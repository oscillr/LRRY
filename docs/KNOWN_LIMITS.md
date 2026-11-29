# Known limits: L/RRY

**L/RRY**
Stereo-Field Morphing Synthesizer
by OSCILL/R

What you can meet in this beta, in plain words. More detail in [KNOWN_ISSUES.md](KNOWN_ISSUES.md).

- **One unit tested.** L/RRY has run on one real FM-1, the author's. Other units, cables and hubs are untested.
- **The way back (V15 or V16)** has worked on that unit only. There is no known rollback beyond it. See [RECOVERY.md](RECOVERY.md).
- **Pattern slots share storage.** The 32 patterns are stored in groups: one storage object holds 11 slots in 3,584 bytes, so the 11 slots of a group share that room.
- **Hidden destinations.** LFO DEPTH and DEPTH 2 do not show as matrix destinations (the depth cards of the pages move them). Two patches, #28 TORCH SONG and #108 YO YA, still carry an aftertouch route to the hidden DEPTH 2, so their LFO 2 does nothing without aftertouch.
- **KEY VELOCITY is off by default.** With it on, a very hard press can come out quiet; the feel has not been measured. AFTERTOUCH is on by default.
- CC 1, 2, 4, 11 and 64 are inputs (mod wheel, breath, foot, expression, sustain pedal) that you can use as sources in the mod matrix; they cannot be assigned to parameters.
- **The editor has no MIDI MAP tab.** Assign CCs with MIDI LEARN on the unit.
- **SUB HARMONICS is switched off.** The HARM card is not on the SUB OSC page; CC17 has no effect.
- **No menu switch and no notice for the second core.** The fallback to one core is automatic and silent.
- **No error screen in the update loader.** The update screen shows progress only; if a write fails the installer page tells you.
- **MIDI** is not tested with many devices.
