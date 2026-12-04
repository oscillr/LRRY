# Installing L/RRY

**L/RRY**
Stereo-Field Morphing Synthesizer
by OSCILL/R

> **Install L/RRY at your own risk.** It has been flashed to and run on **one** real FM-1, the author's (it works). The way back to the official firmware (V15 or V16) has worked on that unit and has not been tried on others. The FM-1 has a single-bank layout and there is no known rollback. No warranty. L/RRY is not affiliated with M-VAVE, and M-VAVE's firmware is not distributed here. Read [RECOVERY.md](RECOVERY.md), [KNOWN_LIMITS.md](KNOWN_LIMITS.md) and [KNOWN_ISSUES.md](KNOWN_ISSUES.md) first.
>
> The installer page is <https://oscillr.github.io/LRRY/install/>; the package `lrry-0.3.1-beta.fwsc` is attached to the [release](https://github.com/oscillr/LRRY/releases) (compare its SHA-256 with the `SHA256SUMS` file there). If the page ever shows "L/RRY firmware is not yet released", no package was found and the install flow stays hidden.

## What you need
- An M-VAVE FM-1.
- A computer with **Chrome or Edge** (the installer uses WebMIDI with SysEx; Safari and Firefox will not work).
- A **data** USB cable. Some cables only charge.
- Nothing to download for L/RRY: the installer page loads the package itself (see "The file" below). Only for the way back you need M-VAVE's official file (V15 or V16, the page shows which).

## Flash checklist
1. Data USB cable, plugged **straight into the computer**. No hub, no dock.
2. **Back up first** (step 2 below).
3. Close other programs that use MIDI (DAWs, other browser tabs).
4. **Do not interrupt** the write: do not unplug, close the tab or let the computer sleep.
5. When it says Done, **switch the FM-1 off and on** before you use it.

## The file
The installer page is `lrry/web/install/index.html`.

| Command | File written to `lrry/build/` |
|---|---|
| `tools/build.py --release` (recommended) | `lrry-<VERSION>.fwsc` (e.g. `lrry-0.3.1-beta.fwsc`; the version is the `VERSION` file; a 0.x.y test version is named `lrry-<VERSION>-beta.fwsc`), plus a folder `release-<VERSION>/` with the package, the app, `SHA256SUMS`, licences |
| `tools/build.py` (no flag) | the same package, without the release folder |

Every build also writes `lrry-latest.fwsc` (the same file) and `lrry-version.json` next to it.

(The package is named `lrry-...`; The device shows the version as "L/RRY" (the `VERSION` file). Build steps: [lrry/BUILDING.md](../lrry/BUILDING.md).)

The page reads the version from `lrry-version.json` and looks for **`lrry-latest.fwsc` next to itself** (then `lrry-<VERSION>.fwsc`, then the older name `lrry-0.1-beta.fwsc`) (in `lrry/web/install/`). If it is not there, the page shows the notice **"L/RRY firmware is not yet released"** and keeps the install flow hidden; the flow appears when the file exists. It accepts only an L/RRY loader package (identity `FM-1_9xx`, which `tools/build.py` makes `FM-1_901`), and it shows the SHA-256 so you can compare it with `SHA256SUMS`.

To view the page, serve the folder `lrry/web/` with any static web server, for example `python3 -m http.server -d lrry/web 8000`, and open `http://localhost:8000/install/`. (Opening the file straight from disk does not work, because the page loads modules.) The same page is published at <https://oscillr.github.io/LRRY/install/> (GitHub Pages), which loads the package attached to the latest release.

## The three cards
The installer page has three separate action cards, each with its own button, progress bar, status line and result line:
- **BACK UP** (step 2): reads the unit and saves a file. Nothing is written to the FM-1.
- **INSTALL L/RRY** (step 5): writes L/RRY. Shown only when a L/RRY package is found or chosen. The bar says "Writing L/RRY".
- **RETURN TO OFFICIAL FIRMWARE** (the section "Go back to the official firmware"): writes the official M-VAVE firmware back and removes L/RRY. It has its own amber border and warning ("This writes the official M-VAVE firmware back. L/RRY will be removed. Keep the cable connected until DONE."), and its bar says "Writing official firmware".

While one of them runs, a coloured banner at the top says which ("BACKING UP", "INSTALLING L/RRY" or "RETURNING TO THE OFFICIAL FIRMWARE: do not unplug or close this page until it says DONE"), the other two buttons, the file pickers and the checklist are locked (grey, with a note), and the browser asks before the tab is closed. A progress bar appears only in the card that is running. A failure message stays in the card that failed: press the same button again and do not unplug.

## Steps
1. **Checklist.** Tick the four boxes on the page.
2. **Back up.** Press "Save a backup file". It downloads a `LRRY-backup-DATE.json`. Limits: it works only if the FM-1 already runs L/RRY (not the official firmware).
3. **The file.** The page loads the L/RRY package that sits next to it; you do not choose it. (Only the official M-VAVE file for the way back is chosen by hand.)
4. **Connect** the FM-1 and allow MIDI/SysEx in the browser.
5. **Install.** Wait for "Done".
6. **Switch the unit off and on**, then hold HOME and open ABOUT to see the version (L/RRY). While the firmware is written the unit shows the update screen (L/RRY, WRITING, the percent, a bar and DO NOT SWITCH OFF); a dark screen does not mean the write has stopped.

If anything stops: replug the cable and press Install again. The device stays in update mode until the write is finished. See [TROUBLESHOOTING.md](TROUBLESHOOTING.md) and [RECOVERY.md](RECOVERY.md).

## Keep or erase your data
- **To start from scratch while installing:** the INSTALL L/RRY card has the box **"Erase my saved data after installing (start from scratch)"**. The page checks what the FM-1 runs: if it runs L/RRY, the box is unticked (an update keeps your patches and settings); otherwise it is ticked (clean install). The line "Detected: ..." says which case it found; if the page has not talked to the unit yet it says so (press "Check the unit"). You can tick or untick the box yourself at any time, and your choice always wins. If it is ticked, after the install has finished and the unit has restarted into L/RRY, the page connects to it, shows "Erasing your data ..." (the card stays locked: do not unplug) and then "Done. Your saved data was erased. The unit starts as new." If the unit cannot be reached or refuses (for example while it is playing), the card says that the install itself succeeded, that your data was **not** erased, and to use the menu item below.
- **To start from scratch any time:** on the unit, hold HOME, go to SYSTEM > ERASE DATA, press OCT + and confirm with OCT + (OCT - or any page button cancels).
- **It cannot be undone: back up first** (step 2).

## Return to the official firmware
1. On the installer page, in "Go back to the official firmware", press **Check which version**: the card shows the one official file your FM-1 takes back, V15 or V16 (the one whose start-up area the unit already has; the other one is refused and nothing is written).
2. Download that `FM-1.fwsc` yourself: V16 from M-VAVE, <https://www.m-vave.com/download>, or V15 from the link on the page. This project does not host M-VAVE's files.
3. Choose that file in the card. It is checked in your browser (size and SHA-256 must match the unmodified file; nothing is uploaded).
4. Press "Back up and return to the official firmware" in the amber RETURN card. The page saves a backup first (if the unit runs L/RRY), then writes the official firmware. All progress shows in that card only, under an amber banner. Keep the cable connected until the card says "Done. The official firmware is back. Switch the unit off and on." Then switch the unit off and on.

Your L/RRY data cannot be opened by the official firmware. This path is the same method as for installing. It has worked on the author's unit about three times; it is untested on other units.

