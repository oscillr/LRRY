// SPDX-License-Identifier: GPL-3.0-only
// L/RRY installer: the pure state -> UI mapping (no DOM). The page (install/index.html) applies the result;
// test_installer_state.mjs checks it with node.
//
// state = { busy: null | "backup" | "install" | "return" | "duell", ready, hasImage, hasStock, hasDuell }
//   ready     WebMIDI is available
//   hasImage  a L/RRY package was accepted
//   hasStock  the official V15 or V16 file was chosen and verified
//   hasDuell  DUELL's package was fetched and checked (2026-11-29, owner: our firmwares and the official ones only)
export const ACTIONS = ["backup", "install", "return", "duell"];

export const BANNERS = {
  backup:  { kind: "backup",  text: "BACKING UP: do not unplug or close this page until it says DONE. Nothing is written to the FM-1." },
  install: { kind: "install", text: "INSTALLING L/RRY: do not unplug or close this page until it says DONE." },
  return:  { kind: "return",  text: "RETURNING TO THE OFFICIAL FIRMWARE: do not unplug or close this page until it says DONE." },
  duell:   { kind: "install", text: "INSTALLING DUELL: do not unplug or close this page until it says DONE." },
};
const NAMES = { backup: "the backup", install: "the L/RRY install", return: "the return to the official firmware", duell: "the DUELL install" };

// The optional "Erase my saved data after installing" box in the INSTALL card (off by default). Pure texts and outcomes; the page
// does the talking (install/index.html eraseAfterInstall -> fm1backup.js eraseAllData).
export const ERASE = {
  label: "Erase my saved data after installing (start from scratch)",
  help: "Erases your settings (theme, scale, MIDI channels, favourites), the autosave, your patches and your patterns. " +
        "The unit's own sounds and patterns come back. This cannot be undone: back up first. " +
        "Left off, your saved data stays and the unit comes back as you left it.",
  status: "Erasing your data ...",
  done: "Done. Your saved data was erased. The unit starts as new.",
  lockNote: "Locked: the install is running.",
};
// rc: the unit's answer to ERASE_ALL (0 erased); err: why there was none (the unit did not appear, no answer, the connection broke).
// Only rc 0 is "erased"; everything else says plainly that the install worked and the data is still there.
export function eraseOutcome(rc, err = null) {
  if (rc === 0) return { erased: true, bad: false, text: ERASE.done };
  const why = rc === 3 ? "The unit was playing." : rc === 1 ? "The unit refused the request." : rc === 4 ? "The unit could not write its memory." :
    err ? "The unit could not be reached." : "The unit did not confirm.";
  return { erased: false, bad: true,
    text: `The install itself succeeded, but your saved data was NOT erased (${why}) and is still on the unit. ` +
          "To start from scratch, use MENU > SYSTEM > ERASE DATA on the unit." };
}

