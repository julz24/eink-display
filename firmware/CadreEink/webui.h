#pragma once
// Web page of the e-ink frame (served by the ESP32-S3 at http://cadre-eink.local), French / English

const char INDEX_HTML[] PROGMEM = R"rawliteral(<!doctype html>
<html lang="fr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Cadre e-ink</title>
<script>try{const t=localStorage.getItem("theme");if(t)document.documentElement.dataset.theme=t}catch(e){}</script>
<style>
:root{color-scheme:light;--bg:#f3f2ee;--card:#fff;--fg:#1d1d1b;--mut:#6f6d66;--line:#e3e1da;--acc:#2f5bd3;--accbg:#e8eefc;--bad:#c0392b;--ok:#1f8a4c;--warn:#d99a1e;--sh:0 1px 2px rgba(0,0,0,.04),0 3px 10px rgba(0,0,0,.04)}
:root[data-theme=dark]{--bg:#121212;--card:#1c1c1c;--fg:#ececec;--mut:#9b9b9b;--line:#2d2d2d;--acc:#7c9cff;--accbg:#1f2740;--bad:#ff6b5b;--ok:#4cc38a;--sh:none;color-scheme:dark}
@media(prefers-color-scheme:dark){:root:not([data-theme=light]){--bg:#121212;--card:#1c1c1c;--fg:#ececec;--mut:#9b9b9b;--line:#2d2d2d;--acc:#7c9cff;--accbg:#1f2740;--bad:#ff6b5b;--ok:#4cc38a;--sh:none;color-scheme:dark}}
*{box-sizing:border-box}
body{margin:0;font:15px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--fg)}
.top{position:sticky;top:0;z-index:5;background:var(--bg);display:flex;align-items:center;gap:10px;padding:12px 16px;max-width:980px;margin:0 auto}
.top h1{font-size:18px;margin:0;flex:1;letter-spacing:-.01em}
.dot{width:9px;height:9px;border-radius:50%;background:var(--mut);flex:none}
.dot.ok{background:var(--ok)}.dot.busy{background:var(--warn)}
.ib{width:38px;height:38px;display:grid;place-items:center;border-radius:10px;border:1px solid var(--line);background:var(--card);color:var(--fg);cursor:pointer;padding:0;flex:none}
.ib svg{width:20px;height:20px}
main{max-width:980px;margin:0 auto;padding:0 16px 48px;display:grid;gap:24px}
h2{font-size:12.5px;text-transform:uppercase;letter-spacing:.07em;color:var(--mut);margin:0 0 10px;font-weight:600}
.live{background:var(--card);border:1px solid var(--line);border-radius:16px;box-shadow:var(--sh);padding:12px}
.screen{aspect-ratio:5/3;background:#e9e8e3;border-radius:9px;overflow:hidden;border:1px solid var(--line)}
.screen img{width:100%;height:100%;object-fit:contain;display:block;background:#fff}
.lbar{display:flex;align-items:center;gap:10px;margin-top:10px}
.now{flex:1;min-width:0}.now b{display:block;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}.now span{color:var(--mut);font-size:13px}
button{font:inherit;padding:8px 14px;border-radius:10px;border:1px solid var(--line);background:var(--card);color:var(--fg);cursor:pointer}
button.pri{background:var(--acc);border-color:var(--acc);color:#fff}
button.del{color:var(--bad)}
button:disabled{opacity:.4;cursor:default}
.btn-i{display:inline-flex;align-items:center;gap:6px}.btn-i svg{width:16px;height:16px}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(150px,1fr));gap:10px}
.tile{position:relative;text-align:left;padding:14px;display:flex;flex-direction:column;gap:7px;min-height:142px;border-radius:16px;border:1px solid var(--line);background:var(--card);box-shadow:var(--sh);cursor:pointer;transition:transform .12s,border-color .12s;color:var(--fg)}
.tile:hover{border-color:var(--acc)}
.tile:active{transform:scale(.98)}
.tile:focus-visible{outline:2px solid var(--acc);outline-offset:2px}
.tile.off .ico,.tile.off b,.tile.off small{opacity:.45}
.tile.cur{border-color:var(--acc);box-shadow:0 0 0 1px var(--acc)}
.ico{width:46px;height:46px;border-radius:13px;display:grid;place-items:center;background:color-mix(in srgb,var(--tc) 14%,transparent);color:var(--tc);flex:none}
:root[data-theme=dark] .ico{color:color-mix(in srgb,var(--tc) 55%,#fff);background:color-mix(in srgb,var(--tc) 28%,transparent)}
@media(prefers-color-scheme:dark){:root:not([data-theme=light]) .ico{color:color-mix(in srgb,var(--tc) 55%,#fff);background:color-mix(in srgb,var(--tc) 28%,transparent)}}
.ico svg{width:26px;height:26px}
.ico.lg{background:#fff!important;box-shadow:inset 0 0 0 1px rgba(0,0,0,.08)}
.ico.lg img{max-width:36px;max-height:34px;display:block}
.tile b{font-size:15px;line-height:1.2}
.tile small{color:var(--mut);font-size:12.5px;line-height:1.3;overflow:hidden;display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical;word-break:break-word}
.tf{margin-top:auto;display:flex;align-items:center;justify-content:space-between;font-size:12px;color:var(--mut)}
.badge{position:absolute;top:12px;right:12px;font-size:11px;font-weight:600;color:var(--acc);background:var(--accbg);padding:2px 8px;border-radius:99px}
.add{border-style:dashed;align-items:center;justify-content:center;color:var(--mut);box-shadow:none;background:transparent}
.add svg{width:28px;height:28px}
.sw{position:relative;width:40px;height:23px;flex:none;display:inline-block}
.sw input{opacity:0;width:0;height:0;position:absolute}
.sw span{position:absolute;inset:0;border-radius:99px;background:var(--line);transition:.15s;cursor:pointer}
.sw span:after{content:"";position:absolute;width:17px;height:17px;left:3px;top:3px;border-radius:50%;background:#fff;transition:.15s;box-shadow:0 1px 2px rgba(0,0,0,.25)}
.sw input:checked+span{background:var(--acc)}
.sw input:checked+span:after{transform:translateX(17px)}
.sw input:focus-visible+span{outline:2px solid var(--acc);outline-offset:2px}
.ov{position:fixed;inset:0;background:rgba(0,0,0,.42);display:none;z-index:20;align-items:flex-end;justify-content:center}
.ov.on{display:flex}
.sheet{background:var(--card);width:100%;max-width:560px;max-height:92vh;overflow:auto;border-radius:20px 20px 0 0;padding:18px 16px 16px}
@media(min-width:640px){.ov{align-items:center}.sheet{border-radius:20px}}
.sh{display:flex;align-items:center;gap:12px;margin-bottom:16px}.sh h3{margin:0;font-size:17px;flex:1}
.fields{display:grid;gap:12px}
label.f{display:flex;flex-direction:column;gap:5px;font-size:13px;color:var(--mut)}
label.f input,label.f select{font:inherit;padding:9px 11px;border-radius:10px;border:1px solid var(--line);background:var(--bg);color:var(--fg);min-width:0;width:100%}
.two{display:grid;grid-template-columns:1fr 1fr;gap:12px}
.inl{display:flex;align-items:center;justify-content:space-between;gap:10px;font-size:14px}
.acts{display:flex;gap:8px;flex-wrap:wrap;margin-top:18px;padding-top:14px;border-top:1px solid var(--line)}
.acts .sp{flex:1}
.hint{color:var(--mut);font-size:12.5px;margin:0}
.types{display:grid;grid-template-columns:repeat(auto-fill,minmax(120px,1fr));gap:8px}
.types .tile{min-height:104px;padding:12px}
.drw{position:fixed;top:0;right:0;bottom:0;width:min(440px,100%);background:var(--card);border-left:1px solid var(--line);z-index:30;transform:translateX(100%);transition:transform .2s;overflow:auto;padding:16px;visibility:hidden}
.drw.on{transform:none;visibility:visible}
.kv{display:grid;grid-template-columns:auto 1fr;gap:6px 14px;font-size:14px}.kv span{color:var(--mut)}
.err{color:var(--bad);font-size:13.5px;word-break:break-word;margin:12px 0 0}
pre.log{background:var(--bg);border:1px solid var(--line);border-radius:10px;padding:10px;font-size:11.5px;line-height:1.45;max-height:48vh;overflow:auto;white-space:pre-wrap;word-break:break-word;margin:0}
.ph{border:1px solid var(--line);border-radius:10px;padding:6px;font-size:12px;display:flex;flex-direction:column;gap:5px;word-break:break-all}
.ph canvas{width:100%;background:#fff;display:block;border-radius:5px}
.pad{position:relative;width:100%;aspect-ratio:5/3;border:1px solid var(--line);border-radius:10px;overflow:hidden;background:#fff;touch-action:none}
.pad canvas{width:100%;height:100%;display:block;touch-action:none;cursor:crosshair}
.tools{display:flex;flex-wrap:wrap;gap:6px;align-items:center}
.tools button{padding:7px 11px}
.tools select{font:inherit;padding:7px 9px;border-radius:10px;border:1px solid var(--line);background:var(--bg);color:var(--fg)}
.pad .fsx{display:none;position:absolute;top:10px;right:10px;padding:8px 14px}
.pad:fullscreen{display:flex;align-items:center;justify-content:center;border:none;border-radius:0;background:#222}
.pad:fullscreen canvas{width:min(100vw,166.67vh);height:auto;aspect-ratio:5/3;background:#fff}
.pad:fullscreen .fsx{display:block}
.tools button.on{background:var(--accbg);border-color:var(--acc);color:var(--acc)}
label.f textarea{font:inherit;padding:9px 11px;border-radius:10px;border:1px solid var(--line);background:var(--bg);color:var(--fg);width:100%;min-height:130px;resize:vertical}
.pgrid{display:grid;grid-template-columns:repeat(auto-fill,minmax(120px,1fr));gap:8px;margin-top:12px}
progress{width:100%;height:10px}
#toast{position:fixed;bottom:18px;left:50%;transform:translateX(-50%);background:var(--fg);color:var(--bg);padding:9px 15px;border-radius:10px;opacity:0;transition:opacity .25s;pointer-events:none;z-index:40;max-width:90vw}
#toast.on{opacity:1}
.sechead{display:flex;align-items:center;justify-content:space-between;gap:10px;margin-bottom:10px}.sechead h2{margin:0}
button.sm{padding:5px 12px;font-size:13px;border-radius:99px}
.reorder .tile[data-i]{cursor:grab;touch-action:none;user-select:none;-webkit-user-select:none}
.reorder .tile[data-i]:active{transform:none}
.reorder .tf .sw,.reorder .add{display:none}
.grip{position:absolute;top:12px;right:12px;color:var(--mut)}.grip svg{width:18px;height:18px}
.tile.dragging{position:fixed;z-index:50;pointer-events:none;box-shadow:0 14px 34px rgba(0,0,0,.28);transform:scale(1.04);margin:0}
.tile.slot{border:2px dashed var(--acc);background:var(--accbg);box-shadow:none}
.galw{max-height:320px;overflow:auto;border-radius:10px}.gal{display:grid;grid-template-columns:repeat(auto-fill,minmax(100px,1fr));gap:6px;padding:2px}
.gi{padding:0;border:2px solid transparent;border-radius:9px;overflow:hidden;position:relative;background:var(--bg);display:block;min-height:0}
.gi img{width:100%;height:auto;aspect-ratio:5/3;object-fit:cover;display:block}
.gi.on{border-color:var(--acc)}
.gi.on:after{content:"✓";position:absolute;top:4px;right:4px;background:var(--acc);color:#fff;border-radius:50%;width:20px;height:20px;font-size:12px;display:grid;place-items:center}
.gi.rand{display:grid;place-items:center;min-height:62px;font-size:12.5px;color:var(--mut);text-align:center;line-height:1.25}
.chips{display:flex;flex-wrap:wrap;gap:6px}.chip{display:inline-flex;align-items:center;gap:6px;font-size:12.5px;padding:4px 6px 4px 10px;border-radius:99px;background:var(--bg);border:1px solid var(--line);max-width:100%}
.chip span{overflow:hidden;text-overflow:ellipsis;white-space:nowrap;max-width:240px}.chip button{padding:0 6px;border:0;background:none;color:var(--mut)}
.row{display:flex;gap:8px}.row input{flex:1}
.ib.lang{font-size:12.5px;font-weight:700;letter-spacing:.03em}
</style></head><body>
<div class="top"><span class="dot" id="dot" data-tt="État de la connexion"></span><h1 data-t="Cadre e-ink">Cadre e-ink</h1>
<button class="ib lang" id="langBtn" onclick="toggleLang()"></button>
<button class="ib" id="themeBtn" onclick="cycleTheme()"></button>
<button class="ib" id="infoBtn" onclick="openInfo()" data-tt="État et journal"></button></div>
<main>
<section data-ta="Écran en direct"><div class="live"><div class="screen"><img id="prev" data-talt="Aperçu de l'écran"></div>
<div class="lbar"><div class="now"><b id="nowT">—</b><span id="nowS"></span></div>
<button class="btn-i" id="nextBtn" onclick="nextSlide()"></button><button class="ib" id="refBtn" onclick="loadPrev()" data-tt="Rafraîchir l'aperçu"></button></div></div></section>
<section><div class="sechead"><h2 data-t="Diaporama">Diaporama</h2><button class="sm" id="reBtn" onclick="toggleReorder()"></button></div><div class="grid" id="tiles"></div></section>
<section><h2 data-t="Système">Système</h2><div class="grid" id="sys"></div></section>
</main>
<div class="ov" id="ov" onclick="if(event.target===this)closeM()"><div class="sheet" id="sheet" role="dialog" aria-modal="true"></div></div>
<div class="ov" id="ovi" onclick="closeInfo()" style="background:rgba(0,0,0,.25);z-index:25"></div>
<aside class="drw" id="drw" data-ta="État"></aside>
<div id="toast" role="status"></div>

<script>
// ---------- Language (FR/EN): French is the source text, EN_T gives the English ----------
let LANG='fr';
try{LANG=localStorage.getItem('lang')||'fr';}catch(e){}
const EN_T={
'Cadre e-ink':'E-ink frame','État de la connexion':'Connection status','État et journal':'Status and log','Écran en direct':'Live screen',"Aperçu de l'écran":'Screen preview',
"Rafraîchir l'aperçu":'Refresh preview','Diaporama':'Slideshow','Système':'System','Réorganiser':'Reorder','Terminé':'Done','État':'Status','Suivante':'Next',
'Connexion…':'Connecting…','Connecté':'Connected','Occupé':'Busy','Cadre occupé (rafraîchissement de l’écran en cours)…':'Frame busy (screen refresh in progress)…',
'Prochain changement dans {0} min {1} s':'Next change in {0} min {1} s','Config illisible, recharge la page':'Could not read the config, reload the page',
'Météo':'Weather','Compte à rebours':'Countdown','Ce jour-là':'On this day','Bourse':'Stocks','Sports':'Sports','Photo':'Photo','NASA, image du jour':'NASA picture of the day',
'Wikipédia, image du jour':'Wikipedia picture of the day','Bande dessinée':'Comic','Une du journal':'Newspaper front page','Note':'Note',
'Personnalisé':'Custom','Halloween':'Halloween','Noël':'Christmas','Saint-Valentin':"Valentine's Day",'Pâques':'Easter','Relâche scolaire':'March Break','St-Jean-Baptiste':'St-Jean-Baptiste Day','Vacances':'Vacation',
'Remplir l’écran (bords rognés)':'Fill the screen (edges cropped)','Image entière (bandes blanches)':'Whole image (white bars)','Pleine largeur, haut de l’image':'Full width, top of the image',
'Aucun journal':'No newspaper','Formule 1':'Formula 1',
'Code ESPN de l’équipe : mtl, tor, bos, ott, wsh…':'ESPN team code: mtl, tor, bos, ott, wsh…','Code ESPN : tor, nyy, bos, lad, sea…':'ESPN code: tor, nyy, bos, lad, sea…','Code ESPN : buf, kc, phi, gb, dal…':'ESPN code: buf, kc, phi, gb, dal…',
'Abréviation CFL : MTL, TOR, HAM, OTT, WPG, SSK… (source : CFL officielle). Un code inconnu affiche la liste complète.':'CFL abbreviation: MTL, TOR, HAM, OTT, WPG, SSK… (source: official CFL). An unknown code shows the full list.',
'Abréviation (ARS, LIV, MNC, CHE, TOT…) ou ID ESPN numérique (359 = Arsenal).':'Abbreviation (ARS, LIV, MNC, CHE, TOT…) or numeric ESPN ID (359 = Arsenal).',
' Mo':' MB',' Ko':' KB',
'Course, résultat et classement':'Race, result and standings','Équipe {0}':'Team {0}','Tous les matchs, en rotation':'All games, rotating','Ma ville':'My city','Événement':'Event',' · date auto':' · auto date',' · fond noir':' · black background',
'Texte vide':'Empty text','Dessin':'Drawing','Dessin vide':'Empty drawing','{0} image web':'{0} web image','{0} images web en rotation':'{0} web images, rotating','Photos locales':'Local photos',
'À l’écran':'On screen','texte grand':'large text','texte très grand':'extra large text','Active dans le diaporama':'Active in the slideshow','Ajouter':'Add',
'Photos':'Photos','{0} photo':'{0} photo','{0} photos':'{0} photos','Réglages':'Settings','Ville':'City','Mise à jour':'Update','Firmware {0}':'Firmware {0}',
'Enregistrement déjà en cours…':'Already saving…','Cadre occupé, nouvel essai…':'Frame busy, retrying…','Enregistré, redémarrage…':'Saved, rebooting…','Enregistré':'Saved','Non enregistré : {0}':'Not saved: {0}',
'Diapo activée':'Slide on','Diapo désactivée':'Slide off','Fermer':'Close',
'Utilise la ville et les coordonnées des Réglages. Données Open-Meteo, sans clé.':'Uses the city and coordinates from Settings. Open-Meteo data, no key.',
'Fête':'Holiday','Titre (vide = « {0} »)':'Title (empty = "{0}")','Titre':'Title','Mon événement':'My event','Date (vide = automatique, chaque année)':'Date (empty = automatic, every year)','Date':'Date',
'Par défaut : la semaine du 1er lundi de mars. Vérifie le calendrier de ton centre de services scolaire et corrige la date au besoin.':'Default: the week of the 1st Monday of March. Check your school calendar and correct the date if needed.',
'Pâques est calculé automatiquement chaque année.':'Easter is calculated automatically every year.','Décor':'Decoration','Celui de la fête':"The holiday's own",'Aucun':'None',
'Fond noir (texte et dessins blancs)':'Black background (white text and drawings)',
'La taille du texte agrandit le titre et le nombre de jours. Le jour même, un message de fête remplace le décompte.':'The text size enlarges the title and the number of days. On the day itself, a holiday greeting replaces the countdown.',
'Le texte suit la langue de l’écran (FR/EN).':'The text follows the screen language (FR/EN).','Symboles Yahoo (max 6, séparés par des virgules)':'Yahoo symbols (max 6, comma separated)',
'Exemples : ^GSPC (S&amp;P 500), ^GSPTSE (TSX), SHOP.TO, BTC-USD, CAD=X. Pour choisir le nom affiché : <b>RY.TO:Banque Royale</b>.':'Examples: ^GSPC (S&amp;P 500), ^GSPTSE (TSX), SHOP.TO, BTC-USD, CAD=X. To choose the displayed name: <b>RY.TO:Royal Bank</b>.',
'Afficher le nom de la société (sinon le symbole)':'Show the company name (otherwise the symbol)','Ligue':'League','Logo de la ligue en haut (sinon son nom)':'League logo at the top (otherwise its name)',
'Adresse du logo (facultatif)':'Logo address (optional)','vide = logo officiel ESPN':'empty = official ESPN logo',
'ESPN ne fournit pas de logo CFL : colle l’adresse d’une image PNG ou JPEG, sinon « CFL » s’affiche en texte.':'ESPN has no CFL logo: paste the address of a PNG or JPEG image, otherwise "CFL" is shown as text.',
'Vide = logo officiel fourni par ESPN, converti en noir et blanc et gardé en mémoire.':'Empty = official logo from ESPN, converted to black and white and kept in memory.',
'Prochaine course et dernier podium. Pendant 3 jours après un Grand Prix : le résultat complet. Le classement des pilotes est toujours affiché.':'Next race and last podium. For 3 days after a Grand Prix: the full result. The driver standings are always shown.',
'Équipe':'Team','Chargement des équipes…':'Loading teams…','« Tous les matchs » : matchs du jour (ou du prochain jour de matchs), répartis en pages si la liste dépasse l’écran.':'"All games": today\'s games (or the next game day), split into pages if the list does not fit.',
'Source':'Source','Photos locales (rotation)':'Local photos (rotating)','URL web (JPEG)':'Web URL (JPEG)','Cadrage':'Fit','Gère tes photos dans Système › Photos.':'Manage your photos in System › Photos.',
'L’image astronomique du jour de la NASA (la plus récente qui n’est pas une vidéo). Sans clé.':"NASA's astronomy picture of the day (the most recent one that is not a video). No key.",'Afficher le titre':'Show the title',
'L’image du jour de Wikipédia, avec sa description. Sans clé.':"Wikipedia's picture of the day, with its description. No key.",'Langue de la description':'Description language','Afficher la description':'Show the description',
'Le dernier épisode, affiché en entier. Sources : flux officiels (comme InkyPi).':'The latest episode, shown in full. Sources: official feeds (like InkyPi).','Journal':'Newspaper',
'La une du jour via Freedom Forum (394 journaux, comme InkyPi). Aucun journal québécois francophone n’y est offert.':"Today's front page from Freedom Forum (394 newspapers, like InkyPi). No French-language Quebec newspaper is available.",
'fin':'thin','moyen':'medium','gros':'thick','très gros':'extra thick','Type de note':'Note type','Dessin à main levée':'Hand drawing','Texte tapé':'Typed text','Texte':'Text',
'Souper à 18 h&#10;Ramasser le lait':'Dinner at 6 PM&#10;Pick up milk','Alignement':'Alignment','Centré':'Centered','À gauche':'Left','Fond noir (texte blanc)':'Black background (white text)',
'La taille s’ajuste toute seule : plus la note est courte, plus elle est grosse. Un retour de ligne = une nouvelle ligne.':'The size adjusts itself: the shorter the note, the bigger it is. A line break = a new line.',
'Crayon':'Pen','Gomme':'Eraser','Épaisseur':'Thickness','Annuler le dernier trait':'Undo the last stroke','Annuler':'Undo','Annuler::fermer':'Cancel','Tout effacer':'Clear all','Zone de dessin':'Drawing area','Dessiner en plein écran':'Draw full screen',
'Fond noir (dessin en blanc)':'Black background (white drawing)','Dessine au doigt, au stylet ou à la souris. La zone a les proportions de l’écran (800×480). Le stylet suit la pression.':'Draw with a finger, a stylus or the mouse. The area has the screen proportions (800×480). The stylus follows pressure.',
'Rien à annuler':'Nothing to undo','Écris quelque chose':'Write something','Dessine quelque chose':'Draw something','Le dessin est vide':'The drawing is empty','Envoi du dessin : {0}':'Sending the drawing: {0}',
'Durée d’affichage (minutes)':'Display time (minutes)','Taille du texte (les écrans se simplifient en Grande et Très grande)':'Text size (screens get simpler in Large and Extra large)','Normale':'Normal','Grande':'Large','Très grande':'Extra large',
'Évite moins de 3 min : chaque changement fait un rafraîchissement complet de l’écran (~4 s).':'Avoid less than 3 min: every change does a full screen refresh (~4 s).',
'Monter':'Move up','Descendre':'Move down','Supprimer':'Delete','Afficher':'Show','Enregistrer':'Save','Choisis au moins une image':'Pick at least one image','Affichage en cours…':'Showing…','Supprimer cette diapo ?':'Delete this slide?',
'Tous les matchs (rotation)':'All games (rotating)','Code {0} (introuvable dans la liste)':'Code {0} (not in the list)','Équipe : code (vide = tous les matchs)':'Team: code (empty = all games)','Réessayer la liste':'Retry the list',
'Liste des équipes indisponible ({0}). Le cadre est peut-être en train de rafraîchir l’écran.':'Team list unavailable ({0}). The frame may be refreshing the screen.',
'Aléatoire<br>à chaque fois':'Random<br>every time','Image {0}':'Image {0}','Touche les images pour les choisir. Plusieurs images = rotation à chaque passage de la diapo. Source : Picsum, en noir et blanc.':'Tap the images to pick them. Several images = rotation on every pass of the slide. Source: Picsum, in black and white.',
'Ajouter ta propre URL (JPEG)':'Add your own URL (JPEG)','Aléatoire':'Random','Retirer':'Remove','Aucune image choisie.':'No image selected.','URL invalide':'Invalid URL',
'automatique':'automatic','clair':'light','sombre':'dark','Thème : {0}':'Theme: {0}','Glisse les tuiles pour changer l’ordre':'Drag the tiles to change the order',
'Ajouter une diapo':'Add a slide','Ville (affichée sur la météo)':'City (shown on the weather)','Fuseau horaire':'Time zone','Heure d’été (désactivé = heure normale)':'Daylight saving time (off = standard time)','Heure d’été':'Daylight saving time','Personnalisé':'Custom','Amérique du Nord':'North America','Amérique du Sud':'South America','Afrique':'Africa','Asie':'Asia','Océanie':'Oceania','Montréal, Toronto, New York':'Montréal, Toronto, New York','Halifax, Atlantic':'Halifax, Atlantic','St. John’s (Terre-Neuve)':'St. John’s (Newfoundland)','Regina (Saskatchewan)':'Regina (Saskatchewan)','La Havane':'Havana','Panama, Jamaïque':'Panama, Jamaica','Porto Rico':'Puerto Rico','Londres':'London','Lisbonne':'Lisbon','Athènes, Helsinki, Kyiv':'Athens, Helsinki, Kyiv','Paris, Berlin, Madrid, Rome':'Paris, Berlin, Madrid, Rome','Moscou':'Moscow','Le Caire':'Cairo','Tel Aviv, Jérusalem':'Tel Aviv, Jerusalem','Riyad, Bagdad':'Riyadh, Baghdad','Téhéran':'Tehran','Dubaï':'Dubai','Katmandou':'Kathmandu','Dacca':'Dhaka','Bangkok, Hanoï':'Bangkok, Hanoi','Singapour, Kuala Lumpur':'Singapore, Kuala Lumpur','Manille':'Manila','Séoul':'Seoul','Adélaïde':'Adelaide','Afficher l’heure de mise à jour et l’IP':'Show the update time and IP','Dernière mise à jour de l’écran':'Screen last updated','Changer de cadre (app)':'Switch frame (app)','{0} image(s) reçue(s) du téléphone. Choisis le tramage puis « Convertir et envoyer ».':'{0} image(s) received from the phone. Pick the dithering, then tap “Convert and send”.','Pied de page':'Footer',
'Nom du réseau (SSID)':'Network name (SSID)','Mot de passe (vide = inchangé)':'Password (empty = unchanged)','Changer le WiFi redémarre le cadre.':'Changing the WiFi reboots the frame.',
'Photos locales':'Local photos','Les images sont recadrées en 800×480 et converties en noir et blanc dans ton navigateur avant l’envoi. Tous les formats que ton navigateur ouvre sont acceptés.':'Images are cropped to 800×480 and converted to black and white in your browser before sending. Any format your browser can open is accepted.',
'Tramage (meilleur pour les photos)':'Dithering (better for photos)','Tramage':'Dithering','Convertir et envoyer':'Convert and send','Choisis des images':'Pick images','Conversion {0}/{1} : {2}':'Converting {0}/{1}: {2}',
'{0}/{1} photo(s) envoyée(s)':'{0}/{1} photo(s) sent','Aucune photo.':'No photos.','Supprimer {0} ?':'Delete {0}?',
'Mise à jour du firmware':'Firmware update',
'Version actuelle : <b>{0}</b>. Dans l’Arduino IDE : Croquis › Exporter les binaires compilés, puis envoie <b>CadreEink.ino.bin</b> (pas le .merged.bin, .bootloader.bin ni .partitions.bin). Les réglages et les photos sont conservés.':'Current version: <b>{0}</b>. In the Arduino IDE: Sketch › Export Compiled Binary, then send <b>CadreEink.ino.bin</b> (not the .merged.bin, .bootloader.bin or .partitions.bin). Settings and photos are kept.',
'Mettre à jour':'Update','Choisis un fichier .bin':'Pick a .bin file','Prends le fichier CadreEink.ino.bin':'Use the CadreEink.ino.bin file','Fichier trop gros pour la partition (3 Mo max)':'File too large for the partition (3 MB max)',
'Flasher {0} ({1}) ?':'Flash {0} ({1})?','Envoi…':'Sending…','Envoi {0} %':'Sending {0} %','Flash réussi, redémarrage… la page va se recharger.':'Flash done, rebooting… the page will reload.','Échec : {0}':'Failed: {0}',
'Connexion perdue pendant l’envoi. Réessaie (l’écran était peut-être en train de se rafraîchir).':'Connection lost during the upload. Try again (the screen may have been refreshing).',
'L’appareil ne répond pas encore, recharge la page manuellement.':'The device is not answering yet, reload the page manually.',
'Journal':'Log','Actualiser':'Refresh','Chargement…':'Loading…','Redémarrer le cadre':'Reboot the frame','Diapo':'Slide','Prochaine dans':'Next in','IP':'IP',' (mode config)':' (setup mode)',
'WiFi':'WiFi','Heap libre':'Free heap','PSRAM libre':'Free PSRAM','Stockage':'Storage','Heure':'Time','non synchronisée':'not synchronized','Firmware':'Firmware',' (mise à jour en cours)':' (update in progress)','Uptime':'Uptime',
'{0} j {1} h {2} min':'{0} d {1} h {2} min','{0} min {1} s':'{0} min {1} s','Dernière erreur : {0}':'Last error: {0}','(vide)':'(empty)','Journal indisponible (cadre occupé ?)':'Log unavailable (frame busy?)',
'Redémarrer le cadre ?':'Reboot the frame?','Redémarrage…':'Rebooting…','Diapo suivante…':'Next slide…',
'Canada':'Canada','États-Unis':'United States','Afrique du Sud':'South Africa','Allemagne':'Germany','Argentine':'Argentina','Australie':'Australia','Autriche':'Austria','Belgique':'Belgium','Brésil':'Brazil','Chili':'Chile','Chine':'China',
'Colombie':'Colombia','Corée du Sud':'South Korea','Croatie':'Croatia','Espagne':'Spain','Estonie':'Estonia','Fidji':'Fiji','Grèce':'Greece','Géorgie':'Georgia','Inde':'India','Irlande':'Ireland','Israël':'Israel','Italie':'Italy',
'Kosovo':'Kosovo','Koweït':'Kuwait','Luxembourg':'Luxembourg','Malaisie':'Malaysia','Maroc':'Morocco','Mexique':'Mexico','Nouvelle-Zélande':'New Zealand','Pakistan':'Pakistan','Panama':'Panama','Pays-Bas':'Netherlands',
'Philippines':'Philippines','Qatar':'Qatar','Roumanie':'Romania','Royaume-Uni':'United Kingdom','Russie':'Russia','Singapour':'Singapore','Slovaquie':'Slovakia','Suisse':'Switzerland','Suède':'Sweden','Taïwan':'Taiwan','Turquie':'Turkey','Émirats arabes unis':'United Arab Emirates'
};
function t(s,...a){let r=LANG==='en'&&EN_T[s]!==undefined?EN_T[s]:s.split('::')[0];   // 'text::context' = same French text, different English
a.forEach((v,i)=>{r=r.split('{'+i+'}').join(v);});return r;}
// Static texts of the page: data-t (text), data-tt (title + aria-label), data-ta (aria-label), data-talt (alt)
function applyStatic(){document.documentElement.lang=LANG;document.title=t('Cadre e-ink');
 document.querySelectorAll('[data-t]').forEach(e=>e.textContent=t(e.dataset.t));
 document.querySelectorAll('[data-tt]').forEach(e=>{e.title=t(e.dataset.tt);e.setAttribute('aria-label',t(e.dataset.tt));});
 document.querySelectorAll('[data-ta]').forEach(e=>e.setAttribute('aria-label',t(e.dataset.ta)));
 document.querySelectorAll('[data-talt]').forEach(e=>e.alt=t(e.dataset.talt));
 const b=$('langBtn');b.textContent=LANG==='en'?'EN':'FR';b.title=LANG==='en'?'Language: English (switch to French)':'Langue : français (passer en anglais)';b.setAttribute('aria-label',b.title);
 $('reBtn').textContent=t(reorder?'Terminé':'Réorganiser');$('nextBtn').innerHTML=svg(I.next)+'<span>'+t('Suivante')+'</span>';setThemeBtn();}
// The language is saved in the frame's config: the screen and every browser follow it
async function toggleLang(){const nl=LANG==='en'?'fr':'en';const n=clone(cfg);n.lang=nl;
 LANG=nl;try{localStorage.setItem('lang',nl);}catch(e){}applyStatic();renderTiles();renderSys();if($('drw').classList.contains('on'))openInfo();
 if(await saveCfg(true,n)){toast(nl==='en'?'English':'Français');if(st.slide>=0)try{await api('/api/show?i='+st.slide,{method:'POST'});}catch(e){}}}
const I={
pen:'<path d="M4 20l1.2-4.3L16.3 4.6a2.1 2.1 0 0 1 3 3L8.3 18.8z"/><path d="M14.2 6.8l3 3"/><path d="M13 20h7"/>',
info:'<circle cx="12" cy="12" r="9"/><path d="M12 11v5.5"/><path d="M12 7.6v.2"/>',
refresh:'<path d="M20 11a8 8 0 1 0-2.3 5.7"/><path d="M20 4v7h-7"/>',
next:'<path d="M6 5l9 7-9 7z"/><path d="M18 5v14"/>',
x:'<path d="M6 6l12 12M18 6L6 18"/>',
plus:'<path d="M12 5v14M5 12h14"/>',
weather:'<path d="M7.5 2.5v1.3M2.9 4.4l.9.9M1.2 8.8h1.3M12.1 4.4l-.9.9"/><path d="M4.4 11.4a3.6 3.6 0 1 1 6.7-2.7"/><path d="M8 20.5h9.5a3.6 3.6 0 0 0 .3-7.2 5 5 0 0 0-9.6 1.2A3 3 0 0 0 8 20.5z"/>',
hourglass:'<path d="M6 3h12M6 21h12"/><path d="M7.5 3c0 4.5 4.5 5 4.5 9s-4.5 4.5-4.5 9M16.5 3c0 4.5-4.5 5-4.5 9s4.5 4.5 4.5 9"/>',
cal:'<rect x="3.5" y="5" width="17" height="15.5" rx="2"/><path d="M3.5 10h17M8 3v4M16 3v4"/><path d="M8 13.8h2.6v2.6H8z"/>',
chart:'<path d="M4 4v16h16"/><path d="M7.5 14.5l3.5-4 3 2.5 5-6"/><path d="M15.5 7h3.5v3.5"/>',
photo:'<rect x="3" y="4.5" width="18" height="15" rx="2"/><circle cx="9" cy="10" r="1.8"/><path d="M21 16l-4.5-4.5L8 19.5"/>',
hockey:'<path d="M7 3l6.4 13a2 2 0 0 0 1.8 1.1H20"/><path d="M17 3l-3.2 6.5"/><path d="M11.2 13.4l-.9 1.9a2 2 0 0 1-1.8 1.1H4"/><ellipse cx="12" cy="20.6" rx="3" ry="1.2"/>',
baseball:'<circle cx="12" cy="12" r="8.5"/><path d="M7.2 5.2c1.9 2.3 1.9 11.3 0 13.6M16.8 5.2c-1.9 2.3-1.9 11.3 0 13.6"/>',
football:'<path d="M4.5 19.5c-1.5-6 2.5-15 15-15 1.5 6-2.5 15-15 15z"/><path d="M9.5 14.5l5-5M10.3 11.3l2.4 2.4M12.3 9.3l2.4 2.4"/>',
soccer:'<circle cx="12" cy="12" r="8.5"/><path d="M12 8l3.3 2.4-1.3 3.9h-4l-1.3-3.9z"/><path d="M12 3.5V8M15.3 10.4l4-1.5M14 14.3l2.4 3.6M10 14.3l-2.4 3.6M8.7 10.4l-4-1.5"/>',
flag:'<path d="M5 21V3.5"/><path d="M5 4h14v10H5"/><path fill="currentColor" stroke="none" d="M5 4h3.5v2.5H5zM12 4h3.5v2.5H12zM8.5 6.5H12V9H8.5zM15.5 6.5H19V9h-3.5zM5 9h3.5v2.5H5zM12 9h3.5v2.5H12zM8.5 11.5H12V14H8.5zM15.5 11.5H19V14h-3.5z"/>',
gear:'<circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.7 1.7 0 0 0 .3 1.8l.1.1a2 2 0 1 1-2.8 2.8l-.1-.1a1.7 1.7 0 0 0-1.8-.3 1.7 1.7 0 0 0-1 1.5V21a2 2 0 1 1-4 0v-.1a1.7 1.7 0 0 0-1.1-1.5 1.7 1.7 0 0 0-1.8.3l-.1.1a2 2 0 1 1-2.8-2.8l.1-.1a1.7 1.7 0 0 0 .3-1.8 1.7 1.7 0 0 0-1.5-1H3a2 2 0 1 1 0-4h.1a1.7 1.7 0 0 0 1.5-1.1 1.7 1.7 0 0 0-.3-1.8l-.1-.1a2 2 0 1 1 2.8-2.8l.1.1a1.7 1.7 0 0 0 1.8.3H9a1.7 1.7 0 0 0 1-1.5V3a2 2 0 1 1 4 0v.1a1.7 1.7 0 0 0 1 1.5 1.7 1.7 0 0 0 1.8-.3l.1-.1a2 2 0 1 1 2.8 2.8l-.1.1a1.7 1.7 0 0 0-.3 1.8V9a1.7 1.7 0 0 0 1.5 1H21a2 2 0 1 1 0 4h-.1a1.7 1.7 0 0 0-1.5 1z"/>',
images:'<rect x="3" y="7" width="14" height="13" rx="2"/><path d="M7 4h12a2 2 0 0 1 2 2v10"/><circle cx="8" cy="11.5" r="1.5"/><path d="M17 17l-4-4-7 7"/>',
update:'<path d="M12 15V3M7 8l5-5 5 5"/><path d="M4 15v4a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2v-4"/>',
sun:'<circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M2 12h2M20 12h2M4.9 4.9l1.4 1.4M17.7 17.7l1.4 1.4M4.9 19.1l1.4-1.4M17.7 6.3l1.4-1.4"/>',
moon:'<path d="M20 14.5A8 8 0 1 1 9.5 4a6.5 6.5 0 0 0 10.5 10.5z"/>',
auto:'<circle cx="12" cy="12" r="8.5"/><path d="M12 3.5v17" /><path fill="currentColor" stroke="none" d="M12 3.5a8.5 8.5 0 0 1 0 17z"/>',
star:'<path d="M12 3.2l2.6 5.4 5.9.8-4.3 4.1 1 5.9L12 16.6l-5.2 2.8 1-5.9L3.5 9.4l5.9-.8z"/>',
wiki:'<path d="M2.5 6.5l3.6 11 3-8.2 2.9 8.2 3.6-11"/><path d="M16.6 6.5h5"/>',
bubble:'<path d="M4 4.5h16v11.5H9.5L4 20.5z"/><path d="M8 9h8M8 12.5h5"/>',
news:'<rect x="3" y="4" width="14" height="16" rx="1.5"/><path d="M17 8h3v10a2 2 0 0 1-2 2"/><path d="M6 8h8M6 11.5h8M6 15h5"/>',
grip:'<circle cx="9" cy="6" r="1.2" fill="currentColor"/><circle cx="15" cy="6" r="1.2" fill="currentColor"/><circle cx="9" cy="12" r="1.2" fill="currentColor"/><circle cx="15" cy="12" r="1.2" fill="currentColor"/><circle cx="9" cy="18" r="1.2" fill="currentColor"/><circle cx="15" cy="18" r="1.2" fill="currentColor"/>'
};
const svg=p=>`<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">${p}</svg>`;
const TYPES={weather:{n:'Météo',i:'weather',c:'#2d6cb5'},countdown:{n:'Compte à rebours',i:'hourglass',c:'#b0651a'},onthisday:{n:'Ce jour-là',i:'cal',c:'#6d46b0'},stocks:{n:'Bourse',i:'chart',c:'#1f7a45'},sports:{n:'Sports',i:'hockey',c:'#2b4c9b'},photo:{n:'Photo',i:'photo',c:'#23797a'},apod:{n:'NASA, image du jour',i:'star',c:'#1d3d8f'},wpotd:{n:'Wikipédia, image du jour',i:'wiki',c:'#4b525d'},comic:{n:'Bande dessinée',i:'bubble',c:'#b8487a'},newspaper:{n:'Une du journal',i:'news',c:'#7a6236'},note:{n:'Note',i:'pen',c:'#c2410c'}};
const COMICS={xkcd:'XKCD',smbc:'SMBC (Saturday Morning Breakfast Cereal)',pbf:'The Perry Bible Fellowship',qc:'Questionable Content',cnh:'Cyanide & Happiness'};
const FETES={'':'Personnalisé',halloween:'Halloween',noel:'Noël',stvalentin:'Saint-Valentin',paques:'Pâques',relache:'Relâche scolaire',stjean:'St-Jean-Baptiste',vacances:'Vacances'};
const FITS={cover:'Remplir l’écran (bords rognés)',contain:'Image entière (bandes blanches)',top:'Pleine largeur, haut de l’image'};
const PAPERS=[["Canada",[["Calgary Herald","CAN_CH"],["Daily Commercial News and Construction Record (Markham)","CAN_DCN"],["Edmonton Journal","CAN_EJ"],["Edmonton Sun","CAN_ES"],["Montreal Gazette","CAN_MG"],["National Post (Toronto)","CAN_NP"],["The Calgary Sun","CAN_CS"],["The Globe and Mail (Toronto)","CAN_TGAM"],["The Macleod Gazette (Fort Macleod)","CAN_TMG"],["The Ottawa Sun","CAN_OS"],["The Province (Vancouver)","CAN_TP"],["The Vancouver Sun","CAN_VS"],["The Windsor Star","CAN_TWS"],["Toronto Sun","CAN_TSUN"],["Winnipeg Free Press","CAN_WFP"]]],["États-Unis",[["Akron Beacon Journal (Ohio)","OH_ABJ"],["Altoona Mirror (Pennsylvania)","PA_AM"],["Anchorage Daily News (Alaska)","AK_ADN"],["Argus Leader (South Dakota)","SD_SFAL"],["Arizona Daily Star (Arizona)","AZ_ADS"],["Arkansas Democrat-Gazette (Arkansas)","AR_ADG"],["Austin American-Statesman (Texas)","TX_AAS"],["Belleville News-Democrat (Illinois)","IL_BND"],["Bellingham Herald (Washington)","WA_BH"],["Bemidji Pioneer (Minnesota)","MN_BP"],["Bigfork Eagle (Montana)","MT_BE"],["Bonner County Daily Bee (Idaho)","ID_BCDB"],["Brainerd Dispatch (Minnesota)","MN_BD"],["Carroll County Times (Maryland)","MD_CCT"],["Centre Daily Times (Pennsylvania)","PA_CDT"],["Chattanooga Times Free Press (Tennessee)","TN_CTFP"],["Chicago Sun-Times (Illinois)","IL_CST"],["Chicago Tribune (Illinois)","IL_CT"],["Chino Valley Review (Arizona)","AZ_CVR"],["Chronicle-Tribune (Indiana)","IN_CT"],["Citrus County Chronicle (Florida)","FL_CCC"],["Coeur d’Alene Press (Idaho)","ID_CDAP"],["Columbia Basin Herald (Washington)","WA_CBH"],["Concord Monitor (New Hampshire)","NH_CM"],["Connecticut Post (Connecticut)","CT_CP"],["Daily American (Pennsylvania)","PA_DA"],["Daily Inter Lake (Montana)","MT_DIL"],["Daily News (Kentucky)","KY_DN"],["Daily News (New York)","NY_DN"],["Daily Press (Virginia)","VA_DPRESS"],["Daily Record (New Jersey)","NJ_DR"],["Daily Southtown (Illinois)","IL_DS"],["Daily Tribune (Wisconsin)","WI_DT"],["Daily World (Louisiana)","LA_DW"],["Dayton Daily News (Ohio)","OH_DDN"],["Decatur Herald & Review (Illinois)","IL_DHR"],["Denton Record-Chronicle (Texas)","TX_DRC"],["Detroit Free Press (Michigan)","MI_DFP"],["East Bay Times (California)","CA_EBT"],["El Diario - La Prensa (New York)","NY_EDLP"],["El Nuevo Herald (Florida)","FL_ENH"],["Fairbanks Daily News-Miner (Alaska)","AK_FDNM"],["Florida Today (Florida)","FL_FT"],["Frankfort Times (Indiana)","IN_FT"],["Fulton Sun (Missouri)","MO_FS"],["Galveston County Daily News (Texas)","TX_GCDN"],["Gaston Gazette (North Carolina)","NC_GG"],["Grand Forks Herald (North Dakota)","ND_GFH"],["Green Bay Press-Gazette (Wisconsin)","WI_GBP"],["Greenwich Time (Connecticut)","CT_GT"],["Greenwood Commonwealth (Mississippi)","MS_GC"],["Hartford Courant (Connecticut)","CT_HC"],["Herald News (New Jersey)","NJ_HN"],["Herald Times Reporter (Wisconsin)","WI_HTR"],["Houston Chronicle (Texas)","TX_HC"],["Hungry Horse News (Montana)","MT_HHN"],["Idaho Statesman (Idaho)","ID_IS"],["Iowa City Press-Citizen (Iowa)","IA_PC"],["Ithaca Journal (New York)","NY_IJ"],["Journal News (Ohio)","OH_JN"],["Journal Star (Illinois)","IL_JS"],["Kalamazoo Gazette (Michigan)","MI_KG"],["Kennebec Journal (Maine)","ME_KJ"],["Keys Citizen (Florida)","FL_KC"],["Kilgore News Herald (Texas)","TX_KNH"],["Kokomo Tribune (Indiana)","IN_KT"],["LNP (Pennsylvania)","PA_LNP"],["La Opinión (California)","CA_LO"],["La Porte County Herald-Dispatch (Indiana)","IN_LCHD"],["Lake County News-Sun (Illinois)","IL_LCNS"],["Lansing State Journal (Michigan)","MI_LSJ"],["Laredo Morning Times (Texas)","TX_LMT"],["Las Cruces Sun-News (New Mexico)","NM_LCSN"],["Las Vegas Review-Journal (Nevada)","NV_LVRJ"],["Las Vegas Sun (Nevada)","NV_SUN"],["Lawrence Journal-World (Kansas)","KS_LJW"],["Lebanon Daily News (Pennsylvania)","PA_LDN"],["Ledger-Enquirer (Georgia)","GA_LE"],["Lexington Herald-Leader (Kentucky)","KY_LHL"],["Log Cabin Democrat (Arkansas)","AR_LCD"],["Longview News-Journal (Texas)","TX_LNJ"],["Los Angeles Times (California)","CA_LAT"],["Marshfield News-Herald (Wisconsin)","WI_MNH"],["Merced Sun-Star (California)","CA_MSS"],["Milwaukee Journal Sentinel (Wisconsin)","WI_MJS"],["Mitchell Republic (South Dakota)","SD_DR"],["Montgomery Advertiser (Alabama)","AL_MA"],["Morning Sentinel (Maine)","ME_MS"],["Naples Daily News (Florida)","FL_NDN"],["New Haven Register (Connecticut)","CT_NHR"],["News Sentinel (Tennessee)","TN_KNS"],["News Tribune (Missouri)","MO_NT"],["News-Leader (Missouri)","MO_NL"],["Newsday (New York)","NY_ND"],["POLITICO (Virginia)","VA_POL"],["Palladium-Item (Indiana)","IN_PI"],["Parkersburg News and Sentinel (West Virginia)","WV_PNS"],["Pensacola News Journal (Florida)","FL_PNJ"],["Pharos-Tribune (Indiana)","IN_PHA"],["Pioneer Press (Minnesota)","MN_PP"],["Pittsburgh Post-Gazette (Pennsylvania)","PA_PPG"],["Portland Press Herald (Maine)","ME_PPH"],["Post-Tribune (Indiana)","IN_PT"],["Poughkeepsie Journal (New York)","NY_PJ"],["Prescott Valley Tribune (Arizona)","AZ_PVT"],["Press Journal (Florida)","FL_VBPJ"],["Rapid City Journal (South Dakota)","SD_RCJ"],["Record Searchlight (California)","CA_RS"],["Reno Gazette-Journal (Nevada)","NV_RGJ"],["Rochester Democrat and Chronicle (New York)","NY_RDC"],["Rome News-Tribune (Georgia)","GA_RNT"],["San Antonio Express-News (Texas)","TX_SAEN"],["San Francisco Chronicle (California)","CA_SFC"],["Sarasota Herald-Tribune (Florida)","FL_SHT"],["Springfield News Sun (Ohio)","OH_SNS"],["St. Louis Post-Dispatch (Missouri)","MO_SLPD"],["St. Lucie News Tribune (Florida)","FL_SLNT"],["Stamford Advocate (Connecticut)","CT_TA"],["Standard-Times (Texas)","TX_ST"],["Star Tribune (Minnesota)","MN_ST"],["Staten Island Advance (New York)","NY_SIA"],["Statesman Journal (Oregon)","OR_SJ"],["Sun Herald (Mississippi)","MS_SH"],["Sun Sentinel (Florida)","FL_SS"],["TBT* (Florida)","FL_TB"],["Tallahassee Democrat (Florida)","FL_TD"],["Tampa Bay Times (Florida)","FL_TIMES"],["Temple Daily Telegram (Texas)","TX_TDT"],["Texarkana Gazette (Texas)","TX_TG"],["The Acadiana Advocate (Louisiana)","LA_ACA"],["The Advocate (Louisiana)","LA_TA"],["The Arizona Republic (Arizona)","AZ_AR"],["The Ark (California)","CA_ARK"],["The Atlanta Journal-Constitution (Georgia)","GA_AJC"],["The Baldwyn News (Mississippi)","MS_BN"],["The Baltimore Sun (Maryland)","MD_TS"],["The Beacon-News (Illinois)","IL_BN"],["The Beaumont Enterprise (Texas)","TX_BE"],["The Blade (Ohio)","OH_TB"],["The Boston Globe (Massachusetts)","MA_BG"],["The Bradenton Herald (Florida)","FL_BH"],["The Buffalo News (New York)","NY_BN"],["The Burlington Free Press (Vermont)","VT_BFP"],["The Cherokee County Herald (Alabama)","AL_CCH"],["The Chronicle-Telegram (Ohio)","OH_CT"],["The Citizens' Voice (Pennsylvania)","PA_CV"],["The Clarion-Ledger (Mississippi)","MS_CL"],["The Columbian (Washington)","WA_COL"],["The Columbus Dispatch (Ohio)","OH_CD"],["The Commercial Appeal (Tennessee)","TN_CA"],["The Courier (Arkansas)","AR_CN"],["The Courier-Journal (Kentucky)","KY_CJ"],["The Courier-News (Illinois)","IL_CN"],["The Courier-Times (Indiana)","IN_TCT"],["The Daily Advertiser (Louisiana)","LA_DA"],["The Daily Courier (Arizona)","AZ_DC"],["The Daily Herald (Utah)","UT_DH"],["The Daily Item (Pennsylvania)","PA_DI"],["The Daily Journal (New Jersey)","NJ_DJ"],["The Daily Sentinel (Colorado)","CO_DS"],["The Daily Times (Maryland)","MD_DT"],["The Daily Times (Tennessee)","TN_DT"],["The Dallas Morning News (Texas)","TX_DMN"],["The Day (Connecticut)","CT_TD"],["The Decatur Daily (Alabama)","AL_DD"],["The Des Moines Register (Iowa)","IA_DR"],["The Desert Sun (California)","CA_DS"],["The Detroit News (Michigan)","MI_DN"],["The Dickinson Press (North Dakota)","ND_DP"],["The Durango Herald (Colorado)","CO_DH"],["The Eagle-Tribune (Massachusetts)","MA_ET"],["The Elkhart Truth (Indiana)","IN_ET"],["The Epoch Times: Chinese New York Edition (New York)","NY_ETCNY"],["The Florida Times-Union (Florida)","FL_FTU"],["The Forum (North Dakota)","ND_TF"],["The Fresno Bee (California)","CA_FB"],["The Gazette (Colorado)","CO_TG"],["The Gazette (Iowa)","IA_TG"],["The Grand Rapids Press (Michigan)","MI_GRP"],["The Greenville News (South Carolina)","SC_GN"],["The Herald (Pennsylvania)","PA_HER"],["The Herald Bulletin (Indiana)","IN_HB"],["The Herald-Palladium (Michigan)","MI_HP"],["The Independent (Ohio)","OH_TI"],["The Indianapolis Star (Indiana)","IN_IS"],["The Island Packet (South Carolina)","SC_IP"],["The Jamestown Sun (North Dakota)","ND_JS"],["The Joplin Globe (Missouri)","MO_JG"],["The Journal News (New York)","NY_JN"],["The Kansas City Star (Missouri)","MO_KCS"],["The Laconia Daily Sun (New Hampshire)","NH_LDS"],["The Marshall News Messenger (Texas)","TX_MNM"],["The Medina-Gazette (Ohio)","OH_MG"],["The Mercury News (California)","CA_MN"],["The Miami Herald (Florida)","FL_MH"],["The Middletown Press (Connecticut)","CT_MP"],["The Modesto Bee (California)","CA_MB"],["The Morning Call (Pennsylvania)","PA_MC"],["The Muskegon Chronicle (Michigan)","MI_MC"],["The Naperville Sun (Illinois)","IL_NS"],["The New York Times (New York)","NY_NYT"],["The News Journal (Delaware)","DE_NJ"],["The News Leader (Virginia)","VA_NL"],["The News Tribune (Washington)","WA_NT"],["The News-Press (Florida)","FL_NP"],["The News-Star (Louisiana)","LA_NS"],["The News-Times (Connecticut)","CT_NT"],["The Norwalk Hour (Connecticut)","CT_TH"],["The Olympian (Washington)","WA_TO"],["The Palm Beach Post (Florida)","FL_PBP"],["The Panola Watchman (Texas)","TX_PW"],["The Pantagraph (Illinois)","IL_TP"],["The Patriot-News (Pennsylvania)","PA_PN"],["The Philadelphia Inquirer (Pennsylvania)","PA_PI"],["The Plain Dealer (Ohio)","OH_CPD"],["The Post-Crescent (Wisconsin)","WI_PC"],["The Post-Standard (New York)","NY_PS"],["The Providence Journal (Rhode Island)","RI_PJ"],["The Record (New Jersey)","NJ_TR"],["The Reporter (Wisconsin)","WI_TR"],["The Repository (Ohio)","OH_REP"],["The Republican (Massachusetts)","MA_TR"],["The Republican-Herald (Pennsylvania)","PA_RH"],["The Sacramento Bee (California)","CA_SB"],["The Salem News (Massachusetts)","MA_SN"],["The Salinas Californian (California)","CA_SC"],["The Santa Fe New Mexican (New Mexico)","NM_SFNM"],["The Seattle Times (Washington)","WA_ST"],["The Sentinel-Record (Arkansas)","AR_SR"],["The Sheboygan Press (Wisconsin)","WI_SP"],["The Silver City Daily Press and Independent (New Mexico)","NM_SCDPI"],["The Spectrum (Utah)","UT_TS"],["The Spokesman-Review (Washington)","WA_SR"],["The Standard-Times (Massachusetts)","MA_ST"],["The Star (North Carolina)","NC_TS"],["The Star News (Wisconsin)","WI_SN"],["The Star Press (Indiana)","IN_SP"],["The Star-Ledger (New Jersey)","NJ_SL"],["The State Journal (Kentucky)","KY_SJ"],["The Stuart News (Florida)","FL_SN"],["The Telegraph (Georgia)","GA_TT"],["The Tennessean (Tennessee)","TN_TT"],["The Times (Indiana)","IN_TT"],["The Times (Louisiana)","LA_TT"],["The Times of Trenton (New Jersey)","NJ_TTT"],["The Times-Picayune/The New Orleans Advocate (Louisiana)","LA_TPNOA"],["The Times-Tribune (Pennsylvania)","PA_TT"],["The Tri-City Record (New Mexico)","NM_TCR"],["The Tribune (California)","CA_TT"],["The Tribune-Democrat (Pennsylvania)","PA_TD"],["The Tribune-Star (Indiana)","IN_TS"],["The Villages Daily Sun (Florida)","FL_VDS"],["The Wall Street Journal (New York)","WSJ"],["The Washington Post (District of Columbia)","DC_WP"],["The Washington Times (District of Columbia)","DC_WT"],["The Wausau Daily Herald (Wisconsin)","WI_WDH"],["The Westerly Sun (Rhode Island)","RI_WS"],["The Wichita Eagle (Kansas)","KS_WE"],["Times Herald (Michigan)","MI_TH"],["Times Record News (Texas)","TX_TRN"],["Times Union (New York)","NY_TU"],["TimesDaily (Alabama)","AL_TD"],["Today's News-Herald (Arizona)","AZ_TNH"],["Tri-City Herald (Washington)","WA_TCH"],["Tribune-Review - Westmoreland Edition (Pennsylvania)","PA_TRW"],["Tyler Morning Telegraph (Texas)","TX_TMT"],["USA Today (Virginia)","USAT"],["Valley News (New Hampshire)","NH_VN"],["Valley Press (Montana)","MT_VP"],["Ventura County Star (California)","CA_VCS"],["Victoria Advocate (Texas)","TX_VA"],["Visalia Times-Delta (California)","CA_VTD"],["West Central Tribune (Minnesota)","MN_WCT"],["Whitefish Pilot (Montana)","MT_WP"],["World Journal - Los Angeles (California)","CA_WJLA"],["World Journal - New York (New York)","NY_WJNY"],["Yankton Daily Press (South Dakota)","SD_YDP"],["York Daily Record (Pennsylvania)","PA_YDR"],["York Dispatch (Pennsylvania)","PA_YD"]]],["Afrique du Sud",[["Cape Times (Cape Town)","SAF_CT"],["The Mercury (Durban)","SAF_TM"]]],["Allemagne",[["Augsburger Allgemeine","GER_AA"],["Die Tageszeitung (Berlin)","GER_TAZ"],["Frankfurter Allgemeine Zeitung","GER_FAZ"],["Mannheimer Morgen","GER_MM"],["Neue Westfälische (Bielefeld)","GER_NW"],["Passauer Neue Presse","GER_PNP"],["Rhein-Zeitung (Koblenz)","GER_RZ"]]],["Argentine",[["Clarin (Buenos Aires)","ARG_CLA"]]],["Australie",[["The West Australian (Perth)","AUS_WA"]]],["Autriche",[["Der Standard (Vienna)","AUT_DS"],["Kurier (Vienna)","AUT_KUR"],["Neue Vorarlberger Tageszeitung","AUT_NVT"],["Salzburger Nachrichten","AUT_SN"],["Vorarlberger Nachrichten","AUT_VN"]]],["Belgique",[["De Morgen (Brussels)","BEL_DM"]]],["Brésil",[["A Tarde (Salvador da Bahia)","BRA_ATARDE"],["Correio Braziliense (Brasilia)","BRA_CB"],["Folha de S. Paulo (São Paulo)","BRA_FDSP"],["Jornal do Commercio (Recife)","BRA^PE_JDC"],["O Estado de S. Paulo (São Paulo)","BRA_OE"]]],["Chili",[["El Mercurio (Santiago)","CHIL_EM"]]],["Chine",[["China Daily (Beijing)","CHI_CD"],["People’s Daily (Beijing)","CHI_PD"]]],["Colombie",[["El Universal (Cartagena)","COL_EU"],["Vanguardia Liberal (Bucaramanga)","COL_VL"]]],["Corée du Sud",[["JoongAng Ilbo (Seoul)","SKOR_JAI"],["The Chosun Ilbo (Seoul)","SKOR_CI"],["The Dong-a Ilbo (Seoul)","SKOR_DID"],["The Maeil Business Newspaper (Seoul)","SKOR_MB"]]],["Croatie",[["Vecernji List (Zagreb)","CRO_VL"]]],["Espagne",[["ARA (Barcelona)","SPA_ARA"],["La Vanguardia (Barcelona)","SPA_LV"],["Segre (Lleida)","SPA_SEGRE"]]],["Estonie",[["Õhtuleht (Tallinn)","EST_SLO"]]],["Fidji",[["The Fiji Times (Suva)","FIJI_FT"]]],["Grèce",[["Nea Kriti (Heraklion)","GREE_NK"]]],["Géorgie",[["The Messenger (Tbilisi)","GEOR_TM"]]],["Inde",[["New Indian Express (Chennai)","IND_NIE"],["Newsdanka (Mumbai)","IN_NSDA"],["Prahaar - Mumbai","IND_PRAHM"],["Prahaar - Ratnagiri","IND_PRAHR"],["Prahaar - Sindhudurg","IND_PRAHS"]]],["Irlande",[["Irish Examiner (Cork)","IRL_IE"],["Irish Times (Dublin)","IRL_IT"]]],["Israël",[["Haaretz - English Edition (Tel Aviv)","ISR_HA"],["Haaretz - Hebrew Edition (Tel Aviv)","ISR_HAHE"],["The Jerusalem Post","ISR_JP"],["Yedioth Ahronoth (RISHON LETZION)","ISR_YA"]]],["Italie",[["La Stampa (Torino)","ITA_LS"]]],["Kosovo",[["Koha Ditore (Prishtina)","KOS_KD"]]],["Koweït",[["Kuwait Times","KUW_KT"]]],["Luxembourg",[["Luxemburger Wort (Luxembourg City)","LUX_LW"]]],["Malaisie",[["Star (Kuala Lumpur)","MAL_STAR"]]],["Maroc",[["Alahdath Almaghrebia (Casablanca)","MOR_AA"]]],["Mexique",[["Diario de Yucatán (Mérida)","MEX_DDY"],["El Heraldo de Saltillo","MEX_EHDS"],["El Informador (Guadalajara)","MEX_INF"],["El Universal (Mexico City)","MEX_EU"],["La Razón de México (Mexico City)","MEX_LRDM"],["Milenio Estado de México (Toluca)","MEX_MEDM"],["Milenio Hidalgo (Pachuca)","MEX_MH"],["Milenio Jalisco (Guadalajara)","MEX_PM"],["Milenio Laguna (Torreon)","MEX_LOM"],["Milenio León","MEX_ML"],["Milenio Monterrey","MEX_MDDM"],["Milenio Tamaulipas (Tampico)","MEX_MT"],["Reforma (Mexico City)","MEX_REF"],["Vanguardia (Saltillo)","MEX_VAN"]]],["Nouvelle-Zélande",[["The Dominion Post (Wellington)","NEWZ_DP"],["The Press (Christchurch)","NEWZ_TP"]]],["Pakistan",[["Dawn (Karachi)","PAK_DAWN"]]],["Panama",[["La Estrella de Panama (Panama City)","PAN_LEP"]]],["Pays-Bas",[["AD (Rotterdam)","NET_AD2"],["Het Financieele Dagblad (Amsterdam)","NET_HFD"],["Het Parool (Amsterdam)","NET_HP"],["Trouw (Amsterdam)","NET_TROUW"],["de Volkskrant (Amsterdam)","NET_DV"]]],["Philippines",[["Manila Bulletin","PHI_MB"]]],["Qatar",[["The Peninsula (Doha)","QATAR_TS"]]],["Roumanie",[["Informatia Zilei (Satu Mare)","ROM_IZ"]]],["Royaume-Uni",[["Daily Mail (London)","UK_MAIL"]]],["Russie",[["Moskovskaya Pravda (Moscow)","RUS_MP"]]],["Singapour",[["Lianhe Zaobao (Singapore)","SING_LZ"]]],["Slovaquie",[["Denník N (Bratislava)","SLK_DEN"]]],["Suisse",[["Blick (Zürich)","SWI_BK"]]],["Suède",[["Dagens Nyheter (Stockholm)","SWE_DN"],["Expressen (Stockholm)","SWE_EX"],["Göteborgstidningen","SWE_GT"],["Kvällsposten (Malmö)","SWE_KV"]]],["Taïwan",[["The Merit Times (Taipei)","TAIW_TMT"]]],["Turquie",[["Daily Sabah (Istanbul)","TUR_DS"],["Fotomac (Istanbul)","TUR_FOTO"],["Sabah (Istanbul)","TUR_SAB"],["Takvim (Istanbul)","TUR_TAK"],["Ticaret Gazetesi (Izmir)","TUR_TICAR"],["Yeniasir (Izmir)","TUR_YEN"]]],["Émirats arabes unis",[["Gulf News (Dubai)","UAE_GN"],["The National (Abu Dhabi)","UAE_TN"]]]];
function fitsT(){return Object.fromEntries(Object.entries(FITS).map(([k,v])=>[k,t(v)]));}
function paperName(slug){for(const [,l] of PAPERS)for(const [n,s] of l)if(s===slug)return n;return slug||t('Aucun journal');}
// League logos for the tiles (96 px PNG, from the supplied SVGs)
const LOGO={nhl:'data:image/png;base64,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',
 mlb:'data:image/png;base64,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',
 nfl:'data:image/png;base64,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',
 cfl:'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAGAAAABYCAMAAAA9bwLKAAAAwFBMVEXl5eUAAAAhISEYGBjy8vL///9XV1c7Ozu5ubnHx8dKSkpmZmbl5eWcnJzEJCrl5eXX19fm5ubn5+eGhobl5eXn5+cKCgqkpKS/v795eXmqqqrb29vm5ubXlZfi2NjBEhjQaGzDHSPdt7h/f3/JQ0jbqqzgy8vBDBPMzMzINTvOXGDSd3va2toAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAALVZWMAAAAQHRSTlP+AP///wL////////O//8y/4+x/3BI//8E/wMOFf///////wL/////Bf///yMAAAAAAAAAAAAAAAAAAAAAAAAAdDFUpAAAA6pJREFUeNrtmtmWojAQhqOBsEvYBBRtWnub5f2fbyoLCCgmaHPOzBz+C4QQ6kulCGAqaDUqsyjEzj7M0iiOfR9J+X4cR2kW7sX5ojDHraAR4ya/pqjANDdsGKgnfuz7gKl2vP7OnAAQ1sMs8pmlgek+Bk76URby1ph6AJNV/GLG75keeONHIVx1vsFAtxofMutokoCRhq3zowB2ukonW28Ycbq/QnQBLE5hpN0zN/sqAjfM3U0AM5/F6GHrrRthzwvU6ZzMf9a8RGSiuR0AMx/G32H+ygsO0DJv863jiAOqQEQVeCEBgNpHytY7LtikhucZ7NeylV6kX3zoIcbJfGXnGDmmMG4N12VbigP1FT4LxQrx5t+/9/h9W+IkD4JkvU6SJEhwSWl7alTRflWgVTjafHa1Y+eJR1xrjdd4C8Jiu8Z4bbmkTHKIxijF8MMVSsfw1AHTrmW5LvHKMiA4sW3bsSwHfhJMgrL0CGHnSRmMxRwiMRZcaHkQ5LZDZSfxGMAuxAC2FOe80OANsfMcao4hlJ3f3KUuLytLXuY6w4f28xImKe0cLFq06C8WDHw6p32aEKujkhcmZKiAl5fyKNG3b8OzvqMt4aXuFve1FU89S5RvPe3nnQOvlq6wx4tJvxTKEwHAspY2wBtYGgWUjwGopQt40IO2hwYx+DYP7Mb+4C5qAZL7PCDojwUJwK7dSLzUngD0r2gBg/oL4H8EOFJ0HsBwIM8AaMbZbIDZPfjnAe1DdiYAXrtSwTKSF4ASkM8FaAaS6/FPQk9+FKoAFmnu33zyZ4uhAbh8bm4V0ySKD69RwKV+rugs8ixA4QHMScwLgH8C7H1yC8DfMzcAva96DQDKSSdmzZd/4wEZVHYnx0BMFdkXUVkkNbzrrjTrv69Fi2abN5ii43Gq+XRa/bqe1qL03tTydfNPH5vNh6PtBJ9aLlST4129bUBv2tUhiVDoTu9zB1D9stm81MZRr/liep8nKKpUGezj6VgfDgxwONTHk0Zw9zzL0qZYlDkQ1j3162bzWsPOT5X56PclxaKXJDJ+fYJxFgPYfB6MSUki0FmZ5jow2y8gAPx4V6W5zPP0RN3xdHo/gN5PH8rW7x5MNbZZiUdSjU0s9s8kS6u7ydJLujf1J6ZMDc10b5uwBkaMNCGsViysaySsJYNtqyyKdVLucZRVU1LusqdE9SpsFw0YV2sG+KIBsTTBHF2YgMYXLJzl0gSg8GUP7boHtuqhs+zBNM07yx7+AP1MQTUkc7ezAAAAAElFTkSuQmCC',
 epl:'data:image/png;base64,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',
 f1:'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAGAAAAAYCAMAAAAyNwimAAAAwFBMVEXvAAAAAAD4AADsAADvAADMAADtAAC5AADqAADsAADuAAB/AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAADafeFdAAAAQHRSTlP9AAp4zwWJAytQqwIAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAJ+2jRAAAARNJREFUeNq1lduOwyAMRO0xwUD+/38Xuq2Wiwlpy47Ul0qcM3GAEJtB+UXxyTl6J8KhXSBk4pU5Jno/ntHx2RIUvKM9fJA1HnzS3uSrIdB+jPf5YejP44jAkfb1HwX6Od/qPwiOzf17gW7k4xdJ7fylXed8DMg5LqPArH8r6Pku5v9ClFV8mPZvBD0/nSq3Nqw/pv1rgXZ8uXse/EX/SoCBL1/un1awk49645DNj+y39H8KoBv5aI8u/W//h2Dd300iRv8TwztY9Jd8lnmSgf/63FYCLPjhscbIadwPQGlTvrh/Au3mEXr+AfsJzPtHkiSkekq04utkOqdx/2ewoChqgVzzZ+PPj+W6DVUu1SBBvNSCH5SRCNJ46p2IAAAAAElFTkSuQmCC'};
const LEAGUES={
 nhl:{n:'NHL',i:'hockey',c:'#2b4c9b',ph:'mtl',hint:'Code ESPN de l’équipe : mtl, tor, bos, ott, wsh…'},
 mlb:{n:'MLB',i:'baseball',c:'#b23a3a',ph:'tor',hint:'Code ESPN : tor, nyy, bos, lad, sea…'},
 nfl:{n:'NFL',i:'football',c:'#2f6b3a',ph:'buf',hint:'Code ESPN : buf, kc, phi, gb, dal…'},
 cfl:{n:'CFL',i:'football',c:'#c0392b',ph:'mtl',hint:'Abréviation CFL : MTL, TOR, HAM, OTT, WPG, SSK… (source : CFL officielle). Un code inconnu affiche la liste complète.'},
 epl:{n:'Premier League',i:'soccer',c:'#5b2a86',ph:'ars',hint:'Abréviation (ARS, LIV, MNC, CHE, TOT…) ou ID ESPN numérique (359 = Arsenal).'},
 f1:{n:'Formule 1',i:'flag',c:'#d13a1e'}};
const DEF={weather:{},countdown:{fete:'noel',title:'',date:'',decor:'auto',invert:false},onthisday:{lang:'fr'},stocks:{symbols:'^GSPC,^GSPTSE,AAPL,BTC-USD'},sports:{league:'nhl',team:''},photo:{source:'local',url:'',urls:[],fit:'cover'},apod:{fit:'cover',caption:true},wpotd:{lang:'fr',fit:'cover',caption:true},comic:{comic:'xkcd',caption:true},newspaper:{paper:'CAN_MG',fit:'top'},note:{mode:'draw',img:'',body:'',align:'center',invert:false}};
let cfg=null,st={},lastRenders=-1,ed=null,photoCount=null,online=false;
const $=id=>document.getElementById(id);
const esc=s=>String(s??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const clone=o=>JSON.parse(JSON.stringify(o));
function toast(m){const t=$('toast');t.textContent=m;t.classList.add('on');clearTimeout(t._h);t._h=setTimeout(()=>t.classList.remove('on'),2800);}
async function api(u,o){const r=await fetch(u,o);const ct=r.headers.get('content-type')||'';const b=ct.includes('json')?await r.json():await r.text();if(!r.ok)throw new Error(typeof b==='string'?b:JSON.stringify(b));return b;}
function fmtB(b){return b>1048576?(b/1048576).toFixed(1)+t(' Mo'):(b/1024).toFixed(0)+t(' Ko');}
function fmtDate(s){try{return new Date(s+'T12:00').toLocaleDateString(LANG==='en'?'en-CA':'fr-CA',{day:'numeric',month:'short',year:'numeric'})}catch(e){return s}}
function host(u){try{return new URL(u).host}catch(e){return ''}}

function tileInfo(s){
 if(s.type==='sports'){const L=LEAGUES[s.league]||LEAGUES.nhl;
  return {name:t(L.n),ico:L.i,img:LOGO[s.league],tc:L.c,sub:s.league==='f1'?t('Course, résultat et classement'):(s.team?(s.teamName||t('Équipe {0}',s.team.toUpperCase())):t('Tous les matchs, en rotation'))};}
 const T=TYPES[s.type]||{n:s.type,i:'info',c:'#777'};let sub='';
 switch(s.type){
  case 'weather':sub=cfg.city||t('Ma ville');break;
  case 'countdown':sub=(s.title||(s.fete?t(FETES[s.fete]):'')||t('Événement'))+(s.date?' · '+fmtDate(s.date):(s.fete&&s.fete!=='vacances'?t(' · date auto'):''))+(s.invert?t(' · fond noir'):'');break;
  case 'onthisday':sub='Wikipédia '+LANG.toUpperCase();break;
  case 'stocks':sub=(s.symbols||'').split(',').map(x=>x.trim()).filter(Boolean).join(' · ');break;
  case 'apod':sub='Astronomy Picture of the Day';break;
  case 'wpotd':sub='Wikipédia '+LANG.toUpperCase();break;
  case 'comic':sub=COMICS[s.comic]||'XKCD';break;
  case 'newspaper':sub=paperName(s.paper);break;
  case 'note':sub=s.mode==='text'?((s.body||'').split('\n').find(x=>x.trim())||t('Texte vide')).slice(0,40):(s.img?t('Dessin'):t('Dessin vide'));break;
  case 'photo':{const n=(s.urls&&s.urls.length)||(s.url?1:0);sub=s.source==='web'?t(n>1?'{0} images web en rotation':'{0} image web',n):t('Photos locales');break;}}
 return {name:t(T.n),ico:T.i,tc:T.c,sub};}

// Tile icon: league logo when there is one, otherwise the line icon
function icoHtml(t,st=''){return `<div class="ico${t.img?' lg':''}"${st}>${t.img?`<img src="${t.img}" alt="">`:svg(I[t.ico])}</div>`;}
function tileHtml(t,attrs,extra=''){return `<div class="tile" tabindex="0" role="button" style="--tc:${t.tc}" ${attrs}>${extra}${icoHtml(t)}<b>${esc(t.name)}</b><small>${esc(t.sub)}</small>`;}
function renderTiles(){
 $('tiles').innerHTML=cfg.slides.map((s,i)=>{const ti=tileInfo(s),cur=st.slide===i;
  return tileHtml(ti,`data-i="${i}" onclick="openSlide(${i})" onkeydown="if(event.key==='Enter')openSlide(${i})"`,reorder?`<span class="grip">${svg(I.grip)}</span>`:(cur?'<span class="badge">'+t('À l’écran')+'</span>':'')).replace('class="tile"',`class="tile${s.on?'':' off'}${cur&&!reorder?' cur':''}"`)
  +`<div class="tf"><span>${s.dur} min${s.text>0&&s.type!=='photo'&&s.type!=='note'?' · '+t(s.text>1?'texte très grand':'texte grand'):''}</span><label class="sw" onclick="event.stopPropagation()" title="${t('Active dans le diaporama')}"><input type="checkbox" aria-label="${t('Active dans le diaporama')}" ${s.on?'checked':''} onchange="toggleOn(${i},this.checked)"><span></span></label></div></div>`}).join('')
 +`<div class="tile add" tabindex="0" role="button" onclick="openPicker()" onkeydown="if(event.key==='Enter')openPicker()">${svg(I.plus)}<span>${t('Ajouter')}</span></div>`;}
function renderSys(){
 const items=[
  {name:t('Photos'),ico:'images',tc:'#23797a',sub:photoCount==null?t('Photos locales'):t((LANG==='en'?photoCount!==1:photoCount>1)?'{0} photos':'{0} photo',photoCount),fn:'openPhotos()'},
  {name:t('Réglages'),ico:'gear',tc:'#555b66',sub:(cfg.city||t('Ville'))+(cfg.wifi_ssid?' · '+cfg.wifi_ssid:''),fn:'openSettings()'},
  {name:t('Mise à jour'),ico:'update',tc:'#2f5bd3',sub:t('Firmware {0}',st.fw||'?'),fn:'openOta()'}];
 $('sys').innerHTML=items.map(t=>tileHtml(t,`onclick="${t.fn}" onkeydown="if(event.key==='Enter')${t.fn}"`)+'</div>').join('');}

// Sends a NEW config; the page only adopts it after the frame answers (no duplicate if the send fails).
// The full overwrite is idempotent: it is safe to retry while the frame is refreshing the screen.
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
let saving=false;
async function saveCfg(quiet,next){next=next||clone(cfg);if(saving){toast(t('Enregistrement déjà en cours…'));return false;}saving=true;
 try{let r,err;
  for(let k=0;k<4;k++){try{r=await api('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(next)});err=null;break;}catch(e){err=e;if(k<3){if(k===0)toast(t('Cadre occupé, nouvel essai…'));await sleep(4000);}}}
  if(err)throw err;
  next.wifi_pass='';cfg=next;if(!quiet||r.reboot)toast(t(r.reboot?'Enregistré, redémarrage…':'Enregistré'));renderTiles();renderSys();return true;
 }catch(e){toast(t('Non enregistré : {0}',e.message));try{cfg=await api('/api/config');}catch(_){}renderTiles();renderSys();return false;}
 finally{saving=false;}}
function toggleOn(i,v){const n=clone(cfg);n.slides[i].on=v;saveCfg(true,n).then(ok=>ok&&toast(t(v?'Diapo activée':'Diapo désactivée')));}

function openM(){$('ov').classList.add('on');document.body.style.overflow='hidden';}
function closeM(){$('ov').classList.remove('on');document.body.style.overflow='';ed=null;}
document.addEventListener('keydown',e=>{if(e.key==='Escape'){closeM();closeInfo();}});
function sheetHead(h){return `<div class="sh">${icoHtml(h,` style="--tc:${h.tc}"`)}<h3>${esc(h.name)}</h3><button class="ib" onclick="closeM()" aria-label="${t('Fermer')}">${svg(I.x)}</button></div>`;}

const F={
 txt:(k,l,ph='',type='text')=>`<label class="f">${l}<input type="${type}" value="${esc(ed.d[k]??'')}" placeholder="${esc(ph)}" oninput="ed.d['${k}']=this.value"></label>`,
 num:(k,l,mn,mx)=>`<label class="f">${l}<input type="number" min="${mn}" max="${mx}" value="${esc(ed.d[k])}" oninput="ed.d['${k}']=Math.max(${mn},Math.min(${mx},+this.value||${mn}))"></label>`,
 sw0:(k,l)=>`<div class="inl"><span>${l}</span><label class="sw"><input type="checkbox" aria-label="${esc(l)}" ${ed.d[k]===true?'checked':''} onchange="ed.d['${k}']=this.checked"><span></span></label></div>`,
 sw:(k,l)=>`<div class="inl"><span>${l}</span><label class="sw"><input type="checkbox" aria-label="${esc(l)}" ${ed.d[k]!==false?'checked':''} onchange="ed.d['${k}']=this.checked"><span></span></label></div>`,
 sel:(k,l,o,re)=>`<label class="f">${l}<select onchange="ed.d['${k}']=this.value;${re?`onSel('${k}')`:''}">${Object.entries(o).map(([v,t])=>`<option value="${v}" ${ed.d[k]===v?'selected':''}>${esc(t)}</option>`).join('')}</select></label>`};
function onSel(k){if(k==='lang')return;if(k==='league')ed.d.team='';if(k==='fete'){ed.d.title='';if(ed.d.fete&&ed.d.fete!=='vacances')ed.d.date='';}renderEd();}
function fieldsFor(d){switch(d.type){
 case 'weather':return '<p class="hint">'+t('Utilise la ville et les coordonnées des Réglages. Données Open-Meteo, sans clé.')+'</p>';
 case 'countdown':{const fe=d.fete||'',auto=fe&&fe!=='vacances',FT=Object.fromEntries(Object.entries(FETES).map(([k,v])=>[k,t(v)]));
  return F.sel('fete',t('Fête'),FT,true)
  +F.txt('title',fe?t('Titre (vide = « {0} »)',FT[fe]):t('Titre'),fe?FT[fe]:t('Mon événement'))
  +F.txt('date',t(auto?'Date (vide = automatique, chaque année)':'Date'),'','date')
  +(fe==='relache'?'<p class="hint">'+t('Par défaut : la semaine du 1er lundi de mars. Vérifie le calendrier de ton centre de services scolaire et corrige la date au besoin.')+'</p>':'')
  +(fe==='paques'?'<p class="hint">'+t('Pâques est calculé automatiquement chaque année.')+'</p>':'')
  +F.sel('decor',t('Décor'),Object.assign({auto:t('Celui de la fête'),aucun:t('Aucun')},Object.fromEntries(Object.entries(FT).filter(([k])=>k))))
  +F.sw0('invert',t('Fond noir (texte et dessins blancs)'))
  +'<p class="hint">'+t('La taille du texte agrandit le titre et le nombre de jours. Le jour même, un message de fête remplace le décompte.')+'</p>';}
 case 'onthisday':return '<p class="hint">'+t('Le texte suit la langue de l’écran (FR/EN).')+'</p>';
 case 'stocks':return F.txt('symbols',t('Symboles Yahoo (max 6, séparés par des virgules)'),'^GSPC,^GSPTSE,AAPL')+'<p class="hint">'+t('Exemples : ^GSPC (S&amp;P 500), ^GSPTSE (TSX), SHOP.TO, BTC-USD, CAD=X. Pour choisir le nom affiché : <b>RY.TO:Banque Royale</b>.')+'</p>'+F.sw('names',t('Afficher le nom de la société (sinon le symbole)'));
 case 'sports':{const L=LEAGUES[d.league]||LEAGUES.nhl;
  return F.sel('league',t('Ligue'),Object.fromEntries(Object.entries(LEAGUES).map(([k,v])=>[k,t(v.n)])),true)
  +F.sw('showLogo',t('Logo de la ligue en haut (sinon son nom)'))
  +(d.showLogo!==false?F.txt('logo',t('Adresse du logo (facultatif)'),d.league==='cfl'?'https://…/logo-cfl.png':t('vide = logo officiel ESPN'))
    +'<p class="hint">'+t(d.league==='cfl'?'ESPN ne fournit pas de logo CFL : colle l’adresse d’une image PNG ou JPEG, sinon « CFL » s’affiche en texte.':'Vide = logo officiel fourni par ESPN, converti en noir et blanc et gardé en mémoire.')+'</p>':'')
  +(d.league==='f1'?'<p class="hint">'+t('Prochaine course et dernier podium. Pendant 3 jours après un Grand Prix : le résultat complet. Le classement des pilotes est toujours affiché.')+'</p>'
   :`<label class="f">${t('Équipe')}<select id="teamSel" disabled onchange="setTeam(this)"><option>${t('Chargement des équipes…')}</option></select></label><div id="teamAlt"></div>
     <p class="hint" id="teamHint">${t('« Tous les matchs » : matchs du jour (ou du prochain jour de matchs), répartis en pages si la liste dépasse l’écran.')}</p>`);}
 case 'photo':return F.sel('source',t('Source'),{local:t('Photos locales (rotation)'),web:t('URL web (JPEG)')},true)+(d.source==='web'?F.sel('fit',t('Cadrage'),fitsT())+webPicker():'<p class="hint">'+t('Gère tes photos dans Système › Photos.')+'</p>');
 case 'apod':return '<p class="hint">'+t('L’image astronomique du jour de la NASA (la plus récente qui n’est pas une vidéo). Sans clé.')+'</p>'+F.sel('fit',t('Cadrage'),fitsT())+F.sw('caption',t('Afficher le titre'));
 case 'wpotd':return '<p class="hint">'+t('L’image du jour de Wikipédia, avec sa description. Sans clé.')+'</p>'+F.sel('fit',t('Cadrage'),fitsT())+F.sw('caption',t('Afficher la description'));
 case 'comic':return F.sel('comic',t('Bande dessinée'),COMICS)+'<p class="hint">'+t('Le dernier épisode, affiché en entier. Sources : flux officiels (comme InkyPi).')+'</p>'+F.sw('caption',t('Afficher le titre'));
 case 'note':return noteFields(d);
 case 'newspaper':return `<label class="f">${t('Journal')}<select onchange="ed.d.paper=this.value">${PAPERS.map(([c,l])=>`<optgroup label="${esc(t(c))}">${l.map(([n,s])=>`<option value="${s}" ${(ed.d.paper||'').toUpperCase()===s?'selected':''}>${esc(n)}</option>`).join('')}</optgroup>`).join('')}</select></label>`
   +F.sel('fit',t('Cadrage'),{top:t(FITS.top),contain:t(FITS.contain)})+'<p class="hint">'+t('La une du jour via Freedom Forum (394 journaux, comme InkyPi). Aucun journal québécois francophone n’y est offert.')+'</p>';}
 return '';}

// ---------- Notes: hand drawing (converted here to 800×480 black and white) or text ----------
const PEN={fin:3,moyen:6,gros:12,'très gros':24};
function noteFields(d){
 const top=F.sel('mode',t('Type de note'),{draw:t('Dessin à main levée'),text:t('Texte tapé')},true);
 if(d.mode==='text')return top+`<label class="f">${t('Texte')}<textarea oninput="ed.d.body=this.value" placeholder="${t('Souper à 18 h&#10;Ramasser le lait')}">${esc(d.body||'')}</textarea></label>`
  +F.sel('align',t('Alignement'),{center:t('Centré'),left:t('À gauche')})+F.sw0('invert',t('Fond noir (texte blanc)'))
  +'<p class="hint">'+t('La taille s’ajuste toute seule : plus la note est courte, plus elle est grosse. Un retour de ligne = une nouvelle ligne.')+'</p>';
 const p=ed.pad||(ed.pad={tool:'pen',size:'moyen',undo:[],data:null,dirty:false,loaded:false});
 return top+`<div class="tools">
  <button data-tool="pen" class="${p.tool==='pen'?'on':''}" onclick="padTool('pen')">${t('Crayon')}</button><button data-tool="eraser" class="${p.tool==='eraser'?'on':''}" onclick="padTool('eraser')">${t('Gomme')}</button>
  <select aria-label="${t('Épaisseur')}" onchange="ed.pad.size=this.value">${Object.keys(PEN).map(k=>`<option value="${k}" ${p.size===k?'selected':''}>${t(k)}</option>`).join('')}</select>
  <span class="sp"></span><button onclick="padUndo()" title="${t('Annuler le dernier trait')}">${t('Annuler')}</button><button class="del" onclick="padClear()">${t('Tout effacer')}</button></div>
  <div class="pad" id="padBox"><canvas id="padCv" width="800" height="480" aria-label="${t('Zone de dessin')}"></canvas><button class="fsx pri" onclick="document.exitFullscreen()">${t('Terminé')}</button></div>
  ${document.fullscreenEnabled?'<button onclick="$(\'padBox\').requestFullscreen().catch(()=>{});try{screen.orientation.lock(\'landscape\').catch(()=>{})}catch(e){}">'+t('Dessiner en plein écran')+'</button>':''}`
  +F.sw0('invert',t('Fond noir (dessin en blanc)'))+'<p class="hint">'+t('Dessine au doigt, au stylet ou à la souris. La zone a les proportions de l’écran (800×480). Le stylet suit la pression.')+'</p>';}
function padTool(tool){ed.pad.tool=tool;document.querySelectorAll('.tools button[data-tool]').forEach(b=>b.classList.toggle('on',b.dataset.tool===tool));}
function padSave(){const p=ed.pad;p.data=p.ctx.getImageData(0,0,800,480);}
function padUndo(){const p=ed.pad;if(!p.undo.length)return toast(t('Rien à annuler'));p.ctx.putImageData(p.undo.pop(),0,0);p.dirty=true;padSave();}
function padClear(){const p=ed.pad;p.undo.push(p.ctx.getImageData(0,0,800,480));if(p.undo.length>15)p.undo.shift();p.ctx.fillStyle='#fff';p.ctx.fillRect(0,0,800,480);p.dirty=true;padSave();}
async function initPad(){const p=ed.pad,cv=$('padCv');if(!cv)return;p.cv=cv;const x=p.ctx=cv.getContext('2d',{willReadFrequently:true});
 x.fillStyle='#fff';x.fillRect(0,0,800,480);
 if(p.data)x.putImageData(p.data,0,0);
 else if(ed.d.img&&!p.loaded){p.loaded=true;try{const b=await (await fetch('/api/note?name='+encodeURIComponent(ed.d.img))).arrayBuffer();
   if(b.byteLength===48000&&ed&&ed.pad===p){x.drawImage(binToCanvas(new Uint8Array(b)),0,0);padSave();}}catch(e){}}
 const pos=e=>{const r=cv.getBoundingClientRect();return [(e.clientX-r.left)*800/r.width,(e.clientY-r.top)*480/r.height];};
 const width=e=>{let w=PEN[p.size]||6;if(p.tool==='eraser')w*=3;else if(e.pointerType==='pen'&&e.pressure>0)w*=.4+e.pressure*1.2;return w;};
 const seg=(a,b,w)=>{x.strokeStyle=x.fillStyle=p.tool==='eraser'?'#fff':'#000';x.lineWidth=w;x.lineCap=x.lineJoin='round';x.beginPath();x.moveTo(a[0],a[1]);x.lineTo(b[0],b[1]);x.stroke();};
 cv.onpointerdown=e=>{e.preventDefault();cv.setPointerCapture(e.pointerId);p.undo.push(x.getImageData(0,0,800,480));if(p.undo.length>15)p.undo.shift();
  p.down=true;p.last=pos(e);const w=width(e);x.fillStyle=p.tool==='eraser'?'#fff':'#000';x.beginPath();x.arc(p.last[0],p.last[1],w/2,0,7);x.fill();p.dirty=true;};
 cv.onpointermove=e=>{if(!p.down)return;e.preventDefault();const evs=e.getCoalescedEvents?e.getCoalescedEvents():[e];
  for(const ev of (evs.length?evs:[e])){const q=pos(ev);seg(p.last,q,width(ev));p.last=q;}};
 cv.onpointerup=cv.onpointercancel=()=>{if(!p.down)return;p.down=false;padSave();};}
function padToBin(){const d=ed.pad.ctx.getImageData(0,0,800,480).data,out=new Uint8Array(48000);let ink=0;
 for(let i=0;i<384000;i++){const v=.299*d[i*4]+.587*d[i*4+1]+.114*d[i*4+2];if(v<128){out[i>>3]|=0x80>>(i&7);ink++;}}
 return ink?out:null;}
// Before saving or showing: uploads the drawing if it changed
async function edPrep(){if(!edValid())return false;const d=ed.d;
 if(d.type==='note'&&d.mode==='text'){if(!(d.body||'').trim()){toast(t('Écris quelque chose'));return false;}d.img='';}   // the drawing is no longer needed and will be deleted from the frame
 if(d.type!=='note'||d.mode==='text')return true;
 const p=ed.pad;if(!p||!p.ctx||!p.dirty){if(!d.img){toast(t('Dessine quelque chose'));return false;}return true;}
 const bin=padToBin();if(!bin){toast(t('Le dessin est vide'));return false;}
 const name='note_'+Date.now().toString(36)+'.bin';
 try{const fd=new FormData();fd.append('file',new Blob([bin]),name);await api('/api/note',{method:'POST',body:fd});}catch(e){toast(t('Envoi du dessin : {0}',e.message));return false;}
 d.img=name;p.dirty=false;return true;}
function openSlide(i){if(reorder)return;const d=clone(cfg.slides[i]);if(d.type==='photo'&&!Array.isArray(d.urls))d.urls=d.url?[d.url]:[];ed={i,d,isNew:false};renderEd();openM();}
function openNew(type,extra){const d=Object.assign({type,on:true,dur:10},clone(DEF[type]),extra||{});if('lang' in d)d.lang=LANG;ed={i:cfg.slides.length,d,isNew:true};renderEd();openM();}
function renderEd(){const d=ed.d,ti=tileInfo(d),n=cfg.slides.length;
 $('sheet').innerHTML=sheetHead(ti)+`<div class="fields">
 <div class="inl"><span>${t('Active dans le diaporama')}</span><label class="sw"><input type="checkbox" aria-label="${t('Active dans le diaporama')}" ${d.on?'checked':''} onchange="ed.d.on=this.checked"><span></span></label></div>
 ${F.num('dur',t('Durée d’affichage (minutes)'),1,1440)}
 ${d.type==='photo'||d.type==='note'?'':`<label class="f">${t('Taille du texte (les écrans se simplifient en Grande et Très grande)')}<select onchange="ed.d.text=+this.value">${['Normale','Grande','Très grande'].map((x,k)=>`<option value="${k}" ${(+ed.d.text||0)===k?'selected':''}>${t(x)}</option>`).join('')}</select></label>`}
 <p class="hint">${t('Évite moins de 3 min : chaque changement fait un rafraîchissement complet de l’écran (~4 s).')}</p>
 ${fieldsFor(d)}</div>
 <div class="acts">${ed.isNew?'':`<button onclick="mv(-1)" ${ed.i===0?'disabled':''} title="${t('Monter')}" aria-label="${t('Monter')}">↑</button><button onclick="mv(1)" ${ed.i===n-1?'disabled':''} title="${t('Descendre')}" aria-label="${t('Descendre')}">↓</button><button class="del" onclick="delSlide()">${t('Supprimer')}</button>`}
 <span class="sp"></span><button onclick="showNow()">${t('Afficher')}</button><button class="pri" onclick="saveEd()">${t(ed.isNew?'Ajouter':'Enregistrer')}</button></div>`;
 if(d.type==='sports'&&d.league!=='f1')fillTeams();
 if(d.type==='note'&&d.mode!=='text')initPad();}
function edValid(){const d=ed.d;if(d.type==='photo'&&d.source==='web'){if(!d.urls||!d.urls.length){toast(t('Choisis au moins une image'));return false;}d.url=d.urls[0];}return true;}
function withEd(){const n=clone(cfg),d=clone(ed.d);let i=ed.i;if(ed.isNew){n.slides.push(d);i=n.slides.length-1;}else n.slides[i]=d;return {n,i};}
function adopted(i){ed.isNew=false;ed.i=i;ed.d=clone(cfg.slides[i]);}
async function saveEd(){if(!await edPrep())return;const {n,i}=withEd();if(await saveCfg(false,n))closeM();}   // on failure the window stays open with your changes
async function showNow(){if(!await edPrep())return;const {n,i}=withEd();if(!await saveCfg(true,n))return;adopted(i);try{await api('/api/show?i='+i,{method:'POST'});toast(t('Affichage en cours…'));closeM();}catch(e){toast(e.message);}}
async function mv(dir){if(ed.isNew)return;const {n,i}=withEd(),j=i+dir;if(j<0||j>=n.slides.length)return;[n.slides[i],n.slides[j]]=[n.slides[j],n.slides[i]];if(await saveCfg(true,n)){adopted(j);renderEd();}}
async function delSlide(){if(!confirm(t('Supprimer cette diapo ?')))return;const n=clone(cfg);n.slides.splice(ed.i,1);if(await saveCfg(false,n))closeM();}

// ---------- Teams (list provided by the frame, same codes as the firmware) ----------
const teamsCache={};
async function fillTeams(){const d=ed&&ed.d;if(!d)return;const lg=d.league,sel=$('teamSel');if(!sel)return;
 try{const list=teamsCache[lg]||(teamsCache[lg]=await api('/api/teams?league='+lg));
  if(!ed||ed.d.league!==lg||!$('teamSel'))return;
  const cur=(ed.d.team||'').toUpperCase();
  let h='<option value="">'+t('Tous les matchs (rotation)')+'</option>'+list.map(t=>`<option value="${esc(t.c)}" ${t.c===cur?'selected':''}>${esc(t.n)} (${esc(t.c)})</option>`).join('');
  if(cur&&!list.some(t=>t.c===cur))h+=`<option value="${esc(cur)}" selected>${t('Code {0} (introuvable dans la liste)',esc(cur))}</option>`;
  sel.innerHTML=h;sel.disabled=false;
 }catch(e){if(!$('teamSel'))return;
  $('teamSel').closest('label').remove();
  $('teamAlt').innerHTML=F.txt('team',t('Équipe : code (vide = tous les matchs)'),(LEAGUES[lg]||{}).ph||'')+`<button class="sm" style="margin-top:8px" onclick="renderEd()">${t('Réessayer la liste')}</button>`;
  $('teamHint').textContent=t('Liste des équipes indisponible ({0}). Le cadre est peut-être en train de rafraîchir l’écran.',e.message);}}
function setTeam(s){ed.d.team=s.value;ed.d.teamName=s.value?s.options[s.selectedIndex].text.replace(/ \([^)]*\)$/,''):'';}

// ---------- Web image gallery (Picsum, black and white) ----------
const PICS=[10,11,13,15,16,17,18,19,28,29,37,42,43,49,54,57,58,65,76,84,96,101,110,116,119,122,124,128,129,130,135,142,152,155,164,167,174,177,184,188,191,200,211,213,214,217,218,219,220,221];
const RAND='https://picsum.photos/800/480.jpg?grayscale';
const picUrl=id=>`https://picsum.photos/id/${id}/800/480.jpg?grayscale`;
function webPicker(){const u=ed.d.urls||(ed.d.urls=[]);
 const items=[`<button type="button" class="gi rand ${u.includes(RAND)?'on':''}" data-u="${RAND}" onclick="togUrl(this)">${t('Aléatoire<br>à chaque fois')}</button>`]
  .concat(PICS.map(id=>{const url=picUrl(id);return `<button type="button" class="gi ${u.includes(url)?'on':''}" data-u="${url}" onclick="togUrl(this)" aria-label="${t('Image {0}',id)}"><img loading="lazy" alt="" src="https://picsum.photos/id/${id}/240/144.jpg?grayscale" onerror="this.parentNode.remove()"></button>`}));
 return `<p class="hint">${t('Touche les images pour les choisir. Plusieurs images = rotation à chaque passage de la diapo. Source : Picsum, en noir et blanc.')}</p>
 <div class="galw"><div class="gal">${items.join('')}</div></div>
 <label class="f">${t('Ajouter ta propre URL (JPEG)')}<div class="row"><input id="cUrl" type="url" placeholder="https://…/image.jpg"><button type="button" onclick="addUrl()">${t('Ajouter')}</button></div></label>
 <div class="chips" id="chips">${chipsHtml()}</div>`;}
function chipsHtml(){const u=ed.d.urls||[];return u.length?u.map((x,k)=>`<span class="chip"><span>${esc(x===RAND?t('Aléatoire'):x.startsWith('https://picsum.photos/id/')?'Picsum '+x.split('/')[4]:x)}</span><button type="button" aria-label="${t('Retirer')}" onclick="rmUrl(${k})">✕</button></span>`).join(''):'<span class="hint">'+t('Aucune image choisie.')+'</span>';}
function togUrl(b){const u=ed.d.urls,url=b.dataset.u,k=u.indexOf(url);if(k<0)u.push(url);else u.splice(k,1);b.classList.toggle('on',k<0);$('chips').innerHTML=chipsHtml();}
function rmUrl(k){const url=ed.d.urls.splice(k,1)[0];document.querySelectorAll('.gi').forEach(b=>{if(b.dataset.u===url)b.classList.remove('on')});$('chips').innerHTML=chipsHtml();}
function addUrl(){const v=$('cUrl').value.trim();if(!/^https?:\/\//.test(v))return toast(t('URL invalide'));if(!ed.d.urls.includes(v))ed.d.urls.push(v);$('cUrl').value='';$('chips').innerHTML=chipsHtml();}

// ---------- Theme ----------
const THEMES=['auto','light','dark'],TNAME={auto:'automatique',light:'clair',dark:'sombre'},TICO={auto:'auto',light:'sun',dark:'moon'};

// ---------- Android app hooks (window.CadreApp exists only inside the app) ----------
function appBar(){if(window.CadreApp)setTimeout(()=>{try{CadreApp.bar(getComputedStyle(document.body).backgroundColor)}catch(e){}},50);}
try{matchMedia('(prefers-color-scheme: dark)').addEventListener('change',appBar);}catch(e){}
// Back button: close the open drawer/sheet first; returns true when something was closed
window.appBack=()=>{if($('drw').classList.contains('on')){closeInfo();return true;}if($('ov').classList.contains('on')){closeM();return true;}return false;};
// Images shared from the phone (Share -> Cadre e-ink): [{name,type,b64}] -> Photos sheet, ready to convert
window.appShare=list=>{try{const dt=new DataTransfer();
 for(const o of list){const b=atob(o.b64),u=new Uint8Array(b.length);for(let i=0;i<b.length;i++)u[i]=b.charCodeAt(i);dt.items.add(new File([u],o.name,{type:o.type||'image/jpeg'}));}
 closeInfo();openPhotos();$('files').files=dt.files;
 $('upmsg').textContent=t('{0} image(s) reçue(s) du téléphone. Choisis le tramage puis « Convertir et envoyer ».',list.length);}catch(e){toast(e.message);}};
function curTheme(){return document.documentElement.dataset.theme||'auto';}
function setThemeBtn(){const t=curTheme(),b=$('themeBtn');b.innerHTML=svg(I[TICO[t]]);b.title=window.t('Thème : {0}',window.t(TNAME[t]));b.setAttribute('aria-label',b.title);}
function cycleTheme(){const t=THEMES[(THEMES.indexOf(curTheme())+1)%3];
 if(t==='auto')delete document.documentElement.dataset.theme;else document.documentElement.dataset.theme=t;
 try{t==='auto'?localStorage.removeItem('theme'):localStorage.setItem('theme',t)}catch(e){}
 setThemeBtn();appBar();toast(window.t('Thème : {0}',window.t(TNAME[t])));}

// ---------- Drag-and-drop reordering (mouse and touch) ----------
let reorder=false,drag=null,orderDirty=false;
async function toggleReorder(){reorder=!reorder;const b=$('reBtn');b.textContent=t(reorder?'Terminé':'Réorganiser');b.classList.toggle('pri',reorder);
 $('tiles').classList.toggle('reorder',reorder);renderTiles();
 if(reorder)toast(t('Glisse les tuiles pour changer l’ordre'));
 else if(orderDirty){orderDirty=false;await saveCfg();}}
function dragStart(e){if(!reorder||e.button>0)return;const t=e.target.closest('.tile[data-i]');if(!t)return;e.preventDefault();
 const r=t.getBoundingClientRect(),slot=document.createElement('div');slot.className='tile slot';slot.style.minHeight=r.height+'px';t.after(slot);
 Object.assign(t.style,{width:r.width+'px',height:r.height+'px',left:r.left+'px',top:r.top+'px'});t.classList.add('dragging');
 drag={t,slot,ox:e.clientX-r.left,oy:e.clientY-r.top};}
function dragMove(e){if(!drag)return;e.preventDefault();
 drag.t.style.left=(e.clientX-drag.ox)+'px';drag.t.style.top=(e.clientY-drag.oy)+'px';
 if(e.clientY<70)scrollBy(0,-12);else if(e.clientY>innerHeight-70)scrollBy(0,12);
 const over=document.elementFromPoint(e.clientX,e.clientY),tg=over&&over.closest('#tiles .tile[data-i]');
 if(!tg||tg===drag.t)return;
 const r=tg.getBoundingClientRect(),after=(e.clientY>r.bottom-r.height/3)||(e.clientY>r.top+r.height/3&&e.clientX>r.left+r.width/2);
 if(after)tg.after(drag.slot);else tg.before(drag.slot);}
function dragEnd(){if(!drag)return;const {t,slot}=drag;drag=null;
 slot.replaceWith(t);t.classList.remove('dragging');
 const order=[...$('tiles').querySelectorAll('.tile[data-i]')].map(el=>+el.dataset.i);
 if(order.some((v,k)=>v!==k)){cfg.slides=order.map(k=>cfg.slides[k]);orderDirty=true;}   // local preview; if saving fails, saveCfg reloads the real config
 renderTiles();}
document.addEventListener('pointerdown',dragStart);
document.addEventListener('pointermove',dragMove,{passive:false});
document.addEventListener('pointerup',dragEnd);
document.addEventListener('pointercancel',dragEnd);

function openPicker(){
 const opts=[['weather'],['countdown'],['note'],['onthisday'],['stocks'],['photo'],['apod'],['wpotd'],['comic'],['newspaper'],...Object.keys(LEAGUES).map(l=>['sports',{league:l}])];
 $('sheet').innerHTML=sheetHead({name:t('Ajouter une diapo'),ico:'plus',tc:'#2f5bd3'})+'<div class="types">'+opts.map(([ty,ex],k)=>{const t=tileInfo(Object.assign({type:ty},clone(DEF[ty]),ex||{}));
  return `<div class="tile" tabindex="0" role="button" style="--tc:${t.tc}" onclick="pick(${k})" onkeydown="if(event.key==='Enter')pick(${k})">${icoHtml(t)}<b>${esc(t.name)}</b></div>`}).join('')+'</div>';
 window._opts=opts;openM();}
function pick(k){const [ty,ex]=window._opts[k];openNew(ty,ex);}


// Time zones: [label, POSIX standard time, DST suffix ('' = no DST)]. DST off = standard time all year.
const TZ=[
['Amérique du Nord',[
 ['Montréal, Toronto, New York','EST5','EDT,M3.2.0,M11.1.0'],['Halifax, Atlantic','AST4','ADT,M3.2.0,M11.1.0'],['St. John’s (Terre-Neuve)','NST3:30','NDT,M3.2.0,M11.1.0'],
 ['Winnipeg, Chicago','CST6','CDT,M3.2.0,M11.1.0'],['Regina (Saskatchewan)','CST6',''],['Edmonton, Denver','MST7','MDT,M3.2.0,M11.1.0'],['Phoenix','MST7',''],
 ['Vancouver, Los Angeles','PST8','PDT,M3.2.0,M11.1.0'],['Anchorage','AKST9','AKDT,M3.2.0,M11.1.0'],['Honolulu','HST10',''],['Mexico City','CST6',''],['La Havane','CST5','CDT,M3.2.0/0,M11.1.0/1'],['Panama, Jamaïque','EST5',''],['Porto Rico','AST4','']]],
['Amérique du Sud',[
 ['Bogotá, Lima, Quito','<-05>5',''],['Caracas','<-04>4',''],['Santiago','<-04>4','<-03>3,M9.1.6/24,M4.1.6/24'],['Buenos Aires, São Paulo','<-03>3','']]],
['Europe',[
 ['Reykjavik','GMT0',''],['Londres','GMT0','BST,M3.5.0/1,M10.5.0'],['Dublin','GMT0','IST,M3.5.0/1,M10.5.0'],['Lisbonne','WET0','WEST,M3.5.0/1,M10.5.0'],
 ['Paris, Berlin, Madrid, Rome','CET-1','CEST,M3.5.0,M10.5.0/3'],['Athènes, Helsinki, Kyiv','EET-2','EEST,M3.5.0/3,M10.5.0/4'],['Istanbul','<+03>-3',''],['Moscou','MSK-3','']]],
['Afrique',[
 ['Casablanca','<+01>-1',''],['Lagos','WAT-1',''],['Le Caire','EET-2','EEST,M4.5.5/0,M10.5.4/24'],['Johannesburg','SAST-2',''],['Nairobi','EAT-3','']]],
['Asie',[
 ['Tel Aviv, Jérusalem','IST-2','IDT,M3.4.4/26,M10.5.0'],['Riyad, Bagdad','<+03>-3',''],['Téhéran','<+0330>-3:30',''],['Dubaï','<+04>-4',''],['Karachi','PKT-5',''],['Delhi, Mumbai','IST-5:30',''],['Katmandou','<+0545>-5:45',''],['Dacca','<+06>-6',''],
 ['Bangkok, Hanoï','<+07>-7',''],['Jakarta','WIB-7',''],['Singapour, Kuala Lumpur','<+08>-8',''],['Hong Kong','HKT-8',''],['Shanghai, Taipei','CST-8',''],['Manille','PST-8',''],['Séoul','KST-9',''],['Tokyo','JST-9','']]],
['Océanie',[
 ['Perth','AWST-8',''],['Adélaïde','ACST-9:30','ACDT,M10.1.0,M4.1.0/3'],['Brisbane','AEST-10',''],['Sydney, Melbourne','AEST-10','AEDT,M10.1.0,M4.1.0/3'],['Auckland','NZST-12','NZDT,M9.5.0,M4.1.0/3']]]];
const TZF=[];TZ.forEach(([g,l])=>l.forEach(z=>TZF.push(z)));
function tzFind(s){for(let i=0;i<TZF.length;i++){const z=TZF[i];if(z[2]&&s===z[1]+z[2])return{i,dst:true};if(s===z[1])return{i,dst:false};}return null;}
function tzStr(){const d=ed.d;if(d.tzi<0)return d.tzraw;const z=TZF[d.tzi];return z[2]&&d.dst?z[1]+z[2]:z[1];}
function tzUI(){const d=ed.d,z=d.tzi>=0?TZF[d.tzi]:null,has=!!(z&&z[2]);let i=0;
 const opts=(d.tzi<0?`<option value="-1" selected>${t('Personnalisé')} (${esc(d.tzraw)})</option>`:'')+TZ.map(([g,l])=>`<optgroup label="${esc(t(g))}">`+l.map(zz=>`<option value="${TZF.indexOf(zz)}" ${TZF.indexOf(zz)===d.tzi?'selected':''}>${esc(t(zz[0]))}</option>`).join('')+'</optgroup>').join('');
 return `<label class="f">${t('Fuseau horaire')}<select onchange="ed.d.tzi=+this.value;ed.d.dst=ed.d.tzi>=0&&!!TZF[ed.d.tzi][2];tzRefresh()">${opts}</select></label>`
 +`<div class="inl" id="tzdst" style="${d.tzi<0?'display:none':''}"><span>${t('Heure d’été (désactivé = heure normale)')}</span><label class="sw"><input type="checkbox" aria-label="${t('Heure d’été')}" ${d.dst&&has?'checked':''} ${has?'':'disabled'} onchange="ed.d.dst=this.checked"><span></span></label></div>`;}
function tzRefresh(){const d=ed.d,z=d.tzi>=0?TZF[d.tzi]:null,has=!!(z&&z[2]),r=$('tzdst');if(!r)return;r.style.display=d.tzi<0?'none':'';const c=r.querySelector('input');c.disabled=!has;c.checked=has&&d.dst;}
function openSettings(){ed={d:{city:cfg.city||'',lat:cfg.lat,lon:cfg.lon,tz:cfg.tz||'',wifi_ssid:cfg.wifi_ssid||'',wifi_pass:'',footer:cfg.footer!==false}};
 {const raw=cfg.tz||'EST5EDT,M3.2.0,M11.1.0',f=tzFind(raw);ed.d.tzraw=raw;ed.d.tzi=f?f.i:-1;ed.d.dst=f?f.dst:true;}
 $('sheet').innerHTML=sheetHead({name:t('Réglages'),ico:'gear',tc:'#555b66'})+`<div class="fields">
 ${F.txt('city',t('Ville (affichée sur la météo)'),'Châteauguay')}
 <div class="two">${F.txt('lat','Latitude','45.38','number')}${F.txt('lon','Longitude','-73.75','number')}</div>
 ${tzUI()}
 <div class="inl"><span>${t('Afficher l’heure de mise à jour et l’IP')}</span><label class="sw"><input type="checkbox" aria-label="${t('Pied de page')}" ${ed.d.footer?'checked':''} onchange="ed.d.footer=this.checked;$('updInfo').style.display=this.checked?'':'none'"><span></span></label></div>
 <p class="hint" id="updInfo" style="${ed.d.footer?'':'display:none'}">${t('Dernière mise à jour de l’écran')} : <b>${esc(st.upd||'--')}</b> · IP : <b>${esc(st.ip||'--')}</b></p>
 ${window.CadreApp?`<button onclick="CadreApp.changeFrame()">${t('Changer de cadre (app)')}</button>`:''}
 <h2 style="margin:6px 0 0">WiFi</h2>
 ${F.txt('wifi_ssid',t('Nom du réseau (SSID)'))}
 ${F.txt('wifi_pass',t('Mot de passe (vide = inchangé)'),'','password')}
 <p class="hint">${t('Changer le WiFi redémarre le cadre.')}</p></div>
 <div class="acts"><span class="sp"></span><button onclick="closeM()">${t('Annuler::fermer')}</button><button class="pri" onclick="saveSettings()">${t('Enregistrer')}</button></div>`;openM();}
async function saveSettings(){const d=ed.d,n=clone(cfg);n.city=d.city;n.lat=parseFloat(d.lat);n.lon=parseFloat(d.lon);n.tz=tzStr();n.wifi_ssid=d.wifi_ssid;n.wifi_pass=d.wifi_pass;n.footer=d.footer;
 if(await saveCfg(false,n))closeM();}

function openPhotos(){ed=null;
 $('sheet').innerHTML=sheetHead({name:t('Photos locales'),ico:'images',tc:'#23797a'})+`<p class="hint">${t('Les images sont recadrées en 800×480 et converties en noir et blanc dans ton navigateur avant l’envoi. Tous les formats que ton navigateur ouvre sont acceptés.')}</p>
 <div class="fields" style="margin-top:12px"><input type="file" id="files" accept="image/*" multiple>
 <div class="inl"><span>${t('Tramage (meilleur pour les photos)')}</span><label class="sw"><input type="checkbox" id="dith" checked aria-label="${t('Tramage')}"><span></span></label></div>
 <button class="pri" onclick="upload()">${t('Convertir et envoyer')}</button><div id="upmsg" class="hint"></div></div><div id="photos" class="pgrid"></div>`;openM();loadPhotos();}
async function toBin(file,dither){
 const bmp=await createImageBitmap(file);const c=document.createElement('canvas');c.width=800;c.height=480;const x=c.getContext('2d');
 x.fillStyle='#fff';x.fillRect(0,0,800,480);const s=Math.max(800/bmp.width,480/bmp.height),w=bmp.width*s,h=bmp.height*s;
 x.drawImage(bmp,(800-w)/2,(480-h)/2,w,h);
 const d=x.getImageData(0,0,800,480).data,N=384000,g=new Float32Array(N);
 for(let i=0;i<N;i++)g[i]=.299*d[i*4]+.587*d[i*4+1]+.114*d[i*4+2];
 const hist=new Uint32Array(256);for(let i=0;i<N;i++)hist[Math.max(0,Math.min(255,g[i]|0))]++;
 let lo=0,hi=255,a=0;while(lo<254&&(a+=hist[lo])<N*.01)lo++;a=0;while(hi>1&&(a+=hist[hi])<N*.01)hi--;
 if(hi-lo>16)for(let i=0;i<N;i++)g[i]=(g[i]-lo)*255/(hi-lo);
 const out=new Uint8Array(48000);
 for(let y=0;y<480;y++)for(let xx=0;xx<800;xx++){const i=y*800+xx,o=g[i],n=o<128?0:255,e=o-n;
  if(!n)out[y*100+(xx>>3)]|=0x80>>(xx&7);
  if(dither){if(xx<799)g[i+1]+=e*7/16;if(y<479){if(xx>0)g[i+799]+=e*3/16;g[i+800]+=e*5/16;if(xx<799)g[i+801]+=e/16;}}}
 return out;}
function binToCanvas(bin){const c=document.createElement('canvas');c.width=800;c.height=480;const x=c.getContext('2d'),im=x.createImageData(800,480);
 for(let i=0;i<384000;i++){const v=((bin[i>>3]>>(7-(i&7)))&1)?0:255;im.data[i*4]=im.data[i*4+1]=im.data[i*4+2]=v;im.data[i*4+3]=255;}
 x.putImageData(im,0,0);return c;}
async function upload(){const fs=[...$('files').files];if(!fs.length)return toast(t('Choisis des images'));const dith=$('dith').checked;let ok=0;
 for(const [k,f] of fs.entries()){$('upmsg').textContent=t('Conversion {0}/{1} : {2}',k+1,fs.length,f.name);
  try{const bin=await toBin(f,dith);const name=(f.name.replace(/\.[^.]+$/,'').replace(/[^A-Za-z0-9_-]/g,'_').slice(0,40)||'photo')+'.bin';
   const fd=new FormData();fd.append('file',new Blob([bin]),name);await api('/api/upload',{method:'POST',body:fd});ok++;}
  catch(e){toast(f.name+' : '+e.message);}}
 $('upmsg').textContent=t('{0}/{1} photo(s) envoyée(s)',ok,fs.length);$('files').value='';loadPhotos();}
async function loadPhotos(){try{const r=await api('/api/photos');photoCount=r.files.length;renderSys();const el=$('photos');if(!el)return;el.innerHTML='';
 if(!r.files.length){el.innerHTML='<p class="hint">'+t('Aucune photo.')+'</p>';return;}
 const cards=r.files.map(p=>{const d=document.createElement('div');d.className='ph';d.innerHTML=`<div>${esc(p.name)}</div><button class="del">${t('Supprimer')}</button>`;
  d.querySelector('button').onclick=async()=>{if(!confirm(t('Supprimer {0} ?',p.name)))return;await api('/api/photo?name='+encodeURIComponent(p.name),{method:'DELETE'});loadPhotos();};
  el.appendChild(d);return [p,d];});
 for(const [p,d] of cards){try{const b=await (await fetch('/api/photo?name='+encodeURIComponent(p.name))).arrayBuffer();d.prepend(binToCanvas(new Uint8Array(b)));}catch(e){}}
}catch(e){}}

function openOta(){ed=null;
 $('sheet').innerHTML=sheetHead({name:t('Mise à jour du firmware'),ico:'update',tc:'#2f5bd3'})+`<p class="hint">${t('Version actuelle : <b>{0}</b>. Dans l’Arduino IDE : Croquis › Exporter les binaires compilés, puis envoie <b>CadreEink.ino.bin</b> (pas le .merged.bin, .bootloader.bin ni .partitions.bin). Les réglages et les photos sont conservés.',esc(st.fw||'?'))}</p>
 <div class="fields" style="margin-top:12px"><input type="file" id="fw" accept=".bin"><button class="pri" onclick="ota()">${t('Mettre à jour')}</button>
 <progress id="otaP" max="100" value="0" style="display:none"></progress><div id="otaMsg" class="hint"></div></div>`;openM();}
function ota(){const f=$('fw').files[0];if(!f)return toast(t('Choisis un fichier .bin'));
 if(!/\.bin$/i.test(f.name)||/merged|bootloader|partitions/i.test(f.name))return toast(t('Prends le fichier CadreEink.ino.bin'));
 if(f.size>3*1048576)return toast(t('Fichier trop gros pour la partition (3 Mo max)'));
 if(!confirm(t('Flasher {0} ({1}) ?',f.name,fmtB(f.size))))return;
 const fd=new FormData();fd.append('firmware',f,f.name);const x=new XMLHttpRequest(),p=$('otaP'),m=$('otaMsg');
 p.style.display='block';p.value=0;m.textContent=t('Envoi…');
 x.upload.onprogress=e=>{if(e.lengthComputable){p.value=e.loaded*100/e.total;m.textContent=t('Envoi {0} %',Math.round(p.value));}};
 x.onload=()=>{if(x.status===200){p.value=100;m.textContent=t('Flash réussi, redémarrage… la page va se recharger.');setTimeout(waitBack,5000);}else m.textContent=t('Échec : {0}',x.responseText);};
 x.onerror=()=>{m.textContent=t('Connexion perdue pendant l’envoi. Réessaie (l’écran était peut-être en train de se rafraîchir).');};
 x.open('POST','/api/ota');x.send(fd);}
async function waitBack(){for(let i=0;i<30;i++){try{await api('/api/status');location.reload();return;}catch(e){}await new Promise(r=>setTimeout(r,2000));}
 const m=$('otaMsg');if(m)m.textContent=t('L’appareil ne répond pas encore, recharge la page manuellement.');}

function openInfo(){const d=$('drw');
 d.innerHTML=`<div class="sh"><div class="ico" style="--tc:#555b66">${svg(I.info)}</div><h3>${t('État')}</h3><button class="ib" onclick="closeInfo()" aria-label="${t('Fermer')}">${svg(I.x)}</button></div>
 <div class="kv" id="kv"></div><p class="err" id="ierr" hidden></p>
 <div class="sh" style="margin:20px 0 10px"><h3>${t('Journal')}</h3><button onclick="loadLogs()">${t('Actualiser')}</button></div>
 <pre class="log" id="log">${t('Chargement…')}</pre>
 <div class="acts"><button onclick="reboot()">${t('Redémarrer le cadre')}</button></div>`;
 $('ovi').classList.add('on');d.classList.add('on');renderInfo();loadLogs();}
function closeInfo(){$('ovi').classList.remove('on');$('drw').classList.remove('on');}
function renderInfo(){if(!$('drw').classList.contains('on')||!$('kv'))return;
 const up=st.uptime||0,kv=[['Diapo',st.slide>=0?`${st.slide+1}. ${st.label}`:'—'],['Prochaine dans',st.next_s>0?t('{0} min {1} s',Math.floor(st.next_s/60),st.next_s%60):'—'],
  ['IP',(st.ip||'?')+(st.ap?t(' (mode config)'):'')],['WiFi',(st.rssi??'?')+' dBm'],['Heap libre',st.heap?fmtB(st.heap):'?'],['PSRAM libre',st.psram?fmtB(st.psram):'?'],
  ['Stockage',st.fs_total?fmtB(st.fs_used)+' / '+fmtB(st.fs_total):'?'],['Heure',st.time||t('non synchronisée')],['Firmware',(st.fw||'?')+(st.ota?t(' (mise à jour en cours)'):'')],
  ['Uptime',t('{0} j {1} h {2} min',Math.floor(up/86400),Math.floor(up%86400/3600),Math.floor(up%3600/60))]];
 $('kv').innerHTML=kv.map(([k,v])=>`<span>${t(k)}</span><div>${esc(v)}</div>`).join('');
 const e=$('ierr');e.hidden=!st.error;e.textContent=st.error?t('Dernière erreur : {0}',st.error):'';}
async function loadLogs(){try{const l=await api('/api/logs');const p=$('log');if(p){p.textContent=l.length?l.slice().reverse().join('\n'):t('(vide)');}}catch(e){const p=$('log');if(p)p.textContent=t('Journal indisponible (cadre occupé ?)');}}
async function reboot(){if(confirm(t('Redémarrer le cadre ?'))){try{await api('/api/reboot',{method:'POST'});toast(t('Redémarrage…'));}catch(e){toast(e.message);}}}

async function nextSlide(){try{await api('/api/next',{method:'POST'});toast(t('Diapo suivante…'));}catch(e){toast(e.message);}}
function loadPrev(){$('prev').src='/screen.bmp?t='+Date.now();}
async function poll(){try{const prev=st.slide;st=await api('/api/status');online=true;
 $('dot').className='dot ok';$('dot').title=t('Connecté');
 $('nowT').textContent=st.slide>=0?st.label:'—';
 $('nowS').textContent=st.next_s>0?t('Prochain changement dans {0} min {1} s',Math.floor(st.next_s/60),st.next_s%60):'';
 if(st.slide!==prev&&!drag)renderTiles();
 if(st.renders!==lastRenders){lastRenders=st.renders;loadPrev();}
 renderInfo();
}catch(e){online=false;$('dot').className='dot busy';$('dot').title=t('Occupé');$('nowS').textContent=t('Cadre occupé (rafraîchissement de l’écran en cours)…');}}

(async()=>{appBar();$('infoBtn').innerHTML=svg(I.info);$('refBtn').innerHTML=svg(I.refresh);applyStatic();$('nowS').textContent=t('Connexion…');
 try{cfg=await api('/api/config');}catch(e){toast(t('Config illisible, recharge la page'));return;}
 if(cfg.lang&&cfg.lang!==LANG){LANG=cfg.lang;try{localStorage.setItem('lang',LANG);}catch(e){}applyStatic();}
 renderTiles();await poll();renderSys();
 try{const r=await api('/api/photos');photoCount=r.files.length;renderSys();}catch(e){}
 setInterval(poll,5000);})();
</script></body></html>)rawliteral";
