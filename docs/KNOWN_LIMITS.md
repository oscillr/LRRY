# Known limits: L/RRY

**L/RRY**
Stereo-Field Morphing Synthesizer
by OSCILL/R

What you can meet in L/RRY 1.0, in plain words. More detail in [KNOWN_ISSUES.md](KNOWN_ISSUES.md).

- **Units tested.** L/RRY is developed and tested on one FM-1, the author's, and other people have installed it on theirs. Not every cable and USB hub works: use a data cable straight into the computer.
- **The way back (V15 or V16)** has worked for the author. There is no known rollback beyond it. See [RECOVERY.md](RECOVERY.md).
- **Pattern slots share storage.** The 32 patterns are stored in groups: one storage object holds 11 slots in 3,584 bytes, so the 11 slots of a group share that room.
- **KEY VELOCITY is on by default.** A very hard press can come out quiet; the feel has not been measured. You can switch it off in SETTINGS > PLAYING. AFTERTOUCH is on by default too.
- CC 1, 2, 4, 11 and 64 are inputs (mod wheel, breath, foot, expression, sustain pedal) that you can use as sources in the mod matrix; they cannot be assigned to parameters.
- **No switch in SETTINGS and no notice for the second core.** The fallback to one core is automatic and silent.
- **No error screen in the update loader.** The update screen shows progress only; if a write fails the installer page tells you.
- **The button lights** can dim while a key is held.
- **MIDI** is not tested with many devices.
