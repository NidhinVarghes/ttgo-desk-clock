# Contributing

Thanks for helping. Anyone with a TTGO T-Display can take part, with or without programming.

## Without writing code
- **Report how it runs on your board.** Board revision, USB chip, your computer and browser, what worked and what did not. Use the "Hardware report" issue form.
- **Report a bug** or **suggest a feature** with the issue forms.
- **Improve the instructions** if a step was unclear to you.

Never post your WiFi or eduroam login, or your ntfy topic, in an issue or a screenshot.

## Changing the firmware
1. Fork the repository and make a branch.
2. Change `firmware/ttgo_desk_clock_setup/ttgo_desk_clock_setup.ino`. Build instructions are in the README.
3. Open a pull request. GitHub Actions builds it; the firmware image is attached to the run under "Artifacts".
4. Flash that image on a real clock (address 0x0, for example with https://espressif.github.io/esptool-js/) and say in the pull request what you tested and on which board. A change that was only compiled is welcome too, but say so.

Please keep it to one topic per pull request, and keep one firmware for every clock: personal settings belong on the setup page, not in the code.

`desk_clock_firmware.bin` in the repository root is the released image. Do not replace it in a pull request; the maintainer updates it for a release after a test on hardware.

## Adding a display theme
Themes live in `firmware/ttgo_desk_clock_setup/themes.h`: one line of colours in `THEMES` and one `art_<name>()` function that draws with simple shapes. Run `python tools/preview/preview.py` to see it on a PC (it writes `docs/themes/`), and include the new picture in the pull request. Also add the theme to the list in `index.html`. Do not copy characters, logos or artwork that belong to someone else.

## Ideas that would help
- Time zone choice on the setup page (now fixed to Europe/Berlin).
- Support for other boards, for example the T-Display S3.
- Update over WiFi.
- Display brightness and a night mode.
- Enclosure designs.

## Conduct
Be kind and factual. Questions from beginners are welcome.
