# L/RRY

**Stereo-Field Morphing Synthesizer** by OSCILL/R

L/RRY is free, open-source firmware for the M-VAVE FM-1. Source: <https://github.com/oscillr/LRRY>.

- Install: the installer page <https://oscillr.github.io/LRRY/install/> (Chrome or Edge, a USB data cable). Step by step: [INSTALL.md](../docs/INSTALL.md).
- Back up your patches, patterns and settings before every flash: the installer page or the editor's Backup page <https://oscillr.github.io/LRRY/editor/backup.html>.

## Getting help

Bugs and ideas go to [GitHub Issues](https://github.com/oscillr/LRRY/issues/new/choose): the bug report form for a bug you can repeat (one per issue), the idea form for requests. Common problems: [TROUBLESHOOTING.md](../docs/TROUBLESHOOTING.md). Pull requests are welcome: see [CONTRIBUTING.md](CONTRIBUTING.md).

## A unit that does not start

The full guide is [RECOVERY.md](../docs/RECOVERY.md). In short, in this order:

1. Do not keep pulling cables. Let the installer page show its message.
2. Replug the USB cable (a data cable, straight into the computer, no hub), reload the installer page and press Install again.
3. If the firmware fails twice in a row within its first 30 seconds, the unit goes into update mode by itself and waits with a dark screen. Open the installer page, connect, press Install: the write resumes. The unit stays in update mode until a write has finished.
4. To go back to the official firmware, use the installer's RETURN TO OFFICIAL FIRMWARE card with your own copy of M-VAVE's `FM-1.fwsc`: the card shows whether your FM-1 takes V16 (from <https://www.m-vave.com/download>) or V15 (the link is on the page).
5. Still stuck: open an issue on GitHub with the step that stopped, the page's message and what the screen shows.

The FM-1 keeps one copy of the firmware and has no rollback of its own. You install at your own risk.

## Credits

L/RRY's sound engine is OSCILL/R's own design, first built as a Teensy synthesizer and ported to the FM-1.

The device code around it (screen, storage, MIDI, sequencer, update) started from Felucca by Leo Kuroshita (@kurogedelic), Hügelton Instruments: <https://github.com/hugelton/Felucca> (GPL-3.0). Those files keep Felucca's copyright notice, changed for L/RRY.

Every other part and its licence is listed in [NOTICE.md](../NOTICE.md) and [LICENSING.md](LICENSING.md).

## Licence

Free software: [GPL-3.0-only](LICENSE). The bundled fonts and the ported code keep their own licences ([LICENSES/](LICENSES/)); details in [LICENSING.md](LICENSING.md). No warranty: L/RRY is provided as is, as the GPL-3.0 says.

L/RRY is not affiliated with, endorsed by or supported by M-VAVE. M-VAVE and FM-1 are trademarks of their respective owners.

Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments (Felucca)
Copyright (C) 2026 OSCILL/R (L/RRY)
