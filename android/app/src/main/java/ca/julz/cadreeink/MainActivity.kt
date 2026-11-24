package ca.julz.cadreeink

import android.annotation.SuppressLint
import android.app.Activity
import android.content.ActivityNotFoundException
import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.Color
import android.graphics.ImageDecoder
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.net.Uri
import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.provider.OpenableColumns
import android.text.InputType
import android.util.Base64
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.inputmethod.EditorInfo
import android.webkit.JavascriptInterface
import android.webkit.ValueCallback
import android.webkit.WebChromeClient
import android.webkit.WebResourceError
import android.webkit.WebResourceRequest
import android.webkit.WebView
import android.webkit.WebViewClient
import android.widget.Button
import android.widget.EditText
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast
import org.json.JSONArray
import org.json.JSONObject
import java.io.ByteArrayOutputStream
import java.net.HttpURLConnection
import java.net.URL
import kotlin.concurrent.thread
import kotlin.math.max

/**
 * CadreEink companion app.
 *
 * The frame already serves a phone-friendly web UI (firmware webui.h). This app:
 *  - finds the frame on the WiFi by itself (mDNS service "_http._tcp", instance "cadre-eink"),
 *    remembers it, and falls back to a manual IP field;
 *  - shows the web UI full screen, with the Android back button closing open sheets first;
 *  - receives images from Share (gallery, Google Photos) and hands them to the web UI's
 *    Photos sheet (needs firmware 1.9.3+, which exposes window.appShare);
 *  - supports <input type=file> (photos, firmware .bin) through the system picker.
 */
class MainActivity : Activity() {

    private val main = Handler(Looper.getMainLooper())
    private val prefs by lazy { getSharedPreferences("cadre", Context.MODE_PRIVATE) }

    private lateinit var root: FrameLayout
    private lateinit var web: WebView
    private lateinit var setup: ScrollView
    private lateinit var status: TextView
    private lateinit var progress: ProgressBar
    private lateinit var foundTitle: TextView
    private lateinit var foundList: LinearLayout
    private lateinit var ipField: EditText

    private var host: String? = null          // IP of the frame shown in the WebView
    private var pageReady = false
    private var pendingShare: List<Uri> = emptyList()
    private var fileCallback: ValueCallback<Array<Uri>>? = null

    // mDNS discovery
    private var nsd: NsdManager? = null
    private var discovery: NsdManager.DiscoveryListener? = null
    private val resolveQueue = ArrayDeque<NsdServiceInfo>()
    private var resolving = false
    private val frames = LinkedHashMap<String, String>()   // ip -> name
    private var autoConnect = false
    private var searchGen = 0

    // =================================================================
    // Lifecycle
    // =================================================================
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        nsd = getSystemService(Context.NSD_SERVICE) as NsdManager
        buildViews()
        takeShare(intent)

