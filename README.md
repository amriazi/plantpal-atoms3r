# PlantPal: smart plant waterer

Hardware: M5Stack AtomS3R (C126) + Watering Unit (U101) on the Grove port, powered by USB‑C.

## First start
1. Plug in. A flower grows on the screen, then a QR code appears.
2. Scan the QR code with your phone to join the `PlantPal-XXXX` hotspot.
3. The setup page opens by itself. If it doesn't, scan the second QR code or open http://4.3.2.1.
4. Pick your home WiFi, enter the password, then tap **Connect**.
5. Switch your phone back to home WiFi and open **http://plantpal.local**. You can also scan the QR code on the device's network screen.

## Button
| Action | What it does |
|---|---|
| Click | Next screen: Face → Status → 24 h graph → Network QR |
| Double‑click | Water now. While watering, it stops the pump. During a tank alert, it confirms the tank is refilled. On the WiFi setup screen, it means **use without WiFi** |
| Hold 1 s | **Menu**: Water now, Test pump+sensor, Auto on/off, Water below %, Dose time, WiFi setup, Clear page pass (forgot the web password). In the menu: click = next, double‑click = select |
| Hold 3 s | Change WiFi: starts the setup hotspot |
| Hold 8 s | Factory reset |

**Test mode** (Menu → Test pump+sensor, or 🧪 on the web page): each click turns the pump ON/OFF, with a live sensor graph. The pump turns off by itself after 20 s.

The device works fully **without WiFi**. WiFi only adds the web page.
If the setup page does not open, turn off mobile data and type `http://4.3.2.1`.

## Flower moods
😊 happy · 🙂 ok · 😟 thirsty (wilting, sweating) · 😵 too wet · 💧 drinking · ❗ tank empty?

## Pump protection (dry run)
1. When moisture drops below the threshold, the plant waters one dose. It then soaks before watering again.
2. A few minutes after each automatic dose (5 min by default), it checks that moisture rose by at least 5 %.
3. If it doesn't rise twice in a row, the pump is locked and the face shows **"Tank empty?"**.
4. While locked, it tries one dose every 6 h. If the soil gets wetter, it unlocks by itself. You can also refill the tank, then double-click or tap **Tank refilled**.
5. Safety caps: one pump run lasts at most 20 s, and the pump runs at most 120 s per day.

You can change all of these values on the web page under **Settings → Pump & dry-run protection**, along with the pump flow (600 ml/min by default, used for the water statistics).
**Click once** on the device to see the status screen. It shows the next step ("Next in 7m", "Check in 3m", "Retry in 5h 10m", ...), when the plant was last watered, and how much water it used today.

## Web page
Live plant face and moisture, a water‑now button, a 24 h chart, the watering log, settings (threshold, dose, soak time, quiet hours, time zone, screen), sensor calibration, firmware update over WiFi (upload `.pio/build/atoms3r/firmware.bin`), WiFi change and factory reset.

## Build
`pio run -t upload`

## Remote access (Tailscale)
The device runs Tailscale itself (vendored [MicroLink](https://github.com/CamM2325/microlink), in `lib/microlink`), so you don't need another computer at home.
1. Set a **page password** first (Settings). Visitors coming over Tailscale are refused until a password is set.
2. Open **🌍 Remote access** on the web page and tap **Turn on**. The device restarts.
3. The QR-code screen shows **"Scan: add to Tailscale"**. Scan it, log in, and tap **Connect**. You can instead paste an auth key before turning it on.
4. In the Tailscale admin page, choose **Disable key expiry** for `plantpal`.
5. With the Tailscale app on your phone, open `http://plantpal` or `http://100.x.y.z` (shown on the web page and on the device), then log in as `admin`.

**Forget login** removes the plant from Tailscale on this device. A factory reset does the same.
