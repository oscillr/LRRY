# L/RRY

**Stereo-Field Morphing Synthesizer**  
**by OSCILL/R**

<p align="left"><a href="https://oscillr.github.io/LRRY/"><img src="docs/lrry-deck.png" alt="L/RRY" width="720"></a></p>

**Five sound sources, two filters, two dirt stages, and MORPH to glide between two versions of every patch.** And you can pan every part of the sound. L/RRY is firmware for the M-VAVE FM-1. **Best with headphones.** This is **L/RRY 1.0**.

**[Website](https://oscillr.github.io/LRRY/)** · **[Play it in your browser](https://oscillr.github.io/LRRY/emu/)** · **[Install](https://oscillr.github.io/LRRY/install/)** · **[Firmware Hub](https://thefirmwarehub.com/?q=L%2FRRY#fw-lrry)** · **[Manual](https://oscillr.github.io/LRRY/manual/)** · **[Editor](https://oscillr.github.io/LRRY/editor/)** · **[Patreon](https://www.patreon.com/oscillr)**

> **A personal note.** L/RRY started before the FM-1 got popular, as my own synth on a Teensy. I designed it for myself, not modeled on any other synth I know, and then ported it to the FM-1. Now I'm happy to share it with the community.

## Start in three steps

1. **Try it.** Put your headphones on and play L/RRY [in your browser](https://oscillr.github.io/LRRY/emu/), no FM-1 needed.
2. **Install it.** Open the [installer](https://oscillr.github.io/LRRY/install/) in Chrome or Edge on a computer, with a USB data cable. Save a backup, press Install and wait for Done. The same page takes you back to the official firmware. You can also install it from the [Firmware Hub](https://thefirmwarehub.com/?q=L%2FRRY#fw-lrry).
3. **Play it.** Turn PRESETS to hear the patches. Press HOME for MORPH, roll a new B and turn ALGORITHM to glide.

> **Install at your own risk.** Back up first. If something goes wrong: [here is how to recover](https://oscillr.github.io/LRRY/manual/#recovery). L/RRY is not affiliated with M-VAVE.

## What is in it

- **Five sound sources:** two oscillators, a sub, noise and ring modulation.
- **Two stereo filters:** MULTI FILTER and TWIN FILTER, with LADDER and COMB, each with its own PAN.
- **Two stereo dirt stages:** SOFT, HARD, FOLD, FUZZ or CRUSH.
- **9 filter routings:** two filters and two dirt stages, wired the way you choose.
- **MORPH:** each patch has two versions, A and B. One knob glides between them, and ROLL makes a new B.
- **Modulation:** two envelopes, two LFOs, a CYCLE envelope that can loop, and 12 matrix slots. Modulate the pans while you play.
- **True stereo effects:** CHORUS, DELAY and REVERB keep and build on the stereo soundscape.
- **MACRO page and FILTER SWEEP:** four knobs, and you choose what each one does, plus a third performance filter on the whole sound.
- **BASS GUARD and SUB BUS:** keep your basses protected.
- **Sequencer and arp:** 64 steps with parameter locks, an arpeggiator, and chords with STRUM.
- **128 patches.** Save your own into any of the 128 slots.

Every part of it, with its real screens, is in the **[manual](https://oscillr.github.io/LRRY/manual/)**.

## Read more

| I want to... | Read |
|---|---|
| Keep one page beside the unit | the [Cheat Sheet](https://oscillr.github.io/LRRY/cheatsheet/) |
| See every page and control | [SPEC.md](SPEC.md) |
| Fix a problem | [If something goes wrong](https://oscillr.github.io/LRRY/manual/#recovery), [docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md) |
| Know the limits | [docs/KNOWN_LIMITS.md](docs/KNOWN_LIMITS.md), [docs/KNOWN_ISSUES.md](docs/KNOWN_ISSUES.md) |
| See what changed | [CHANGELOG.md](CHANGELOG.md), [RELEASE_NOTES.md](RELEASE_NOTES.md) |
| Report a bug | the [issues page](https://github.com/oscillr/LRRY/issues) |

## Credits and licence

L/RRY's sound engine is OSCILL/R's own design, first built as a Teensy synthesizer and ported to the FM-1. The device code around it (screen, storage, MIDI, sequencer, update) started from Felucca by Leo Kuroshita (@kurogedelic), Hügelton Instruments: <https://github.com/hugelton/Felucca> (GPL-3.0). Those files keep Felucca's copyright notice, changed for L/RRY.

Every other part and its licence is listed in [CREDITS.md](CREDITS.md). L/RRY is licensed under the **GPL-3.0-only** ([LICENSE](LICENSE)). The L/RRY logo and artwork are the work of OSCILL/R and are not part of the GPL licence. L/RRY is an independent project and is not affiliated with M-VAVE.