        val saved = prefs.getString("host", null)
        if (saved != null) {
            showSetup(getString(R.string.checking, saved), auto = false, search = false)
            probe(saved) { ok -> if (ok) showWeb(saved) else showSetup(getString(R.string.unreachable, saved), auto = true) }
        } else {
            showSetup(null, auto = true)
        }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        takeShare(intent)
    }

    override fun onResume() {
        super.onResume()
        web.onResume()
        if (setup.visibility == View.VISIBLE && discovery == null && frames.isEmpty()) startDiscovery()
    }

    override fun onPause() {
        super.onPause()
        web.onPause()
        stopDiscovery()
    }

    override fun onDestroy() {
        stopDiscovery()
        web.destroy()
        super.onDestroy()
    }

    @Deprecated("Deprecated in Java")
    override fun onBackPressed() {
        if (web.visibility == View.VISIBLE && pageReady) {
            // Let the web UI close its open sheet / drawer first
            web.evaluateJavascript("(window.appBack&&appBack())?1:0") { r -> if (r != "1") finish() }
        } else if (setup.visibility == View.VISIBLE && host != null && pageReady) {
            setup.visibility = View.GONE
            web.visibility = View.VISIBLE
            stopDiscovery()
        } else {
            finish()
        }
    }

    // =================================================================
    // Views
    // =================================================================
    private fun dp(v: Int) = TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v.toFloat(), resources.displayMetrics).toInt()
    private fun col(id: Int) = getColor(id)

    @SuppressLint("SetJavaScriptEnabled")
    private fun buildViews() {
        root = FrameLayout(this)
        root.setBackgroundColor(col(R.color.bg))

        // ---- WebView ----
        web = WebView(this)
        web.settings.apply {
            javaScriptEnabled = true
            domStorageEnabled = true
            setSupportZoom(false)
            builtInZoomControls = false
            mediaPlaybackRequiresUserGesture = true
        }
        web.addJavascriptInterface(Bridge(), "CadreApp")
        web.webViewClient = object : WebViewClient() {
            override fun shouldOverrideUrlLoading(view: WebView, request: WebResourceRequest): Boolean {
                val u = request.url
                if (u.host == host) return false
                // Any other link (Wikipedia, NASA, ...) opens in the browser
                try { startActivity(Intent(Intent.ACTION_VIEW, u)) } catch (_: ActivityNotFoundException) {}
                return true
            }

            override fun onPageFinished(view: WebView, url: String) {
                if (host != null && Uri.parse(url).host == host) {
                    pageReady = true
                    syncBars()
                    if (pendingShare.isNotEmpty()) deliverShare()
                }
            }

            override fun onReceivedError(view: WebView, request: WebResourceRequest, error: WebResourceError) {
                if (request.isForMainFrame) {
                    pageReady = false
                    showSetup(getString(R.string.unreachable, host ?: "?"), auto = true)
                }
            }
        }
        web.webChromeClient = object : WebChromeClient() {
            override fun onShowFileChooser(view: WebView, cb: ValueCallback<Array<Uri>>, params: FileChooserParams): Boolean {
                fileCallback?.onReceiveValue(null)
                fileCallback = cb
                val i = params.createIntent()
                if (params.mode == FileChooserParams.MODE_OPEN_MULTIPLE) i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true)
                return try {
                    @Suppress("DEPRECATION")
                    startActivityForResult(i, REQ_FILE)
                    true
                } catch (_: ActivityNotFoundException) {
                    fileCallback = null
                    false
                }
            }
        }
        root.addView(web, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))

        // ---- Setup / discovery screen ----
        val box = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(24), dp(40), dp(24), dp(24))
        }
        box.addView(TextView(this).apply {
            text = getString(R.string.app_name)
            setTextColor(col(R.color.fg))
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 26f)
            typeface = Typeface.DEFAULT_BOLD
        })
        val row = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setPadding(0, dp(18), 0, dp(8))
        }
        progress = ProgressBar(this).apply { isIndeterminate = true }
        row.addView(progress, LinearLayout.LayoutParams(dp(26), dp(26)).apply { marginEnd = dp(12) })
        status = TextView(this).apply {
            setTextColor(col(R.color.mut))
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 15f)
        }
        row.addView(status, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        box.addView(row)

        foundTitle = label(getString(R.string.found)).apply { visibility = View.GONE }
        box.addView(foundTitle)
        foundList = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        box.addView(foundList)

        box.addView(label(getString(R.string.manual)))
        ipField = EditText(this).apply {
            hint = "192.168.2.x"
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_URI
            imeOptions = EditorInfo.IME_ACTION_GO
            setSingleLine()
            setTextColor(col(R.color.fg))
            setHintTextColor(col(R.color.mut))
            setOnEditorActionListener { _, a, _ -> if (a == EditorInfo.IME_ACTION_GO) { connectManual(); true } else false }
        }
        box.addView(ipField, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        box.addView(button(getString(R.string.connect), primary = true) { connectManual() })
        box.addView(button(getString(R.string.search_again), primary = false) { showSetup(null, auto = false) })

        setup = ScrollView(this).apply {
            isFillViewport = true
            setBackgroundColor(col(R.color.bg))
            addView(box)
        }
        root.addView(setup, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))

        setContentView(root)

        // Edge-to-edge (Android 11+): keep content clear of the status/navigation bars and keyboard
        if (Build.VERSION.SDK_INT >= 30) {
            window.setDecorFitsSystemWindows(false)
            root.setOnApplyWindowInsetsListener { v, ins ->
                val b = ins.getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.ime() or WindowInsets.Type.displayCutout())
                v.setPadding(b.left, b.top, b.right, b.bottom)
                WindowInsets.CONSUMED
            }
        }
    }

    private fun label(s: String) = TextView(this).apply {
        text = s
        setTextColor(col(R.color.fg))
        setTextSize(TypedValue.COMPLEX_UNIT_SP, 15f)
        typeface = Typeface.DEFAULT_BOLD
        setPadding(0, dp(22), 0, dp(6))
    }

    private fun button(s: String, primary: Boolean, onClick: () -> Unit) = Button(this).apply {
        text = s
        isAllCaps = false
        setTextSize(TypedValue.COMPLEX_UNIT_SP, 15f)
        setTextColor(if (primary) Color.WHITE else col(R.color.fg))
        background = GradientDrawable().apply {
            cornerRadius = dp(12).toFloat()
            setColor(if (primary) col(R.color.accent) else col(R.color.card))
        }
        stateListAnimator = null
        setOnClickListener { onClick() }
        layoutParams = LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dp(50)).apply { topMargin = dp(10) }
    }

    // =================================================================
    // Screens
    // =================================================================
    private fun showWeb(ip: String) {
        stopDiscovery()
        val same = ip == host && pageReady
        host = ip
        prefs.edit().putString("host", ip).apply()
        setup.visibility = View.GONE
        web.visibility = View.VISIBLE
        if (same) {
            if (pendingShare.isNotEmpty()) deliverShare()
            return
        }
        pageReady = false
        web.loadUrl("http://$ip/")
    }

    private fun showSetup(msg: String?, auto: Boolean, search: Boolean = true) {
        setup.visibility = View.VISIBLE
        web.visibility = View.INVISIBLE
        setLightBars(isLight(col(R.color.bg)))
        root.setBackgroundColor(col(R.color.bg))
        status.text = msg ?: getString(R.string.searching)
        progress.visibility = View.VISIBLE
        frames.clear()
        foundList.removeAllViews()
        foundTitle.visibility = View.GONE
        if (pendingShare.isNotEmpty()) toast(getString(R.string.share_wait))
        autoConnect = auto
        stopDiscovery()
        if (search) startDiscovery()
    }

    private fun connectManual() {
        val ip = ipField.text.toString().trim().removePrefix("http://").trimEnd('/')
        if (ip.isEmpty()) return
        status.text = getString(R.string.checking, ip)
        probe(ip) { ok -> if (ok) showWeb(ip) else status.text = getString(R.string.unreachable, ip) }
    }

    /** GET /api/status (the frame can be busy for a few seconds while the e-ink refreshes: one retry). */
    private fun probe(ip: String, done: (Boolean) -> Unit) {
        thread {
            var ok = false
            for (attempt in 0..1) {
                ok = try {
                    val c = URL("http://$ip/api/status").openConnection() as HttpURLConnection
                    c.connectTimeout = 3000
                    c.readTimeout = 8000
                    val code = c.responseCode
                    c.disconnect()
                    code == 200
                } catch (_: Exception) { false }
                if (ok) break
                Thread.sleep(1500)
            }
            main.post { done(ok) }
        }
    }

    // =================================================================
    // mDNS discovery (the firmware announces "_http._tcp" as "cadre-eink")
    // =================================================================
    private fun startDiscovery() {
        val mgr = nsd ?: return
        if (discovery != null) return
        val gen = ++searchGen
        val l = object : NsdManager.DiscoveryListener {
            override fun onDiscoveryStarted(serviceType: String) {}
            override fun onDiscoveryStopped(serviceType: String) {}
            override fun onStartDiscoveryFailed(serviceType: String, errorCode: Int) { main.post { discovery = null; searchDone(gen) } }
            override fun onStopDiscoveryFailed(serviceType: String, errorCode: Int) {}
            override fun onServiceLost(info: NsdServiceInfo) {}
            override fun onServiceFound(info: NsdServiceInfo) {
                if (!info.serviceName.lowercase().contains("cadre")) return
                main.post { resolveQueue.addLast(info); resolveNext() }
            }
        }
        discovery = l
        try {
            mgr.discoverServices("_http._tcp.", NsdManager.PROTOCOL_DNS_SD, l)
        } catch (_: Exception) {
            discovery = null
        }
        // Stop after 12 s and report what was found
        main.postDelayed({ if (gen == searchGen) { stopDiscovery(); searchDone(gen) } }, 12000)
    }

    private fun stopDiscovery() {
        val l = discovery ?: return
        discovery = null
        resolveQueue.clear()
        try { nsd?.stopServiceDiscovery(l) } catch (_: Exception) {}
    }

    private fun resolveNext() {
        if (resolving) return
        val info = resolveQueue.removeFirstOrNull() ?: return
        resolving = true
        @Suppress("DEPRECATION")
        nsd?.resolveService(info, object : NsdManager.ResolveListener {
            override fun onResolveFailed(si: NsdServiceInfo, errorCode: Int) {
                main.post { resolving = false; resolveNext() }
            }

            override fun onServiceResolved(si: NsdServiceInfo) {
                @Suppress("DEPRECATION")
                val ip = si.host?.hostAddress
                main.post {
                    resolving = false
                    if (ip != null && !ip.contains(':')) addFrame(ip, si.serviceName)
                    resolveNext()
                }
            }
        }) ?: run { resolving = false }
    }

    private fun addFrame(ip: String, name: String) {
        if (setup.visibility != View.VISIBLE || frames.containsKey(ip)) return
        frames[ip] = name
        foundTitle.visibility = View.VISIBLE
        foundList.addView(button("$name  ·  $ip", primary = true) { showWeb(ip) })
        // Only one frame on the network: connect by itself after a short wait for others
        if (autoConnect && frames.size == 1) {
            val gen = searchGen
            main.postDelayed({ if (gen == searchGen && autoConnect && frames.size == 1 && setup.visibility == View.VISIBLE) showWeb(ip) }, 2000)
        }
    }

    private fun searchDone(gen: Int) {
        if (gen != searchGen || setup.visibility != View.VISIBLE) return
        progress.visibility = View.GONE
        status.text = if (frames.isEmpty()) getString(R.string.none_found) else ""
    }

    // =================================================================
    // Share -> frame
    // =================================================================
    private fun takeShare(i: Intent?) {
        if (i == null) return
        val list: List<Uri> = when (i.action) {
            Intent.ACTION_SEND -> {
                val u: Uri? = if (Build.VERSION.SDK_INT >= 33) i.getParcelableExtra(Intent.EXTRA_STREAM, Uri::class.java)
                else @Suppress("DEPRECATION") i.getParcelableExtra(Intent.EXTRA_STREAM)
                listOfNotNull(u)
            }
            Intent.ACTION_SEND_MULTIPLE -> {
                val l: List<Uri>? = if (Build.VERSION.SDK_INT >= 33) i.getParcelableArrayListExtra(Intent.EXTRA_STREAM, Uri::class.java)
                else @Suppress("DEPRECATION") i.getParcelableArrayListExtra(Intent.EXTRA_STREAM)
                l ?: emptyList()
            }
            else -> emptyList()
        }
        if (list.isEmpty()) return
        i.action = Intent.ACTION_MAIN   // don't re-deliver on rotation / recreation
        pendingShare = list.take(20)
        if (pageReady && web.visibility == View.VISIBLE) deliverShare()
    }

    /** Decode (EXIF rotation applied), shrink to 1600 px, JPEG, base64 -> window.appShare([...]). */
    private fun deliverShare() {
        val uris = pendingShare
        pendingShare = emptyList()
        if (uris.isEmpty()) return
        toast(getString(R.string.preparing, uris.size))
        thread {
            val arr = JSONArray()
            uris.forEachIndexed { k, uri ->
                try {
                    val bmp = ImageDecoder.decodeBitmap(ImageDecoder.createSource(contentResolver, uri)) { dec, info, _ ->
                        val s = info.size
                        val f = max(s.width / 1600.0, s.height / 1600.0)
                        if (f > 1) dec.setTargetSize((s.width / f).toInt(), (s.height / f).toInt())
                        dec.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
                    }
                    val out = ByteArrayOutputStream()
                    bmp.compress(Bitmap.CompressFormat.JPEG, 90, out)
                    bmp.recycle()
                    val base = displayName(uri)?.substringBeforeLast('.') ?: "photo_${k + 1}"
                    arr.put(JSONObject()
                        .put("name", "$base.jpg")
                        .put("type", "image/jpeg")
                        .put("b64", Base64.encodeToString(out.toByteArray(), Base64.NO_WRAP)))
                } catch (e: Exception) {
                    main.post { toast("${displayName(uri) ?: uri.lastPathSegment}: ${e.message}") }
                }
            }
            if (arr.length() == 0) return@thread
            val js = "(function(){if(window.appShare){appShare(${arr});return 1}return 0})()"
            main.post {
                web.evaluateJavascript(js) { r -> if (r != "1") toast(getString(R.string.fw_old)) }
            }
        }
    }

    private fun displayName(uri: Uri): String? = try {
        contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
            if (c.moveToFirst()) c.getString(0) else null
        }
    } catch (_: Exception) { null }

    // =================================================================
    // File chooser result (<input type=file>)
    // =================================================================
    @Deprecated("Deprecated in Java")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        if (requestCode != REQ_FILE) {
            @Suppress("DEPRECATION")
            super.onActivityResult(requestCode, resultCode, data)
            return
        }
        val cb = fileCallback ?: return
        fileCallback = null
        if (resultCode != RESULT_OK || data == null) { cb.onReceiveValue(null); return }
        val clip = data.clipData
        val uris = if (clip != null) Array(clip.itemCount) { clip.getItemAt(it).uri } else listOfNotNull(data.data).toTypedArray()
        cb.onReceiveValue(if (uris.isEmpty()) null else uris)
    }

    // =================================================================
    // Status / navigation bar colours follow the web UI theme
    // =================================================================
    private fun syncBars() {
        web.evaluateJavascript("getComputedStyle(document.body).backgroundColor") { r -> applyBar(r.trim('"')) }
    }

    private fun applyBar(css: String) {
        val m = Regex("""rgba?\((\d+),\s*(\d+),\s*(\d+)""").find(css) ?: return
        val (r, g, b) = m.destructured
        val c = Color.rgb(r.toInt(), g.toInt(), b.toInt())
        root.setBackgroundColor(c)
        setLightBars(isLight(c))
    }

    private fun isLight(c: Int) = (0.299 * Color.red(c) + 0.587 * Color.green(c) + 0.114 * Color.blue(c)) > 140

    private fun setLightBars(light: Boolean) {
        if (Build.VERSION.SDK_INT >= 30) {
            val mask = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS or WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS
            window.insetsController?.setSystemBarsAppearance(if (light) mask else 0, mask)
        } else {
            @Suppress("DEPRECATION")
            window.decorView.systemUiVisibility = if (light)
                View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR or View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR else 0
        }
    }

    private fun toast(s: String) = Toast.makeText(this, s, Toast.LENGTH_LONG).show()

    // =================================================================
    // JavaScript bridge (window.CadreApp in the web UI)
    // =================================================================
    inner class Bridge {
        @JavascriptInterface
        fun bar(css: String) { main.post { applyBar(css) } }

        @JavascriptInterface
        fun changeFrame() { main.post { showSetup(null, auto = false) } }
    }

    companion object {
        private const val REQ_FILE = 42
    }
}
