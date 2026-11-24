# E-ink Display

A standalone, InkyPi-style e-ink picture frame that runs entirely on an **ESP32-S3**.
No Raspberry Pi, no server, no Home Assistant and no API keys: the ESP32 fetches everything itself,
draws the slides and serves its own web page so you can set it up from your phone.

![Slides](docs/images/slides-overview.png)

## Features

- **Slideshow** with a display time for each slide, reordering, and on/off toggles
- **Weather** (Open-Meteo): current conditions plus a 5-day forecast
- **Countdown** with holiday themes: Christmas, Halloween, Valentine's Day, Easter, spring break, St-Jean-Baptiste, vacation, or any custom date
- **Sports** (ESPN, CFL API, Jolpica): NHL, MLB, NFL, CFL, Premier League and Formula 1. Shows one team's schedule and scores, or every game of the day, with live statuses. League logos are converted to black and white.
- **Stocks** (Yahoo Finance) with sparklines and company names
- **On this day** (Wikipedia)
- **Picture of the day** from NASA or Wikipedia, **comics** (xkcd, SMBC, Questionable Content, PBF, Cyanide & Happiness) and **newspaper front pages**
- **Photos**: uploaded from the web page (cropped and dithered in the browser) or loaded from a URL
- **Notes**: draw by hand or type a message in the web page and send it to the screen
- **French or English**, for both the screen and the web page (FR/EN toggle)
- **OTA updates**, from the Arduino IDE or by uploading a `.bin` file in the web page
- **Reliable WiFi**: reconnects by itself after an outage or a router reboot, no need to unplug it
- **Android app** (optional): finds the frame on your WiFi automatically, and adds *Share → Send to the e-ink frame* from your gallery

## Bill of materials

| Part | Notes |
|---|---|
| **ESP32-S3-DevKitC-1 N16R8** | 16 MB flash and 8 MB PSRAM. The PSRAM is required. |
| **Waveshare 7.5" e-Paper V2** (800×480, black/white) **with the e-Paper Driver HAT** | Sold together as the "7.5inch e-Paper HAT" kit |
| 8 female-to-female jumper wires | HAT → ESP32 |
| USB-C cable + 5 V USB power supply | Any phone charger works |
| 3D-printed enclosure | See [Enclosure](#enclosure) |

## Enclosure

I used this case from MakerWorld:
**[Smart E-Paper Desk Dashboard (ESP32, 7.5")](https://makerworld.com/en/models/2443888-smart-e-paper-desk-dashboard-esp32-7-5#profileId-2682125)**

It's not a perfect fit for this exact hardware, but it works for me.

## Wiring

Set the switches on the driver HAT to **Display Config = B** and **Interface Config = 0** (4-wire SPI).

| HAT | ESP32-S3 |
|---|---|
| VCC | 3V3 |
| PWR | 3V3 |
| GND | GND |
| DIN | GPIO 11 |
| CLK | GPIO 12 |
| CS | GPIO 10 |
| DC | GPIO 9 |
| RST | GPIO 14 |
| BUSY | GPIO 13 |

## Flashing the firmware

1. Install the **esp32** board package (version 3.x) in the Arduino IDE.
2. Install these libraries with the Library Manager:
   GxEPD2 (ZinggJM), Adafruit GFX Library, U8g2_for_Adafruit_GFX (olikraus),
   ArduinoJson 7.x (Benoit Blanchon), JPEGDEC (bitbank2) and PNGdec (bitbank2).
3. Open `firmware/CadreEink/CadreEink.ino`. The folder must stay named `CadreEink` and keep `webui.h` and `build_opt.h` next to the sketch.
4. Set these options in the **Tools** menu:

   | Setting | Value |
   |---|---|
   | Board | ESP32S3 Dev Module |
   | Flash Size | 16MB |
   | Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) |
   | PSRAM | OPI PSRAM |
   | USB CDC On Boot | Enabled |

5. Upload over USB.

### First boot

1. On your phone, join the **`Cadre-Eink-Setup`** WiFi network.
2. Open **http://192.168.4.1** and enter your WiFi name and password.
3. The frame restarts and joins your network. From then on, open **http://cadre-eink.local** or the frame's IP address. The IP is also shown in the web page's Settings.

The firmware starts in French. Tap **FR** at the top of the web page to switch the screen and the page to English.

### Updates

After the first USB flash, you can update over WiFi in either of two ways:
- **Arduino IDE:** under *Tools → Port*, pick the network port *cadre-eink*, then click Upload.
- **Web page:** in the IDE, use *Sketch → Export Compiled Binary*. Then upload `CadreEink.ino.bin` in *Firmware update*.

Settings, photos and notes are kept. Always use the same Partition Scheme, or the storage is erased.

## Web interface

The web page lets you add, configure, reorder and preview slides, upload photos, draw notes, switch FR/EN and change the theme.

| Slideshow | Slide editor |
|---|---|
| ![Web interface](docs/images/web-ui.png) | ![Slide editor](docs/images/web-ui-editor.png) |

## Android app (optional)

The app shows the frame's web page full screen and adds a few things a browser can't do:
- It finds the frame on your WiFi through mDNS. You can also type its IP address.
- From the gallery or Google Photos, *Share → Send to the e-ink frame* sends photos straight to the frame's Photos window.
- The back button closes any open window before leaving the app.

**Download:** every change in `android/` builds the APK with GitHub Actions. You'll find it in **Releases → Android app (latest)** → `CadreEink.apk`.
It needs Android 9 or later. To build it yourself, open the `android/` folder in Android Studio.

## Screenshots

These were rendered by running the firmware's drawing code on a PC with sample data.

| | |
|---|---|
| ![Weather](docs/images/weather.png) | ![Christmas countdown](docs/images/countdown-christmas.png) |
| ![St-Jean-Baptiste countdown](docs/images/countdown-st-jean.png) | ![Stocks](docs/images/stocks.png) |
| ![NHL team](docs/images/nhl-team.png) | ![NHL scoreboard](docs/images/nhl-scoreboard.png) |
| ![Formula 1](docs/images/f1.png) | ![On this day](docs/images/on-this-day.png) |

## Repository layout

| Folder | Contents |
|---|---|
| `firmware/CadreEink/` | Arduino sketch: `CadreEink.ino` (firmware), `webui.h` (web page), `build_opt.h` |
| `android/` | Android app (Kotlin, no dependencies) |
| `docs/images/` | Screenshots |

## Data sources

Open-Meteo, Wikipedia / Wikimedia, Yahoo Finance, ESPN, the CFL API, Jolpica (Ergast-compatible F1 API),
NASA, xkcd, SMBC, Questionable Content, PBF, Cyanide & Happiness and the Freedom Forum front pages.
They are all public endpoints, so no account or key is needed. This project is not affiliated with any of them.