// What the unit runs decides the erase box's default. The unit's answer to the editor protocol's INFO (fm1backup.js, cmd 1) starts with
// "<version string>": since 2026-11-07 the unit answers "L/RRY 0.1.0-bench18" with no prefix; other firmware does not answer or answers a bare number.
export const SMART = {
  lrry:   "Updating L/RRY: your patches and settings are kept.",
  clean:   "Clean install recommended: the unit does not run L/RRY, so old data from another firmware is cleared.",
  hint:    "Connect the FM-1 to check.",
  keepOwn: "You chose to keep the data: anything an older firmware left on the unit stays.",
  eraseOwn: "You chose to erase: your patches and settings will be erased after the install.",
  detected: { lrry: (v, p = "L/RRY") => `Detected: ${p} ${v} running`, other: "Detected: not L/RRY (or no answer)", none: "Not checked yet. Connect the FM-1 and press \"Check the unit\"." },
  checking: "Checking the unit ...",
};
// info: the version string from INFO (a string), or null/undefined/anything else when the unit gave no usable answer.
// Returns { kind: "lrry", version } or { kind: "other" }. (Not having asked at all is `null` for the caller, never this.)
export function detectUnit(info) {      // (2026-11-21: the dated test builds, "L/RRY 0.1.0-test-2026-11-21-m", are L/RRY too: they read as other firmware and ticked the erase box)      // (item 91: a test build "L/RRY 1.1.0-test3" is L/RRY too; before, it read as "not L/RRY" and the erase box came up ticked)
  const m = typeof info === "string" ? /^(L\/RRY) (\d+\.\d+(?:\.\d+)?(?:-(?:test|bench)(?:\d+|-\d{4}-\d{2}-\d{2}(?:-[a-z])?))?)(?!\S)/.exec(info.trim()) : null;   // (L/RRY 4.8: "L/RRY 0.1.0-test1", the fork, reads as this firmware family)
  return m ? { kind: "lrry", version: m[2], product: m[1] } : { kind: "other" };
}
// The erase box: detected = detectUnit(...) or null (not asked / could not talk yet); touched = the user clicked the box;
// current = the box as it stands. Once touched the box is never changed. Returns what the page shows.
export function eraseDecision({ detected = null, touched = false, current = false } = {}) {
  const isLrry = !!detected && detected.kind === "lrry";
  const checked = touched ? !!current : !isLrry;
  const line = !detected ? SMART.detected.none : isLrry ? SMART.detected.lrry(detected.version, detected.product) : SMART.detected.other;
  let help = isLrry ? SMART.lrry : SMART.clean;
  if (touched && checked && isLrry) help = SMART.eraseOwn;
  else if (touched && !checked && !isLrry) help = SMART.keepOwn;
  else if (!detected && !touched) help += " " + SMART.hint;
  return { checked, line, help };
}

export function uiState(s) {
  const busy = s.busy || null;
  const wants = {
    backup: s.ready,
    install: s.ready && s.hasImage,
    return: s.ready && s.hasStock,
    duell: s.ready && s.hasDuell,
  };
  const buttons = {};
  for (const a of ACTIONS) {
    let note = "";
    if (busy && busy !== a) note = `Locked: ${NAMES[busy]} is running. Wait until it says DONE.`;
    else if (busy === a) note = "Running. Do not unplug.";
    buttons[a] = { enabled: !busy && !!wants[a], note };
  }
  return {
    banner: busy ? BANNERS[busy] : null,
    buttons,
    bars: { backup: busy === "backup", install: busy === "install", return: busy === "return", duell: busy === "duell" },   // a bar is shown only in its own card, only while it runs
    inputsLocked: !!busy,                  // file pickers and checkboxes
    eraseBox: { disabled: !!busy, note: busy ? ERASE.lockNote : "" },   // the INSTALL card's erase box: locked while anything runs
    confirmUnload: !!busy,                 // beforeunload protection
  };
}

// texts per card
export const SWITCH_OFF_ON = "Switch the unit off and on once.";
export const TEXT = {
  writing: { install: "Writing L/RRY. Do not unplug", return: "Writing official firmware. Do not unplug", duell: "Writing DUELL. Do not unplug" },
  done: {
    install: "Done. Switch the unit off and on once.",   // (owner 2026-10-21, item 31: the boot guard step; the one line after a successful install)
    return: "Done. The official firmware is back. Switch the unit off and on.",
    duell: "Done. DUELL is installed. Switch the unit off and on once.",
  },
};

// (2026-11-29, owner: the installer picks V15 or V16 by itself) which official file this FM-1 takes back: INFO tag 5D 01 (ota.c ota_head_kind),
// 1 V15, 2 V16, 0 neither; undefined = not asked yet, or an L/RRY too old to say (0.1.0). The unit refuses the other one anyway (Failed -5, nothing written).
export const STOCK_FOR = { 1: "V15", 2: "V16" };
export function stockPick(startArea) {
  if (startArea === 1 || startArea === 2)
    return { want: STOCK_FOR[startArea], line: `Your FM-1 takes back ${STOCK_FOR[startArea]}: download that file below.` };
  if (startArea === 0)
    return { want: null, line: "Your FM-1's start-up area is neither the official V15's nor V16's, so this page cannot return it to the official firmware yet. Nothing will be written. Please tell us at github.com/oscillr/LRRY/issues." };
  if (startArea === "old")
    return { want: null, line: "Your L/RRY is too old to say which official version it takes back. Install the current L/RRY with the card above first; then this card shows the one file to download." };
  return { want: null, line: "Press \"Check which version\" to see which official file your FM-1 takes back." };
}
