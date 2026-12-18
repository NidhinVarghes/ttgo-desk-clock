# TTGO desk clock

A small desk clock on a LilyGO TTGO T-Display (ESP32) that shows the time and lets only important [ntfy](https://ntfy.sh) notifications take over the screen. It joins eduroam (WPA2-Enterprise) or a normal WiFi.

This is an open project. If you have the hardware, you can install it in a minute and help improve it: see [CONTRIBUTING.md](CONTRIBUTING.md).

## Install: in the browser, no tools

**Open https://nidhinvarghes.github.io/ttgo-desk-clock/ in Chrome or Edge** (Windows, Mac or Linux).

1. Plug the clock in with a USB cable that carries data.
2. Click **Install**, pick the clock's port, confirm.
3. Enter your eduroam login on the same page and click **Send to clock**.

The page also lists every file, and a by-hand browser method in case the Install button fails. After a password change, only do step 3 again.

For a normal WiFi, or without a computer: hold the left button while plugging the clock in. It opens a setup WiFi `Clock-XXXX` with a page for the login.

The login is stored only on the clock, not online. Anyone who has the clock can read it out.

### Other ways
- Windows (PowerShell): `irm https://raw.githubusercontent.com/NidhinVarghes/ttgo-desk-clock/main/install.ps1 | iex`
- Mac / Linux (Terminal): `curl -fsSL https://raw.githubusercontent.com/NidhinVarghes/ttgo-desk-clock/main/install.sh | bash`

### If the clock is not found: USB driver (once per computer)
Try another USB cable first: many only carry power. The board has a WCH CH9102 or a Silicon Labs CP2104 USB chip.

| Computer | What to do |
|---|---|
| Windows 10/11 | Usually installs by itself. If not: [WCH CH343SER driver](https://www.wch-ic.com/downloads/CH343SER_ZIP.html) |
| Mac | [WCH CH34XSER_MAC driver](https://www.wch-ic.com/downloads/CH34XSER_MAC_ZIP.html), then allow it under System Settings > Privacy & Security and restart |
| Linux | Driver is built in. Add yourself to the serial group once: `sudo usermod -aG dialout $USER`, then log in again |
| Board with a CP2104 chip | [Silicon Labs CP210x driver](https://www.silabs.com/developer-tools/usb-to-uart-bridge-vcp-drivers) |

## Themes
The display has themes: colours plus a small picture. Choose one on the setup page. Each clock can also have a folder in [`people/`](people/) with its theme and start-screen word; the link `...?for=<folder>` fills them in.

![The display themes](docs/themes/all.png)

Themes are in the test version for now (second Install button on the page) until it has been tried on real clocks. To add a theme, edit `firmware/ttgo_desk_clock_setup/themes.h` (a colour line and one drawing function) and look at it on a PC, no clock needed: `python tools/preview/preview.py` (needs g++ and Pillow).

## Hardware
- LilyGO TTGO T-Display v1.1: ESP32, 1.14 inch 135x240 ST7789 display, two buttons (GPIO0 left, GPIO35 right), USB-C.
- Nothing else is needed. An enclosure is optional.

## What it does
- Shows the time (NTP, Europe/Berlin with summer time).
- Polls one private ntfy topic. Only messages with priority high or urgent take over the screen.
- Right button dismisses a notification, left button shows the last one again. A notification also clears by itself after 5 minutes.
- Opens its setup page by itself on a new clock, after a rejected login, or when the left button is held during the start screen.

Send a test: `curl -H "Title: Test" -H "Priority: urgent" -d "Hello desk" https://ntfy.sh/<your topic>`

## Build from source
- Arduino IDE or arduino-cli, board **ESP32 Dev Module**, core **esp32 by Espressif 3.3.12**.
- Library **TFT_eSPI 2.5.43**. In its `User_Setup_Select.h`, comment out `#include <User_Setup.h>` and enable `#include <User_Setups/Setup25_TTGO_T_Display.h>`.
- Sketch: `firmware/ttgo_desk_clock_setup/ttgo_desk_clock_setup.ino`.

```
arduino-cli compile --fqbn esp32:esp32:esp32 --output-dir build firmware/ttgo_desk_clock_setup
```

The image that goes to address 0x0 is the merged one (`*.merged.bin`; if your build does not write it, the merge command is in `.github/workflows/build.yml`). Every push and pull request is built by GitHub Actions; the image is attached to the run as an artifact, so a change can be tested without installing a toolchain.

## Files
| Path | What |
|---|---|
| `index.html`, `manifest.json` | The install and setup page (GitHub Pages) |
| `desk_clock_firmware.bin` | Released firmware image that the page and the scripts install |
| `firmware/ttgo_desk_clock_setup/` | Source |
| `firmware/ttgo_desk_clock_setup/themes.h` | Display themes |
| `tools/preview/` | Draws the themes on a PC |
| `people/` | One folder per clock: theme and start-screen word |
| `beta/` | Test firmware image built by GitHub Actions |
| `install.ps1`, `install.sh` | Terminal installers |

## Licence
MIT, see [LICENSE](LICENSE).
