/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY MORPH (SPEC 3): one fader, two random ends, one percentage. Build step 4a: no page yet.
 *
 * Per part (one): the Original (the part's t->p as stored, saved, edited), End A (fader 0) and End B (fader 127),
 * both random variations of the Original rolled with ONE percentage AMOUNT; the fader blends A .. B.
 * ROLL CHAINED (owner, 2026-10-29: "every roll starts again from the original sound is not how it should work"): the player's ROLL of an end starts from the
 * sound that end has now (the result of its previous roll), so repeated rolls wander further; AMOUNT is the size of one step. Zero / off locks are those of
 * the saved patch (the Original); the tags' limits and the loudness windows stay measured against the Original (morph_roll_step; ROLL_CHAIN_CHANGE.md in
 * LRRY/release_drafts). A sound's saved or own End B, a SAVE's re-make and the settings' fresh B still roll once from the Original (morph_roll_cfg).
 *
 * SMART rules of the owner, 2026-10-28 (FIRMWARE_CHANGE_LIST_2026-10-28.md B.1): a smooth value rolls also from 0 (no wake-up coin); a matrix amount rolls only when it is not 0 (WILD wakes zeros); never rolled: switches and
 * choices, whole-semitone pitch (WILD only), the LFO LEVELs, SUB HARMONICS and the five stored values with no card and no sound (T_GONE); pitch that is not whole semitones rolls (the fine detunes); GLIDE only with the PITCH switch on, the ARP gate only with the ARP switch on (both OFF by default: morph.cfg 0).
 * Tags (MT[] below; SPEC appendix B with the review list as settled, REVIEW_LIST.md):
 *   MK_CONT  continuous: an end = the original + an offset uniform over 0 .. AMOUNT % of the range (truncated, so never
 *            more; at least one step), random sign (owner, 2026-10-11: every parameter moves, "a lot of little changes",
 *            audible at AMOUNT 10-20 %; replaces the bell, whose moves were mostly tiny; morph_move; MF_CAP: at most the cap).
 *            A move that would leave the allowed interval (the range and
 *            the limits below) goes the other way; only when neither way fits is it clipped (toward the side with more room).
 *            The stored value is the perceptual domain already:
 *            times, cutoffs and LFO rates are indices into exponential tables (MF_LOG marks them), so a linear offset and a
 *            linear blend of the index are log-domain ones. Flags: MF_ZERO marks a pitch item (rule 3a; PITCH lifts it, so a zero is rolled like any value),
 *            MF_STEREO only in STEREO (rule 3b), MF_CAP at most lim units from the original (fine detunes: 10 cents),
 *            MF_FLOOR / MF_CEIL an end never below min(original, lim) / above max(original, lim), MF_RISE never more than
 *            lim above the original (loudness), MF_WONLY rolled only
 *            in WILD (a mix tool; its limits stay in WILD); MF_WILD: rolled in WILD only (PATCH LEVEL), never in SMART. Every limit keeps |offset| <= AMOUNT %
 *   MK_FADE  a choice that the audio path cross-fades (mxf, core.h): AMOUNT % chance that an end differs; then any other
 *            allowed value (MF_NFADE: only 0..lim-1, an original outside that is never rolled). Owner, 2026-10-27: the multimode filter's SLOPE
 *            and the oscillator choices are switches: SMART draws them (MF_SW) but never sets them, WILD flips
 *            them; the morph_build still cross-fades an end that differs (a WILD or hand-set end). Owner, 2026-10-28: the LFO shapes (P_LWAVE, P_L2WAVE) are the same
 *   MK_SLOT  a matrix slot (SRC DST AMT as one route). SMART (owner, 2026-10-12): an assigned route stays as it is, SRC and
 *            DST never change, no route is added or removed; only AMT rolls (continuous, by the one percentage), also of a route whose destination the roll does not move. A slot that is
 *            not assigned (SRC or DST 0) is left; an AMT of 0 (nobody switched the route on) stays 0 in SMART, WILD rolls it too (owner 2026-10-28: SRC and DST untouched, at most 4 active routes, a stream of its own). WILD: SRC and DST of an active route each change with AMOUNT % chance (never to OFF, never a
 *            new route to PITCH or VIB, PAN only in STEREO, never onto a parameter that is not continuous, no LFO
 *            self-loop, never to or from MODW / AT / EXPR) and a roll may ADD routes (morph_add_routes: at most 2 new ones, at
 *            most 4 active routes in all, moderate amounts). A route to PITCH / VIB keeps its route
 *   MK_HARD  a choice that cannot be faded: never rolled (rule 2)
 *   MK_EX    never rolled at all (rule 3): level, tuning, voice mode, arp, LFO polarity, insert type, ...
 * Mode-dependent tags (B.4) are read with the original's mode (morph_tag); a roll never changes a mode.
 * Smart rules (rule 4, ideas of the Teensy randomizer, simply; morph_rules, morph_open): no dead filter path (low-pass never below ~130 Hz; a band-pass / high-pass end keeps its band at ~200 Hz..3 kHz / below ~1.3 kHz over the
 * ENV -> FLT sweep and half the LFO -> FLT one, lower for SIN / TRI; when only a move beyond AMOUNT would do that,
 * the end keeps the original's TYPE; tone floors), resonance against drive (a
 * roll that lifts RES above 100 does not lift DRV), ATK never above max(original, ~1 s) (never silent), source levels and
 * depths that only rise a little (MF_RISE: noise, sub, DIST send, LFO -> AMP), SUS floor. New matrix routes only by morph_add_routes, no self-loops (see MK_SLOT).
 The 36 voice slots X28..X63 are tagged
 * (MTX, morph_osc_tag), filter A MODE is L/RRY's smooth blend again (phase 52: smooth, L/RRY's windows). Not done: the spec's render of a test note at roll time (a test render would disturb the live voices);
 * tests/lrry_morph_test.c renders 1000 rolls through the real mix path on the host instead.
 *
 * The fader (morph_apply): continuous values blend linearly (Q8, rounded: fader 0 is End A and 127 End B exactly); a choice
 * that differs fades through mxf (the other end's value and its weight: LFO WAVE 1/2 cross-fade both shapes); a matrix slot whose route is the same
 * at both ends only moves its amount, a slot whose route differs fades the A route out over the first half of the fader and
 * the B route in over the second (the switch happens at amount 0: no jump; nothing needs a ninth slot).
 *
 * The hook (where the blend reaches the sound): morph_begin / morph_end, around each part's block (fx.c mix_block) and around
 * each note-on (voice.c trk_note_on: what the voice reads at note-on: DTUNE, LFO PHASE, GLIDE, ..). As the matrix
 * does with its per-block destinations (mod.c mod_begin), morph_begin writes the blended values into t->p for that window
 * only and morph_end puts the stored ones back; the matrix then modulates on top of the morph. Both run in the audio ISR, so
 * the UI, the editor, presets and projects never see a morphed value: t->p stays the Original. A per-part cache keeps the
 * blend while nothing changes (fader, ends, live values): such a block only writes the values that differ.
 * Manual edits keep working: the morph is an offset on top of the Original. base[] is the Original the ends were rolled
 * from; a continuous value sounds as live + (blend - base), so turning a knob moves the morphed sound by what it moved; a
 * choice or a route the user changed (live != base) is the user's and is not faded. A sound load (ui.c load_end, the sound
 * undo, project_load) re-bases the part's morph (ends = the new Original, history cleared); until then, a part whose
 * engine, preset or user slot differs from the morph's plays unmorphed (and the next action re-bases it).
 *
 * Nothing rolled (both ends equal the Original), AMOUNT 0, or the ends equal to it: the part's list is empty and
 * morph_begin returns at once: the sound is bit-identical (golden renders).
 *
 * Controls (SPEC 3.4, 3.5): ROLL A / ROLL B roll that end one step on from what it is (ROLL CHAINED); history of MORPH_HIST - 1 = 2 earlier rolls per
 * end (9 deep up to memory trim 1); UNDO goes back one roll of the end it is given (knob: left A, right B). There is no KEEP (v2). Replacing an end that is heard (ROLL,
 * UNDO) ramps over ~50 ms: continuous values glide, a changed choice / route dips its end's weight to 0 and back
 * (the other end's value in the middle: two values at a time, continuous). One ramp per part: an action while one runs
 * completes it at once (a roll of the other end). TARGET SELECTED (the part ALGORITHM picked) or
 * BOTH (one fader, each part its own independent ends, the same AMOUNT). 0.2.9: TARGET is ALGORITHM's position on the MORPH page
 * and in PERFORM, RAM only: the stored TARGET bytes are written as
 * before and never read. Seeds: 1..65535, shown; morph_roll_seed with the
 * same Original, AMOUNT and seed gives the same end. The per-part seed is the shown one hashed with the part.
 *
 * v2 (SPEC 3.5): a sound load (morph_rebase_part) puts the fader at A and gives End B: the B saved with the patch (morph_ld: every value
 * where it differs from the Original, absolute, up_xb.h xb_endb_t; 2026-11-18), else a fresh roll at the AMOUNT. Settings (morph.cfg,
 * ui_input.c morph_settings): SMART off = WILD (MC_WILD: the tags lose every exclusion, cap and fade, MK_STEP flips at the
 * middle of the fader, morph_rules is skipped; MF_NEVER items and the globals stay out), ARP (MF_ARP items: the
 * arp's mode / rate / octaves / gate, never its on / off), PITCH (MF_PIT and MF_ZERO items: out unless PITCH is on; on, WILD flips / rolls them, SMART (owner 2026-10-28) draws them and sets no whole-number pitch value, no zero-lift, no ED_PIT / LD_PIT / L2PIT: MF_SW). The
 * roll reads them through mrc (morph_cfg_tag, fm_tag); every end remembers the bits and AMOUNT it was rolled with.
 *
 * Persistence (decided for this step, documented in the report): the morph is RAM state of the parts (mph), not in
 * t->p (no P_* id is used: the 6 free ids stay free). morph_pack / morph_unpack give the block a project would store
 * (MORPH_PACK_SIZE bytes: target, per part fader, AMOUNT, the two seeds and the two ends as absolute values; not the
 * history): the storage step adds it to the project file (a new format after FUN11). Until then a power cycle or a project
 * load starts each part with the fader at A and its saved B (v2). A patch carries End B as its values (SAVE held: upreset.c patch_save_do; morph_b_get). */

#define MORPH_HIST 3u                /* the current end + 2 earlier rolls, per end (memory trim 1: was 9, +8: 6,224 B of ordinary RAM; the owner: one UNDO is enough, 3 deep at most) */
#ifndef XH
#define XH 3u                        /* the roll history of the extension slots (ext.h XV), per end: the current end + XH - 1 earlier rolls. 3 = the ids' depth (memory trim 1: MORPH_HIST 3). XH 1 is the lean setting:
                                      * an UNDO past XH rolls brings the ids' older end back with the slots at the Original (morph_undo_part). Must divide MORPH_HIST (the ring index of a slot is the ids' index mod XH) */
#endif
_Static_assert(XH >= 1u && XH <= MORPH_HIST && MORPH_HIST % XH == 0u, "XH: 1 or 3");
#define MORPH_AMOUNT_DEF 15u          /* the player's AMOUNT at first use (owner, 2026-10-11: 25 before) */
#define MORPH_RAMP_N (FS / 20u)      /* 50 ms */
#define MORPH_RAMP_STEP ((32768u * CTL + MORPH_RAMP_N / 2u) / MORPH_RAMP_N)   /* Q15 a block */
enum { MT_SELECTED };                    /* (the MORPH acts on the one part: the stored TARGET byte is written 0) */
/* cloud job G, EDITABLE B (docs/design/EDITABLE_B_DESIGN.md): at the fader's B end (127) a knob on a value the morph can move sets End B's value for good ("set by hand", pinned): the value is kept as
 * an absolute number in End B's current history entry and marked in pin[] (a bit per wide id). A pinned value ignores the Original's later edits (the other B values follow them as before); a roll drops
 * the marks (its new entry has none), UNDO brings them back with the entry. EDITB_PINH: how many of End B's history entries keep their marks (MORPH_HIST = all; 1 = only the current one: 36 bytes
 * a part less, but an UNDO then leaves the earlier entries' hand-set values without their marks, they follow the Original like rolled ones and a SAVE after such an UNDO does not keep them) */
#ifndef EDITB_PINH
#define EDITB_PINH MORPH_HIST
#endif
_Static_assert(EDITB_PINH >= 1u && EDITB_PINH <= MORPH_HIST && MORPH_HIST % EDITB_PINH == 0u, "EDITB_PINH: 1 or 3");
#define PIN_BYTES ((EXT_P_LEN + 7) / 8)                  /* 20: a bit for each wide id (L/RRY 1.1: EXT_P_LEN 156) */
#define MK_PIN 0x40u                                     /* ment_t.kind: the value is End B's by hand (MK_STEREO 0x80 is the other flag) */

enum { MK_EX, MK_HARD, MK_CONT, MK_FADE, MK_SLOT, MK_STEP };   /* MK_STEP (v2): a choice that flips at the middle of the fader */
#define MF_LOG 1u
#define MF_ZERO 2u
#define MF_STEREO 4u
#define MF_CAP 8u
#define MF_FLOOR 16u
#define MF_CEIL 32u
#define MF_RISE 64u
#define MF_NFADE 128u
#define MF_PIT 256u                                      /* v2: a pitch item (octave, interval, transpose, ..; MF_ZERO ones are too) */
#define MF_NEVER 512u                                    /* v2: never, not even in WILD (mix level, mute, the sequencer pattern, ..) */
#define MF_DRAW 2048u                                    /* v2: an excluded item that used to roll: still draws, so the streams of old seeds stay */
#define MF_ARP 1024u                                     /* v2: an arp setting: only with ARP ON (any mode), never the arp's on / off */
#define MF_WONLY 8192u                                   /* rolled only in WILD (SMART: never); its limits kept there */
#define MF_WILD 32768u                                   /* rolled in WILD only, never in SMART (PATCH LEVEL) */
#define MF_SW 4096u                                      /* a switch SMART must not change (owner, 2026-10-27): the roll makes its draws as ever (the streams of old seeds stay) but sets nothing;
                                                          * set only by a SMART roll (morph_cfg_tag, morph_tag), never in WILD (it flips there) nor in the morph_build's permissive listing */
#define MF_GONE 16384u                                   /* a retired id (the SLICER's, core.h P_FREEA..D): never moves, in no mode;
                                                          * draws what its old tag drew (lim 1: a continuous one, else a switch),
                                                          * so the streams of old seeds (a patch's saved End B) stay */
typedef struct { uint8_t kind; uint16_t flags; int8_t lim; } mtag_t;
#define T_EX {MK_EX, 0, 0}
#define T_HARD {MK_HARD, 0, 0}
#define T_C {MK_CONT, 0, 0}
#define T_CL {MK_CONT, MF_LOG, 0}
#define T_CF(f, l) {MK_CONT, (f), (l)}
#define T_F {MK_FADE, 0, 0}
#define T_FN(n) {MK_FADE, MF_NFADE, (n)}
#define T_SLOT {MK_SLOT, 0, 0}
#define T_PIT {MK_EX, MF_PIT, 0}
#define T_NEV {MK_EX, MF_NEVER, 0}
#define T_GONE(c) {MK_EX, MF_GONE, (c)}
#define T_ARPS {MK_HARD, MF_ARP, 0}
#define T_W(f, l) {MK_CONT, MF_WONLY | (f), (l)}                /* WILD only, continuous */
#define MORPH_SEND_CEIL 64                               /* DELAY and REVERB sends: a roll never above max(Original, ~50 %) (owner 2026-11-26; was 90 %) */
#define MORPH_CHOR_CEIL 76                               /* the CHORUS send: never above max(Original, 60 %) (the Teensy's chorus mix cap) */

/* v2 roll configuration (SPEC 3.5): the bits a roll is made with, kept with the end (saved with a patch). mrc is the one the
 * tag functions read: morph_roll_cfg sets it around a roll, morph_build uses the permissive one (every end, whatever it was
 * rolled with, may be listed). Not set (tests): SMART, no ARP, no PITCH, SPLIT */
#define MC_WILD 1u
#define MC_ARP 2u
#define MC_PIT 4u
#define MC_STEREO 8u
#define MC_PART 16u                                      /* the part the end's stream belongs to (0 / 1) */
#define MC_SET 7u                                        /* the three settings */
#define MC_LIST 32u                                      /* (mrc only, morph_build: a WILD-only item is listed as continuous) */
static uint8_t mrc;

/* the common parameters (B.1); not listed = MK_EX */
static const mtag_t MT[P_E0] = {
    [P_LEVEL] = T_NEV,
    [P_ATK] = T_CF(MF_LOG | MF_CEIL, 96), [P_DEC] = T_CL,                                   /* ATK: never silent (~1 s) */ [P_SUS] = T_CF(MF_FLOOR, 24), [P_REL] = T_CL,
    [P_ED_FLT] = T_GONE(1), [P_ED_PIT] = T_CF(MF_ZERO, 0), [P_ED_SHP] = T_C, [P_FREE_8] = T_GONE(0),
    [P_LRATE] = T_CL, [P_LWAVE] = T_F, [P_LPHASE] = T_C, [P_LFADE] = T_CL,
    [P_LD_PIT] = T_CF(MF_ZERO, 0), [P_LD_FLT] = T_CF(MF_CAP, 32), [P_LD_SHP] = T_C, [P_LD_AMP] = T_CF(MF_CAP, 12),
    [P_AMODE] = T_ARPS, [P_ARATE] = T_ARPS, [P_AOCT] = T_ARPS, [P_AGATE] = T_ARPS,           /* v2: only with ARP ON (review 1: out); MODE, RATE and OCTAVES are switches: WILD only (2026-10-27/28, morph_cfg_tag MF_SW); GATE rolls */
    [P_ASWING] = T_NEV, [P_APROB] = T_NEV, [P_AHOLD] = T_NEV, [P_AORDER] = T_NEV,
    [P_RES2] = T_CF(MF_CEIL, 108), [P_DRV2] = T_CF(MF_RISE, 32), [P_KTRK] = T_NEV, [P_TRANS] = T_PIT,   /* TWIN FILTER: RES 2 (no new self-oscillation: at most max(original, 108)) and DRIVE (never far above the original: loudness) on the ids of ROOT and SCALE; their old draws: morph_old_draw */
    [P_SLEN] = T_NEV, [P_SDIV] = T_NEV, [P_SSWING] = T_NEV, [P_SGATE] = T_NEV,
    [P_FREE_33] = T_GONE(0), [P_CHOR] = T_CF(MF_CEIL, MORPH_CHOR_CEIL), [P_DLY] = T_CF(MF_CEIL, MORPH_SEND_CEIL),
    [P_REV] = T_CF(MF_CEIL, MORPH_SEND_CEIL),   /* (owner 2026-11-26, the Teensy's effect caps: DELAY and REVERB at most ~50 %, CHORUS ~60 %; an Original above keeps its own) */
    [P_VOICE] = T_EX, [P_GLIDE] = T_CF(MF_LOG | MF_ZERO, 0), [P_PAN] = T_CF(MF_STEREO | MF_WILD, 0), [P_MUTE] = T_NEV,   /* (owner 2026-12-04: PATCH PAN "always center", "morph never moves it"; WILD may) */
    [P_GLMODE] = T_HARD, [P_PRIO] = T_HARD, [P_TWTYPE] = T_HARD, [P_DETUNE] = T_CF(MF_CAP, 32),   /* 127 ~ 40 ct: 10 ct */
    [P_FREEA] = T_GONE(0), [P_FREEB] = T_GONE(0), [P_FREEC] = T_GONE(0), [P_FREED] = T_GONE(1),   /* free (the SLICER's
                                       * SLCR PAT RATE DEPTH, removed): never, as T_NEV, with the draws they had (MF_GONE) */
    [P_M1SRC] = T_SLOT, [P_M1DST] = T_SLOT, [P_M1AMT] = T_SLOT, [P_M2SRC] = T_SLOT, [P_M2DST] = T_SLOT, [P_M2AMT] = T_SLOT,
    [P_M3SRC] = T_SLOT, [P_M3DST] = T_SLOT, [P_M3AMT] = T_SLOT, [P_M4SRC] = T_SLOT, [P_M4DST] = T_SLOT, [P_M4AMT] = T_SLOT,
    [P_M5SRC] = T_SLOT, [P_M5DST] = T_SLOT, [P_M5AMT] = T_SLOT, [P_M6SRC] = T_SLOT, [P_M6DST] = T_SLOT, [P_M6AMT] = T_SLOT,
    [P_M7SRC] = T_SLOT, [P_M7DST] = T_SLOT, [P_M7AMT] = T_SLOT, [P_M8SRC] = T_SLOT, [P_M8DST] = T_SLOT, [P_M8AMT] = T_SLOT,
    [P_E2ATK] = T_CL, [P_E2DEC] = T_CL, [P_E2SUS] = T_C, [P_E2REL] = T_CL,
    [P_L2RATE] = T_CL, [P_L2WAVE] = T_F, [P_L2PHASE] = T_C, [P_L2FADE] = T_CL,
    [P_CHRD] = T_NEV, [P_VOIC] = T_NEV, [P_L2SYNC] = T_HARD, [P_L2TRIG] = T_HARD, [P_L2POL] = T_EX,
    [P_ATGT] = T_NEV, [P_SDIR] = T_NEV, [P_M9SRC] = T_SLOT, [P_M9DST] = T_SLOT, [P_M9AMT] = T_SLOT,   /* (matrix slot 9, owner 2026-12-01) */
    [P_LSYNC] = T_HARD, [P_LTRIG] = T_HARD, [P_LPOL] = T_EX, [P_SQNT] = T_NEV, [P_SPRD] = T_CF(MF_STEREO, 0),
    [P_DADRY] = T_C, [P_DBDRY] = T_C,   /* DIRT A / B DRY (owner 2026-11-25): a plain continuous value */
     [P_DRIFT] = T_C,   /* ANALOG DRIFT (owner 2026-11-26): rolls, the AMOUNT its only limit */ [P_WARMTH] = T_C,   /* ANALOG WARMTH: the same */ [P_BGUARD] = T_GONE(0),   /* BASS GUARD (2026-12-02, on the free id 100): never moves, the free id's draws kept (old seeds' End B stay) */
    [P_BLEND] = T_C,                                                                         /* the TWIN FILTER's BLEND (was the old filter TYPE, a fade) */
    [P_ESYNC] = T_HARD,
    [P_M10SRC] = T_SLOT, [P_M10DST] = T_SLOT,   /* (slots 10..12, owner 2026-12-01) */
    [P_M10AMT] = T_SLOT, [P_CUT2] = T_C, [P_M11SRC] = T_SLOT, [P_M11DST] = T_SLOT,
    [P_M12SRC] = T_SLOT, [P_M12DST] = T_SLOT, [P_TRIM] = T_CF(MF_WILD, 0), [P_M12AMT] = T_SLOT,   /* PATCH LEVEL: WILD only */
    [P_M11AMT] = T_SLOT,                              /* its times, THR and DEPTH (never above 50 %): SMART only with the ducker on, WILD also from off; SRC, NOTE, RATE, CURVE never (T_NEV, also in WILD) */
    [P_E2FLT] = T_C, [P_E2SHP] = T_C,   /* (owner 2026-11-23: FILTER ENV to TIMBRE is FILTER ENV DEST K4 again; 2026-11-26: TIMBRE moves only smooth controls on L/RRY, so it rolls in SMART too, as AMP ENV's and LFO 1's) */             /* ENV 2 DEST, LFO 2 DEST (SPEC 2.4); owner 2026-10-28: five stored values have no card and no sound since the 1.1 pages (AMP ENV to MULTI CUTOFF, ENV 2 to TIMBRE, LFO 2 to PITCH, */
    [P_L2PIT] = T_GONE(1), [P_L2FLT] = T_CF(MF_CAP, 32), [P_L2SHP] = T_GONE(1),   /* (owner 2026-11-21: P_L2FLT is MULTI FILTER LFO 2 DEPTH again, rolled as LFO 1's) */   /* LFO 2 to MULTI CUTOFF, LFO 2 to TIMBRE): they never roll, in no mode (MF_GONE: one draw each, as before, so the streams stay) */
};

/* The TWIN FILTER, SUB and CYCLE values with no id (ext.h slots X0..X14; EXTENSION_BLOCK_PLAN 2B, TWIN_FILTER_DESIGN 3.3 and _2 3.5, SUB_AND_CYCLE_DESIGN A4, B2). Together with the five TWIN ids
 * (above: CUTOFF 2 in dial steps = octaves, RES 2, DRIVE, BLEND continuous; TYPE a switch):
 *   continuous (they blend, a roll moves them by the one AMOUNT): the four amounts (KEY TRK 2, ENV 2, LFO 1, LFO 2: like filter 1's FLT depths, a LFO's at most 32 steps; morph_twin_gate: they, like
 *     all TWIN values, stay put while TYPE is OFF in SMART), SUB LEVEL and HARMONICS (never more than 48 above the original: loudness), CYCLE RISE and FALL (the ATK / DEC time tables: log), CURVE
 *   switches, never rolled in SMART, a flip in WILD, and at the middle of the fader when the ends differ (MK_HARD -> MK_STEP in morph_build): TYPE, ROUTE, LINK, SUB OCTAVE, SUB WAVE, CYCLE MODE, CYCLE SYNC
 *   safety rules (SMART, morph_twin_rules): no dead cutoff 2, RES 2 above 100 never with more DRIVE; a roll never switches TWIN on (TYPE OFF stays OFF, in WILD too) nor a sub (LEVEL 0 stays 0, the
 *   other sub values with it); the amounts and the TWIN values stay put while TYPE is OFF */
static const mtag_t MTX[NX] = {
    [X_ROUTE] = T_HARD, [X_LINK] = T_HARD,
    [X_KTRK2] = T_CF(MF_CAP, 32), [X_ENV2] = T_C, [X_LFO1] = T_CF(MF_CAP, 32), [X_LFO2] = T_CF(MF_CAP, 32),
    [X_SUBLVL] = T_CF(MF_RISE, 48), [X_SUBOCT] = T_HARD, [X_SUBWAVE] = T_HARD, [X_SUBBAL] = T_C,   /* (owner 2026-11-29: the SUB's BUS morphs like every source's BUS) */
    [X_CYMODE] = T_HARD, [X_CYRISE] = T_CL, [X_CYFALL] = T_CL, [X_CYCURVE] = T_C, [X_CYSYNC] = T_HARD,
    /* The L/RRY 1.1 DEST cards X15 .. X24 (owner, 2026-10-28: SMART rolls smooth values, also from 0). They roll on the TWIN stream (morph_twin_roll), appended after X14, so no value rolled before moves.
     * Ranges as the nearest existing sibling: an envelope depth is free (as ENV 2 to MULTI CUTOFF), an LFO depth at most 32 steps (as LFO 2 to TWIN CUTOFF). CYCLE to PITCH (X21) stays T_EX: a pitch depth,
     * held like AMP ENV to PITCH and LFO 1 to PITCH. X25 / X26 (the LFO LEVELs) never roll; X27 (STRUM) is not rolled either (morph_tag stops at X_L2BLD) */
    [X_EDBDRV] = T_C, [X_E2BLD] = T_GONE(1), [X_E2DADRV] = T_GONE(1), [X_E2RES] = T_GONE(1),   /* (owner 2026-11-23: no card, moved to the matrix: never roll, the same draws) */ [X_CYCUT2] = T_C, [X_CYPAN] = T_C,
    [X_L2RES2] = T_CF(MF_CAP, 32), [X_L2FAPAN] = T_CF(MF_CAP, 32), [X_L2BLD] = T_CF(MF_CAP, 32),
    /* L/RRY phase 4.4a (LRRY_PHASE44A_REPORT.md): the voice's slots X28 .. X63, each with the tag of its nearest L/RRY sibling (no new kind of rule). They roll on the TWIN stream after X24
     * (morph_twin_roll, slot order), so no value rolled before them moves.
     *   MODEL (the oscillator's wave: the voice has no cross-fade, so the rule for a choice that cannot be faded: T_HARD),
     *   COARSE (whole semitones: T_PIT, as TRANS), FINE (cents: the fine detunes, 10 cents at most), LEVEL (a source level: only a little louder, as the sub and the noise),
     *   PAN (as PAN: L/RRY is always stereo), BAL (the A / B balance: BLEND's T_C; held with filter B OFF, morph_twin_gate), P1 .. P3 by MODEL (morph_osc_tag),
     *   DIRT TYPE (as the INSERT's TYPE: T_EX), its DRIVE (as DRIVE: MF_RISE 32), PAN and LEVEL (held while the unit is OFF, as the INSERT's values), DIRT ROUTE (a switch, as ROUTE),
     *   SUB PAN (phase 50, X62: as PAN), X63 retired (was SIDE: never) */
    [X_O1MODEL] = T_HARD, [X_O1COARSE] = T_PIT, [X_O1FINE] = T_CF(MF_CAP, 10), [X_O1LVL] = T_CF(MF_RISE, 48), [X_O1PAN] = T_CF(MF_STEREO, 0), [X_O1BAL] = T_C,
    [X_O2MODEL] = T_HARD, [X_O2COARSE] = T_PIT, [X_O2FINE] = T_CF(MF_CAP, 10), [X_O2LVL] = T_CF(MF_RISE, 48), [X_O2PAN] = T_CF(MF_STEREO, 0), [X_O2BAL] = T_C,
    [X_NZLVL] = T_CF(MF_RISE, 48), [X_NZPAN] = T_CF(MF_STEREO, 0), [X_NZBAL] = T_C,
    [X_RGLVL] = T_CF(MF_RISE, 48), [X_RGPAN] = T_CF(MF_STEREO, 0), [X_RGBAL] = T_C,
    [X_FAPAN] = T_CF(MF_STEREO, 0), [X_FBPAN] = T_CF(MF_STEREO, 0),
    [X_DATYPE] = T_EX, [X_DAPAN] = T_CF(MF_STEREO, 0), [X_DALVL] = T_CF(MF_RISE, 48),
    [X_DBTYPE] = T_EX, [X_DBDRV] = T_CF(MF_RISE, 32), [X_DBPAN] = T_CF(MF_STEREO, 0), [X_DBLVL] = T_CF(MF_RISE, 48),
    [X_E2PIT] = T_CF(MF_ZERO, 0), [X_SUBPAN] = T_CF(MF_STEREO, 0), [X_RETIRED63] = T_NEV,   /* (X61: FILTER ENV to PITCH since 2026-11-23, a pitch item as AMP ENV's PITCH) */
};
enum { MO_SAW, MO_TRI, MO_SINE, MO_PULSE, MO_SYNC, MO_SUPER, MO_FM, MO_FOLD, MO_N };   /* OSC MODEL (lrry_voice.c LM_*, which comes later in the build: lrry_param.c checks they agree) */
/* P1 .. P3 of an oscillator (k 0..2) by its MODEL (the meaning lrry_param.c gives them), an unused one T_EX;
 * PULSE width T_C; SYNC ratio T_C (the cap lifted); SUPER detune the fine detune's 10 cents (13 of 0..127 = 0..100 cents), saws a count that
 * steps (T_HARD), spread as SPREAD; FOLD amount: no L/RRY sibling, never
 * (open choice, the report) */
static mtag_t morph_osc_tag(int32_t model, uint32_t k)
{
    static const mtag_t TOSC[MO_N][3] = {
        [MO_SAW] = {T_EX, T_EX, T_EX}, [MO_TRI] = {T_EX, T_EX, T_EX}, [MO_SINE] = {T_EX, T_EX, T_EX},
        [MO_PULSE] = {T_C, T_EX, T_EX}, [MO_SYNC] = {T_C, T_EX, T_EX},
        [MO_SUPER] = {T_CF(MF_CAP, 13), T_HARD, T_CF(MF_STEREO, 0)},
        [MO_FM] = {T_PIT, T_CF(MF_RISE | MF_CAP, 12), T_EX},
        [MO_FOLD] = {T_NEV, T_EX, T_EX},
    };
    return TOSC[model >= 0 && model < MO_N ? model : 0][k < 3u ? k : 0u];
}
#define MORPH_OSCP(id) (((id) >= XW_BASE + X_O1P1 && (id) <= XW_BASE + X_O1P3) || ((id) >= XW_BASE + X_O2P1 && (id) <= XW_BASE + X_O2P3))
#define MORPH_GATE_B(id) ((id) == XW_BASE + X_O1BAL || (id) == XW_BASE + X_O2BAL || (id) == XW_BASE + X_NZBAL || (id) == XW_BASE + X_RGBAL || (id) == XW_BASE + X_SUBBAL || (id) == XW_BASE + X_FBPAN)
#define MORPH_GATE_DA(id) ((id) == P_DRV2 || (id) == XW_BASE + X_DAPAN || (id) == XW_BASE + X_DALVL || (id) == XW_BASE + X_E2DADRV)   /* (L/RRY phase 51: and the DEST cards that drive a dirt unit) */
#define MORPH_GATE_DB(id) ((id) == XW_BASE + X_DBDRV || (id) == XW_BASE + X_DBPAN || (id) == XW_BASE + X_DBLVL || (id) == XW_BASE + X_EDBDRV)
#define MORPH_OLD(id) ((id) == P_RES2 || (id) == P_DRV2 || (id) == P_TWTYPE || (id) == P_BLEND || (id) == P_CUT2)   /* the five ids the TWIN FILTER took over */

/* P_E0..P_E7 (retired slots): nothing reads them (PARAM_LIST.md section 3): never rolled, in no mode (L/RRY's rule for stored values with no card and no sound) */

/* parameter id's tag with the original's values o (the mode-dependent ones, B.4); stereo: STEREO mode.
 * v2 (SPEC 3.5): the table's tag, then the roll configuration mrc (morph_cfg_tag): ARP, PITCH, WILD */
static mtag_t morph_cfg_tag(mtag_t g, uint32_t id, uint32_t stereo)
{
    uint32_t pit = g.flags & (MF_ZERO | MF_PIT);
    if (g.flags & MF_GONE)                              /* a retired id: excluded everywhere, its draws kept (morph_roll_pure) */
        return g;
    if (g.flags & MF_NEVER)
        return (mtag_t)T_EX;
    if (g.flags & MF_WONLY) {                           /* the EQ, the DUCK: WILD only, its limits kept */
        if (!(mrc & (MC_WILD | MC_LIST)))
            return (mtag_t)T_EX;
        g.flags &= (uint16_t)~MF_WONLY;
        return g;
    }
    if (g.flags & MF_WILD) {                            /* PATCH LEVEL: WILD as tagged; SMART leaves it (morph_tag) */
        if (!(mrc & (MC_WILD | MC_LIST)))
            return (mtag_t)T_EX;
        return g;
    }
    if (g.flags & MF_ARP) {                             /* the arp's mode / rate / octaves / gate: ARP ON, smart or wild */
        g.kind = !(mrc & MC_ARP) ? MK_EX : id == P_AGATE ? MK_CONT : MK_STEP;
        g.flags &= (uint16_t)~MF_ARP;
        if (id != P_AGATE && !(mrc & (MC_WILD | MC_LIST)))
            g.flags |= MF_SW;                           /* ARP MODE, RATE and OCTAVES are switches: SMART draws, sets nothing (owner 2026-10-28: RATE too; GATE rolls as before) */
        return g;
    }
    if (pit && !(mrc & MC_PIT)) {                       /* PITCH OFF: nothing that moves pitch, also in WILD */
        mtag_t x = T_EX;
        if (g.kind == MK_CONT)
            x.flags = MF_DRAW;
        return x;
    }
    if (mrc & MC_WILD) {                                /* WILD: no exclusion, cap, floor, fade or rule; switches flip */
        if (g.kind == MK_EX || g.kind == MK_HARD || g.kind == MK_FADE)
            g.kind = MK_STEP;
        g.flags &= MF_LOG;
        g.lim = 0;
        return g;
    }
    if ((g.flags & MF_STEREO) && !stereo)
        g.kind = MK_EX;
    if (g.kind == MK_FADE && (id == P_LWAVE || id == P_L2WAVE) && !(mrc & MC_LIST))
        g.flags |= MF_SW;                               /* SMART: the LFO shapes are switches: drawn, not set (WILD flips them above) */
    if (pit) {                                          /* PITCH ON, smart: the whole-number ones step, zero stays zero is lifted */
        if (g.kind == MK_EX)
            g.kind = MK_STEP;
        g.flags &= (uint16_t)~MF_ZERO;
        if (!(mrc & MC_LIST) && id != P_GLIDE)
            g.flags |= MF_SW;                           /* owner 2026-10-28: SMART draws them and sets nothing: the whole-number pitch values (a MK_STEP) never; the pitch depths of AMP ENV and LFO 1 (ED_PIT, LD_PIT)
                                                         * stay held in the roll (morph_roll_full, MK_CONT). GLIDE is a smooth value: with PITCH ON it rolls, also from 0 (owner, 2026-10-28; no MF_SW) */
    }
    return g;
}
/* the TWIN FILTER / SUB / CYCLE tags g of id (a TWIN id or an extension slot) with what the Original o says about whether they may move: a roll never switches TWIN on (TYPE OFF is never rolled, WILD too:
 * TWIN_FILTER_DESIGN 3.3), never a sub (SUB LEVEL 0 keeps the sub's other values too), and in SMART leaves the TWIN values alone while TYPE is OFF (nothing of them is heard; an amount at 0
 * stays 0 as the FLT depths do while the filter is bypassed) and KEY TRK 2's 0. A value left alone still draws (MF_DRAW), so the stream does not depend on it. morph_build (MC_LIST) lists
 * whatever differs */
static mtag_t morph_twin_gate(mtag_t g, const int8_t *o, uint32_t id)
{
    mtag_t x = T_EX;
    x.flags = MF_DRAW;
    if (id == P_TWTYPE) {
        mtag_t n = T_EX;
        return o[P_TWTYPE] ? g : n;
    }
    if (id == XW_BASE + X_SUBBAL)                      /* SUB BUS: the fader glides it between End A and End B like every BUS (T_C); ROLL leaves it (2026-11-29: rolling it made a cliff in the morph test's loudness walk, to look at) */
        return !(mrc & MC_LIST) ? x : g;
    if (id >= XW_BASE + X_SUBLVL && id <= XW_BASE + X_SUBBAL)   /* SUB LEVEL rolls also from 0 (owner, 2026-10-28) */
        return g;
    if ((id == XW_BASE + X_E2BLD || id == XW_BASE + X_CYCUT2 || id == XW_BASE + X_L2RES2 || id == XW_BASE + X_L2BLD) &&
        !(mrc & (MC_WILD | MC_LIST)) && !o[P_TWTYPE])
        return x;                                       /* the L/RRY 1.1 cards that act on the TWIN FILTER: held while TYPE is OFF, like its other values (owner, 2026-10-28) */
    if (!(mrc & (MC_WILD | MC_LIST)) && ((MORPH_GATE_B(id) && !o[P_TWTYPE]) || (MORPH_GATE_DA(id) && !o[XW_BASE + X_DATYPE]) ||
                                         (MORPH_GATE_DB(id) && !o[XW_BASE + X_DBTYPE])))
        return x;                                       /* L/RRY: the A / B balances and FILTER B PAN held while filter B is OFF (as the TWIN values); a DIRT unit's DRIVE, PAN, LEVEL while it is OFF (as the INSERT's) */
    if (!(mrc & (MC_WILD | MC_LIST)) && ((id == P_DRV2 && o[XW_BASE + X_DATYPE] == 5) || (id == XW_BASE + X_DBDRV && o[XW_BASE + X_DBTYPE] == 5)))
        return x;                                       /* (owner 2026-11-21) on CRUSH a DIRT unit's DRIVE is its BITS, a choice, not a curve: SMART never rolls it */
    if (id >= XW_BASE + X_CYMODE || id == P_DRV2)
        return g;
    if (!(mrc & (MC_WILD | MC_LIST)) && !o[P_TWTYPE])  /* TWIN KEY TRK 2 rolls also from 0; the TWIN values still stay put while TYPE is OFF (open question to the owner) */
        return x;
    return g;
}
static mtag_t morph_tag(const int8_t *o, uint32_t id, uint32_t stereo)
{
    mtag_t g = T_EX;
    if (id >= P_COUNT) {                                 /* an extension slot (ext.h): MTX; 127, CYCLE to PITCH, the LFO LEVELs and STRUM: never */
        if (id < XW_BASE || id >= XW_BASE + NX || (id >= XW_BASE + X_LFO1LVL && id <= XW_BASE + X_STRUM) || id == XW_BASE + X_CYPIT)
            return g;
        g = MORPH_OSCP(id) ? morph_osc_tag(o[id >= XW_BASE + X_O2MODEL ? XW_BASE + X_O2MODEL : XW_BASE + X_O1MODEL], (id - XW_BASE - X_O1P1) % 9u) : MTX[id - XW_BASE];
        return morph_twin_gate(morph_cfg_tag(g, id, stereo), o, id);
    }
    if (id == P_FREEA || id == P_FREEB) {               /* filter A (L/RRY's multimode filter): CUT and RES continuous, drawn from a stream of their own (morph_roll_pure); morph_uf_safe keeps every result audible */
        g.kind = MK_CONT;
        return g;
    }
    if (id == P_FREEC) {                                /* filter A's MODE: L/RRY's, continuous like CUT and RES (the blend 0 .. 127; lrry_voice.c lrry_fa_weights), drawn as L/RRY's (morph_uf_safe keeps every result audible) */
        g.kind = MK_CONT;
        return g;
    }
    if (id == P_FREED)                                  /* SLOPE: L/RRY's voice does not cross-fade the two slopes through the MORPH weights (no MXF here), so L/RRY's rule for a filter choice that is not faded, as the TWIN TYPE:
                                                         * never in SMART, a flip in WILD, at the middle of the fader when the ends differ (morph_build) */
        return morph_cfg_tag((mtag_t)T_HARD, id, stereo);
    if (id == P_KTRK) {                                 /* KEY TRK (0.2.21), the multimode filter's: continuous like CUT / RES, at most 32 steps (half the range) from the original's; it rolls also from 0 (owner, 2026-10-28).
                                                         * Its draws are its own stream (morph_roll_pure rs5), so no seed of before moves; no bypass guard (owner, 2026-10-28) */
        g.kind = MK_CONT;
        g.flags = MF_CAP;
        g.lim = 32;
        return g;
    }
    if (id < P_E0) {
        g = morph_cfg_tag(MT[id], id, stereo);
        if ((MT[id].flags & MF_WILD) && !(mrc & (MC_WILD | MC_LIST))) {
            mtag_t x = T_EX;                            /* SMART: PATCH LEVEL stays */
            if (id == P_PAN)
                x.flags = MF_DRAW;                      /* (owner 2026-12-04: SMART never moves PATCH PAN; it still draws, so every other value of a seed rolls as before) */
            return x;
        }
        if (MORPH_OLD(id))
            return morph_twin_gate(g, o, id);           /* the TWIN FILTER's five ids */
        return g;
    }
    return g;                                           /* P_E0 .. P_E7: never (retired) */
}

/* the range of id (the edit table, as the matrix: mod.c); the slots P_E0..P_E7 as the retired placeholder had them (wide: a stored value is kept) */
static const param_desc_t MORPH_E_D = {"-", F_INT, -64, 127, 0, 0, 0};
static const param_desc_t *morph_desc(uint32_t id) { return id >= XW_BASE ? xdesc(0, id - XW_BASE) : id >= P_COUNT ? &XFREE_D : id >= P_E0 ? &MORPH_E_D : &TP[id]; }

/* ----------------------------------------------------------------- the roll (pure) --- */
static uint32_t mr_next(uint32_t *s)                    /* xorshift32 */
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}
static uint32_t mr_below(uint32_t *s, uint32_t n) { return (uint32_t)(((uint64_t)mr_next(s) * n) >> 32); }
/* a continuous move from v (one draw; owner, 2026-10-11): |offset| uniform over 1 .. maxoff (= AMOUNT % of the range: a
 * uniform 0..AMOUNT rounded up to a step, so a value that is rolled moves), random sign; the end stays in [alo, ahi]
 * (which holds v): a move that leaves it goes the other way by as much, and only when neither way fits does it stop at
 * the bound with more room. |end - v| <= maxoff always */
static int32_t morph_move(uint32_t *s, int32_t v, int32_t maxoff, int32_t alo, int32_t ahi)
{
    uint32_t r = mr_next(s);
    int32_t m, x;
    if (maxoff <= 0)
        return v;
    m = 1 + (int32_t)(((uint64_t)(r & 0x7FFFFFFFu) * (uint32_t)maxoff) >> 31);
    x = (r >> 31) ? v - m : v + m;
    if (x < alo || x > ahi) {
        x = 2 * v - x;                                  /* the other way */
        if (x < alo || x > ahi)
            x = ahi - v >= v - alo ? ahi : alo;
    }
    return x;
}
static uint32_t morph_state(uint32_t seed, uint32_t part)   /* the generator of seed on part */
{
    uint32_t x = (seed & 0xFFFFu) * 0x9E3779B1u ^ (part + 1u) * 0x85EBCA77u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    x *= 0x297A2D39u;
    x ^= x >> 15;
    return x ? x : 0x6D2B79F5u;
}

#define MS_PERF(s) ((s) == MS_MODW || (s) == MS_AT || (s) == MS_EXPR || (s) == MS_BREATH || (s) == MS_FOOT || (s) == MS_BEND || (s) == MS_SUS)   /* performance controllers: never rolled (BEND, SUSTAIN: owner 2026-12-01) */
static int morph_loop(uint32_t s, uint32_t d)          /* an LFO that would modulate itself */
{
    return ((s == MS_LFO || s == MS_SH || s == MS_SLEW) && (d == MD_RATE || d == MD_DEPTH)) ||
           (s == MS_LFO2 && (d == MD_RATE2 || d == MD_DEPTH2));
}
#define MS_N_OLD (MS_MORPH + 1)                          /* (L/RRY phase 51: L/RRY's DUCK source, the old last one, is removed) the sources cloud/base3 had: a WILD roll picks a route's new source among these only, so a stored seed (a patch's saved End B) rolls the End B it did;
                                                          * the CYCLE source (cloud job B) is not drawn for (a roll's draws would move), a stored route from it is left whole like MORPH's */
static int morph_src_ok(uint32_t s) { return s > MS_OFF && s < MS_N_OLD && !MS_PERF(s) && s != MS_MORPH; }   /* (4b: never MORPH) */
/* L/RRY: the numbers among 0.2.6's destinations (MD_N_026) a WILD roll never moves a route onto, nor adds one to: TIMBRE 3, 6 .. 9 and 12 .. 19. Until phase 51 they were destinations nothing read
 * (L/RRY's TIMBRE, the sends and SAT, the old slots); since phase 51 they are L/RRY values (TIMBRE, four pans, the model controls, two levels: mod.c MD_*), and the roll keeps the candidates it had
 * (whether a WILD roll should reach them is the owner's question, PHASE51_MATRIX_REPORT.md). L/RRY's rule "destinations only what the engine answers to" (morph_resp) */
static int morph_dead_dst(uint32_t d) { return d == MD_TIMBRE || (d >= MD_O1P1 && d <= MD_O2LVL); }   /* (owner 2026-12-01: the four pans 6..9 are rolled again, as every pan; the levels and the model controls stay out) */
/* owner 2026-12-01 ("End B is rerolled with the new possibilities"): past 0.2.6's destinations a roll also reaches the five newer pans, ANALOG DRIFT, ANALOG WARMTH and the detunes (OSC 1 / OSC 2 FINE); never PITCH,
 * the vibrato or the coarse pitch */
static int morph_new_dst(uint32_t d) { return (d >= MD_O1PAN && d <= MD_SUBPAN) || d == MD_DRIFT || d == MD_WARMTH || d == MD_O1FIN || d == MD_O2FIN; }
static int morph_dst_ok(uint32_t s, uint32_t d, uint32_t stereo)
{
    if (d == MD_OFF || (d >= MD_N_026 && !morph_new_dst(d)) || d == MD_PITCH || d == MD_VIB || morph_loop(s, d) || morph_dead_dst(d))
        return 0;                                       /* (0.2.7: a WILD roll moves a route only among 0.2.6's destinations, so a
                                                         * saved seed rolls the same End B; a route INTO a new one keeps its rules) */
    if (d == MD_PAN)
        return 0;                                       /* (owner 2026-12-02: PATCH PAN is a target the player may choose, but no patch uses it: "we should never use it in any patch as a target ...
                                                         * fuck up the stereo field"; a WILD roll never routes to it. Was: in STEREO only) */
    (void)stereo;
    return 1;
}

/* a route the morph leaves whole (only its amount moves, or nothing): to PITCH / VIB (3a), from a performance controller,
 * onto a retired slot (nothing the morph moves) */
static int morph_route_fixed(uint32_t s, uint32_t d)
{
    return d == MD_PITCH || d == MD_VIB || MS_PERF(s);   /* (phase 51: no slot any more) */
}

/* a continuous value of id (tag g, range pd): one step from the start v (ROLL CHAINED, owner 2026-10-29: the end's value before this roll; the Original
 * itself on a first roll), the limits measured against the Original o (ROLL_CHAIN_CHANGE.md): MF_CAP a window of lim around o (and a step of at most lim),
 * MF_FLOOR / MF_CEIL min(o, lim) / max(o, lim), MF_RISE o + lim, MF_ZERO a zero of o. The start itself is always inside (a WILD end or an edit may have left it
 * outside: the step never jumps back). v == o: exactly the roll of before (the same draws, the same end) */
static int32_t morph_cont(uint32_t *rs, mtag_t g, const param_desc_t *pd, int32_t v, int32_t o, uint32_t amount)
{
    int32_t lo = pd->min, hi = pd->max, maxoff = (int32_t)amount * (hi - lo) / 100;   /* (truncated: |offset| <= maxoff) */
    if (!(mrc & MC_WILD) && (pd == &TP[P_CHOR] || pd == &TP[P_DLY] || pd == &TP[P_REV]))
        maxoff /= 2;                                    /* (owner 2026-12-02: "when smart rolling, the amount should be half to change the effect mix on any of the effects": SMART moves
                                                         * the CHORUS, DELAY and REVERB MIX at most half as far as the other values) */
    v = clamp(v, lo, hi);
    o = clamp(o, lo, hi);
    if ((g.flags & MF_ZERO) && !o) {
        (void)mr_next(rs);                              /* (a pitch item reaching here is never zero-locked: PITCH lifts MF_ZERO; kept as a guard) */
        return v;
    }
    if (g.flags & MF_CAP) {
        if (maxoff > g.lim)
            maxoff = g.lim;
        if (lo < o - g.lim)
            lo = o - g.lim;
        if (hi > o + g.lim)
            hi = o + g.lim;
    }
    if ((g.flags & MF_FLOOR) && lo < (o < g.lim ? o : g.lim))
        lo = o < g.lim ? o : g.lim;
    if ((g.flags & MF_CEIL) && hi > (o > g.lim ? o : g.lim))
        hi = o > g.lim ? o : g.lim;
    if ((g.flags & MF_RISE) && hi > o + g.lim)
        hi = o + g.lim;
    if (lo > v)
        lo = v;
    if (hi < v)
        hi = v;
    return morph_move(rs, v, maxoff, lo, hi);
}

/* a different value in [lo, n) than v, uniformly (v itself when there is none) */
static int32_t morph_other(uint32_t *rs, int32_t lo, int32_t n, int32_t v)
{
    int32_t k;
    if (n - lo < 2)
        return v;
    k = lo + (int32_t)mr_below(rs, (uint32_t)(n - lo - 1));
    return k >= v ? k + 1 : k;
}

/* matrix slot k: the route as one. ROLL CHAINED: the route and amount of the start st (the end before this roll); o: the tags (the start's modes, the
 * Original's on / off locks, morph_roll_full tv); org: the Original (SMART: an amount of 0 in the saved patch stays 0, a 0 a roll made rolls again) */
static void morph_slot(uint32_t *rs, uint32_t *rz, const int8_t *o, const int8_t *st, const int8_t *org, int8_t *end, uint32_t k,
                       uint32_t amount, uint32_t stereo)
{
    uint32_t id = MSLOT_ID(k), idd = MSLOT_DST(k), ida = MSLOT_AMT(k), s = (uint32_t)st[id], d = (uint32_t)st[idd], i, n;   /* (2026-12-01: slot 12's ids are not in a row) */
    int32_t a = st[ida];
    uint8_t cand[MD_N];
    if (!s || !d || s >= MS_N || d >= MD_N)
        return;                                         /* no route assigned: never rolled (SMART adds none; WILD: morph_add_routes) */
    if (!(mrc & MC_WILD) && (!org[id] || !org[idd] || !org[ida]))
        return;                                         /* SMART: no live route in the saved patch here (AMOUNT 0, or a route a WILD roll made): left as the start has it */
    if (!a && (mrc & MC_WILD)) {                        /* AMOUNT 0 = nobody switched the route on (owner, 2026-10-28): SMART leaves it at 0 (above: a 0 of the Original); WILD rolls the amount too, SRC and DST untouched, on a
                                                         * stream of its own (rz: no other value of a saved End B moves), by the one %, with the guards of the active routes below and the cap of 4 active routes */
        if (s == MS_MORPH || (d == MD_PAN && !stereo) || ((d == MD_PITCH || d == MD_VIB) && !(mrc & MC_PIT)))
            return;
        for (i = 0, n = 0; i < NMSLOT; i++) {           /* (the slots before this one as rolled, the others as they are) */
            const int8_t *q = i < k ? end : st;
            n += q[MSLOT_ID(i)] && q[MSLOT_DST(i)] && q[MSLOT_AMT(i)];
        }
        if (n < 4u)
            end[ida] = (int8_t)morph_cont(rz, (mtag_t)T_C, &TP[ida], 0, 0, amount);
        return;
    }
    if (!(mrc & MC_WILD)) {                             /* SMART (owner, 2026-10-12): every active route's AMT rolls by the one %, also one whose */
        end[id] = (int8_t)s;                            /* destination the roll does not move (BOW 0, a pitch item, PAN, ..); SRC, DST stay */
        end[idd] = (int8_t)d;
        if ((d == MD_PITCH || d == MD_VIB) && !(mrc & MC_PIT)) {   /* owner: pitch stays while the PITCH roll is OFF: the amount too */
            (void)mr_next(rs);
            end[ida] = (int8_t)a;
            return;
        }
        if (d == MD_O1CRS || d == MD_O2CRS) {           /* owner 2026-11-23: SMART leaves the coarse pitch modulation (a route to OSC 1 / OSC 2 COARSE): its amount stays, PITCH on or off, */
            (void)mr_next(rs);                          /* as SMART never sets a COARSE value itself; the draw is made as ever, so no other value of a saved End B moves. WILD rolls it as before */
            end[ida] = (int8_t)a;
            return;
        }
        end[ida] = (int8_t)morph_cont(rs, (mtag_t)T_C, &TP[ida], a, a, d == MD_CHO || d == MD_DLY || d == MD_REV ? amount / 2u : amount);   /* (owner 2026-12-02: a route to an effect MIX moves half as far) */
        return;
    }
    if (s == MS_MORPH)
        return;                                         /* (4b) a route from the fader itself: left whole (no feedback) */
    if (d == MD_PAN && !stereo)
        return;                                         /* rule 3b, the route too */
    if ((d == MD_PITCH || d == MD_VIB) && !(mrc & MC_PIT)) {
        (void)mr_next(rs);                              /* v2: PITCH OFF: pitch modulation is left as it is (the draw it had) */
        return;
    }
    (void)o;
    if (!morph_route_fixed(s, d)) {
        if (mr_below(rs, 100u) < amount) {
            for (i = 1, n = 0; i < MS_N; i++)
                if (i != s && morph_src_ok(i) && !morph_loop(i, d))
                    cand[n++] = (uint8_t)i;
            if (n)
                s = cand[mr_below(rs, n)];
        }
        if (mr_below(rs, 100u) < amount) {
            for (i = 1, n = 0; i < MD_N; i++)
                if (i != d && morph_dst_ok(s, i, stereo))
                    cand[n++] = (uint8_t)i;
            if (n)
                d = cand[mr_below(rs, n)];
        }
    }
    if (!(mrc & MC_WILD)) {                             /* SMART (owner, 2026-10-12): the route stays as it is, only its amount rolls */
        s = (uint32_t)st[id];
        d = (uint32_t)st[idd];
    }
    end[id] = (int8_t)s;
    end[idd] = (int8_t)d;
    end[ida] = (int8_t)morph_cont(rs, (mtag_t)T_C, &TP[ida], a, a, amount);
}

/* ----------------------------------------------------------- new matrix routes (B) --- */
/* A roll may add routes into inactive slots, so a default patch (empty matrix) can move. Per end: at most 2 new routes,
 * each with 2 x AMOUNT % chance, at most 4 active routes in all; sources LFO, LFO 2, ENV (not where the engine's own envelopes destinations only what the engine answers to: CUT, SHP, AMP, PAN (STEREO), the
 * continuous E1..E8 (no pitch-like, capped or loudness-limited one, no stepped one), RATE / DEPTH of an LFO that is used.
 * Moderate amounts (6 .. 24 of 64 with AMOUNT; a cutoff up to 16, unipolar sources only opening it; SHP up to 20). The route fades in as any route absent at one end (morph_apply) */
static int morph_resp(uint32_t d)
{
    return !morph_dead_dst(d);                          /* (CUT: filter A, bypassed or not, as L/RRY 0.2.9; SHP: no reader in L/RRY) */
}
static void morph_add_routes(uint32_t *rs, int8_t *end, uint32_t amount, uint32_t stereo)
{
    uint32_t tries, k, i, n, active = 0;
    for (k = 0; k < NMSLOT; k++)
        active += end[MSLOT_ID(k)] && end[MSLOT_DST(k)] && end[MSLOT_AMT(k)];
    for (tries = 0; tries < 2u && active < 4u; tries++) {
        uint8_t ss[8], dd[MD_N];
        uint32_t ns = 0, nd = 0, s, d, q, lfo1 = end[P_LD_FLT] || end[P_LD_SHP] || end[P_LD_AMP], lfo2 = end[P_L2FLT] || end[P_L2SHP], m;
        int32_t a;
        if (mr_below(rs, 100u) >= 2u * amount)          /* (2 x AMOUNT % a try: at 20 %, ~0.8 new routes an end) */
            continue;
        for (k = 0; k < NMSLOT; k++) {
            uint32_t es = (uint32_t)end[MSLOT_ID(k)];
            if (end[MSLOT_DST(k)] && end[MSLOT_AMT(k)]) {
                lfo1 |= es == MS_LFO;
                lfo2 |= es == MS_LFO2;
            }
        }
        for (s = MS_LFO; s < MS_N; s++)
            if (s == MS_LFO || s == MS_LFO2 || s == MS_ENV || s == MS_ENV2 || s == MS_VEL || s == MS_KEY ||
                s == MS_RAND)
                ss[ns++] = (uint8_t)s;
        s = ss[mr_below(rs, ns)];
        for (d = MD_CUT; d < MD_N; d++) {               /* (0.2.7's destinations, and since 2026-12-01 the pans, ANALOG DRIFT / WARMTH and the detunes: morph_new_dst) */
            if (d >= MD_N_026 && !morph_new_dst(d))
                continue;
            if (d == MD_CUT || d == MD_TIMBRE || d == MD_AMP) {
                if (!morph_resp(d))
                    continue;
            } else if (d == MD_PAN || (d >= MD_NZPAN && d <= MD_DBPAN) || (d >= MD_O1PAN && d <= MD_SUBPAN)) {
                if (!stereo)
                    continue;
            } else if (d == MD_DRIFT || d == MD_WARMTH || d == MD_O1FIN || d == MD_O2FIN) {
                ;                                       /* (owner 2026-12-01) */
            } else if (d == MD_RATE || d == MD_DEPTH) {
                if (!lfo1 || morph_loop(s, d))
                    continue;
            } else if (d == MD_RATE2 || d == MD_DEPTH2) {
                if (!lfo2 || morph_loop(s, d))
                    continue;
            } else {
                continue;                               /* sends: not here */
            }
            for (q = 0; q < NMSLOT; q++)                /* (the same route twice: no) */
                if ((uint32_t)end[MSLOT_ID(q)] == s && (uint32_t)end[MSLOT_DST(q)] == d &&
                    end[MSLOT_AMT(q)])
                    break;
            if (q == NMSLOT)
                dd[nd++] = (uint8_t)d;
        }
        if (!nd)
            continue;
        d = dd[mr_below(rs, nd)];
        m = 6u + mr_below(rs, 1u + amount * 18u / 100u);   /* 6 .. 24 (heard: CUT 6 is +-0.4 octave) */
        if (d == MD_CUT)
            m = m > 16u ? 16u : m;                      /* a cutoff: ~1 octave at most (a dead filter is no sound) .. */
        else if (d == MD_TIMBRE)
            m = m > 20u ? 20u : m;
        a = (mr_below(rs, 2u) ? -(int32_t)m : (int32_t)m);
        if (a < 0 && !MS_BIPOLAR(s) && d == MD_CUT)
            a = -a;                                     /* .. and an envelope / VEL never closes it below the floor */
        for (i = 0, n = 0; i < NMSLOT; i++)
            if (!(end[MSLOT_ID(i)] && end[MSLOT_DST(i)] && end[MSLOT_AMT(i)])) {
                n = i + 1u;
                break;
            }
        if (!n)
            break;
        k = n - 1u;
        end[MSLOT_ID(k)] = (int8_t)s;
        end[MSLOT_DST(k)] = (int8_t)d;
        end[MSLOT_AMT(k)] = (int8_t)clamp(a, -64, 63);
        active++;
    }
}


/* rule 4, simply: values moved back toward the original only (the AMOUNT bound holds) */
/* a cutoff floor (0..127): a move below min(o, fl) goes the other way by as much (the move stays whole), else the floor */
static int32_t reflect_floor(int32_t x, int32_t o, int32_t fl)
{
    int32_t m = o < fl ? o : fl, y = 2 * o - x;
    return x >= m ? x : y <= 127 ? y : m;
}
#define MORPH_CUT_FLOOR 30                               /* cutoffs: 30 Hz .. 16 kHz over 0..127, ~14 a octave: */
#define MORPH_HP_CEIL 70                                 /* LP never below ~130 Hz, HP never above ~1.3 kHz, BP within */
#define MORPH_BP_LO 40                                   /* ~200 Hz .. ~3 kHz (see morph_open) */
#define MORPH_BP_HI 90
#define MORPH_CUT_DOWN 32                                /* a roll's net cutoff closing at most (morph_cut_steer) */
#define MORPH_UF_LO 45                                   /* the multimode filter: a low-pass / band-pass share never below this dial step (~1.3 kHz) ... */
#define MORPH_UF_HI 25                                   /* ... a high-pass / band-pass one never above this (~210 Hz); a pure band-pass up to MORPH_UF_BP */
#define MORPH_UF_RESBP 40                                /* the band-pass side: RES at most this (or the original's) */
#define MORPH_UF_BP0 36                                  /* the band-pass side's CUT window */
#define MORPH_UF_BP1 50
#define MORPH_UF_RES 60                                  /* the multimode filter's RES: a roll never above max(original, this) (SMART)  */
#define MORPH_RES_CEIL 108                               /* filter RES: a roll never above max(original, this) (SMART) */
/* "no dead path": a band-pass / high-pass end keeps its band where the notes are over the sweeps of ENV -> FLT and LFO -> FLT
 * (each moves the cutoff up to +-63; the LFO's counted half: it passes, a wah is no dead path): CUT + those inside the window, else ENV depth, LFO depth, then CUT go back toward the
 * original's; still outside (only reachable beyond AMOUNT): the TYPE stays the original's. sine: a source without
 * harmonics (SIN / TRI), the window lower. Low-pass: the floor only */
static int32_t morph_band_over(const int8_t *end, uint32_t cut, int32_t wlo, int32_t whi)   /* how far the sweeps leave the window (steps; 0 = inside) */
{
    int32_t ed = end[P_ED_FLT], e2 = end[P_E2FLT];      /* (ENV 2 DEST's FLT sweeps as ENV 1's; LFO 2's as LFO 1's) */
    int32_t lf = ((end[P_LD_FLT] < 0 ? -end[P_LD_FLT] : end[P_LD_FLT]) + (end[P_L2FLT] < 0 ? -end[P_L2FLT] : end[P_L2FLT])) >> 1;   /* (an LFO: half) */
    int32_t lo = end[cut] + (ed < 0 ? ed : 0) + (e2 < 0 ? e2 : 0) - lf, hi = end[cut] + (ed > 0 ? ed : 0) + (e2 > 0 ? e2 : 0) + lf;
    return (lo < wlo ? wlo - lo : 0) + (hi > whi ? hi - whi : 0);
}
static int morph_band_ok(const int8_t *end, uint32_t cut, int32_t wlo, int32_t whi) { return !morph_band_over(end, cut, wlo, whi); }
static void morph_open(int8_t *end, const int8_t *o, uint32_t cut, uint32_t ftid, int sine)
{
    int32_t ft = end[ftid], wlo = ft == 1 ? MORPH_BP_LO : -255, whi = ft == 1 ? (sine ? 60 : MORPH_BP_HI) : sine ? 50 : MORPH_HP_CEIL;
    if (ft == 1 || ft == 2) {
        while (!morph_band_ok(end, cut, wlo, whi) && end[P_ED_FLT] != o[P_ED_FLT])
            end[P_ED_FLT] = (int8_t)(end[P_ED_FLT] + (o[P_ED_FLT] > end[P_ED_FLT] ? 1 : -1));
        while (!morph_band_ok(end, cut, wlo, whi) && end[P_E2FLT] != o[P_E2FLT])
            end[P_E2FLT] = (int8_t)(end[P_E2FLT] + (o[P_E2FLT] > end[P_E2FLT] ? 1 : -1));
        while (!morph_band_ok(end, cut, wlo, whi) && end[P_LD_FLT] != o[P_LD_FLT])
            end[P_LD_FLT] = (int8_t)(end[P_LD_FLT] + (o[P_LD_FLT] > end[P_LD_FLT] ? 1 : -1));
        while (!morph_band_ok(end, cut, wlo, whi) && end[P_L2FLT] != o[P_L2FLT])
            end[P_L2FLT] = (int8_t)(end[P_L2FLT] + (o[P_L2FLT] > end[P_L2FLT] ? 1 : -1));
        while (!morph_band_ok(end, cut, wlo, whi) && end[cut] != o[cut])
            end[cut] = (int8_t)(end[cut] + (o[cut] > end[cut] ? 1 : -1));
        if (morph_band_ok(end, cut, wlo, whi) || ft == o[ftid])
            return;
        end[ftid] = o[ftid];                            /* (the TYPE back: then as the original's) */
        if (o[ftid] == 1 || o[ftid] == 2)
            return;
    }
    end[cut] = (int8_t)reflect_floor(end[cut], o[cut], MORPH_CUT_FLOOR);
}
/* ------------------------------------------------ loudness rules (owner, 2026-10-11) --- */
/* A SMART roll keeps the loudness near the Original's (tests/roll_loudness.c: at AMOUNT 20, 90 % of the rolls within +-4.5 dB,
 * 99 % within +-8 dB). Measured there, the big swings came from: the DIST insert switched on from 0 (its clipper and make-up,
 * ~-3 dB at any amount; the others), the filter's net cutoff closing (CUT plus the envelopes' FLT depths), the sustain level and, on a sound that
 * decays, its decay time. The rules steer before they cap: a move that would push the loudness too far goes the other way
 * by as much (the move stays whole); only when that does not fit is it shortened. Tone parameters keep the full window.
 * The LFOs' -> FLT depths (LFO 1, LFO 2) move at most 32 steps (MT: at AMOUNT 100 a deep LFO trough, an ENV 2 sweep and a matrix route
 * together closed a pad to -26 dB for the first 0.6 s: tests/morph_test.c never silent) */
/* the net shift of the cutoff as the note's body hears it: CUT, and the ENV / ENV 2 -> FLT depths weighted toward their
 * peak (3/4 of the way from the sustain level: an onset gone dark is heard). Q7 */
static int morph_cut_route(const int8_t *o, const int8_t *x, uint32_t k)
{
    uint32_t id = MSLOT_ID(k), idd = MSLOT_DST(k);
    return o[id] && o[id] == x[id] && o[idd] == MD_CUT && x[idd] == MD_CUT && !MS_BIPOLAR((uint32_t)o[id]) &&
           !MS_PERF((uint32_t)o[id]);
}
static int32_t morph_cut_net(const int8_t *o, const int8_t *x, uint32_t cut)
{
    int32_t s1 = 96 + (x[P_SUS] >> 2), s2 = 96 + (x[P_E2SUS] >> 2), n, k;
    n = ((x[cut] - o[cut]) << 7) + (x[P_ED_FLT] - o[P_ED_FLT]) * s1 + (x[P_E2FLT] - o[P_E2FLT]) * s2;
    for (k = 0; k < (int32_t)NMSLOT; k++)                /* a route to CUT from a unipolar source (VEL, ENV, ..) the same at */
        if (morph_cut_route(o, x, (uint32_t)k))         /* both: its amount, at half (its mean) */
            n += (x[MSLOT_AMT(k)] - o[MSLOT_AMT(k)]) << 6;
    return n;
}
/* the low-pass's net cutoff shift kept within -win / 2 .. +win (win: the AMOUNT window, steps; closing costs loudness
 * faster than opening; closing never beyond MORPH_CUT_DOWN steps, ~2.3 octaves): the moves that push it out turn the other
 * way (the largest first), then are shortened. ft: the filter's type, 0 LP, 1 BP, 2 HP (the directions swap: a lower band
 * lets the note's body through), 3 notch (as LP); a band-pass within -win / 2 .. +win / 2 (lower was up to +12 dB on a
 * bell, higher as much quieter). A route to CUT from a unipolar source counts with its amount at half */
/* ROLL CHAINED: the net shift is still measured from the Original o (the loudness window stays around the saved sound); the moves are this roll's, from
 * the start st: they turn the other way about st and are shortened toward st (a start already outside the window is left as it is). st == o: as before */
static void morph_cut_steer(int8_t *end, const int8_t *o, const int8_t *st, uint32_t cut, int32_t win, int32_t ft)
{
    int32_t dn = win / 2 < MORPH_CUT_DOWN ? win / 2 : MORPH_CUT_DOWN, lo = -(dn << 7), hi = ft == 1 ? dn << 7 : win << 7;
    int32_t n, k, pass, ni = 3, sg = ft == 1 || ft == 2 ? -1 : 1;
    uint32_t id[3 + NMSLOT];
    id[0] = cut;
    id[1] = P_ED_FLT;
    id[2] = P_E2FLT;
    for (k = 0; k < (int32_t)NMSLOT; k++)
        if (morph_cut_route(o, end, (uint32_t)k))
            id[ni++] = MSLOT_AMT(k);
    for (pass = 0; pass < 2; pass++)
        for (k = 0; k < ni; k++) {
            int32_t best = -1, bm = 0, j;
            n = morph_cut_net(o, end, cut) * sg;
            if (n >= lo && n <= hi)
                return;
            for (j = 0; j < ni; j++) {                  /* the largest move pushing out (weighted as in the net); first */
                int32_t m = (end[id[j]] - st[id[j]]) * sg * (j ? (j < 3 ? 112 : 64) : 128), r = 2 * st[id[j]] - end[id[j]];
                if (!pass && (r < (j ? -64 : 0) || r > (j ? 63 : 127)))
                    continue;                           /* (only those that can turn: first) */
                if ((n < lo ? -m : m) > bm) {
                    bm = n < lo ? -m : m;
                    best = j;
                }
            }
            if (best < 0)
                break;
            if (!pass) {
                end[id[best]] = (int8_t)(2 * st[id[best]] - end[id[best]]);   /* the other way, as far */
            } else {                                    /* shortened toward the start until inside */
                while (end[id[best]] != st[id[best]]) {
                    end[id[best]] = (int8_t)(end[id[best]] + (st[id[best]] > end[id[best]] ? 1 : -1));
                    n = morph_cut_net(o, end, cut) * sg;
                    if (n >= lo && n <= hi)
                        return;
                }
            }
        }
}
/* the envelope's loudness: SUS within about -2 / +2 dB of the Original's (a level, not a tone); on a sound that decays
 * (SUS under 48), DEC within ~28 % of the AMOUNT window (its length is the body's loudness there: a pluck's DEC 1 s ->
 * 0.4 s was -4 dB) */
/* ROLL CHAINED: both windows stay around the Original o (the saved sound's loudness); a move turns the other way about the start st, and the start's own
 * value is always allowed (st == o: as before) */
static void morph_env_level(int8_t *end, const int8_t *o, const int8_t *st, uint32_t amount)
{
    int32_t s = o[P_SUS], lo = s - s / 5, hi = s + s / 4 + 2, d = (int32_t)amount * 127 / 450, v = st[P_SUS];
    int32_t dlo = o[P_DEC] - d, dhi = o[P_DEC] + d;
    lo = v < lo ? v : lo;
    hi = v > hi ? v : hi;
    if (s >= 24 && end[P_SUS] < lo)
        end[P_SUS] = (int8_t)(2 * v - end[P_SUS] <= (hi < 127 ? hi : 127) ? 2 * v - end[P_SUS] : lo);
    if (end[P_SUS] > hi && hi < 127)
        end[P_SUS] = (int8_t)(2 * v - end[P_SUS] >= (s >= 24 ? lo : 0) ? 2 * v - end[P_SUS] : hi);
    dlo = st[P_DEC] < dlo ? st[P_DEC] : dlo;
    dhi = st[P_DEC] > dhi ? st[P_DEC] : dhi;
    if (s < 48 && d > 0 && (end[P_DEC] > dhi || end[P_DEC] < dlo))
        end[P_DEC] = (int8_t)(end[P_DEC] > dhi ? dhi : dlo);
}
/* a value x rolled from the start v kept in [lo, hi] (owner 2026-11-26: "if it's beyond it ... it shouldn't make it" the limit: a start already at or beyond a
 * limit is never pulled to it; a move further away turns the other way about the start, toward the limit, by as much, so the move stays whole). A move out
 * of the window from a start inside it is clipped at the edge, as before */
static int32_t morph_turn_in(int32_t x, int32_t v, int32_t lo, int32_t hi)
{
    if ((x > hi && v >= hi) || (x < lo && v <= lo))
        x = 2 * v - x;
    return x < lo ? lo : x > hi ? hi : x;
}
/* the multimode filter's rolled CUT / RES / MODE / SLOPE (SMART and WILD, L/RRY 0.2.9): never silent or dead. The output is the low-pass, band-pass and
 * high-pass shares of the rolled MODE (voice.c uf_run: lw, bw, hw in 1/64); a share of at least a quarter needs its CUT where the content is:
 * band-pass share: CUT 30 .. 50 (~500 Hz .. 2 kHz) and SLOPE 12 dB, RES at most MORPH_UF_RESBP (a thin resonant slice otherwise); low-pass share
 * also CUT >= 45 (~1.3 kHz); high-pass share also CUT <= 40 (with a band-pass share) or <= 25 (~210 Hz, without one). So no kill zone, no closed end,
 * and the level stays within ~26 dB of the original's. The original's own CUT is kept where it is already beyond and its MODE is near (within 8).
 * RES never above max(original, MORPH_UF_RES), no self-oscillation level */
static void morph_uf_range(const int8_t *o, int32_t m, int32_t *lo, int32_t *hi, int32_t *bp)
{
    int32_t oc = o[P_FREEA];
    int32_t bw = m <= 64 ? m : (127 - m) * 64 / 63, lw = m < 64 ? 64 - m : 0, hw = m > 64 ? (m - 64) * 64 / 63 : 0;
    *lo = 0;
    *hi = UF_STEPS;
    *bp = bw >= 16;
    if (bw >= 16) {
        *lo = lw >= 16 ? MORPH_UF_LO : hw >= 16 ? 24 : MORPH_UF_BP0;
        *hi = hw >= 16 ? 30 : MORPH_UF_BP1;
    } else if (lw >= 16) {
        *lo = MORPH_UF_LO;
    } else if (hw >= 16) {
        *hi = MORPH_UF_HI;
    }
    if (m - o[P_FREEC] <= 8 && o[P_FREEC] - m <= 8) {
        *lo = oc < *lo ? oc : *lo;
        *hi = oc > *hi ? oc : *hi;
    }
}
/* ROLL CHAINED: o is the start (the end before this roll: MODE comes back toward the start's, CUT within AMOUNT of the start's, the start's own CUT kept as the
 * Original's was); org the Original, for the RES ceilings only (never above max(Original, start, the ceiling)). o == org: as before. L/RRY's, unchanged */
static void morph_uf_safe(const int8_t *o, const int8_t *org, int8_t *end, uint32_t amount)
{
    int32_t m = end[P_FREEC], c = end[P_FREEA], oc = o[P_FREEA], lo, hi, bp, cc, lim = (int32_t)amount * UF_STEPS / 100, it;
    int32_t rq = org[P_FREEB] > o[P_FREEB] ? org[P_FREEB] : o[P_FREEB];   /* (the RES the ceilings allow) */
    for (it = 0; it < 64; it++) {                         /* MODE comes back toward the original's until the CUT it needs is within AMOUNT of the original's */
        morph_uf_range(o, m, &lo, &hi, &bp);
        cc = c < lo ? lo : c > hi ? hi : c;
        if (((cc - oc <= lim && oc - cc <= lim) && !(bp && o[P_FREED] == 2 && !(mrc & MC_WILD))) || m == o[P_FREEC])   /* (SMART never changes SLOPE, 2026-10-27: a 24 dB original is not rolled into a band-pass, which would need 12 dB) */
            break;
        m += m < o[P_FREEC] ? 2 : -2;
        if ((m - o[P_FREEC]) * (end[P_FREEC] - o[P_FREEC]) < 0)
            m = o[P_FREEC];
    }
    end[P_FREEC] = (int8_t)m;
    morph_uf_range(o, m, &lo, &hi, &bp);
    end[P_FREEA] = (int8_t)morph_turn_in(c, oc, lo, hi);   /* (2026-11-26: a start beyond the window rolls toward it, never further away) */
    if (bp) {
        if (mrc & MC_WILD)                              /* (SMART: SLOPE stays the original's, a switch; a 24 dB original does not get here unless it is itself a band-pass) */
            end[P_FREED] = 1;
        if (end[P_FREEB] > MORPH_UF_RESBP && end[P_FREEB] > rq)
            end[P_FREEB] = (int8_t)morph_turn_in(end[P_FREEB], o[P_FREEB], 0, rq > MORPH_UF_RESBP ? rq : MORPH_UF_RESBP);
    }
    if (end[P_FREEB] > (rq > MORPH_UF_RES ? rq : MORPH_UF_RES))
        end[P_FREEB] = (int8_t)morph_turn_in(end[P_FREEB], o[P_FREEB], 0, rq > MORPH_UF_RES ? rq : MORPH_UF_RES);
}
/* a source without harmonics above the note (SIN / TRI): OSC 1 TRI or SINE and no other source but the SUB (a sine) */
static int morph_sine(const int8_t *x)
{
    int32_t m1 = x[XW_BASE + X_O1MODEL];
    return (m1 == MO_TRI || m1 == MO_SINE) && !x[XW_BASE + X_O2LVL] && !x[XW_BASE + X_NZLVL] && !x[XW_BASE + X_RGLVL];
}
/* filter A (L/RRY is a subtractive voice): a band-pass or high-pass keeps its band where the notes are over the sweeps
 * of ENV 1 / ENV 2 / LFO -> FLT (dial steps: a depth of 58 moves the cutoff 58 steps, 7 octaves: the band left the sound). The depths go back toward the original's, then CUT (inside
 * morph_uf_safe's window again). A sine or triangle source has no harmonics above the note: its window is the lower one */
static void morph_uf_open(const int8_t *o, int8_t *end)
{
    static const uint8_t DEP[4] = {P_ED_FLT, P_E2FLT, P_LD_FLT, P_L2FLT};
    int32_t m = end[P_FREEC], bw = m <= 64 ? m : (127 - m) * 64 / 63, hw = m > 64 ? (m - 64) * 64 / 63 : 0, wlo, whi, k, over;
    uint32_t tried = 0;
    int sine = morph_sine(end);
    if (bw < 16 && hw < 16)
        return;
    wlo = bw >= 16 && hw < 16 ? MORPH_UF_BP0 - 6 : -255;
    whi = bw >= 16 ? (sine ? MORPH_UF_BP1 : MORPH_UF_BP1 + 10) : MORPH_UF_HI + 15;
    {                                                   /* the window the Original's own depths leave at this CUT (a roll that moved MODE to a band-pass share may find even those outside it: then the depths may stay as long as they are no worse) */
        int8_t mine[4];
        for (k = 0; k < 4; k++) {
            mine[k] = end[DEP[k]];
            end[DEP[k]] = o[DEP[k]];
        }
        over = morph_band_over(end, P_FREEA, wlo, whi);
        for (k = 0; k < 4; k++)
            end[DEP[k]] = mine[k];
    }
    while (morph_band_over(end, P_FREEA, wlo, whi) > over) {    /* item 154: the four depths go back TOGETHER, one step at a time, the one that moved the most first (ties: the order of DEP); a depth
                                                         * that would only be allowed with a smaller sweep first goes the other way by as much */
        int32_t best = -1, far = 0, v, mv;
        for (k = 0; k < 4; k++) {
            int32_t d = end[DEP[k]] - o[DEP[k]];
            d = d < 0 ? -d : d;
            if (d > far) {
                far = d;
                best = k;
            }
        }
        if (best < 0)
            break;
        v = end[DEP[best]];
        mv = 2 * o[DEP[best]] - v;
        if (!(tried >> best & 1u) && mv >= TP[DEP[best]].min && mv <= TP[DEP[best]].max) {
            tried |= 1u << best;
            end[DEP[best]] = (int8_t)mv;
            if (morph_band_over(end, P_FREEA, wlo, whi) <= over)
                break;
            end[DEP[best]] = (int8_t)v;
        }
        end[DEP[best]] = (int8_t)(v + (o[DEP[best]] > v ? 1 : -1));
    }
}
/* ROLL CHAINED: o the Original (the windows of the loudness rules), st the start (this roll's moves, the sides a value stays on; st == o: as before). The envelope's loudness, and the
 * cutoff steering on filter A's CUT with filter A's MODE as the type (0 LP, 1 BP, 2 HP: morph_cut_steer's numbering; from the blend's shares) */
static void morph_rules(const int8_t *o, const int8_t *st, int8_t *end, uint32_t amount)
{
    int32_t win = (int32_t)amount * 127 / 100;
    morph_env_level(end, o, st, amount);
    {
        int32_t m = end[P_FREEC], bw = m <= 64 ? m : (127 - m) * 64 / 63, lw = m < 64 ? 64 - m : 0, hw = m > 64 ? (m - 64) * 64 / 63 : 0;
        morph_cut_steer(end, o, st, P_FREEA, win, bw >= lw && bw >= hw && bw >= 16 ? 1 : hw > lw ? 2 : 0);
    }
}

/* The wake-up coin of rule 3g (L/RRY 0.2.11: a stage that is off in the Original was switched on with half the chance, stream rs4) is gone (owner, 2026-10-28): SMART rolls every smooth value also from 0.
 * What still keeps a value at 0: the TWIN values while TYPE is OFF, a matrix amount of 0, a DUCK or INSERT that is off. The bypass guards of the multimode filter are gone (owner, 2026-10-28) */

/* The five ids the TWIN FILTER took over (RES 2 25 and DRIVE 26 were ROOT and SCALE, TYPE 43 was ALLOC, CUTOFF 2 106 the DUCK NOTE, BLEND 101 the retired filter TYPE) keep the draws their old
 * tags made on the roll's stream, so every other id of a stored seed rolls the End B it did (a patch's saved End B is regenerated from its seed): ROOT and SCALE (a pitch item) a step only
 * with PITCH on, ALLOC (a hard switch) only in WILD, the DUCK NOTE (never) none; a step is a coin, then, when it comes up, a second draw for the
 * other value. Their new values roll from a stream of their own (morph_roll_pure rsx) */
static void morph_old_draw(uint32_t *r, uint32_t id, uint32_t amount)
{
    uint32_t step = id == P_RES2 || id == P_DRV2 ? (mrc & MC_PIT) : id == P_TWTYPE ? (mrc & MC_WILD) : id == P_BLEND ? 1u : 0u;   /* (BLEND: the draws the old filter TYPE had) */
    if (step && mr_below(r, 100u) < amount)
        (void)mr_next(r);
}

/* The TWIN FILTER's five ids and the extension slots (ext.h) roll from a stream of their own (part + 40), in id order and then slot order, after every other value: the draws of every
 * other id are the ones they were. A value rolls by its tag (morph_tag: continuous, or a switch that flips in WILD only); TYPE never to OFF */
/* ROLL CHAINED: o the tags (morph_roll_full tv), st the start the values step from, org the Original (morph_cont's limits) */
static void morph_twin_roll(const int8_t *o, const int8_t *st, const int8_t *org, int8_t *end, uint32_t amount, uint32_t seed, uint32_t part)
{
    static const uint8_t TWI[5] = {P_RES2, P_DRV2, P_TWTYPE, P_BLEND, P_CUT2};
    uint32_t rsx = morph_state(seed, part + 40u), k, comb = end[P_TWTYPE] == TT_COMB;
    for (k = 0; k < 5u + NX; k++) {                /* (X15 .. X24 appended after X14, L/RRY's X28 .. X63 after them (X25 .. X27 never roll, no draw): the draws of every value before them are the ones they were) */
        uint32_t id = k < 5u ? TWI[k] : XW_BASE + k - 5u;
        mtag_t g = morph_tag(o, id, 1);
        const param_desc_t *pd = morph_desc(id);
        if (g.kind == MK_CONT) {
            int32_t v = morph_cont(&rsx, g, pd, st[id], org[id], amount);
            if (!(g.flags & MF_SW))
                end[id] = (int8_t)v;
        } else if (g.kind == MK_STEP) {
            if (mr_below(&rsx, 100u) < amount) {
                int32_t v = id == P_TWTYPE ? morph_other(&rsx, TT_LP, TT_COMB + 1, st[id]) : morph_other(&rsx, pd->min, pd->max + 1, st[id]);
                if (!(g.flags & MF_SW))                  /* (SMART with PITCH on: COARSE and FM RATIO drawn, not set) */
                    end[id] = (int8_t)v;
            }
        } else if (g.kind == MK_EX && (g.flags & MF_DRAW)) {
            (void)mr_next(&rsx);
        }
    }
    comb = end[P_TWTYPE] == TT_COMB;                    /* each value in the range of its meaning at this end (CUTOFF 2: OFFSET / CUTOFF / TUNE, RES 2: RES / FDBK) */
    if (end[P_CUT2] != st[P_CUT2])
        end[P_CUT2] = (int8_t)clamp(end[P_CUT2], comb ? -24 : end[XW_BASE + X_LINK] ? -TW_OFF_MAX : 0, comb ? 24 : end[XW_BASE + X_LINK] ? TW_OFF_MAX : UF_STEPS);
    if (end[P_RES2] != st[P_RES2])
        end[P_RES2] = (int8_t)clamp(end[P_RES2], comb ? -64 : 0, comb ? 63 : 127);
}
/* SMART's safety rules for filter 2 (TWIN_FILTER_DESIGN 3.3, the multimode filter's morph_uf_range): RES 2 above 100 is never rolled with more DRIVE; no dead cutoff 2: the
 * cutoff it works at (filter 1's, plus OFFSET, with LINK on; CUTOFF 2 itself with LINK off) stays where the type is heard: a low-pass or LADDER at or above min(the original's, MORPH_UF_LO), a
 * high-pass at or below max(the original's, MORPH_UF_HI), a band-pass within min .. max of its own and MORPH_UF_BP0 .. MORPH_UF_BP1. CUTOFF 2 itself moves the least that is needed (filter 1's own
 * end has its rules). DRIVE's "never far above the original" is the tag (MF_RISE). A notch (never silent) and COMB (TUNE follows the key) have no window. TYPE OFF: nothing */
/* SMART: the whole filter path for a held note (owner 2026-11-21: "the problem is if it really filters it that bad that the sound is just super quiet
 * for a long time, not for a filter sweep or an LFO adjustment"). Each filter's cutoff where a held note sits: its CUTOFF (the TWIN's as LINK makes it)
 * plus its FILTER ENV depth at the FILTER ENV's SUSTAIN (MX_AMT steps at full: voice.c / lrry_param.c); LFOs, CYCLE ENV, the matrix and the accent do
 * not count (they move it, they do not hold it shut). A filter is shut when that cutoff is where its type passes nothing much: a low-pass (MULTI MODE
 * up to ~38 %, TWIN LP and LADDER) below step MORPH_PATH_LO (~100 Hz), a high-pass (MULTI MODE from ~63 %, TWIN HP) above MORPH_PATH_HI (~6 kHz), a
 * band-pass outside the two; NOTCH and COMB never. The path: SERIES needs both, PARALLEL the side BLEND gives at least a third. A roll that shuts a
 * path the Original keeps open gives back, one step at a time, the FILTER ENV depths, the CUTOFFs, MODE and BLEND toward the Original, then the
 * TYPE and ROUTE; the rest of the roll stays. */
#define MORPH_PATH_LO 18                              /* dial steps (0 .. UF_STEPS, ~7.7 an octave): ~100 Hz */
#define MORPH_PATH_HI 62                              /* ~6 kHz */
#define MORPH_LPHP_GAP 8                              /* a low-pass into a high-pass (or the other way): the low-pass's cutoff at least ~an octave above */
static int32_t morph_twin_eff(const int8_t *r);
static int morph_fshut(int32_t kind, int32_t c)       /* kind: 0 low-pass, 1 band-pass, 2 high-pass, 3 never */
{
    return kind == 0 ? c < MORPH_PATH_LO : kind == 2 ? c > MORPH_PATH_HI : kind == 1 ? (c < MORPH_PATH_LO || c > MORPH_PATH_HI) : 0;
}
static int morph_path_shut(const int8_t *r)
{
    int32_t sus = clamp(r[P_E2SUS], 0, 127), mode = clamp(r[P_FREEC], 0, 127), ty = r[P_TWTYPE];
    int32_t ca = r[P_FREEA] + MX_AMT(r[P_E2FLT]) * sus / 127;
    int32_t ka = mode < 48 ? 0 : mode <= 80 ? 1 : 2;
    int32_t sa = morph_fshut(ka, ca), sb = 0, kb, cb, bl = r[P_BLEND];
    if (ty <= TT_OFF)
        return sa;
    kb = ty == 1 || ty == TT_LADDER ? 0 : ty == 2 ? 1 : ty == 3 ? 2 : 3;
    cb = morph_twin_eff(r) + MX_AMT(r[XW_BASE + X_ENV2]) * sus / 127;
    sb = morph_fshut(kb, cb);
    if (LAY_FSER(r[XW_BASE + X_ROUTE]))               /* filter A into filter B (LAYOUT SANDWICH, CHAIN) */
        return sa || sb || (ka == 0 && kb == 2 && ca < cb + MORPH_LPHP_GAP) || (ka == 2 && kb == 0 && cb < ca + MORPH_LPHP_GAP);   /* (owner 2026-11-26, the Teensy's rule: in series the
                                                         * low-pass stays at least ~an octave above the high-pass, else nothing much passes between them) */
    return (bl < 22 ? sa : 1) && (bl > -22 ? sb : 1);   /* PARALLEL: BLEND -64 all MULTI .. 63 all TWIN; a side with a third or more has to pass */
}
static void morph_path_open(const int8_t *o, int8_t *end)
{
    static const uint8_t back[] = {P_E2FLT, XW_BASE + X_ENV2, P_FREEA, P_CUT2, P_FREEC, P_BLEND};
    uint32_t k, n = 0;
    if (!morph_path_shut(end) || morph_path_shut(o))
        return;
    for (k = 0; k < sizeof back && morph_path_shut(end); k++)
        while (morph_path_shut(end) && end[back[k]] != o[back[k]] && n++ < 600u)
            end[back[k]] = (int8_t)(end[back[k]] + (o[back[k]] > end[back[k]] ? 1 : -1));
    if (morph_path_shut(end)) {                       /* (still shut: the switches as the Original's) */
        end[P_TWTYPE] = o[P_TWTYPE];
        end[XW_BASE + X_ROUTE] = o[XW_BASE + X_ROUTE];
    }
}
/* SMART: the pan chain (owner 2026-11-21, found on the Force: a roll could leave the sound near silent for good). The stage pans (MULTI FILTER, TWIN FILTER,
 * DIRT A, DIRT B) are BALANCES on a stereo signal (lrry_voice.c lrry_pan_set): one panned right takes the left side away. A source panned hard right into a
 * filter panned hard left comes out silent. morph_pan_energy follows every source (its LEVEL, its pan law) through the filters (as ROUTE and the
 * balances send it) and the DIRT units that are on (their pan counted by their LEVEL): what is left of it, summed. A roll that leaves less than a
 * sixteenth (-12 dB) of what the Original keeps gives back, one step at a time, the stage pans, then the sources' pans, toward the Original's; the
 * rest stays rolled. Integer, 1/64 steps; the pan law as energy (left (64 - p), right (64 + p)) */
static void morph_pan_stage(int64_t *e, int32_t q)       /* a balance: panned right, the left side goes down (and the other way) */
{
    q = clamp(q, -64, 64);                            /* (the far side's gain falls like the pan law's: as energy about ((64 - |q|) / 64) squared) */
    if (q > 0)
        e[0] = e[0] * (64 - q) * (64 - q) / 4096;
    else if (q < 0)
        e[1] = e[1] * (64 + q) * (64 + q) / 4096;
}
static int64_t morph_pan_energy(const int8_t *r)
{
    static const uint8_t lv[5] = {X_O1LVL, X_O2LVL, X_NZLVL, X_RGLVL, X_SUBLVL}, pn[5] = {X_O1PAN, X_O2PAN, X_NZPAN, X_RGPAN, X_SUBPAN};
    static const int8_t bl[5] = {X_O1BAL, X_O2BAL, X_NZBAL, X_RGBAL, X_SUBBAL};
    const int8_t *x = r + XW_BASE;
    int32_t twin = r[P_TWTYPE] > TT_OFF, ser = !twin || LAY_FSER(x[X_ROUTE]), dser = LAY_DSER(x[X_ROUTE]);   /* (LAYOUT, an estimate: the lanes as SERIES / PARALLEL) */
    int32_t qa = x[X_DATYPE] ? x[X_DAPAN] * clamp(x[X_DALVL], 0, 127) / 127 : 0, qb = x[X_DBTYPE] ? x[X_DBPAN] * clamp(x[X_DBLVL], 0, 127) / 127 : 0;
    int64_t sum = 0;
    uint32_t s, k;
    for (s = 0; s < 5u; s++) {
        int64_t l = clamp(x[lv[s]], 0, 127), e[2], f[2][2], g[2];
        int32_t p = clamp(x[pn[s]], -64, 64), b = clamp((bl[s] >= 0 ? x[bl[s]] : 0) + r[P_BLEND], -64, 64);
        if (!l)
            continue;
        e[0] = l * l * (64 - p);
        e[1] = l * l * (64 + p);
        for (k = 0; k < 2u; k++) {                    /* f[0]: through the MULTI FILTER, f[1]: through the TWIN */
            f[k][0] = e[0];
            f[k][1] = e[1];
        }
        morph_pan_stage(f[0], x[X_FAPAN]);
        if (ser) {
            if (twin)
                morph_pan_stage(f[0], x[X_FBPAN]);
            g[0] = f[0][0];
            g[1] = f[0][1];
        } else {                                      /* PARALLEL: the balance splits it (as energy) */
            morph_pan_stage(f[1], x[X_FBPAN]);
            g[0] = (f[0][0] * (64 - b) + f[1][0] * (64 + b)) / 128;
            g[1] = (f[0][1] * (64 - b) + f[1][1] * (64 + b)) / 128;
        }
        if (dser) {
            morph_pan_stage(g, qa);
            morph_pan_stage(g, qb);
        } else if (qa || qb) {                        /* PARALLEL dirt: the two branches' mean */
            int64_t h[2] = {g[0], g[1]};
            morph_pan_stage(g, qa);
            morph_pan_stage(h, qb);
            g[0] = (g[0] + h[0]) / 2;
            g[1] = (g[1] + h[1]) / 2;
        }
        sum += g[0] + g[1];
    }
    return sum;
}
static void morph_pan_open(const int8_t *o, int8_t *end)
{
    static const uint8_t back[] = {X_FAPAN, X_FBPAN, X_DAPAN, X_DBPAN, X_O1PAN, X_O2PAN, X_NZPAN, X_RGPAN, X_SUBPAN};
    int64_t want = morph_pan_energy(o) / 16;
    uint32_t k, n = 0;
    for (k = 0; k < sizeof back && morph_pan_energy(end) < want; k++) {
        int8_t *v = &end[XW_BASE + back[k]];
        int8_t t = o[XW_BASE + back[k]];
        while (morph_pan_energy(end) < want && *v != t && n++ < 1200u)
            *v = (int8_t)(*v + (t > *v ? 1 : -1));
    }
}
/* the cutoff 2 filter 2 works at in r (dial steps) */
static int32_t morph_twin_eff(const int8_t *r)
{
    int32_t bo = r[XW_BASE + X_LINK] ? r[P_FREEA] : 0;
    return bo + (r[XW_BASE + X_LINK] ? TW_OFF_STEPS(clamp(r[P_CUT2], -TW_OFF_MAX, TW_OFF_MAX)) : r[P_CUT2]);
}
/* SMART: the sources (owner 2026-11-26, the Teensy's rules). OSC 1, OSC 2, NOISE, RING and SUB LEVEL: (1) at least one stays audible: when the Original has a
 * source at MORPH_SRC_AUD or more and the roll left none there, the Original's loudest comes back toward its value, one step at a time; (2) the five
 * summed are never above max(the Original's sum, MORPH_SRC_SUM): the source that rose the most steps back toward the Original's first. */
#define MORPH_SRC_AUD 38                              /* ~30 % */
#define MORPH_SRC_SUM 229                             /* 1.8 sources at full */
static void morph_src_rules(const int8_t *o, int8_t *end)
{
    static const uint8_t lv[5] = {X_O1LVL, X_O2LVL, X_NZLVL, X_RGLVL, X_SUBLVL};
    int32_t k, top = 0, aud = 0, sum = 0, osum = 0, cap, n = 0;
    for (k = 0; k < 5; k++) {
        int32_t a = XW_BASE + lv[k];
        if (o[a] > o[XW_BASE + lv[top]])
            top = k;
        aud |= end[a] >= MORPH_SRC_AUD;
        sum += end[a];
        osum += o[a];
    }
    if (!aud && o[XW_BASE + lv[top]] >= MORPH_SRC_AUD) {
        int32_t a = XW_BASE + lv[top];
        while (end[a] < MORPH_SRC_AUD && end[a] != o[a])
            end[a] = (int8_t)(end[a] + (o[a] > end[a] ? 1 : -1));
    }
    cap = osum > MORPH_SRC_SUM ? osum : MORPH_SRC_SUM;
    for (sum = 0, k = 0; k < 5; k++)
        sum += end[XW_BASE + lv[k]];
    while (sum > cap && n++ < 700) {
        int32_t best = -1, far = 0;
        for (k = 0; k < 5; k++) {
            int32_t a = XW_BASE + lv[k], d = end[a] - o[a];
            if (d > far) {
                far = d;
                best = k;
            }
        }
        if (best < 0)
            break;
        end[XW_BASE + lv[best]]--;
        sum--;
    }
}
/* SMART: the amp envelope never clicks (owner 2026-11-26, the Teensy's rule): SUS under MORPH_CLK_SUS with DEC under MORPH_CLK_DEC (~6 ms) is a click; a roll
 * that makes one where the Original has none gives DEC back toward the Original's, one step at a time */
#define MORPH_CLK_SUS 10
#define MORPH_CLK_DEC 24
static void morph_amp_click(const int8_t *o, int8_t *end)
{
    if (o[P_SUS] < MORPH_CLK_SUS && o[P_DEC] < MORPH_CLK_DEC)
        return;
    while (end[P_SUS] < MORPH_CLK_SUS && end[P_DEC] < MORPH_CLK_DEC && end[P_DEC] != o[P_DEC])
        end[P_DEC] = (int8_t)(end[P_DEC] + (o[P_DEC] > end[P_DEC] ? 1 : -1));
    while (end[P_SUS] < MORPH_CLK_SUS && end[P_DEC] < MORPH_CLK_DEC && end[P_SUS] != o[P_SUS])
        end[P_SUS] = (int8_t)(end[P_SUS] + (o[P_SUS] > end[P_SUS] ? 1 : -1));
}
/* ROLL CHAINED: the resonance-against-drive rule is this roll's (from the start st: a roll that lifts RES 2 above max(start's, 100) does not lift DRIVE above the
 * start's); the cutoff windows let the Original o's and the start's own cutoff stay (st == o: as before) */
static void morph_twin_rules(const int8_t *o, const int8_t *st, int8_t *end)
{
    int32_t ty = end[P_TWTYPE], link = end[XW_BASE + X_LINK], be = link ? end[P_FREEA] : 0, eo = morph_twin_eff(o), es = morph_twin_eff(st), lo = -255, hi = 255, c, cd;   /* (1.0: with LINK on CUTOFF 2 is whole semitones, the window is in dial steps) */
    int32_t el = eo < es ? eo : es, eh = eo > es ? eo : es;
    if (end[P_FREEB] > (st[P_FREEB] > 100 ? st[P_FREEB] : 100) && end[P_DRV2] > st[P_DRV2])
        end[P_DRV2] = st[P_DRV2];                       /* (L/RRY: the same rule for filter A and DIRT A's DRIVE) */
    if (ty <= TT_OFF)
        return;
    if (ty != TT_COMB && end[P_RES2] > (st[P_RES2] > 100 ? st[P_RES2] : 100) && end[XW_BASE + X_DBDRV] > st[XW_BASE + X_DBDRV])
        end[XW_BASE + X_DBDRV] = st[XW_BASE + X_DBDRV];   /* (L/RRY: filter B's drive is DIRT B's, the unit after it in PARALLEL; DIRT A's below) */
    if (ty == TT_LP || ty == TT_LADDER)
        lo = el < MORPH_UF_LO ? el : MORPH_UF_LO;
    else if (ty == TT_HP)
        hi = eh > MORPH_UF_HI ? eh : MORPH_UF_HI;
    else if (ty == TT_BP) {
        lo = el < MORPH_UF_BP0 ? el : MORPH_UF_BP0;
        hi = eh > MORPH_UF_BP1 ? eh : MORPH_UF_BP1;
    } else
        return;
    c = end[P_CUT2];
    cd = link ? TW_OFF_STEPS(clamp(c, -TW_OFF_MAX, TW_OFF_MAX)) : c;
    if (cd + be < lo || cd + be > hi) {                 /* (2026-11-26: a start at or beyond the window rolls toward it, never further away: morph_turn_in) */
        int32_t t = morph_turn_in(cd + be, es, lo, hi);
        c = link ? TW_STEPS_OFF(t - be) : t - be;
    }
    end[P_CUT2] = (int8_t)clamp(c, link ? -TW_OFF_MAX : 0, link ? TW_OFF_MAX : UF_STEPS);
}

/* an end from the start st, one step (ROLL CHAINED, owner 2026-10-29: st is the end's sound before this roll; the Original itself on a first roll), with the
 * Original org (EXT_P_LEN values of the part: the ids, a gap at 127, the extension slots): AMOUNT 0..100 (the size of the one step), seed 1..65535,
 * the part (its own stream), stereo: STEREO mode. What reads which (ROLL_CHAIN_CHANGE.md): the values step from st; the tags read st's modes (o below: the
 * tag view) but the Original's on / off locks (DUCK DEPTH, INSERT TYPE, TWIN TYPE); every zero lock (a matrix amount, MF_ZERO, ARP off, the pitch draws) is a
 * zero of the Original; the limits of the tags (MF_CAP, MF_FLOOR, MF_CEIL, MF_RISE) and the loudness rules' windows stay around the Original; the moves of a
 * rule (the other way, back toward) and the sides a value keeps are the start's. Pure: the same arguments give the same end; st == org: the roll of before */
static void morph_roll_step(const int8_t *org, const int8_t *st, int8_t *end, uint32_t amount, uint32_t seed,
                            uint32_t part, uint32_t stereo)
{
    uint32_t rs = morph_state(seed, part), rs2 = morph_state(seed, part + 8u), rs3 = morph_state(seed, part + 16u), rs5 = morph_state(seed, part + 32u), rs6 = morph_state(seed, part + 48u), id;
    int8_t tv[EXT_P_LEN];                                /* the tag view: the start, with the Original's on / off locks */
    const int8_t *o = tv;
    for (id = 0; id < EXT_P_LEN; id++)
        end[id] = tv[id] = st[id];
    tv[P_TWTYPE] = org[P_TWTYPE] ? st[P_TWTYPE] : org[P_TWTYPE];   /* (TWIN TYPE OFF in the saved patch: never switched on, its values held) */
    tv[XW_BASE + X_DATYPE] = org[XW_BASE + X_DATYPE];    /* (L/RRY: a DIRT unit OFF in the saved patch: its values stay, as the INSERT's) */
    tv[XW_BASE + X_DBTYPE] = org[XW_BASE + X_DBTYPE];
    if (!amount)
        return;
    amount = amount > 100u ? 100u : amount;
    for (id = 0; id < P_COUNT; id++) {
        mtag_t g = morph_tag(o, id, stereo);
        const param_desc_t *pd = morph_desc(id);
        uint32_t *r = id >= P_E2FLT && id <= P_L2SHP ? &rs2 : &rs;   /* (ENV 2 / LFO 2 DEST: their own stream, so a seed of
                                                                       * before draws every other value as it did) */
        if (MORPH_OLD(id)) {                             /* the TWIN FILTER's ids: the draws they had (task 3 rolls their new values) */
            morph_old_draw(r, id, amount);
            continue;
        }
        if (id == P_KTRK) {                              /* 0.2.21: KEY TRK, on a stream of its own (morph_tag) */
            if (g.kind == MK_CONT)
                end[id] = (int8_t)morph_cont(&rs5, g, pd, st[id], org[id], amount);
            continue;
        }
        if (id >= P_FREEA && id <= P_FREED) {   /* L/RRY 0.2.2: the filter's CUT, RES (0.2.9: MODE, SLOPE): rs3 (so a seed of before draws every */
            if (id == P_FREED)                           /* other value as it did); the SLICER's draws they had stay on rs */
                (void)mr_next(r);
            else if ((mrc & MC_WILD) && mr_below(r, 100u) < amount)
                (void)mr_next(r);
            if (g.kind == MK_CONT)
                end[id] = (int8_t)morph_cont(&rs3, g, pd, st[id], org[id], amount);
            else if ((g.kind == MK_FADE || g.kind == MK_STEP) && mr_below(&rs3, 100u) < amount) {
                int32_t v = morph_other(&rs3, pd->min, pd->max + 1, st[id]);
                if (!(g.flags & MF_SW))                  /* (SMART: MODE and SLOPE are switches (MK_HARD: no draw); WILD flips them) */
                    end[id] = (int8_t)v;
            }
        } else if (g.kind == MK_CONT) {
            int32_t v = morph_cont(r, g, pd, st[id], org[id], amount);   /* (MF_SW: a pitch item SMART leaves: its depths always, a zero of the others (the lift): drawn, not set) */
            if (!(g.flags & MF_SW) || (org[id] && id != P_ED_PIT && id != P_LD_PIT && id != P_L2PIT))
                end[id] = (int8_t)v;
        } else if (g.kind == MK_FADE) {
            if (mr_below(r, 100u) < amount) {
                int32_t v = morph_other(r, 0, (g.flags & MF_NFADE) ? g.lim : pd->max + 1, st[id]);
                if (!(g.flags & MF_SW))                  /* (SMART: a choice is a switch: drawn, not set) */
                    end[id] = (int8_t)v;
            }
        } else if (g.kind == MK_EX && (g.flags & MF_DRAW)) {
            (void)mr_next(r);                           /* (v2: a pitch item PITCH OFF leaves alone: the draw it had) */
        } else if (g.kind == MK_EX && (g.flags & MF_GONE)) {   /* the SLICER's retired ids: the draws they had, nothing set */
            if (g.lim)
                (void)mr_next(r);                       /* DEPTH (continuous): its move, SMART and WILD */
            else if ((mrc & MC_WILD) && mr_below(r, 100u) < amount)
                (void)mr_next(r);                       /* SLCR PAT RATE (WILD: a switch that flips, the pick's draw) */
        } else if (g.kind == MK_STEP) {                 /* v2: a choice that flips (WILD, PITCH, ARP) */
            if (mr_below(r, 100u) < amount && !(id == P_AMODE && !org[id])) {   /* (an arp that is off in the saved patch stays off) */
                int32_t v = morph_other(r, id == P_AMODE ? 1 : pd->min, pd->max + 1, st[id]);
                if (!(g.flags & MF_SW))                  /* (SMART: ARP MODE, RATE and OCTAVES and the whole-number pitch values are switches: drawn, not set) */
                    end[id] = (int8_t)v;
            }
        } else if (g.kind == MK_SLOT && mslot_of(id) % 3 == 0) {   /* (2026-12-01: 12 slots, core.h MSLOT_TAB) */
            morph_slot(&rs, &rs6, o, st, org, end, (uint32_t)mslot_of(id) / 3u, amount, stereo);
        }
    }
    /* (owner, 2026-10-28: the bypass guard that held the depths of ENV, ENV 2, LFO 1 and LFO 2 to MULTI CUTOFF at 0 while the Original's filter is bypassed is gone: the filter is bypassed only in the editor's test bypass, which rolls too) */
    end[P_BGUARD] = org[P_BGUARD];                          /* BASS GUARD (2026-12-02): a switch of the patch, End B is End A's */
    end[P_TRIM] = org[P_TRIM];                            /* L/RRY 0.2.19: the PATCH TRIM never moves (a morph keeps the sound's loudness; the MIXER level, P_LEVEL, is T_NEV). Its table
                                                         * entry and draw are those of the legacy DUCK HOLD (0.2.5: never read, value never moved) it replaced, so the streams of old seeds
                                                         * (a patch's saved End B) stay */
    if (mrc & MC_WILD)                                  /* SMART adds no route (owner, 2026-10-12) */
        morph_add_routes(&rs, end, amount, stereo);
    if (!(mrc & MC_WILD))
        morph_rules(org, st, end, amount);                 /* (WILD: no dead-filter, resonance, tone or loudness rule) */
    morph_uf_safe(st, org, end, amount);                 /* (filter A, SMART and WILD: never a silent or dead combination) */
    if (!(mrc & MC_WILD))
        morph_uf_open(st, end);
    morph_twin_roll(o, st, org, end, amount, seed, part);     /* the TWIN FILTER's, the sub's and CYCLE's values: their own stream, after everything else */
    if (!(mrc & MC_WILD)) {
        morph_twin_rules(org, st, end);
        morph_src_rules(org, end);                      /* (2026-11-26: one source audible, the sources' sum capped) */
        morph_amp_click(org, end);                      /* (2026-11-26: no click) */
        morph_path_open(org, end);                      /* (last: the whole path, after every filter's own rule) */
        morph_pan_open(org, end);                       /* (and the pan chain: no source panned into a stage panned away from it, for good) */
    }
}
/* an end from the Original o itself (the roll of before ROLL CHAINED; the tests' and the re-makes' one) */
static void morph_roll_full(const int8_t *o, int8_t *end, uint32_t amount, uint32_t seed, uint32_t part, uint32_t stereo)
{
    morph_roll_step(o, o, end, amount, seed, part, stereo);
}
/* the ids only (P_COUNT values in and out; the extension slots at their defaults): the roll of the values every store has had since before the slots, the one the tests of the old ids use */
static void morph_roll_pure(const int8_t *o, int8_t *end, uint32_t amount, uint32_t seed,
                            uint32_t part, uint32_t stereo)
{
    int8_t of[EXT_P_LEN], ef[EXT_P_LEN];
    uint32_t k;
    memcpy(of, o, P_COUNT);
    of[P_COUNT] = 0;
    for (k = 0; k < NX; k++)
        of[XW_BASE + k] = (int8_t)XTP[k].def;
    morph_roll_full(of, ef, amount, seed, part, stereo);
    memcpy(end, ef, P_COUNT);
}

/* ------------------------------------------------------------------ the parts' state --- */
typedef struct { uint8_t id, kind, mx; int8_t lo, hi; } ment_t;   /* a value the fader moves (morph_build) */
#define MK_STEREO 0x80u                                  /* ment_t.kind: PAN / SPREAD, (L/RRY: always stereo) */
#define MV_N (P_COUNT + NX)                              /* values the fader can move at once: every id and every extension slot */
typedef struct {
    int8_t base[EXT_P_LEN];                              /* the Original the ends belong to (by wide id: the ids, a gap at 127, the extension slots) */
    int8_t h[2][MORPH_HIST][P_COUNT];                    /* each end's rolls; h[e][top[e]] is the end */
    int8_t hx[2][XH][NX];                                /* the extension slots' (XH deep, ring index = the ids' index mod XH): hx[e][top[e] % XH] is the end's */
    uint8_t xv[2];                                       /* .. how many of the entries ending at top[e] hold a roll's slots (1 .. XH; fewer after an UNDO past XH rolls: the slots at the Original) */
    uint16_t seed[2][MORPH_HIST];                        /* .. their seeds (0: not a roll: the Original) */
    uint8_t rcfg[2][MORPH_HIST], ramt[2][MORPH_HIST];    /* v2: .. the MC_* bits and the AMOUNT each was rolled with */
    uint8_t rdep[2][MORPH_HIST];                         /* ROLL CHAINED: .. how many rolls from the Original each is (0: the Original, 1: its seed makes it again from the Original, 2..255: a chain the seed alone does not) */
    uint8_t top[2], n[2];                                /* n: entries kept (1 .. MORPH_HIST) */
    uint8_t fader, amount;                               /* 0..127, 0..100 */
    uint8_t aset;                                        /* the AMOUNT the player last chose (knob, MIDI, settings): what the settings keep; a patch load changes mp->amount only */
    uint8_t apre;                                        /* v2: amount was set from the settings before the first use */
    uint8_t pin[EDITB_PINH][PIN_BYTES];                  /* EDITABLE B: End B's values set by hand, a bit per wide id, for each of its history entries (index = the entry's index mod EDITB_PINH) */
    uint8_t bstay;                                       /* .. End B's current entry was made by a stay at the B end (the edits since arriving go into it; a roll, UNDO or leaving 127 ends it) */
    uint8_t preset, user;                                /* the sound base came from (t->preset, t->user) */
    uint8_t nid;                                         /* the values the fader moves (ent): 0 = idle */
    ment_t ent[MV_N];
    int8_t sm_old[P_COUNT];                              /* the ~50 ms ramp of an end replaced while heard: it was */
    int8_t smx_old[NX];                                  /* .. (its extension slots) */
    uint8_t sm_end;                                      /* .. that end */
    uint16_t sm_r;                                       /* .. Q15 progress, 32768 = none */
    /* the hook's cache (morph_begin): the values it writes (cid: those that differ from the live ones, and every faded
     * choice and route), the live values they replace (clive, put back by morph_end) and the blend (cval, cxf). Valid while
     * the list, the fader, the stereo mode and those live values stay (no ramp): a block then only writes cval */
    uint8_t cvalid, cfader, cst, cn;
    volatile uint8_t cbusy;                              /* (2026-11-10, ) the main loop is copying a finished blend into the cache (morph_prep; on the unit with the interrupts off): the hook neither reads nor writes it meanwhile */
    uint8_t cid[MV_N];
    int16_t clive[MV_N], cval[MV_N];
    mxf_t cxf;
} morph_part_t;
static morph_part_t mph;
static struct {
    uint8_t cfg;                                         /* v2 (SPEC 3.5): MC_WILD (SMART off), MC_ARP, MC_PIT: the settings */
    uint8_t target;                                      /* MT_SELECTED (always) */
    uint16_t seed;                                       /* the last roll's (shown) */
    uint32_t gen;                                        /* the seed generator */
} morph;

static const int8_t *morph_cur(const morph_part_t *mp, uint32_t e) { return mp->h[e][mp->top[e]]; }
static const int8_t *morph_curx(const morph_part_t *mp, uint32_t e) { return mp->hx[e][mp->top[e] % XH]; }   /* end e's extension slots (X0 .. X15) */
static int32_t morph_wb(uint32_t f) { return f >= 127u ? 32768 : (int32_t)((f * 32768u + 63u) / 127u); }   /* B's weight */
static uint32_t morph_mx(uint32_t id)
{
    return id == P_LWAVE ? MX_LWAVE : id == P_L2WAVE ? MX_L2WAVE : id == P_FREED ? MX_SLOPE : 0xFFu;
}

static int morph_stale(const track_t *t, const morph_part_t *mp);

#if defined(FM1_IRQ_TARGET) || defined(HOST_IRQ_HOOK)    /* (HOST_IRQ_HOOK: tests/loadcost_test.c counts the windows) */
#define MORPH_LOCK() fm1_irq_off()
#define MORPH_UNLOCK() fm1_irq_on()
#else
#define MORPH_LOCK() ((void)0)                           /* (host builds: one thread) */
#define MORPH_UNLOCK() ((void)0)
#endif

/* the list of values the fader moves: those where an end (or the ramp's old end) differs from the Original */
static void morph_build(morph_part_t *mp)
{
    const int8_t *a = morph_cur(mp, 0), *b = morph_cur(mp, 1), *s = mp->sm_old;
    const int8_t *ax = morph_curx(mp, 0), *bx = morph_curx(mp, 1), *sx = mp->smx_old;   /* (the extension slots: the same by their slot number) */
    uint32_t ii, id, q, n = 0, ramp = mp->sm_r < 32768u;
    const uint8_t *pn = mp->pin[mp->top[1] % EDITB_PINH];   /* End B's values set by hand */
    uint8_t sv = mrc;
    mrc = MC_ARP | MC_PIT | MC_LIST;                     /* v2: smart, permissive: whatever an end was rolled with is listed */
    for (ii = 0; ii < MV_N; ii++) {
        mtag_t g;
        uint32_t w, diff = 0, x = ii >= P_COUNT, ix = x ? ii - P_COUNT : ii, wq = x ? 1u : P_COUNT - ii < 3u ? P_COUNT - ii : 3u;
        const int8_t *A = x ? ax : a, *B = x ? bx : b, *S = x ? sx : s, *O = x ? mp->base + XW_BASE : mp->base;
        id = x ? XW_BASE + ix : ii;
        for (q = 0; q < wq; q++) {                      /* nothing differs here (a slot is 3 wide): listed whatever the tag says, so */
            uint32_t iq = x ? ix + q : MSLOT_F(ix, q);  /* (2026-12-01: slot 12's AMT is not next to its DST) */
            diff |= A[iq] != O[iq] || B[iq] != O[iq] ||   /* skip the tag lookup (most values: it */
                    (ramp && S[iq] != O[iq]) ||  /* cost ~15 k instructions a build, with interrupts off) */
                    (pn[(id + iq - ix) >> 3] >> ((id + iq - ix) & 7u) & 1u);
        }   /* (a value set by hand is listed even where it equals the Original: the Original may move) */
        if (!diff)
            continue;
        diff = 0;
        g = morph_tag(mp->base, id, 1);
        w = g.kind == MK_SLOT ? 3u : 1u;
        if (g.kind == MK_EX || g.kind == MK_HARD ||     /* (a WILD end: a switch flips; a fade outside its values flips) */
            (g.kind == MK_FADE && (g.flags & MF_NFADE) &&
             (A[ix] < 0 || A[ix] >= g.lim || B[ix] < 0 || B[ix] >= g.lim || S[ix] < 0 || S[ix] >= g.lim)))
            g.kind = MK_STEP;
        if ((id == P_CUT2 && ax[X_LINK] != bx[X_LINK]) ||     /* the two meanings of CUTOFF 2 (OFFSET / CUTOFF) and of RES 2 (RES / FEEDBACK) do not blend: when the ends differ in LINK / in being COMB */
            (id == P_RES2 && (a[P_TWTYPE] == TT_COMB) != (b[P_TWTYPE] == TT_COMB)))   /* the value steps with the switch, at the middle of the fader */
            g.kind = MK_STEP;
        if (g.kind != MK_CONT && g.kind != MK_FADE && g.kind != MK_SLOT && g.kind != MK_STEP)
            continue;
        if (g.kind == MK_SLOT && mslot_of(id) % 3)
            continue;                                   /* (the slot's DST and AMT go with its SRC) */
        for (q = 0; q < w; q++) {
            uint32_t iq = x ? ix + q : MSLOT_F(ix, q);
            diff |= A[iq] != O[iq] || B[iq] != O[iq] ||
                    (ramp && S[iq] != O[iq]) || (pn[(id + iq - ix) >> 3] >> ((id + iq - ix) & 7u) & 1u);
        }
        if (!diff)
            continue;
        mp->ent[n].id = (uint8_t)id;
        q = g.kind == MK_SLOT ? MSLOT_F(id, 2u) : id;           /* (a slot's amount is the value that can be set by hand) */
        mp->ent[n].kind = (uint8_t)(g.kind | ((g.flags & MF_STEREO) ? MK_STEREO : 0u) | ((pn[q >> 3] >> (q & 7u) & 1u) ? MK_PIN : 0u));
        mp->ent[n].mx = (uint8_t)morph_mx(id);
        mp->ent[n].lo = (int8_t)morph_desc(id)->min;
        mp->ent[n].hi = (int8_t)morph_desc(id)->max;
        n++;
    }
    mrc = sv;
    mp->nid = (uint8_t)n;
    mp->cvalid = 0;
}

/* end X's weight in the ramp's dip: the B weight w with X's share scaled by |1 - 2r| */
static int32_t morph_dip(int32_t w, uint32_t x, int32_t r)
{
    int32_t d = r < 16384 ? 32768 - 2 * r : 2 * r - 32768;
    return x ? (w * d) >> 15 : 32768 - (((32768 - w) * d) >> 15);
}

/* the blend into p (in place: each value is read, then written): B's weight w (Q15, 0..32768), ramp: the ~50 ms ramp
 * applies; the faded choices into xf. p holds the live values (the Original as edited) */
static void morph_apply(const morph_part_t *mp, int16_t *p, int32_t w, int ramp, mxf_t *xf)
{
    const int8_t *A0 = morph_cur(mp, 0), *B0 = morph_cur(mp, 1), *base0 = mp->base, *O0 = mp->sm_old;
    const int8_t *Ax = morph_curx(mp, 0), *Bx = morph_curx(mp, 1), *basex = mp->base + XW_BASE, *Ox = mp->smx_old;   /* (the extension slots, by slot number) */
    uint32_t j, X = mp->sm_end;
    int32_t r = mp->sm_r;
    ramp = ramp && r < 32768;
    for (j = 0; j < mp->nid; j++) {
        const ment_t *en = &mp->ent[j];
        uint32_t id = en->id, kind = en->kind, x = id >= XW_BASE, ix = x ? id - XW_BASE : id;
        const int8_t *A = x ? Ax : A0, *B = x ? Bx : B0, *O = x ? Ox : O0, *base = x ? basex : base0;
        uint32_t pin = kind & MK_PIN;                    /* End B's value was set by hand: it is the sound at the B end, whatever the Original has become */
        kind &= 0x3Fu;
        if (kind == MK_CONT) {
            int32_t a8 = A[ix] << 8, b8 = B[ix] << 8, v;
            if (ramp && O[ix] != (X ? B : A)[ix]) {      /* the replaced end glides from what it was */
                int32_t o8 = O[ix] << 8, x8 = o8 + ((((X ? B : A)[ix] - O[ix]) * 256 * r) >> 15);
                if (X)
                    b8 = x8;
                else
                    a8 = x8;
            }
            if (pin)
                a8 += (p[id] - base[ix]) << 8;           /* (A's side still follows the Original) */
            v = (a8 + (((b8 - a8) * w) >> 15) + 128) >> 8;
            p[id] = (int16_t)clamp(pin ? v : p[id] + v - base[ix], en->lo, en->hi);
        } else if (kind == MK_FADE) {
            int32_t a = A[ix], b = B[ix], we = w;
            if (p[id] != base[ix]) {
                if (!pin)
                    continue;                           /* the user's choice */
                a = p[id];                              /* (a pinned B: the B end is B's, the rest is the user's) */
            }
            if (ramp && O[ix] != (X ? B : A)[ix]) {      /* dip: the old value out, the new one in */
                if (r < 16384) {
                    if (X)
                        b = O[ix];
                    else
                        a = O[ix];
                }
                we = morph_dip(w, X, r);
            }
            if (a == b || we <= 0) {
                p[id] = (int16_t)a;
            } else if (we >= 32768) {
                p[id] = (int16_t)b;
            } else {
                p[id] = (int16_t)a;
                xf->b[en->mx] = (uint8_t)b;
                xf->w[en->mx] = (uint16_t)we;
                xf->on = 1;
            }
        } else if (kind == MK_STEP) {                   /* v2: a switch flips at the middle of the fader */
            if (p[id] != base[ix] && (!pin || w < 16384))
                continue;                               /* the user's choice */
            p[id] = (int16_t)(w < 16384 ? A[ix] : B[ix]);
        } else {                                        /* MK_SLOT: SRC DST AMT at id .. id + 2 */
            int32_t sa = A[ix], da = A[MSLOT_F(id, 1u)], aa = A[MSLOT_F(id, 2u)] << 8, sb = B[ix], db = B[MSLOT_F(id, 1u)], ab = B[MSLOT_F(id, 2u)] << 8;
            int32_t we = w, s, d, v8;
            if (p[id] != base[ix] || p[MSLOT_F(id, 1u)] != base[MSLOT_F(id, 1u)])
                continue;                               /* the user's route */
            if (ramp && (O[ix] != (X ? B : A)[ix] || O[MSLOT_F(id, 1u)] != (X ? B : A)[MSLOT_F(id, 1u)] ||
                         O[MSLOT_F(id, 2u)] != (X ? B : A)[MSLOT_F(id, 2u)])) {
                const int8_t *N = X ? B : A;
                if (O[ix] == N[id] && O[MSLOT_F(id, 1u)] == N[MSLOT_F(id, 1u)]) {   /* the same route: its amount glides */
                    int32_t x8 = (O[MSLOT_F(id, 2u)] << 8) + (((N[MSLOT_F(id, 2u)] - O[MSLOT_F(id, 2u)]) * 256 * r) >> 15);
                    if (X)
                        ab = x8;
                    else
                        aa = x8;
                } else {                                /* another route: dip */
                    if (r < 16384) {
                        if (X) {
                            sb = O[ix];
                            db = O[MSLOT_F(id, 1u)];
                            ab = O[MSLOT_F(id, 2u)] << 8;
                        } else {
                            sa = O[ix];
                            da = O[MSLOT_F(id, 1u)];
                            aa = O[MSLOT_F(id, 2u)] << 8;
                        }
                    }
                    we = morph_dip(w, X, r);
                }
            }
            if (pin)
                aa += (p[MSLOT_F(id, 2u)] - base[MSLOT_F(id, 2u)]) << 8; /* (a pinned amount: A's side follows the Original) */
            if (sa == sb && da == db) {                 /* one route: the amount moves */
                s = sa;
                d = da;
                v8 = aa + (((ab - aa) * we) >> 15);
            } else if (we < 16384) {                    /* A's route fades out .. */
                s = sa;
                d = da;
                v8 = (aa * (32768 - 2 * we)) >> 15;
            } else {                                    /* .. B's fades in */
                s = sb;
                d = db;
                v8 = (ab * (2 * we - 32768)) >> 15;
            }
            p[id] = (int16_t)s;
            p[MSLOT_F(id, 1u)] = (int16_t)d;
            p[MSLOT_F(id, 2u)] = (int16_t)clamp(pin ? (v8 + 128) >> 8 : p[MSLOT_F(id, 2u)] + ((v8 + 128) >> 8) - base[MSLOT_F(id, 2u)], -64, 63);
        }
    }
}

/* ------------------------------------------------------------- the hook (audio ISR) --- */
/* a part's window (MIXSPLIT job 2): its state is in track_t (mwon: the window is open, mwmp: its morph_part_t, mxw: the cross-fade), so morph_end finds it at a fixed
 * offset from t. The blend's work arrays are the part's own too (static: off the ISR's stack; used inside one morph_begin only) */
typedef struct {
    uint8_t tid[MV_N], chk[MV_N];                        /* morph_begin's blend */
    int16_t tlive[MV_N];
} mwork_t;
static mwork_t mwork;

static int morph_stale(const track_t *t, const morph_part_t *mp)   /* another sound than the morph's */
{
    return t->preset != mp->preset || t->user != mp->user;
}

/* before part t's block (adv: a block passes, the ramp moves) or note-on: the blend into t->p. 1 = applied */
static int morph_begin(track_t *t, int adv)
{
    uint32_t j, q, m = 0, n;
    morph_part_t *mp;
    mxf_t *mxp = &t->mxw;
    mp = &mph;
    t->mf = mp->fader;                                  /* (4b) the matrix's MORPH source for this block (mod.c) */
    if (!mp->nid || t->mwon || morph_stale(t, mp))
        return 0;
    t->mwon = 1;
    t->mwpi = 0u;
    if (!mp->cbusy && mp->cvalid && mp->cfader == mp->fader && mp->cst == 1u) {   /* as the block before: write the values */
        n = mp->cn;
        for (j = 0; j < n; j++) {
            uint32_t id = mp->cid[j];
            if (t->p[id] != mp->clive[j])
                break;                                  /* (an edit: blend again) */
            t->p[id] = mp->cval[j];
        }
        if (j == n) {
            if (mp->cxf.on)
                *mxp = mp->cxf;
            return 1;
        }
        while (j--)
            t->p[mp->cid[j]] = mp->clive[j];
    }
    {
        uint8_t *tid = mwork.tid, *chk = mwork.chk;
        int16_t *tlive = mwork.tlive;
        for (j = 0; j < mp->nid; j++) {
            const ment_t *en = &mp->ent[j];
            uint32_t kind = en->kind & 0x3Fu;
            for (q = 0; q < (kind == MK_SLOT ? 3u : 1u); q++) {
                int16_t v = t->p[MSLOT_F(en->id, q)];   /* (2026-12-01: slot 12's AMT, MSLOT_F) */
                tid[m] = (uint8_t)MSLOT_F(en->id, q);
                chk[m] = (en->kind & MK_PIN) || kind != MK_CONT || v <= en->lo || v >= en->hi;   /* (see below; a pinned value does not depend on the live one) */
                tlive[m++] = v;
            }
        }
        morph_apply(mp, t->p, morph_wb(mp->fader), 1, mxp);
        /* the cache keeps what was written, and what depends on its live value without a write now: a faded choice or
         * route (the user's once edited), a continuous value at the edge of its range (clamped to itself).
         * (2026-11-10, not while the main loop is writing the cache, morph_prep; this block's blend is written above either way) */
        if (!mp->cbusy) {
            for (j = 0, n = 0; j < m; j++)
                if (t->p[tid[j]] != tlive[j] || chk[j]) {
                    mp->cid[n] = tid[j];
                    mp->clive[n] = tlive[j];
                    mp->cval[n++] = t->p[tid[j]];
                }
            mp->cn = (uint8_t)n;
            mp->cxf = *mxp;
            mp->cfader = mp->fader;
            mp->cst = 1u;
            mp->cvalid = mp->sm_r >= 32768u;            /* (a ramp: every block anew) */
        }
    }
    if (adv && mp->sm_r < 32768u)
        mp->sm_r = (uint16_t)(mp->sm_r + MORPH_RAMP_STEP < 32768u ? mp->sm_r + MORPH_RAMP_STEP : 32768u);
    return 1;
}

/* after it: the stored values back (nothing else writes these in the window: mod_end puts its own back before, the */
static void morph_end(track_t *t)
{
    const morph_part_t *mp = &mph;
    uint32_t j;
    if (!t->mwon)
        return;
    for (j = 0; j < mp->cn; j++)
        t->p[mp->cid[j]] = mp->clive[j];
    t->mwon = 0;
    if (t->mxw.on)
        memset(&t->mxw, 0, sizeof t->mxw);
}

/* THE FADER'S BLEND IN THE MAIN LOOP (2026-11-10, ported where it ended the knob crackle: a moving fader made the hook blend the whole list
 * in the audio ISR at every half's first block, 100..220 us of core 0 in a half already full; L/RRY's morph_begin is the same hook, and a note start calls it too).
 * When the fader moves (the knob, its CC, the bench), the main loop blends the list on a copy of the live values and leaves the result in the hook's cache, as
 * morph_begin would have; the next block only writes it. The same values: morph_apply on the same live values at the same fader, the same cache rule. A block that
 * comes meanwhile plays the position before. Not during a ramp (a roll's 50 ms: every block anew)
 * nor for another sound (stale): the hook does those as before */
/* 2026-12-12 (owner "Yes, fix and test"; the dropout of bench 1212N at a MORPH jump): the new fader and its finished blend reach the hook TOGETHER. Before, the fader
 * changed first and cbusy stood for the whole blend: an audio half that started meanwhile could neither read the cache nor keep its own blend, so all its blocks blended
 * the whole list again (HALF_FRAMES / CTL = 4 times), in a half already full. Now the blend is made in mprep, off the cache, and the hook plays the last finished
 * position until the new one is put in its place with the interrupts off (a short copy): at most about one half later. cbusy stands for that copy only (a host with an audio thread) */
static struct {
    uint8_t cid[MV_N];
    int16_t clive[MV_N], cval[MV_N];
    int16_t live[EXT_P_LEN];                             /* the live values the blend is made from: an edit that comes meanwhile does not match clive, so the hook blends again */
} mprep;
static void morph_prep(uint32_t f)                       /* the fader to f */
{
    track_t *t;
    morph_part_t *mp;
    int16_t q[EXT_P_LEN];
    mxf_t xf;
    uint32_t j, k, n = 0;
    t = &trk;
    mp = &mph;
    if (!mp->nid || mp->sm_r < 32768u || morph_stale(t, mp)) {
        mp->fader = (uint8_t)f;
        return;
    }
    memcpy(mprep.live, t->p, sizeof mprep.live);
    memcpy(q, mprep.live, sizeof q);
    memset(&xf, 0, sizeof xf);
    morph_apply(mp, q, morph_wb(f), 1, &xf);
    for (j = 0; j < mp->nid; j++) {
        const ment_t *en = &mp->ent[j];
        uint32_t kind = en->kind & 0x3Fu;
        for (k = 0; k < (kind == MK_SLOT ? 3u : 1u); k++) {
            uint32_t id = MSLOT_F(en->id, k);
            int16_t v = mprep.live[id];
            if (q[id] != v || (en->kind & MK_PIN) || kind != MK_CONT || v <= en->lo || v >= en->hi) {
                mprep.cid[n] = (uint8_t)id;
                mprep.clive[n] = v;
                mprep.cval[n++] = q[id];
            }
        }
    }
    MORPH_LOCK();
    mp->cbusy = 1;
    __asm__ volatile("" ::: "memory");
    memcpy(mp->cid, mprep.cid, n);
    memcpy(mp->clive, mprep.clive, n * sizeof mp->clive[0]);
    memcpy(mp->cval, mprep.cval, n * sizeof mp->cval[0]);
    mp->cn = (uint8_t)n;
    mp->cxf = xf;
    mp->cfader = mp->fader = (uint8_t)f;
    mp->cst = 1u;
    mp->cvalid = 1;
    __asm__ volatile("" ::: "memory");
    mp->cbusy = 0;
    MORPH_UNLOCK();
}

/* ------------------------------------------------------------- the display (main loop) --- */
/* The parameter pages show what the fader sounds like (the blend morph_begin writes), not the stored Original. Pure: nothing is
 * written. morph_view_on: the morph has a live morph (a list of moved values, its sound the morph's). morph_view(id): the
 * value of id as the audio path has it at this fader = morph_apply's result on a copy of the stored values (a continuous
 * value: live + (blend - Original), so a knob edit of the Original shows at once; a switch: A below the fader's middle, B from
 * it; a faded choice and a matrix route: the dominant end's); the stored value for anything the morph never moves (EX, HARD,
 * never-tagged, the MORPH pages, a value the user edited away from the Original: the user's choice stays) */
static int morph_view_on(void)
{
    const morph_part_t *mp = &mph;
    return mp->n[0] && mp->nid && !morph_stale(&trk, mp);
}
/* item 159: every value at once into v[EXT_P_LEN] (the editor's DUMP / pushes: one blend, not one per id); morph_view(id) is v[id] */
static void morph_view_all(int16_t *v)
{
    mxf_t xf;
    uint32_t j;
    memcpy(v, trk.p, sizeof trk.p);
    if (!morph_view_on())
        return;
    memset(&xf, 0, sizeof xf);
    morph_apply(&mph, v, morph_wb(mph.fader), 1, &xf);
    for (j = 0; j < mph.nid; j++) {                  /* a faded choice: the dominant end (the audio path crossfades) */
        const ment_t *en = &mph.ent[j];
        if ((en->kind & 0x3Fu) == MK_FADE && en->id < EXT_P_LEN && xf.on && xf.w[en->mx] >= 16384u)
            v[en->id] = xf.b[en->mx];
    }
}
static int32_t morph_view(uint32_t id)
{
    int16_t v[EXT_P_LEN];
    if (id >= EXT_P_LEN || (id >= P_COUNT && id < XW_BASE))
        return 0;
    if (!morph_view_on())
        return trk.p[id];
    morph_view_all(v);
    return v[id];
}
/* the card of id marks a value the morph is moving now (shown differs from the stored Original) */
static int morph_view_moved(uint32_t id)
{
    return morph_view_on() && morph_view(id) != trk.p[id];
}

/* ------------------------------------------------------------- actions (main loop) --- */
static uint32_t morph_new_seed(void);
static void morph_roll_cfg(uint32_t x, uint32_t seed, uint32_t amount, uint32_t cfg);
static uint32_t morph_cfg_of(void) { return (morph.cfg & MC_SET) | MC_STEREO; }
/* End B saved with a patch or the autosave (up_xb.h xb_endb_t: every value where it differs from the Original, absolute, and the AMOUNT knob + 1).
 * morph_ld: the one of the sound being loaded (set by up_load / project_load before load_end, read by morph_rebase_part); 0 = none */
static const xb_endb_t *morph_ld;
static xb_endb_t morph_ds_eb;                            /* a unit sound's End B as exact values while it loads (sounds.c ds_endb; static: 182 bytes off the stack) */
static uint16_t mb_said;                                 /* the last message of the B edits (kind << 8 | id), once each until the fader leaves 127 / the sound changes */
static void morph_b_load(morph_part_t *mp, const xb_endb_t *eb);
/* (owner 2026-12-04: PATCH PAN "always center", "morph never moves it") a loaded End B (a saved patch's, a unit sound's exact one) keeps End A's PATCH PAN: an End B rolled
 * before this rule moved it on 127 of the 128 unit sounds, and PATCH PAN stayed off centre on every patch after */
static void morph_pan_home(morph_part_t *mp)
{
    mp->h[1][mp->top[1]][P_PAN] = mp->base[P_PAN];
    mp->pin[mp->top[1] % EDITB_PINH][P_PAN >> 3] &= (uint8_t)~(1u << (P_PAN & 7u));
}
static void morph_rebase_part(void)               /* ends = the Original, no history; then (v2) the fader at A and a B */
{
    morph_part_t *mp = &mph;
    const track_t *t = &trk;
    uint32_t id, e;
    MORPH_LOCK();
    for (id = 0; id < EXT_P_LEN; id++)
        mp->base[id] = (int8_t)clamp(t->p[id], -128, 127);
    for (e = 0; e < 2u; e++) {
        memcpy(mp->h[e][0], mp->base, P_COUNT);
        memcpy(mp->hx[e][0], mp->base + XW_BASE, NX);
        mp->xv[e] = 1;
        mp->seed[e][0] = 0;
        mp->rcfg[e][0] = mp->ramt[e][0] = mp->rdep[e][0] = 0;
        mp->top[e] = 0;
        mp->n[e] = 1;
    }
    memset(mp->pin, 0, sizeof mp->pin);                  /* (EDITABLE B: a new sound has no values set by hand) */
    mp->bstay = 0;
    mb_said = 0;
    mp->preset = t->preset;
    mp->user = t->user;
    mp->sm_r = 32768;
    mp->nid = 0;
    mp->fader = 0;                                       /* a loaded sound always starts at A (SPEC 3.5) */
    MORPH_UNLOCK();
    if (morph_ld && morph_ld->amt) {                     /* End B as saved: the Original with the saved values on top, each one End B's own (pinned: it stays when the Original is edited) */
        mp->amount = (uint8_t)(morph_ld->amt - 1u > 100u ? 100u : morph_ld->amt - 1u);   /* the patch's own AMOUNT knob */
        morph_b_load(mp, morph_ld);
        morph_pan_home(mp);
    } else if (!t->user && t->preset < ds_count() && ds_endb(t->preset, &morph_ds_eb)) {   /* a unit sound with its End B as exact values (sounds.c ds_endb, 2026-11-24): as a saved patch's */
        mp->amount = (uint8_t)(morph_ds_eb.amt - 1u > 100u ? 100u : morph_ds_eb.amt - 1u);
        morph_b_load(mp, &morph_ds_eb);
        morph_pan_home(mp);
    } else if (!t->user && t->preset < ds_count()) {   /* L/RRY: a unit sound (sounds.c): its own B, always
                                                         * stream (on either part); PAN only where the mode lets it (3b).
                                                         * The part's AMOUNT knob stays the player's (a setting, kept over
                                                         * power cycles): it is the next ROLL's */
        morph_roll_cfg(1u, ds_seed(t->preset), ds_amount(t->preset),
                       MC_STEREO);
        mp->amount = (uint8_t)ds_amount(t->preset);   /* ... and the part's AMOUNT knob follows the sound's category amount */
    } else {                                             /* none saved: a fresh roll at the current AMOUNT */
        morph_roll_cfg(1u, morph_new_seed(), mp->amount, morph_cfg_of());
    }
}
static void morph_ready_first(void);
static void morph_rebase(const track_t *t)               /* a sound was loaded into t (ui.c, project.c) */
{
    if (mph.n[0])
        morph_rebase_part();
    else if (morph_ld)                    /* a part whose morph was never used: the first use would find no saved End B (it was lost until a ROLL) */
        morph_ready_first();
    morph_ld = 0;
}
static void morph_rebase_all(void)
{
    {
morph_rebase(&trk);
}
}

/* the part ready for an action: first use (power-on: AMOUNT's default), another sound (a load the hooks missed) */
static void morph_ready_first(void)
{
    morph_part_t *mp = &mph;
    if (!mp->apre)
        mp->aset = mp->amount = MORPH_AMOUNT_DEF;
    mp->n[0] = 1;                                        /* (morph_roll_cfg asks for the part ready: no loop) */
    morph_rebase_part();
}
static morph_part_t *morph_ready(void)
{
    morph_part_t *mp = &mph;
    if (!mp->n[0]) {
        morph_ready_first();
    } else if (trk.preset != mp->preset || trk.user != mp->user) {
        morph_rebase_part();            /* (the sound's identity) */
    }
    return mp;
}

/* end e as it sounds with the live values (e at its extreme, no ramp) into out (EXT_P_LEN: the ids, the gap, the extension slots) */
static void morph_effective_x(uint32_t e, int16_t *out)
{
    mxf_t xf;
    memcpy(out, trk.p, EXT_P_LEN * sizeof trk.p[0]);
    morph_apply(&mph, out, e ? 32768 : 0, 0, &xf);
}
/* .. the ids only (out: P_COUNT) */
static void morph_effective(uint32_t e, int16_t *out)
{
    int16_t v[EXT_P_LEN];
    morph_effective_x(e, v);
    memcpy(out, v, P_COUNT * sizeof v[0]);
}

/* the edits made since the ends were rolled go into them: each end = what it sounds like now, the Original = the live
 * values (nothing heard changes). Called locked */
static void morph_fold(void)
{
    morph_part_t *mp = &mph;
    int16_t v[EXT_P_LEN];
    uint32_t e, id;
    for (e = 0; e < 2u; e++) {
        int8_t *c = mp->h[e][mp->top[e]], *cx = mp->hx[e][mp->top[e] % XH];
        morph_effective_x(e, v);
        for (id = 0; id < P_COUNT; id++)
            c[id] = (int8_t)clamp(v[id], -128, 127);
        for (id = 0; id < NX; id++)
            cx[id] = (int8_t)clamp(v[XW_BASE + id], -128, 127);
    }
    for (id = 0; id < EXT_P_LEN; id++)
        mp->base[id] = (int8_t)clamp(trk.p[id], -128, 127);
    mp->sm_r = 32768;
    morph_build(mp);
}

/* before end x of mp is replaced: a ramp when it is heard */
static void morph_ramp(morph_part_t *mp, uint32_t x)
{
    int32_t w = morph_wb(mp->fader), wx = x ? w : 32768 - w;
    if (wx <= 0) {
        mp->sm_r = 32768;
        return;
    }
    memcpy(mp->sm_old, morph_cur(mp, x), P_COUNT);
    memcpy(mp->smx_old, morph_curx(mp, x), NX);
    mp->sm_end = (uint8_t)x;
    mp->sm_r = 0;
}

/* ROLL end x (0 A, 1 B): seed 1..65535, AMOUNT, cfg (MC_*: the settings the roll is made with, STEREO mode, the stream it belongs to). The same Original, seed, AMOUNT and cfg give the same end */
/* ROLL CHAINED: from the start st (EXT_P_LEN values; the Original mp->base for a roll from the Original) */
static void morph_end_pure(morph_part_t *mp, const int8_t *st, int8_t *end, uint32_t seed, uint32_t amount, uint32_t cfg)
{
    uint32_t part = cfg & MC_PART ? 1u : 0u;
    uint8_t sv = mrc;
    mrc = (uint8_t)(cfg & (MC_SET | MC_STEREO));
    morph_roll_step(mp->base, st, end, amount, seed, part, (cfg & MC_STEREO) != 0u);
    mrc = sv;
}
static uint32_t pin_count(const uint8_t *pn);
/* chain 0: end x rolled from the Original (a sound's saved / own End B, a SAVE's re-make, the settings' fresh B, the bench); chain 1: from the end as it
 * is now (ROLL CHAINED, owner 2026-10-29: the player's ROLL, morph_roll_seed) */
static void morph_roll_from(uint32_t x, uint32_t seed, uint32_t amount, uint32_t cfg, uint32_t chain)
{
    morph_part_t *mp;
    int8_t end[EXT_P_LEN], st[EXT_P_LEN];
    uint32_t k, dep = 0, ndep;
    mp = morph_ready();
    x &= 1u;
    amount = amount > 100u ? 100u : amount;
    MORPH_LOCK();
    morph_fold();
    MORPH_UNLOCK();
    memcpy(st, mp->base, EXT_P_LEN);                     /* (the main loop is the only writer of the ends: read after the fold, unlocked) */
    if (chain) {                                         /* the end as it sounds at its extreme (the fold put the edits in): the ids, the gap as the Original, the slots */
        memcpy(st, morph_cur(mp, x), P_COUNT);
        memcpy(st + XW_BASE, morph_curx(mp, x), NX);
        dep = mp->rdep[x][mp->top[x]];
    }
    morph_end_pure(mp, st, end, seed, amount, cfg);
    ndep = dep < 255u ? dep + 1u : 255u;
    if (chain && !amount && !(x && pin_count(mp->pin[mp->top[1] % EDITB_PINH]))) {   /* a step of 0: the end stays what it is, so the new entry keeps what makes it (its seed, AMOUNT, bits and depth) */
        uint32_t t = mp->top[x];
        seed = mp->seed[x][t];
        cfg = mp->rcfg[x][t];
        amount = mp->ramt[x][t];
        ndep = dep;                                      /* (the start's depth: 0 when it is the Original) */
    }
    MORPH_LOCK();
    morph_ramp(mp, x);
    k = (mp->top[x] + 1u) % MORPH_HIST;
    memcpy(mp->h[x][k], end, P_COUNT);
    memcpy(mp->hx[x][k % XH], end + XW_BASE, NX);
    mp->xv[x] = (uint8_t)(mp->xv[x] < XH ? mp->xv[x] + 1u : XH);
    mp->seed[x][k] = (uint16_t)seed;
    mp->rcfg[x][k] = (uint8_t)cfg;
    mp->ramt[x][k] = (uint8_t)amount;
    mp->rdep[x][k] = (uint8_t)ndep;
    mp->top[x] = (uint8_t)k;
    if (mp->n[x] < MORPH_HIST)
        mp->n[x]++;
    if (x) {                                             /* EDITABLE B: a new B has nothing set by hand (UNDO brings the earlier entry's back) */
        memset(mp->pin[k % EDITB_PINH], 0, PIN_BYTES);
        mp->bstay = 0;
    }
    morph_build(mp);
    MORPH_UNLOCK();
}
static void morph_roll_cfg(uint32_t x, uint32_t seed, uint32_t amount, uint32_t cfg)   /* from the Original (as before ROLL CHAINED) */
{
    morph_roll_from(x, seed, amount, cfg, 0u);
}
/* the player's ROLL (page, MIDI): ROLL CHAINED (owner, 2026-10-29): from the end as it is now, one step of the part's AMOUNT; the same start, AMOUNT, settings
 * and seed give the same end */
static void morph_roll_seed(uint32_t x, uint32_t seed)
{
    morph_roll_from(x, seed, morph_ready()->amount, morph_cfg_of(), 1u);
}

/* ------------------------------------------------------------- EDITABLE B (cloud job G) --- */
static uint8_t *morph_pins(morph_part_t *mp) { return mp->pin[mp->top[1] % EDITB_PINH]; }   /* the marks of End B's current entry */
static uint32_t pin_get(const uint8_t *pn, uint32_t wid) { return pn[wid >> 3] >> (wid & 7u) & 1u; }
static uint32_t pin_count(const uint8_t *pn)
{
    uint32_t i, n = 0;
    for (i = 0; i < PIN_BYTES; i++)
        n += (uint32_t)__builtin_popcount(pn[i]);
    return n;
}
static int8_t *morph_bval(morph_part_t *mp, uint32_t wid)   /* End B's current value of wide id wid (0..126, 128 ..) */
{
    return wid < P_COUNT ? &mp->h[1][mp->top[1]][wid] : &mp->hx[1][mp->top[1] % XH][wid - XW_BASE];
}

/* Whether the morph can move wide id wid at all, i.e. End B may differ from A in it (EDITABLE_B_DESIGN 3.2): every continuous value, faded choice and matrix AMOUNT, plus the switches with a planned cross-fade
 * (TWIN TYPE, ROUTE, LINK, SUB OCTAVE / WAVE, CYCLE MODE, WAVE's STEPS). The tags are the roll's (morph_tag) read as morph_build reads them: whatever an end may hold is editable, and the player's PITCH / ARP /
 * stereo settings decide the pitch and arp items (strict; a loaded list is read with every setting permitted, lenient). The rest (voice mode, arp on / off, insert TYPE, PATCH LEVEL,
 * CYCLE SYNC, matrix SRC / DST, ..) is shared by both ends */
static int morph_editable(const morph_part_t *mp, uint32_t wid, int strict)
{
    uint8_t sv = mrc;
    uint32_t k;
    mtag_t g;
    if (wid >= EXT_P_LEN || wid == P_COUNT || (wid > P_COUNT && wid < XW_BASE) || (wid >= XW_BASE + NX))
        return 0;
    if (wid == P_TWTYPE || wid == XW_BASE + X_ROUTE || wid == XW_BASE + X_LINK || wid == XW_BASE + X_SUBOCT || wid == XW_BASE + X_SUBWAVE ||
        wid == XW_BASE + X_CYMODE)
        return 1;
    mrc = (uint8_t)(MC_LIST | (strict ? morph.cfg & (MC_ARP | MC_PIT) : MC_ARP | MC_PIT));
    g = morph_tag(mp->base, wid, 1u);
    mrc = sv;
    k = g.kind;
    if (g.flags & MF_GONE)
        return 0;
    if (k == MK_SLOT)
        return mslot_of(wid) % 3 == 2;
    return k == MK_CONT || k == MK_FADE;
}

/* The knob of the UI at sound value wid of part: 0 = an ordinary edit (the Original); 1 = End B's (the fader is at the B end, also where End B still equals A); 2 = a value
 * both ends share: an ordinary edit that moves A and B together (the message line says so) */
static uint32_t morph_b_mode(uint32_t wid)
{
    const morph_part_t *mp = &mph;
    if (!mp->n[0] || mp->fader != 127u || morph_stale(&trk, mp) || wid >= EXT_P_LEN || wid == P_COUNT)   /* (2026-11-18: also with End B = A, AMOUNT 0: the owner's "slide the fader to the B ... and make a bunch of changes") */
        return 0;
    return morph_editable(mp, wid, 1) ? 1u : 2u;
}
static uint32_t morph_b_say(uint32_t kind, uint32_t wid)   /* 1 = say it now (not said for this value yet) */
{
    uint16_t k = (uint16_t)(kind << 8 | (kind == 3u ? 0u : wid));
    if (k == mb_said)
        return 0;
    mb_said = k;
    return 1;
}

/* a stay at the B end begins: End B's current entry is copied into a new one (the edits of the stay go into it; UNDO takes them all back in one step). Called locked */
static void morph_b_stay(morph_part_t *mp)
{
    uint32_t t = mp->top[1], k = (t + 1u) % MORPH_HIST;
    memcpy(mp->h[1][k], mp->h[1][t], P_COUNT);
    if (k % XH != t % XH)                                /* (the device's libc has no memmove; the two rows are the same row only at XH 1) */
        memcpy(mp->hx[1][k % XH], mp->hx[1][t % XH], NX);
    mp->seed[1][k] = mp->seed[1][t];
    mp->rcfg[1][k] = mp->rcfg[1][t];
    mp->ramt[1][k] = mp->ramt[1][t];
    mp->rdep[1][k] = mp->rdep[1][t];
    if (k % EDITB_PINH != t % EDITB_PINH)
        memcpy(mp->pin[k % EDITB_PINH], mp->pin[t % EDITB_PINH], PIN_BYTES);
    mp->xv[1] = (uint8_t)(mp->xv[1] < XH ? mp->xv[1] + 1u : XH);
    mp->top[1] = (uint8_t)k;
    if (mp->n[1] < MORPH_HIST)
        mp->n[1]++;
    mp->bstay = 1;
}
/* End B's value of wide id wid := v, set by hand (no limit on how many: 2026-11-18). 0 = done. The caller checked morph_b_mode == 1 */
static int morph_b_set(uint32_t wid, int32_t v)
{
    morph_part_t *mp = &mph;
    const param_desc_t *d = morph_desc(wid);
    MORPH_LOCK();
    if (!mp->bstay)
        morph_b_stay(mp);
    *morph_bval(mp, wid) = (int8_t)clamp(v, d->min, d->max);
    morph_pins(mp)[wid >> 3] |= (uint8_t)(1u << (wid & 7u));
    morph_build(mp);
    MORPH_UNLOCK();
    return 0;
}
/* Whether End B can ever differ from the Original in wide id wid, in any mode (the store's bound, up_xb.h XB_BV_MAX): not the reserved id 127, the engine
 * slots, the ids the morph never moves (MF_NEVER, MF_GONE: the mixer level, mute, the sequencer's, the retired ones) nor the slots it never rolls
 * (CYCLE to PITCH, the LFO LEVELs, STRUM, the retired X63). The same exceptions as morph_tag: filter A's CUT RES MODE SLOPE and KEY TRK move */
static int morph_b_can(uint32_t wid)
{
    if (wid >= EXT_P_LEN || wid == P_COUNT || (wid > P_COUNT && wid < XW_BASE))
        return 0;
    if (wid >= XW_BASE) {
        uint32_t k = wid - XW_BASE;
        return !((k >= X_LFO1LVL && k <= X_STRUM) || k == X_CYPIT || (MTX[k].flags & (MF_NEVER | MF_GONE)));
    }
    if (wid == P_FREEA || wid == P_FREEB || wid == P_FREEC || wid == P_FREED || wid == P_KTRK)
        return 1;
    return wid < P_E0 && !(MT[wid].flags & (MF_NEVER | MF_GONE));
}
/* a saved End B (up_xb.h) onto End B's current entry: each value End B's own (pinned); ids no End B can hold are left out */
static void morph_b_load(morph_part_t *mp, const xb_endb_t *eb)
{
    uint32_t wid;
    uint8_t *pn = morph_pins(mp);
    MORPH_LOCK();
    for (wid = 0; wid < EXT_P_LEN; wid++) {
        int16_t v;
        const param_desc_t *d;
        if (!morph_b_can(wid) || !xb_endb_get(eb, wid, &v))
            continue;
        d = morph_desc(wid);
        *morph_bval(mp, wid) = (int8_t)clamp(v, d->min, d->max);
        pn[wid >> 3] |= (uint8_t)(1u << (wid & 7u));
    }
    morph_build(mp);
    MORPH_UNLOCK();
}
/* End B as it sounds now (the fader at B; whatever made it: rolls, chained rolls, values set at the B end), for a save: every value where it
 * differs from the Original, absolute, and the AMOUNT knob (eb->amt = AMOUNT + 1). A part whose morph was never used gets its first B now (as a load would) */
static void morph_b_get(xb_endb_t *eb)
{
    int16_t v[EXT_P_LEN];
    uint32_t wid;
    xb_endb_clear(eb);
    morph_ready();
    morph_effective_x(1u, v);
    for (wid = 0; wid < EXT_P_LEN; wid++)
        if (morph_b_can(wid) && v[wid] != trk.p[wid])
            (void)xb_endb_add(eb, wid, v[wid]);
    eb->amt = (uint8_t)(mph.amount + 1u);
}
/* what the autosave hashes of the morph: End B's roll and AMOUNT, and the values set by hand */
static uint32_t morph_sig(void)
{
    uint32_t wid, h = 2166136261u;
    {
        morph_part_t *mp = &mph;
        uint32_t e = mp->top[1], v;
        v = mp->n[0] ? (uint32_t)mp->seed[1][e] | (uint32_t)mp->rcfg[1][e] << 16 | (uint32_t)mp->ramt[1][e] << 24 : 0u;
        h = (h ^ v) * 16777619u;
        h = (h ^ (mp->n[0] ? mp->rdep[1][e] : 0u)) * 16777619u;   /* (a chained roll with the same seed) */
        h = (h ^ (mp->n[0] ? mp->amount : 0u)) * 16777619u;
        if (!(!mp->n[0])) {
        for (wid = 0; wid < EXT_P_LEN; wid++)
            if (pin_get(morph_pins(mp), wid))
                h = (h ^ (wid | (uint32_t)(uint8_t)*morph_bval(mp, wid) << 8)) * 16777619u;
        }
    }
    return h;
}

/* the autosave loaded (project.c): the AMOUNT and End B as stored (eb: none or amt 0: a fresh roll at that AMOUNT), the fader at A: the rule of a patch load */
static void morph_load_part(const xb_endb_t *eb, uint32_t amount)
{
    morph_part_t *mp = &mph;
    amount = eb && eb->amt ? eb->amt - 1u : amount;
    amount = amount > 100u ? 100u : amount;
    mp->amount = (uint8_t)amount;
    mp->apre = 1;
    if (!mp->n[0])
        mp->n[0] = 1;                                    /* (ready: morph_roll_cfg asks for the part, no first-use rebase) */
    morph_ld = eb && eb->amt ? eb : 0;
    morph_rebase_part();
    morph_ld = 0;
    mp->amount = (uint8_t)amount;
}

static uint32_t morph_new_seed(void)
{
    uint32_t s;
    morph.gen = morph.gen * 1664525u + 1013904223u + fm1_ms;
    s = (morph.gen >> 16) & 0xFFFFu;
    return s ? s : 1u;
}

/* ROLL A (0) / ROLL B (1): returns the seed (shown) */
static uint32_t morph_roll(uint32_t x)
{
    uint32_t seed = morph_new_seed();
    morph_roll_seed(x, seed);
    morph.seed = (uint16_t)seed;
    return seed;
}

/* UNDO: end x's (0 A, 1 B) previous roll. 0 = nothing to go back to */
static int morph_undo_part(uint32_t x)
{
    morph_part_t *mp;
    x &= 1u;
    mp = morph_ready();
    if (mp->n[x] <= 1u)
        return 0;
    MORPH_LOCK();
    morph_ramp(mp, x);
    mp->top[x] = (uint8_t)((mp->top[x] + MORPH_HIST - 1u) % MORPH_HIST);
    mp->n[x]--;
    if (x) {
        mp->bstay = 0;
        if (EDITB_PINH == 1u)                            /* (the lean setting keeps one entry's marks: the earlier entries' are not known) */
            memset(mp->pin, 0, sizeof mp->pin);
    }
    if (mp->xv[x] > 1u)
        mp->xv[x]--;
    else
        memcpy(mp->hx[x][mp->top[x] % XH], mp->base + XW_BASE, NX);   /* (XH under 9: the roll's slots are gone from the ring: at the Original) */
    morph_build(mp);
    MORPH_UNLOCK();
    return 1;
}

static int morph_undo(uint32_t x)
{
    return morph_undo_part(x);
}
static void morph_set_fader(uint32_t f)                  /* the MORPH fader, 0..127 (CC 70 on the part's channel, MIDI_MAP_DEFAULTS.csv) */
{
    morph_part_t *mp = morph_ready();
    f = f > 127u ? 127u : f;
    if (f != 127u) {
        mp->bstay = 0;                                   /* (EDITABLE B: the next arrival at the B end starts a new stay) */
        mb_said = 0;
    }
    morph_prep(f);                                       /* (the blend now, not in the audio ISR; the fader moves with it) */
}
static void morph_set_amount(uint32_t a)                 /* AMOUNT 0..100 % */
{
    morph_ready()->aset = morph_ready()->amount = (uint8_t)(a > 100u ? 100u : a);
}
static void morph_set_cfg(uint32_t bit, uint32_t on)      /* v2: SMART (on = bit MC_WILD clear), ARP, PITCH */
{
    morph.cfg = (uint8_t)(on ? morph.cfg | bit : morph.cfg & ~bit);
}

/* ------------------------------------------------- the page, MIDI, the matrix (4b) --- */
/* The MORPH page (ui_input.c morph_knob), MIDI (midi_control.c midi_morph) and the matrix's MORPH source act through
 * these (the matrix reads the fader as t->mf, set by morph_begin before the part's block). MIDI arrives in the audio ISR (events_block): a roll is too
 * heavy for it and the actions take the lock, so the ISR only queues (morph_push) and the main loop runs the queue in
 * order (morph_pop, ui_input.c morph_poll). */
enum { MQ_FADER, MQ_AMOUNT, MQ_FREE2, MQ_ROLL, MQ_UNDO, MQ_SMART, MQ_ARP, MQ_PITCH };   /* (v2: no KEEP) */
#define MQ_N 16u
static uint32_t mq_buf[MQ_N];                            /* kind | value << 16 */
static volatile uint8_t mq_w, mq_r;                      /* (the ISR writes mq_w, the main loop mq_r) */
static volatile uint8_t mq_lost;                         /* actions dropped (the queue full) */

/* what the page shows of the morph without touching it (never used: AMOUNT's default, ends at the Original) */
static uint32_t morph_fader_of(void) { return mph.fader; }
static uint32_t morph_amount_of(void) { return mph.n[0] ? mph.amount : MORPH_AMOUNT_DEF; }
static uint32_t morph_seed_of(uint32_t e)  /* end e's seed, 0: no roll (the Original) */
{
    const morph_part_t *mp = &mph;
    return mp->n[0] ? mp->seed[e & 1u][mp->top[e & 1u]] : 0u;
}
static uint32_t morph_hist_of(uint32_t e)  /* end e's rolls UNDO can go back over */
{
    const morph_part_t *mp = &mph;
    return mp->n[e & 1u] > 1u ? mp->n[e & 1u] - 1u : 0u;
}

/* an action, main loop. MQ_ROLL / MQ_UNDO v: the end (0 A, 1 B); returns the seed (UNDO: 1 = some part
 * went back). MQ_FADER 0..127, MQ_AMOUNT 0..100 %,
 * MQ_SMART / MQ_ARP / MQ_PITCH 0 / 1 */
static uint32_t morph_do(uint32_t kind, uint32_t v)
{
    uint32_t r = 0, seed = 0;
    if (kind >= MQ_SMART) {
        morph_set_cfg(kind == MQ_SMART ? MC_WILD : kind == MQ_ARP ? MC_ARP : MC_PIT, kind == MQ_SMART ? !v : v);
        return 0;
    }
    if (kind == MQ_ROLL)
        seed = morph_new_seed();
    switch (kind) {
    case MQ_FADER:
        (void)morph_ready();
        v = v > 127u ? 127u : v;
        if (v != 127u) {
            mph.bstay = 0;                               /* (EDITABLE B: the next arrival at the B end starts a new stay) */
            mb_said = 0;
        }
        morph_prep(v);                                   /* (the blend now, not in the audio ISR; the fader moves with it) */
        break;
    case MQ_AMOUNT: morph_ready()->aset = morph_ready()->amount = (uint8_t)(v > 100u ? 100u : v); break;
    case MQ_ROLL: morph_roll_seed(v & 1u, seed); break;
    default: r |= (uint32_t)morph_undo_part(v); break;   /* MQ_UNDO */
    }
    if (kind == MQ_ROLL) {
        morph.seed = (uint16_t)seed;
        return seed;
    }
    return r;
}

/* audio ISR (MIDI): queue an action. A fader or AMOUNT right after the same one still waiting replaces its value
 * (a CC stream takes one slot) */
static void morph_push(uint32_t kind, uint32_t v)
{
    uint32_t w = mq_w, e = kind | v << 16;
    if (w != mq_r && (kind == MQ_FADER || kind == MQ_AMOUNT) && (mq_buf[(w - 1u) % MQ_N] & 0xFFFFu) == kind) {
        mq_buf[(w - 1u) % MQ_N] = e;                     /* (the main loop takes the queue with the ISR off) */
        return;
    }
    if ((uint8_t)(w - mq_r) >= MQ_N) {
        mq_lost = 1;
        return;
    }
    mq_buf[w % MQ_N] = e;
    mq_w = (uint8_t)(w + 1u);
}
/* main loop: the queued actions into q (at most MQ_N), in order; their number */
static uint32_t morph_pop(uint32_t *q)
{
    uint32_t n = 0;
    MORPH_LOCK();
    while (mq_r != mq_w && n < MQ_N) {
        q[n++] = mq_buf[mq_r % MQ_N];
        mq_r = (uint8_t)(mq_r + 1u);
    }
    MORPH_UNLOCK();
    return n;
}

/* ------------------------------------------------------------- persistence block --- */
#define MORPH_PACK_PART (8u + 2u * P_COUNT)
#define MORPH_PACK_SIZE (4u + MORPH_PACK_PART)
/* the morph as a project would keep it: 'M', version 1, TARGET, parts; per part FADER, AMOUNT, seed A, seed B (16 bit),
 * the chain depth of end A and of end B (ROLL CHAINED: rolls from the Original, 0..255; were 2 spare 0 bytes), end A, end B (absolute, P_COUNT bytes each,
 * P_* order). Returns its size */
static uint32_t morph_pack(uint8_t *b)
{
    uint32_t e;
    b[0] = 'M';
    b[1] = 1;
    b[2] = morph.target;
    b[3] = 1;
    {
        morph_part_t *mp = morph_ready();
        uint8_t *q = b + 4u;
        q[0] = mp->fader;
        q[1] = mp->amount;
        for (e = 0; e < 2u; e++) {
            q[2u + 2u * e] = (uint8_t)mp->seed[e][mp->top[e]];
            q[3u + 2u * e] = (uint8_t)(mp->seed[e][mp->top[e]] >> 8);
            memcpy(q + 8u + e * P_COUNT, morph_cur(mp, e), P_COUNT);
            q[6u + e] = mp->rdep[e][mp->top[e]];
        }
    }
    return MORPH_PACK_SIZE;
}
/* after the parts' sounds are loaded: the Original = each part's values, the ends as stored. 0 = not a morph block */
static int morph_unpack(const uint8_t *b, uint32_t n)
{
    uint32_t e;
    if (n < 4u || b[0] != 'M' || b[1] != 1u)
        return 0;
    if (b[3] == 0u)                                      /* (a block of no part: nothing to read) */
        return 1;
    if (n < 4u + MORPH_PACK_PART)
        return 0;
    /* b[2] TARGET: reserved (0.2.9: ALGORITHM's BOTH is not saved; morph_pack still writes it) */
    {
        morph_part_t *mp = morph_ready();
        const uint8_t *q = b + 4u;
        morph_rebase_part();
        MORPH_LOCK();
        mp->fader = q[0] > 127u ? 127u : q[0];
        mp->amount = q[1] > 100u ? 100u : q[1];
        for (e = 0; e < 2u; e++) {
            mp->top[e] = 0;                              /* (v2: the rebase rolled a B: back to one entry) */
            mp->n[e] = 1;
            mp->xv[e] = 1;
            memcpy(mp->hx[e][0], mp->base + XW_BASE, NX);   /* (the pack holds the ids: the slots at the Original) */
            mp->rcfg[e][0] = 0;
            mp->ramt[e][0] = mp->amount;
            mp->seed[e][0] = (uint16_t)(q[2u + 2u * e] | q[3u + 2u * e] << 8);
            mp->rdep[e][0] = q[6u + e] ? q[6u + e] : mp->seed[e][0] ? 1u : 0u;   /* (a block of before: 0, one roll) */
            memcpy(mp->h[e][0], q + 8u + e * P_COUNT, P_COUNT);
        }
        morph_build(mp);
        MORPH_UNLOCK();
    }
    return 1;
}
