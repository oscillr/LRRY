# Credits

**L/RRY**<br>
**Stereo-Field Morphing Synthesizer**<br>
**by OSCILL/R**

Thank you. Each line names the source, the link, the licence and what L/RRY uses. The same list, with the exact files, is in [NOTICE.md](NOTICE.md) and [lrry/LICENSING.md](lrry/LICENSING.md). L/RRY itself is GPL-3.0-only.

**The base**
- L/RRY's sound engine is **OSCILL/R's own design**, first built as a Teensy synthesizer and ported to the FM-1.
- **DUELL** by OSCILL/R, <https://github.com/oscillr/DUELL>, GPL-3.0. OSCILL/R's other firmware for the FM-1; the device code came to L/RRY through it.
- **Felucca** by Leo Kuroshita (@kurogedelic), Hügelton Instruments, <https://github.com/hugelton/Felucca>, GPL-3.0. The device code around L/RRY's sound engine (screen, storage, MIDI, sequencer, update) started from it; those files keep Felucca's copyright notice, changed for L/RRY.

**Ideas and code that came into L/RRY**
- **Skiff** by **illuminus5**, <https://github.com/illuminus5/skiff>, GPL-3.0. How the way back to the official firmware puts back its own sounds (the update writes V15's sound area from the official file).
- **FM-1 Big Screen** by **Patrick F. Kellogg**, <https://github.com/pfkellogg/fm1-big-screen-builds>, MIT. The unit's screen, lights and panel on a computer over USB, for FM-1 Live and FM-1 Big Screen.
- **PANEL OUT** by **PolarPatch**, <https://github.com/PolarPatch/Arctic-scream-FM-1>, MIT. The buttons, keys and knobs as played, sent to an app such as FM-1 Live.
- **Velo** (fm1-velocity) by **Charles Vestal**, <https://github.com/charlesvestal/fm1-velocity>, GPL-3.0-only. The method of key velocity and aftertouch (KEY SENSE). The code is written again for L/RRY; none is copied.
- **CHOMPI Club**, <https://github.com/CHOMPI-Club/CHOMPI>, MIT. The idea of the PLATE reverb (Emilie Gillet's plate reverb, rewritten as integer code); no code copied. The name and logo of CHOMPI are not used.
- **Emilie Gillet** (Mutable Instruments), <https://github.com/pichenettes/eurorack>, MIT. The plate reverb of Rings and Clouds, which the PLATE reverb goes back to.
- **FM-1 Screen Reader** by **Charles Vestal**, <https://github.com/charlesvestal/fm1-reader>, MPL-2.0. The unit's screen read aloud over USB.

**In the source code only, not in the firmware**

These belong to files of DUELL's engines that are still in the source folder for the tests. L/RRY's firmware does not use them.
- **DaisySP** by Electrosmith, <https://github.com/electro-smith/DaisySP>, MIT, and **Rings** by Emilie Gillet, MIT.
- **msfa** from **Dexed** by Google Inc. and Pascal Gauthier, <https://github.com/asb2m10/dexed>, Apache-2.0.
- **CrispyZebra** by Leo Kuroshita (Hügelton Instruments), <https://github.com/hugelton/CrispyZebra>, GPL-3.0.
- **klattsch** by Tony Gies, <https://github.com/tgies/klattsch>, MIT. A design reference; no code copied.
- **aquanodemusic** (Aquanode Soundscapes), <https://github.com/aquanodemusic/aquanode-soundscapes>, CC0 1.0.
- **J. W. Cooley and J. W. Tukey** (the fast Fourier transform, 1965) and the wavetable file convention of **Xfer Serum**: ideas only.

**Fonts, icons and the packages**
- **Inter Tight** by The Inter Project Authors, SIL OFL 1.1. The text on the update screen.
- **Barlow Semi Condensed** by The Barlow Project Authors, SIL OFL 1.1. The text on the screen and in the editor.
- **Fukiai** icon font by Hügelton Instruments, <https://github.com/hugelton/Fukiai>, MIT.
- **JieLi AC79 SDK** by JieLi Technology, Apache-2.0: three unmodified files inside every firmware package.


The L/RRY logo and artwork are the work of OSCILL/R and are not part of the GPL licence. L/RRY is not affiliated with M-VAVE.
