# 🌱 PlantPal: a self-watering plant pot for the M5Stack AtomS3R

PlantPal turns an **M5Stack AtomS3R (C126)** and an **M5Stack Watering Unit (U101)** into a small device that waters one plant by itself. It shows an animated flower whose mood follows the soil moisture. It has a web dashboard, dry-run protection for the pump, water statistics, and optional remote access over Tailscale.

<p>
<img src="docs/img/face-happy.png" width="160" alt="Happy plant">
<img src="docs/img/face-thirsty.png" width="160" alt="Thirsty plant">
<img src="docs/img/face-watering.png" width="160" alt="Watering">
<img src="docs/img/screen-status.png" width="160" alt="Status screen">
</p>

**Use it the way you like.** Every feature below is optional:

| Mode | What you get | What you need |
|---|---|---|
| **No WiFi** | Automatic watering, flower face, status, 24 h graph, pump test, menu with the main settings | Only USB power |
| **Home WiFi** | Everything above, plus the web dashboard (statistics, all settings, calibration, firmware update) | Your 2.4 GHz WiFi |
| **Home WiFi + Tailscale** | Everything above, plus the dashboard from anywhere, password-protected | A free Tailscale account |

You can switch between modes at any time. Watering never depends on WiFi.

---

## Contents
1. [Hardware](#1-hardware)
2. [Install the firmware](#2-install-the-firmware)
3. [First start](#3-first-start)
4. [The screens](#4-the-screens)
5. [The button](#5-the-button)
6. [The menu](#6-the-menu)
7. [Test mode: pump and sensor](#7-test-mode-pump-and-sensor)
8. [How automatic watering works](#8-how-automatic-watering-works)
9. [Dry-run protection and statistics](#9-dry-run-protection-and-statistics)
10. [Web dashboard](#10-web-dashboard)
11. [Remote access with Tailscale](#11-remote-access-with-tailscale)
12. [Calibration](#12-calibration)
13. [All settings](#13-all-settings)
14. [Resets](#14-resets)
15. [Troubleshooting](#15-troubleshooting)
16. [For developers](#16-for-developers)

---

## 1. Hardware

| Part | Notes |
|---|---|
| [M5Stack AtomS3R (C126)](https://docs.m5stack.com/en/core/AtomS3R) | ESP32‑S3 with 8 MB PSRAM, a 128×128 screen, and the screen itself works as a button |
| [M5Stack Watering Unit (U101)](https://docs.m5stack.com/en/unit/watering) | Capacitive moisture sensor + small pump (~560 ml/min) |
| Grove cable | Comes with the U101 |
| Silicone tube + water tank | The tube comes with the U101. Any jar or bottle works as a tank |
| USB‑C power supply | 5 V, 1 A is plenty |

**Assembly**
1. Connect the U101 to the **Grove port** on the back of the AtomS3R. The firmware reads the sensor on **G1** and drives the pump on **G2**.
2. Push the sensor into the soil **up to the line** on the sensor board. Keep the electronics above the line dry.
3. Put the pump's inlet tube into the tank. Put the outlet tube in the pot, close to the plant's roots.
4. Place the tank **lower than the pot** if you can. Otherwise water can siphon through the tube after the pump stops.
5. Power the AtomS3R over USB‑C.

> Tip: tape the end of the outlet tube to a small stick in the pot, so the water always lands in the same spot near the sensor. Dry-run detection works best when watering reaches the sensor.

---

## 2. Install the firmware

### Easiest: in the browser, no tools needed
Open **[amriazi.github.io/plantpal-atoms3r](https://amriazi.github.io/plantpal-atoms3r/)** in **Chrome or Edge on a computer**, connect the AtomS3R with USB‑C, and click **Install**.
If no port appears, hold the AtomS3R's side button for 2 s until the green LED blinks (download mode), then try again.

### With PlatformIO (for developers)
You need [VS Code](https://code.visualstudio.com/) with the [PlatformIO](https://platformio.org/) extension, or the PlatformIO command line.

```bash
git clone https://github.com/amriazi/plantpal-atoms3r.git
cd plantpal-atoms3r
pio run -t upload            # add --upload-port COMx if several ports are found
```

### Updates
PlantPal updates itself over WiFi from this repository. Every update is downloaded over HTTPS with the certificate checked.
- **Automatic** (on by default): it checks once a day and installs new versions while the pump is idle. Turn this off under web page → **Device → Install updates automatically**.
- **Web page:** **Device → Check for update → Install**.
- **On the device:** **Menu → Update firmware**.
- **Manual file:** download `plantpal-X.Y.Z-ota.bin` from [Releases](https://github.com/amriazi/plantpal-atoms3r/releases) and upload it under **Device → Firmware update**.

A screen shows the progress. If a new version fails to start properly, the device goes back to the previous version by itself. Updates keep your settings, WiFi and statistics.

## 3. First start

A flower grows on the screen, then the **WiFi setup** begins.

<p>
<img src="docs/img/setup-step1.png" width="200" alt="Setup step 1">
<img src="docs/img/setup-step2.png" width="200" alt="Setup step 2">
<img src="docs/img/web-setup.png" width="230" alt="Setup page on the phone">
</p>

**Option A: connect to your home WiFi**
1. **Step 1:** scan the QR code with your phone camera to join the `PlantPal-XXXX` hotspot.
2. **Step 2:** the screen shows a second QR code. Scan it, or open **http://4.3.2.1**. The setup page often opens by itself.
3. Pick your home WiFi from the list, type the password, and tap **Connect**. Only **2.4 GHz** networks work.
4. The page counts down 5 seconds and closes the hotspot. Your phone goes back to your home WiFi, and the page shows the link to your plant: **http://plantpal.local** or its IP address.

**Option B: use it without WiFi**
**Double‑click** on the setup screen. The device remembers this choice and starts directly next time. You can set up WiFi later from the menu.

> If the setup page does not open, turn off **mobile data** on your phone, then type `http://4.3.2.1`. Some versions of Chrome block local devices: allow "Nearby devices / Local network" for Chrome, or use Firefox.

---

## 4. The screens

**Click** once to go to the next screen:

| Face | Status | 24 h graph | Network |
|---|---|---|---|
| <img src="docs/img/face-happy.png" width="150"> | <img src="docs/img/screen-status.png" width="150"> | <img src="docs/img/screen-graph.png" width="150"> | <img src="docs/img/screen-network.png" width="150"> |
| Flower, moisture and mood | Moisture ring (the red tick marks the watering threshold), **what happens next**, last watering, and water today | Moisture over the last 24 hours (the red line is the threshold) | QR code that opens the dashboard on your phone, the IP address, and the Tailscale address if remote access is on |

**The status screen tells you what happens next:**

| Text | Meaning |
|---|---|
| `Waters below 35%` | The soil is fine. The plant waters when moisture drops below the threshold |
| `Watering soon` | Moisture is below the threshold, so the next dose comes within seconds |
| `Next in 7m` | Waiting (soaking) after the last dose before watering again |
| `Checking 6m` | Waiting to see whether the last dose made the soil wetter |
| `Retry in 5h 10m` | The pump is locked ("Tank empty?"). It tries one dose at that time |
| `Quiet hours` / `Daily max done` / `Daily limit hit` | Watering is paused by a setting |
| `Auto is off` / `Sensor missing` / `Refill tank` | Watering needs you |

**Flower moods**

| Happy | OK | Thirsty | Drinking | Too wet | Tank empty? |
|---|---|---|---|---|---|
| <img src="docs/img/face-happy.png" width="110"> | <img src="docs/img/face-ok.png" width="110"> | <img src="docs/img/face-thirsty.png" width="110"> | <img src="docs/img/face-watering.png" width="110"> | <img src="docs/img/face-soaked.png" width="110"> | <img src="docs/img/face-tank.png" width="110"> |

The screen turns off after 1 minute (you can change this). Any click wakes it up, and that first click does nothing else.

---

## 5. The button

The whole screen is the button.

| Action | What it does |
|---|---|
| **Click** | Next screen |
| **Double‑click** | **Water now**. While watering it stops the pump. During a "Tank empty?" alert it confirms that you refilled the tank. On the WiFi setup screen it means **use without WiFi** |
| **Hold 1 s** | Open the **menu** |
| **Hold 3 s** | **WiFi setup**: forget the WiFi (and page password) and start the setup hotspot |
| **Hold 8 s** | **Factory reset**: erase everything |

While you hold the button, a progress bar at the **top** of the screen (above your finger) shows what happens when you let go:

<p>
<img src="docs/img/hold-menu.png" width="180" alt="Release: Menu">
<img src="docs/img/hold-wifi.png" width="180" alt="Release: WiFi">
<img src="docs/img/hold-reset.png" width="180" alt="Factory reset">
</p>

---

## 6. The menu

**Hold 1 s** to open it. **Click** = next item, **double‑click** = select. The menu closes by itself after 20 s.

<p>
<img src="docs/img/menu-water.png" width="180">
<img src="docs/img/menu-auto.png" width="180">
<img src="docs/img/menu-more.png" width="180">
</p>

| Item | What it does |
|---|---|
| Water now | One dose right now (uses the dose time) |
| Test pump+sensor | Opens [test mode](#7-test-mode-pump-and-sensor) |
| Auto water: ON/OFF | Turns automatic watering on or off |
| Water below N% | Threshold. Each select steps through 20 → 25 → 30 → 35 → 40 → 45 → 50 → 60 % |
| Dose time | Pump time per watering. Each select steps through 2 → 3 → 5 → 8 → 12 s |
| WiFi setup | Starts the WiFi setup hotspot |
| Clear page pass | Removes the web page password (if you forgot it) |
| Update firmware | Checks GitHub for a newer version and installs it |
| < Back | Closes the menu |

These are the main settings, so the device is fully usable **without WiFi**. The [web dashboard](#13-all-settings) has every setting.

---

## 7. Test mode: pump and sensor

<img src="docs/img/test-mode.png" width="200" align="right" alt="Test mode">

Use it to check the hardware, fill the tube, or see how fast the sensor reacts.

- **Menu → Test pump+sensor**, or **🧪 Test pump & sensor** on the web page.
- **Click** = pump ON/OFF. The pump stops by itself after 20 s.
- The screen shows moisture, the **raw** sensor value (lower = wetter) and a live graph.
- **Double‑click** = exit. Test mode also closes after 60 s without a click.
- Automatic watering pauses during the test. Test runs don't count in the statistics.

<br clear="right">

---

## 8. How automatic watering works

```
moisture < threshold ──► one dose (3 s ≈ 28 ml) ──► soak 10 min ──► still below? ──► next dose
                                   │
                                   └──► check: did moisture rise within 10 min?  (see section 9)
```

1. The device reads the sensor every 2 seconds and smooths the value.
2. When moisture drops **below the threshold** (default 35 %), it gives **one dose** (default 3 s).
3. It then **soaks** (default 10 min) so the water can spread, and only then decides whether more is needed. Small doses with pauses in between avoid overwatering.
4. Limits: at most **6 automatic doses a day**, at most **20 s per run**, and at most **120 s of pumping a day**. Optional **quiet hours** stop watering at night (needs WiFi once, to get the time).

---

## 9. Dry-run protection and statistics

A pump that runs without water wears out, and a dose that never reached the soil isn't really a watering. PlantPal checks every dose:

1. After a dose, it waits up to **10 minutes** for moisture to rise by at least **5 %**.
2. **It rose ✅:** the dose counts as a real watering. Its water volume is added to the statistics.
3. **It did not rise ❌:** the dose is logged as "no rise (not counted)" and is **not** added to the water statistics.
4. After **2 doses in a row without a rise**, the pump is **locked**. The flower shows **"Tank empty?"**, and the web page shows a warning.
5. **Retries:** while locked, it tries **one dose every 6 hours**. If moisture rises, it unlocks by itself ("Water is back!").
6. Refill the tank, then **double‑click** on the device or tap **Tank refilled** on the web page to unlock at once.

Doses given while the soil is already very wet (85 % or more) are not judged, because moisture can't rise much more.

**Statistics** (web page): waterings today, water today, water over the last 7 days, all-time water (only doses that reached the soil), the number of failed doses, a 14-day bar chart, and a log of recent waterings with moisture before → after.

Water volume = pump time × pump flow. The U101 pump moves about **560 ml/min**. Measure yours with test mode and a measuring cup, then set it under Settings.

---

## 10. Web dashboard

Open **http://plantpal.local** or the IP address shown on the network screen. Many Android phones can't open `.local` addresses, so use the IP address there.

<p>
<img src="docs/img/web-dashboard.png" width="330" alt="Dashboard">
<img src="docs/img/web-settings.png" width="330" alt="Settings">
</p>

- Live flower, moisture, and **what happens next**
- **Water now** with a choice of dose
- 🧪 Test pump & sensor with a live graph
- Statistics, a 24 h moisture chart, water per day, and the watering log
- ⚙️ All settings, 🌍 remote access, 🎯 calibration, 📟 device info, firmware update, and resets

**Page password:** set it under Settings (user name `admin`). It is optional on your home network, but **required for remote access**.

---

## 11. Remote access with Tailscale

[Tailscale](https://tailscale.com) builds a private, encrypted network between your own devices. PlantPal runs Tailscale **on the device itself**, so you don't need a computer or Home Assistant running at home. The free plan is enough.

1. **Set a page password first** (Settings → Page password). Visitors coming over Tailscale are refused until a password is set.
2. On the web page, open **🌍 Remote access (Tailscale)** and tap **Turn on**. The device restarts. Watering is not affected.
3. The network screen shows **"Scan: add to Tailscale"**. Scan the QR code, log in to Tailscale and tap **Connect**. Your phone can be on any network for this step. (You can instead paste an auth key `tskey-auth-…` before you tap Turn on.)
4. In the [Tailscale admin console](https://login.tailscale.com/admin/machines), open the **⋯** menu next to `plantpal` and choose **Disable key expiry**. Otherwise you'd need to log in again after 180 days.
5. Install the Tailscale app on your phone and log in with the same account.
6. Anywhere in the world, open **http://plantpal** or the `100.x.y.z` address shown on the device and the web page. Log in as `admin`.

**Forget login** (on the web page) removes the plant from Tailscale on the device. A factory reset does the same. Remove it from the admin console as well.

**How it works:** Tailscale's servers only introduce your devices to each other. The traffic goes directly and end-to-end encrypted between your phone and the plant, or through an encrypted relay when a direct path isn't possible. This uses [MicroLink](https://github.com/CamM2325/microlink), a Tailscale client for ESP32, included in `lib/microlink`.

---

## 12. Calibration

0 % should mean dry soil, and 100 % fully soaked soil. The defaults match a typical potting mix. To calibrate your own:

1. Open **🎯 Sensor calibration** on the web page.
2. When the soil is **dry** and needs water, tap **Save as DRY**.
3. Right after a thorough watering (soil **fully soaked**), tap **Save as WET**.

You can also calibrate in air (dry) and in a glass of water (wet). Then the soil values usually land between about 50 % and 80 %. Set the threshold to match.

---

## 13. All settings

| Setting | Default | Where | Meaning |
|---|---|---|---|
| Automatic watering | on | menu, web | Water by itself |
| Water when below | 35 % | menu, web | Threshold |
| Pump time per watering | 3 s (≈ 28 ml) | menu, web | One dose |
| Soak time | 10 min | web | Wait after a dose before watering again |
| Max automatic waterings per day | 6 | web | |
| Quiet hours | off, 22–7 | web | No automatic watering at night |
| Time zone | Central Europe | web | For quiet hours and the log |
| Pump flow | 560 ml/min | web | For water statistics |
| Count a watering only if moisture rises within | 10 min | web | Dry-run check window |
| Soil must get wetter by at least | 5 % | web | Minimum rise |
| Lock pump after N doses with no rise | 2 | web | |
| While locked, try one dose every | 6 h (0 = never) | web | Automatic retry |
| Longest single pump run | 20 s | web | Safety limit |
| Max pump time per day | 120 s | web | Safety limit |
| Screen brightness / screen off after | 120 / 1 min | web | |
| Page password | none | web | User `admin`. Required for remote access |

**Reset settings to defaults** (web) keeps the name, time zone, calibration, WiFi and password.

---

## 14. Resets

| What | How | Erases |
|---|---|---|
| Clear page password | Menu → Clear page pass | Web password |
| Change WiFi | Hold 3 s, Menu → WiFi setup, or web → Device → Change WiFi | WiFi + web password |
| Reset settings | Web → Settings → Reset settings to defaults | Watering/pump/screen settings |
| Clear statistics | Web → Device → Clear statistics | Counters, water history, log |
| Forget Tailscale | Web → Remote access → Forget login | Tailscale identity |
| **Factory reset** | Hold 8 s, or web → Device → Factory reset | **Everything** |

---

## 15. Troubleshooting

| Problem | Fix |
|---|---|
| Setup page doesn't open | Turn off mobile data, open `http://4.3.2.1`. In Chrome, allow Nearby devices, or use Firefox |
| "Wrong WiFi password?" | Type it again (it is case-sensitive) |
| "Not found / 5GHz?" | Use the 2.4 GHz network. Some routers need separate names for 2.4 and 5 GHz |
| `plantpal.local` doesn't open | Use the IP address from the network screen. Android often can't open `.local` addresses |
| Chrome: `ERR_LOCAL_NETWORK_PERMISSION_MISSING` | Chrome → Settings → Site settings → allow local network / Nearby devices, or use Firefox |
| "No sensor!" | The U101 isn't connected. Check the Grove cable |
| Moisture jumps between 0 % and 100 % | Loose Grove cable, or the sensor isn't pushed into the soil |
| "Tank empty?" but the tank is full | Check the tube for air or kinks, and that the water lands near the sensor. Then double‑click. If it happens often, raise the dose time or lower "must get wetter by" |
| The pump keeps dripping after stopping | The tank is higher than the pot (siphon). Place it lower |
| Forgot the page password | Menu → Clear page pass |
| Remote: "needs a page password" | Set one under Settings (on home WiFi) |
| Remote: shows the Tailscale QR again | The login expired. Scan again, then disable key expiry |

---

## 16. For developers

```
src/main.cpp      watering logic, dry-run protection, button, menu, USB serial commands
src/ui.cpp        all screens (M5GFX, 128×128 canvas)
src/net.cpp       WiFi setup portal, web server, JSON API
src/remote.cpp    Tailscale (MicroLink)
src/web_page.h    setup page + dashboard (HTML/CSS/JS)
lib/microlink     MicroLink 2.3.0 (MIT) + wireguard-lwip (BSD‑3), built as an Arduino library
```

**USB serial commands** (115200 baud), used to make the screenshots in this guide: `shot` (dumps the screen as hex), `screen N`, `menu N`, `test`, `hold MS`, `setup 1|2`, `fake PCT` (display only, 200 = watering), `normal`.

**Releasing a new version:** bump `FW_VERSION` in `src/state.h`, commit, then `git tag -a v1.3.1 -m "what changed" && git push --tags`. GitHub Actions builds it, creates the Release, and updates the [install page](https://amriazi.github.io/plantpal-atoms3r/) and `latest.json`. Devices then pick it up within a day.

**JSON API:** `/api/status`, `/api/history`, `/api/settings`, `/api/water`, `/api/stop`, `/api/ack`, `/api/test`, `/api/pump`, `/api/calibrate`, `/api/remote`, `/api/fwcheck`, `/api/fwinstall`, `/api/resetsettings`, `/api/resetstats`, `/api/wifireset`, `/api/factory`, `/update`.

Pull requests are welcome.
