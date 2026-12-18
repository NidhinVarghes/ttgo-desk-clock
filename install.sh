#!/usr/bin/env bash
# Desk clock installer for macOS and Linux: flashes the clock and stores your eduroam login on it.
#   curl -fsSL https://raw.githubusercontent.com/NidhinVarghes/ttgo-desk-clock/main/install.sh | bash
# The password goes only over the USB cable to the clock; it is not sent anywhere else.
set -eo pipefail
REPO="NidhinVarghes/ttgo-desk-clock"; BRANCH="main"
WORK="$(mktemp -d)"; CATPID=""
cleanup() { [ -n "$CATPID" ] && kill "$CATPID" 2>/dev/null; rm -rf "$WORK"; }
trap cleanup EXIT
say() { printf '\n\033[1;33m%s\033[0m\n' "$*"; }
die() { printf '\n\033[1;31m%s\033[0m\n' "$*"; exit 1; }

case "$(uname -s)-$(uname -m)" in
  Darwin-arm64)  PLAT=macos-arm64 ;;   Darwin-x86_64) PLAT=macos-amd64 ;;
  Linux-x86_64)  PLAT=linux-amd64 ;;   Linux-aarch64) PLAT=linux-aarch64 ;;
  Linux-armv7l)  PLAT=linux-armv7 ;;   *) die "This system is not supported." ;;
esac
ports() { ls /dev/cu.usbserial* /dev/cu.wchusbserial* /dev/cu.SLAB_USBtoUART* /dev/ttyUSB* /dev/ttyACM* 2>/dev/null || true; }

say "1/4  Plug the clock into this computer (USB cable that carries data)."
P=()
for i in $(seq 45); do P=($(ports)); [ "${#P[@]}" -gt 0 ] && break; sleep 2; done
if [ "${#P[@]}" -eq 0 ]; then
  [ "$(uname -s)" = Darwin ] && open "https://www.wch-ic.com/downloads/CH34XSER_MAC_ZIP.html" 2>/dev/null || true
  die "No clock found. Try another USB cable (many only carry power). Mac: install the driver from the page that just opened, allow it under System Settings > Privacy & Security, restart, and run this again."
fi
PORT="${P[0]}"
if [ "${#P[@]}" -gt 1 ]; then
  for i in "${!P[@]}"; do echo "  $((i+1))) ${P[$i]}"; done
  read -r -p "Which one is the clock? " n </dev/tty; PORT="${P[$((n-1))]}"
fi
echo "Clock on $PORT"
[ -w "$PORT" ] || die "No permission for $PORT. Linux: run  sudo usermod -aG dialout \$USER , log out and in, and run this again."

say "2/4  Your login (stored only on the clock)"
read -r -p "eduroam username (e.g. name@uos.de): " USERNAME </dev/tty
while true; do
  read -r -s -p "eduroam password: " PASS </dev/tty; echo
  read -r -s -p "password again:   " PASS2 </dev/tty; echo
  [ -n "$PASS" ] && [ "$PASS" = "$PASS2" ] && break; echo "Not the same (or empty), please again."
done
unset PASS2
read -r -p "ntfy topic for notifications (Enter = none): " TOPIC </dev/tty
read -r -p "word on the start screen (Enter = CLOCK): " SPLASH </dev/tty

say "3/4  Downloading and installing the firmware (about 1 minute)"
URL=$(curl -fsSL https://api.github.com/repos/espressif/esptool/releases/latest | grep -o "https://[^\"]*-$PLAT\.tar\.gz" | head -1)
[ -n "$URL" ] || die "Could not find the esptool download."
curl -fsSL "$URL" | tar -xz -C "$WORK"
ESPTOOL=$(find "$WORK" -type f -name esptool | head -1); chmod +x "$ESPTOOL"
curl -fsSL "https://raw.githubusercontent.com/$REPO/$BRANCH/desk_clock_firmware.bin" -o "$WORK/fw.bin"
if ! "$ESPTOOL" --chip esp32 --port "$PORT" --baud 921600 write-flash 0x0 "$WORK/fw.bin"; then
  echo "Retrying slower. If it fails again: hold the LEFT button on the clock while it starts."
  "$ESPTOOL" --chip esp32 --port "$PORT" --baud 115200 write-flash 0x0 "$WORK/fw.bin" || die "Flashing failed."
fi

say "4/4  Sending your login to the clock"
hex() { printf '%s' "$1" | od -An -v -tx1 | tr -d ' \n'; }
LINE="CFG1 edu|$(hex "$USERNAME")||$(hex "$PASS")|$(hex "$TOPIC")|$(hex "$SPLASH")"
unset PASS
SF=-F; [ "$(uname -s)" = Darwin ] && SF=-f
sleep 2
exec 3<>"$PORT"
stty $SF "$PORT" 115200 raw -echo -hupcl clocal 2>/dev/null || stty $SF "$PORT" 115200 raw -echo
cat <&3 > "$WORK/serial.log" & CATPID=$!
ok=0
for i in $(seq 20); do
  printf '%s\n' "$LINE" >&3
  sleep 1.5
  if grep -q "CFG-OK" "$WORK/serial.log"; then ok=1; break; fi
  if grep -q "CFG-ERR" "$WORK/serial.log"; then die "The clock refused the login: $(grep -o 'CFG-ERR [a-z]*' "$WORK/serial.log" | head -1)"; fi
done
unset LINE
exec 3>&-
[ "$ok" = 1 ] || die "The clock did not answer. Unplug it, plug it in again and run this again."
say "Done. The clock restarts and joins eduroam. From now on it connects by itself whenever it has power."
echo "After a password change: run the same command again."
