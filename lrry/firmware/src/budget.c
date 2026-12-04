/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY NOTES budget (the API and the units: budget.h). The number of notes each part may play at
 * once, from what is switched on in the settings, so that every note the budget allows can sound together without the audio running out of
 *
 *   notes(part) = floor((limit - global - this part's stages) / this part's cost)
 *
 * plays as many (budget_solve). The worst case is taken over every way the shared voice pool can be split (a + b over NVOICE cannot all sound at once). That
 * makes the numbers depend on the settings only, not on the order of the calls, on what plays or on a half-solved other number, and switching an item on
 * can only lower them (an earlier version that gave the cheaper part the leftover notes raised one part's number when the other got dearer). A part that
 * is muted costs nothing. Never below 1 a part.
 * L/RRY 1.1 (HANDOFF_V2 item 90) THE TWO-CORE RULE (release_drafts/TWO_CORE_DESIGN.md 3.4): while core 1 plays a part (bd_two_now), each part has its own core and its number. The globals are counted on BOTH cores:
 * core 0 runs them after it has waited for core 1's part, so they are on core 1's path too. The moment core 1
 * pauses or stops, the one-core numbers (bnotes1, always worked out) are in force again (voice.c trk_nvoice reads them while bd_one_now is set by the runner, which fades
 * the notes above them at once: twocore_run.c).
 * The one-core rule: one core runs everything. Nothing here runs per sample: flash code, called when a setting changes
 * (budget_poll, once a UI frame) and by the tests; the note-on path (voice.c trk_nvoice) reads the numbers it left in bnotes.
 *
 * The cost table is ONE table, in host instructions a sample (the load bench's scale, tests/cpu_bench.c: 3281.25 = 100 % of a half); BD_U turns them into 1/100 % and
 * applies BUDGET_MARGIN. L/RRY 1.1 item 90 re-measured it on the 1.1 sources (2026-10-25):
 *   (cal)    tests/poly_calib.c: the cost of ONE MORE note (5 notes less 1 note, over 4), every sound cleaned of TWIN / SUB / matrix, the dearest one;
 *            the filter and TWIN rows are the dearest paired difference (the same sound with and without). The part's own work that runs once while it sounds is BD_PART_ON
 *            (before item 90 every voice paid it, and the TWIN rows were estimates: the old table read 1.2 to 1.4 x the measured note);
 *   (bench)  tests/cpu_bench.c on the same sources (inserts, SAT, EQ, DUCK, the buses, the master stages);
 *   (lin)    measured on Linux with valgrind in the bench's way (a slot, an LFO, the arp): only the ratios were used;
 *   (old)    the VOICE CAP's figures of 0.2.11 (voice.c VC_MORPH, VC_FADE).
 * The unit: the one-core bench B2 of 2026-10-18 on the owner's unit read 0.90 .. 1.08 x the same host model for every voice row (release_drafts/bench_results/
 * bench_B2_run1_core1off_2026-10-18.csv); BUDGET_MARGIN (1.15) stays. L/RRY 1.1 item 132 (owner): BUDGET_LIMIT 80 -> 90 % (both rules), the hand-over no longer charged; the
 * two-core runner's deadline (twocore_run.c tcr_deadline: part_fixed, part_cost, global_cost, i.e. BD_U with the margin) reads neither and is unchanged (tests/deadline_test.c).
 * L/RRY 1.1 item 137 (owner): BUDGET_MARGIN 1.15 -> 1.00 (the caps charge the measured cost) and BUDGET_LIMIT 88 -> 81 (model + 6 points of peak fits core 0 and core 1: budget.h); the runner's
 * deadline and wait limit read the _dl figures (BD_UDL, BUDGET_DL_MARGIN 1.15) and stay bit for bit (tests/deadline_test.c).
 * L/RRY 1.1 item 142 (owner-approved, HANDOFF_V2 items 139 / 140): a part's MORPH ends are charged as they SOUND (bd_end: morph_apply on the live values), not as stored, so an edit
 * after a load (TWIN OFF, 24 -> 12 dB) is no longer charged at both ends; BUDGET_LIMIT
 * 81 -> 84 with the runner's wait limit at true cost (twocore_run.c tcr_deadline, budget.h).
 * L/RRY 1.1 item 147 (owner): SAT is charged like the filters and the TWIN, from its played value at the morph's ends (live on, or on at either end as it sounds), not from the live value only;
 * the cap may differ for a patch whose SAT is on at End B only (tests/budget_test.c item 147 (f)). */

#include "budget.h"

#define BD_UM(i, m) ((((uint32_t)(i)) * 64u * (m) + 2099u) / 2100u)   /* host instructions a sample -> 1/100 % (3281.25 = 100 %), margin m (percent) applied, rounded up */
#define BD_U(i) BD_UM(i, BUDGET_MARGIN)                 /* the NOTES caps (item 137: margin 1.00) */
#define BD_UDL(i) BD_UM(i, BUDGET_DL_MARGIN)            /* the two-core runner's deadline and wait limit (item 137: the 1.15 they always had) */

/* ----------------------------------------------------------------- the table (host instructions a sample) --- */
/* one more note with the multimode filter bypassed (cal); the filter (MULTI) is added by the slope the part really has. BD_F12 holds the chain path too: with
 * CHAIN_ALL every note whose filter 1 runs goes through the voice chain (voice_chain.c), and the calibration measured them together */
#define BD_F12 89u              /* MULTI 12 dB a note, the chain path included (cal: the dearest paired difference, 83 .. 89) */
#define BD_F24 123u             /* .. 24 dB (cal: 115 .. 123) */
#define BD_PART_ON 64u          /* the part's own work while it sounds, once whatever the number of notes (cal: the first note's extra over the next ones, 39 .. 64) */
#define BD_MORPH 16u            /* the MORPH a voice (old: 0.5 %) */
#define BD_CYCLE 6u             /* COST-CAL item 116: a slot reading CYCLE 5.7 a voice (GOOD) */
/* the part's own stages */
#define BD_KTRK 1u              /* KEY TRK with the filter on: uf_test.c "under 1 instruction a sample" */
#define BD_MX_SLOT 20u /* budget-real2: measured the part's own work 1.5 us a slot (extra.csv 'A12 + 4 slots' fixed +5.8 us for 4); was 8 */ /* old:           (a matrix slot with SRC, DST and AMT set (lin: 7 a slot, 4 voices; the voice share is in the margin)) */
#define BD_LFO 0u /* budget-real2: measured 0 (extra.csv 'A12 + LFO1>CUT' equals 'A12 + VEL>CUT'); was 5 */ /* old:               (an LFO that a slot reads (lin: under 5; LFO 1 / LFO 2)) */
#define BD_ARP 303u /* budget-real2: measured +22 us a block (feat.csv 'ARP UP' fixed 126.1 against 104.1); was 18 */ /* old:              (the arp's own step work a part) */
/* the delay and the reverb run whenever SENDS is ON, the chorus only while some part sends to it) */

static const uint16_t BD_IDLE[2] = {317, 319};                                 /* COST-CAL item 116 (OK: one run spreads 21 %), rounded up */
static const uint16_t BD_BUS[2] = {238, 496};                                   /* nothing fed, HALL + DIGITAL (the power-on) */
static const uint16_t BD_CHO[2] = {305, 553};                                   /* + the chorus fed */
static const uint16_t BD_DLY[2][4] = {{295, 320, 365, 413}, {539, 537, 673, 712}};   /* DIGITAL PING-PONG RANDOM OCT UP, fed */
static const uint16_t BD_REV[2][6] = {{246, 272, 295, 289, 299, 312}, {463, 516, 535, 590, 555, 565}};   /* ROOM SPRING HALL SHIM(UP) RESO PLATE, fed */
static const uint16_t BD_SHD[2] = {386, 752};                                   /* SHIM PITCH DOWN */
static const uint16_t BD_SHM[2] = {390, 758};                                   /* SHIM PITCH UP + MOD 50 */
#define BD_SHDM 387u            /* SHIM PITCH DOWN + MOD 50, */
#define BD_REV_BYP 121u         /* the bus section  with the REVERB BYPASS on: HALL fed 294.9 less the 173.9 the bypass saved */
#define BD_WIDTH 39u
#define BD_BMONO 38u
#define BD_LR_WIDTH 46u         /* L/RRY 2026-11-12, MEASURED on the unit (bench 1112I, MASTER2: MULTI-filter saw, 12 keys, two cores, core 0 average): WIDTH 150 +1.4 points = 46 host instructions a sample */
#define BD_LR_WARM 73u          /* ANALOG WARMTH (2026-11-26, from DUELL 1.4; fx.c warm_stage): an ESTIMATE, DUELL's 60 scaled by L/RRY's measured BASS MONO (46 / 38): to be measured on the unit */
#define BD_LR_BMONO 46u         /* .. BASS MONO 200 Hz +1.4 points (bench 1112J, MASTER). COMP measured +1.6 (removed: core.h LRRY_COMP). Were the Mac rows at 71 % (0.9, 0.8): too low */
/* 2026-12-02 REFIT (owner 2026-12-02: "Let's refit them"), the effects as the unit MEASURED them (bench 1202Z and 1202F, LRRY-FXCOST: #16 TEST SAW, 1 and 4 keys, two cores,
 * each effect alone fed at 100, then all three; the CPU average against SENDS OFF; 1 point = 32.8 host instructions a sample):
 *   BD_LR_SENDS_ON  +12.1 points whenever SENDS is ON, fed or not (REVERB HALL and DELAY DIGITAL running, nothing sent: the stereo chorus, delay, reverb and the chain's right side run idle)
 *   BD_LR_REVF      the REVERB fed, over that: ROOM +1.3, HALL +0.9, PLATE +1.3 (a stored SPRING plays PLATE, SHIM and RESO play HALL: params.c rtype_run)
 *   BD_LR_DLYF      the DELAY fed: DIGITAL +0.9, PING-PONG +1.1 (a stored RANDOM or OCT UP plays PING-PONG: fx.c dly_mode_run)
 *   BD_LR_CHOF      the CHORUS fed: +0.8
 * All three fed measured +14.9 at 1 key and +15.0 at 4 keys (no change with the keys); the rows add up to 15.3 (the screen errs low). Was: the 2026-11-12 rows of the mono effects
 * (+3.7 idle, +4.6 HALL fed) plus the stereo estimates of the morning of 2026-12-02: 4.4 to 10.2 points charged where the unit spends 12.1 to 14.9 */
#define BD_LR_SENDS_ON 397u
/* .. of it, what the DELAY and the REVERB cost while they run with nothing in (2026-12-02, owner "Yes, fix it": they rest at MIX 0 or bypassed once their tail is
 * gone, fx.c dly_idle / rev_idle): ESTIMATES from the Mac (scratch timing of mix_sends, HALL and DIGITAL idle: the delay 23..25 % of SENDS ON's idle cost, the reverb
 * 68 %, the chain and the chorus the rest), given back a little short (20 % and 60 %) until the unit measures them */
#define BD_LR_DLY_IDLE 79u
#define BD_LR_REV_IDLE 238u
static const uint16_t BD_LR_REVF[6] = {43, 43, 30, 30, 30, 43};   /* ROOM SPRING HALL SHIM RESO PLATE, fed */
static const uint16_t BD_LR_DLYF[4] = {30, 36, 36, 36};           /* DIGITAL PING-PONG RANDOM OCT UP, fed */
#define BD_LR_CHOF 26u

/* ----------------------------------------------------------------- the parts --- */
typedef struct {                /* one part's items, host instructions a sample (the ablations of budget_reason zero one) */
    uint32_t eng, filt, ext;    /* a voice: the voice itself, the multimode filter's slope, the morph's extras */
    uint32_t misc;              /* fixed: the rest (KEY TRK, matrix, LFOs, arp) */
    uint32_t base;              /* fixed: the part's own work while it sounds (BD_PART_ON; no ablation removes it) */
    uint32_t cap;               /* the most notes it can have: NOTES_MAX, the pool */
    uint32_t on;                /* sounds at all (not muted) */
    uint32_t mxs;               /* 2026-11-23: the matrix slots in use (their peak spikes, BD_LR_MXPK) */
    uint32_t chpk;              /* 2026-12-02: the chord keys' extra peak (BD_LR_CHORDPK), two cores */
    uint32_t bst, bst0;         /* L/RRY: the note-on burst (PHASE62 section 10): extra peak a voice that has it, and once for the sound (host instructions a sample; 0 = none) */
} bd_part_t;
typedef struct { uint32_t idle, fx; bd_part_t p; } bd_t;   /* the global items too */

static uint32_t bd_slope(const int16_t *p)  /* filter A, the multimode filter: 0 bypassed, 1 12 dB, 2 24 dB */
{
    uint32_t i, mc = 0;
    for (i = 0; i < NMSLOT; i++)
        mc |= p[MSLOT_ID(i)] && p[MSLOT_DST(i)] == MD_CUT && p[MSLOT_AMT(i)];
    if (p[P_FREEA] >= (int16_t)UF_STEPS && p[P_FREEC] <= 0 && p[P_FREEB] <= 0 && !p[P_KTRK] &&   /* (item 90: the effective cut at the open end: no depth or route that moves the cut;
                                                                                    * 2026-11-26: and no RESONANCE, lrry_param.c fa_always: a resonant filter A runs at the open end too) */
        !p[P_LD_FLT] && !p[P_E2FLT] && !p[P_ED_FLT] && !p[P_L2FLT] && !mc)
        return 0;
    return p[P_FREED] == 2 ? 2u : 1u;
}
/* L/RRY 1.1 item 142 (HANDOFF_V2 item 140): end e (0 = A, 1 = B) of the part's MORPH as it SOUNDS: morph.c morph_apply on a copy of the live values with the fader at that end
 * and no ramp (= morph_effective_x). A continuous value is live + (end - Original); a choice the player changed (live != Original, not pinned at End B) stays the player's and is never
 * faded; a value End B holds by hand (pinned) is End B's. Before item 142 the budget read the ends' STORED values (morph_cur): a loaded patch edited to TWIN OFF / 12 dB was
 * still charged its Original's TWIN and 24 dB at both ends, which can never sound. q: EXT_P_LEN values */
static void bd_end(const track_t *t, const morph_part_t *mp, uint32_t e, int16_t *q)
{
    mxf_t xf;
    memcpy(q, t->p, EXT_P_LEN * sizeof q[0]);
    xf.on = 0;
    morph_apply(mp, q, e ? 32768 : 0, 0, &xf);          /* (at the ends nothing is cross-faded: xf is never written) */
}

/* ------------------------------------------------------------------------------------------------- L/RRY: the stereo voice's cost, FROM THE UNIT'S OWN MEASUREMENTS.
 * Every row below is in TENTHS OF A MICROSECOND of one 725 us block (BD_LR_T turns them into the table's host instructions a sample: 1 us a block = 4.526). THE ROWS COME FROM
 * PHASE62_VOICE_COST_REPORT.md (bench12, unit FM-1_901, 2026-11-01); update them there first, here second, each time speed work changes a cost:
 *   BD_LR_BASE      a plain SAW voice as the quick bench measures it, all-in (kernel 22 us + envelope, matrix, control, mix): the straight-line slope of the clean one-core tests of #16 TEST SAW,
 *                   bench_runs/quick/2026-11-01_bench12/results.csv, 1 to 12 keys: (500 - 146) / 11 = 32 us. (report section 8.2: voices 250 us at 12 keys)
 *   the extras      section 1 "Remaining per-voice cost (kernel bench, extra us per voice per block over a plain SAW)": SUPERSAW +56 (7 saws: 8 us a saw), LADDER +53, 24 dB +44 (the table uses
 *                   57: the dearer of this and the 24 dB row of the ticket of 2026-11-01, so the number errs low), filter MODE blend +37, SUB +27, second oscillator +8, dirt A+B +22 (11 each)
 *   checked against the quick bench's slopes (results.csv, one core, us a block a key): #06 WIDE PAD 121 (model 133), #14 STEREO TEST 43 (43), #07 COMB PLUCK 41 (41), #12 FULL STRESS about 270 (280)
 *   budget-real2: the former ESTIMATES (oscillator models, NOISE, RING, SUB, filter A 12 / 24 dB, filter B types, dirt types, modulation, matrix, LFO, arp) are now MEASURED, one core, isolated, see each row below
 *   (bench_runs/2026-11-02-B17). Pan routes (ramping pans) measured +0 (feat.csv 'PAN route LFO1'), SAT +0 (not run), CYCLE +0.4 us a voice (BD_CYCLE kept). NOT measured: filter A 24 dB with the MODE blend, the COMB note-on burst of a real sound.
 * L/RRY budget-real (owner: the counter shows the true maximum): the fixed work of a block is BD_LR_GLOBAL (below), measured; BD_LR_FIXED_PCT (71 %) scales only what is left of the old Mac rows (buses with
 * LRRY_FX_SENDS 1, COMP, WIDTH, BASS MONO, KEY SENSE: ESTIMATES). With the sends compiled out the measured saving is the 2.5 us of the sends stage (report section 8.2), so nothing else is taken off.
 * THE SHOWN NUMBER (budget_solve2): the largest k whose predicted PEAK (bd_lr_peak: average + steady peak J + the note-on burst) stays under the lowest measured first-miss peak less 2 points, one core and
 * two cores separately (LRRY_CP_LIM1, LRRY_CP_LIM). Misses follow the peak, not the average (PHASE62 section 10.2, 5). */
#define BD_LR_T(t10) (((t10) * 4526u + 5000u) / 10000u)  /* tenths of us a block -> host instructions a sample, rounded */
#define BD_LR_FIXED_PCT 71u
/* budget-real2: every row below that was an ESTIMATE is now MEASURED on the unit FM-1_901 (bench17, tag B17, one core, 1 / 4 / 8 keys, slope of the average load over the keys, TEST SAW base): bench_runs/2026-11-02-B17/feat.csv, runs 'O1 TRI' .. 'ARP UP'; and bench_runs/2026-11-02-B17/extra.csv ('A12 + ..'). PHASE62_VOICE_COST_REPORT.md section 11 has the table. */
static const uint16_t BD_LR_MODEL[8] = {0, 0, 4, 14, 31, 0 /* SUPER: below */, 61, 0};   /* SAW TRI SINE PULSE SYNC SUPER FM FOLD, over SAW: measured +0 (TRI -2.8 and FOLD -0.3 us, charged 0), +0.4, +1.4, +3.1, +6.1 us (feat.csv 'O1 TRI' 'O1 SINE' 'O1 PULSE' 'O1 SYNC' 'O1 FM' 'O1 FOLD') */
#define BD_LR_BASE 228u         /* 2026-11-23 refit (bench 1123, LRRY-VOICES one core, keys 1 / 4 / 8, the slope of the average; LRRY/working docs/reports/voice-count-bench_2026-11-23.md): 24.8 us a plain SAW voice with its LAYOUT step (2.0), so 22.8; was 283. Before: one plain SAW voice, all-in: 2026-11-12 measured 3.9 % = 28.3 us a voice (bench 1112H, LIGHT-FIT one core, keys 1 / 4 / 8, the slope of the average); was 320 (measured before the decode cache) */
#define BD_LR_OSC2 96u          /* 2026-11-23 refit (bench 1123, LRRY-VOICES one core, keys 1 / 4 / 8, the slope of the average; LRRY/working docs/reports/voice-count-bench_2026-11-23.md): +9.6 us; was 83. Before: a second oscillator rendered: measured +8.3 us SAW, +9.1 SINE (feat.csv 'O2 SAW', 'O2 SINE'; was 80 from the report) */
#define BD_LR_NOISE 53u         /* 2026-11-11: measured +5.3 us (2026-11-11 refit: bench 1111C, LRRY-COST one core, keys 1 / 4 / 8, the slope of the average over the clean keys only, scratch run cost/); was 72: measured +7.2 us (feat.csv 'NOISE'; was an estimate, 20) */
#define BD_LR_RING 64u          /* 2026-11-23 refit (bench 1123, LRRY-VOICES one core, keys 1 / 4 / 8, the slope of the average; LRRY/working docs/reports/voice-count-bench_2026-11-23.md): RING +16.0 us in all with O2 9.6, so 6.4; was 59. Before: 2026-11-11: RING +14.2 us in all with O2 (2026-11-11 refit: bench 1111C, LRRY-COST one core, keys 1 / 4 / 8, the slope of the average over the clean keys only, scratch run cost/), less BD_LR_OSC2 8.3 = 5.9; was 35: RING measured +11.8 us in all with O2 level 0 (feat.csv 'RING'), of which BD_LR_OSC2 83 is charged with it (o2 below), so 35 here; was an estimate, 140 */
#define BD_LR_FA12 244u         /* 2026-11-23 refit (bench 1123, LRRY-VOICES one core, keys 1 / 4 / 8, the slope of the average; LRRY/working docs/reports/voice-count-bench_2026-11-23.md): +24.4 us; was 183. Before: 2026-11-12: +18.3 us (bench 1112H, LIGHT-FIT one core: cut 50 6.43 % a voice against the open filter 3.90 %); was 176. 2026-11-11: +17.6 us (2026-11-11 refit: bench 1111C, LRRY-COST one core, keys 1 / 4 / 8, the slope of the average over the clean keys only, scratch run cost/); was 217: filter A 12 dB at pure LP (MODE 0): measured +21.7 us (feat.csv 'A 12dB LP'; was 370, the MODE blend row) */
#define BD_LR_FAMIX 30u         /* 2026-11-23 refit (bench 1123, LRRY-VOICES one core, keys 1 / 4 / 8, the slope of the average; LRRY/working docs/reports/voice-count-bench_2026-11-23.md): BAND-PASS 64 measured +2.1 us over pure LP, charged 3.0; was 110. Before: filter A with the MODE blend away from pure LP (BAND-PASS 64): measured +32.7 us against +21.7 (feat.csv 'A 12dB BP'); also charged at 24 dB (NOT measured there) */
#define BD_LR_FA24 405u         /* 2026-11-23 refit (bench 1123, LRRY-VOICES one core, keys 1 / 4 / 8, the slope of the average; LRRY/working docs/reports/voice-count-bench_2026-11-23.md): +40.5 us; was 350. Before: 2026-11-11: +35.0 us, keys 1 and 4 (8 keys engaged the overload guard) (2026-11-11 refit: bench 1111C, LRRY-COST one core, keys 1 / 4 / 8, the slope of the average over the clean keys only, scratch run cost/); was 428: filter A 24 dB at pure LP: measured +42.8 us (feat.csv 'A 24dB LP'; was 570) */
static const uint16_t BD_LR_FB_SVF[7] = {0, 140, 120, 150, 160, 0, 0};   /* 2026-11-23 check run (bench 1123C, LRRY-VOICES-FIT, one core): HP +38.9 us less filter A 24.4 = 14.5 (charged 15.0; was 27.4); LP 11.7 there (charged 14.0, kept). Before: 2026-11-23 cost run 2 (bench 1123B, LRRY-COST-2, one core, keys 1 / 4 / 8, the slope of the average): BP +35.7 us over the base, NOTCH +39.7, less filter A 24.4 = 11.3 and 15.3 (charged 12.0, 16.0; were 26.1, 27.1); HP not measured (the test was spoiled by hanging notes), kept. Before: 2026-11-23 refit (bench 1123, LRRY-VOICES one core, keys 1 / 4 / 8, the slope of the average; LRRY/working docs/reports/voice-count-bench_2026-11-23.md): TWIN LP +38.4 us over the base, less filter A 12 dB 24.4 = LP 14.0 (was 172); BP HP NOTCH not measured, kept. Before: 2026-11-11: LP +17.2 us (TWIN LP +34.8 over the base with filter A 12 dB +17.6 on, keys 1 and 4) (2026-11-11 refit: bench 1111C, LRRY-COST one core, keys 1 / 4 / 8, the slope of the average over the clean keys only, scratch run cost/); BP HP NOTCH not re-measured, kept. Was: filter B SVF by P_TWTYPE (1 LP, 2 BP, 3 HP, 4 NOTCH): measured +22.1, +26.1, +27.4, +27.1 us (feat.csv 'B LP' 'B BP' 'B HP' 'B NOTCH'; was 370 for all) */
#define BD_LR_FB_LAD 349u       /* 2026-11-23 refit (bench 1123, LRRY-VOICES one core, keys 1 / 4 / 8, the slope of the average; LRRY/working docs/reports/voice-count-bench_2026-11-23.md): TWIN LADDER +59.3 us less filter A 24.4 = 34.9; was 326. Before: 2026-11-11: +32.6 us (TWIN LADDER +50.2 over the base, less filter A 12 dB 17.6, keys 1 and 4) (2026-11-11 refit: bench 1111C, LRRY-COST one core, keys 1 / 4 / 8, the slope of the average over the clean keys only, scratch run cost/); was 506: filter B LADDER: measured +50.6 us (feat.csv 'B LADDER'; was 530) */
/* BASS GUARD (owner 2026-12-02, P_BGUARD; lrry_voice.c LK_BK): the makeup's one-pole, ESTIMATED from the Mac (a ladder, a COMB, a FOLD voice timed with it ON and OFF: +11 % of the ladder's
 * own time, about twice that on the COMB's sample loop, +12 % of FOLD's), scaled by the unit's measured costs below; NOT measured on the unit. Charged whenever the stage can make up (a LADDER, any COMB:
 * a matrix may swing its FEEDBACK negative), so the counter stays on the safe side */
#define BD_LR_BK_LAD 40u
#define BD_LR_BK_COMB 80u
#define BD_LR_BK_FOLD 30u
#define BD_LR_FB_COMB 259u      /* 2026-11-23 refit (bench 1123, LRRY-VOICES one core, keys 1 / 4 / 8, the slope of the average; LRRY/working docs/reports/voice-count-bench_2026-11-23.md): TWIN COMB +50.3 us less filter A 24.4 = 25.9 (measured before the COMB change of 0.1.0-test-2026-11-23-c); was 199. Before: filter B COMB: measured +19.9 us in steady state (feat.csv 'B COMB'; was 70, a fit). The note-on burst (BD_LR_BURST) is NOT re-measured: the isolated tests (extra.csv 'burst B COMB', window 0.05 to 0.4 s) show none on a sustained TEST SAW + COMB */
static const uint16_t BD_LR_DIRT[6] = {0, 160, 142, 233, 181, 202};   /* 2026-11-23 cost run 2 (bench 1123B, LRRY-COST-2, one core, keys 1 / 4 / 8, the slope of the average): FOLD +23.3 us (was 13.2), FUZZ +17.9 (kept 18.1); HARD not measured (spoiled test), kept. Before: 2026-11-23 refit (bench 1123, LRRY-VOICES one core, keys 1 / 4 / 8, the slope of the average; LRRY/working docs/reports/voice-count-bench_2026-11-23.md): SOFT +16.0, CRUSH +20.2 us (was 13.8, 17.2); HARD, FOLD, FUZZ not measured, raised by the same 16 %. Before: a dirt unit by type (1 SOFT, 2 HARD, 3 FOLD, 4 FUZZ, 5 CRUSH): measured +13.8, +12.2, +11.4, +15.6, +17.2 us, dirt A and B alike (feat.csv 'DIRT A ..', 'DIRT B SOFT', 'DIRT B CRUSH'; was 110 for all) */
#define BD_LR_MXV0 78u          /* 2026-11-23 cost run 2 (bench 1123B, LRRY-COST-2, one core, keys 1 / 4 / 8, the slope of the average): the matrix a voice, once when any slot is in use: 4 slots +12.7 us, 8 slots +17.6 us = 7.8 + 1.22 a slot */
#define BD_LR_SLOTV 12u         /* (with BD_LR_MXV0) was 32 (4 slots only). Before: 2026-11-23 refit (bench 1123, LRRY-VOICES one core, keys 1 / 4 / 8, the slope of the average; LRRY/working docs/reports/voice-count-bench_2026-11-23.md): 4 slots +12.7 us a voice (MATRIX4: 5.17 % a voice against 3.42), so 3.2 a slot; was 2. Before: a matrix slot, per voice: measured +0.9 us a voice for 4 slots (extra.csv 'A12 + 4 slots' against 'A12 + LFO1>CUT'..; the part's own work is BD_MX_SLOT) */
#define BD_LR_MS 20u
#define BD_LR_DRY 238u          /* DIRT DRY (owner 2026-11-25): a DIRT unit that runs with DRY above 0 (or a matrix route on its DRY), a voice: bench 1125 (LRRY-DRY, one core, TEST SAW + DIRT A SOFT,
                                 * keys 1 / 4 / 8, the slope of the average): DRY 50 % 6.51 % a voice against DRY 0 5.69 % = 0.82 % of the 2,902 us half = +23.8 us */
#define BD_LR_PAN 35u           /* 2026-11-23 refit: a pan off centre, a voice (bd_lrry_voice) */
#define BD_LR_SUB 92u           /* 2026-11-23 refit (bench 1123, LRRY-VOICES one core, keys 1 / 4 / 8, the slope of the average; LRRY/working docs/reports/voice-count-bench_2026-11-23.md): +9.2 us; was 67. Before: 2026-11-11: +6.7 us (2026-11-11 refit: bench 1111C, LRRY-COST one core, keys 1 / 4 / 8, the slope of the average over the clean keys only, scratch run cost/); was 106, SUB: measured +10.6 us (feat.csv 'SUB'; was 270, report +27) */
/* the split by voice. BD_LR_CTL: the control work of a voice that stays on core 0 when the voice's audio goes to core 1 (envelope, glide, pitch, matrix: lrry_voice_ctl), a constant, from the
 * two-core slopes of the quick bench (a key adds 22 us on TEST SAW, 27.6 on STEREO TEST, 60 on WIDE PAD: ctl + (voice - ctl) / 2, ctl 0 .. 12; 12 is used, the dearest).
 * BD_LR_HO0 / HO1: the hand-over a block, host instructions a sample (core 0 copies and hashes the 888-byte job context, core 1 hashes it again and clears and reads the accumulator), counted
 * from the code in L/RRY 4.3b (about 9 and 10 us); not measured on its own: the two-core fixed figure above holds it */
#ifndef BD_LR_CTL
#define BD_LR_CTL 85u           /* tenths of us a block. L/RRY budget-real: DERIVED from the two-core rows of #16 TEST SAW (bench_runs/2026-11-01-NOLIM1/runs.csv, cores 2, keys 1 to 12, 8 rows: least squares on the
                                 * critical-path model below, c 32 us, fixed 111.5 us: ctl 7.1 us, HO0 42.4 us, HO1 1.6 us, largest error 0.14 points); was 12 us (a guess: "0 .. 12") */
#endif
#ifndef BD_LR_HO0
#define BD_LR_HO0 235u          /* core 0's two-core overhead a block, host instructions a sample (42.4 us; same derivation. It is the whole hand-over AND the split's fixed work: 10 to 11 keys of #16 step by 4.4 points
                                 * on the odd key, 1.2 on the even one, the first pair costs 49 us against 32 for a lone key). Was 40 (8.8 us, counted from the code, not measured) */
#endif
#define BD_LR_HO1 5u            /* core 1's head of its job (1.6 us, same derivation; was 45 = 10 us, counted from the code) */
#define BD_LR_GLOBAL 1048u      /* tenths of us a block: the idle mix that always runs, WITHOUT the part's own fixed work (that is bd_part's base, misc ...). Measured fixed work of one block with a plain SAW:
                                 * 114 us (#16 TEST SAW one key: bench_runs/quick/2026-11-01_bench12/results.csv Q16_1C_N01 146 us less the voice 32; the intercept of the runs.csv one-core line of #16 is 113 us;
                                 * report section 8.2 stage timers, one key: 108 us without the voice and without the sends) less 2.5 us for the sends stage (report section 8.2), which LRRY_FX_SENDS 0 compiles out =
                                 * 111.5 us, less the model's own fixed work of #16 (17.0 us: budget_solve's F) = 94.5 us. The old figure was 49.7 us (317 host instructions at 71 %), 62 us too low */
#ifndef BD_LR_BURST
#define BD_LR_BURST 0u        /* 2026-11-23: 0, the COMB burst is not seen on this firmware (TWIN COMB clean to 10 keys, 12 at the line; two runs). Was 215. tenths of us: the note-on burst of a COMB voice (filter B COMB), extra PEAK over the average in the first 0.5 s, per voice on the core that plays it: runs.csv #07 COMB PLUCK, peak less
                                 * average less the steady peak, least squares over both modes (one core 1..9 keys: 3.16 points = 22.9 us, two cores 1..12 keys, core 0's voices: 2.91 points = 21.1 us; joint 2.96 points =
                                 * 21.5 us). Report 8.1 gives 69 us against 41 (+28) from the 12-key one-core run */
#endif
#ifndef BD_LR_BURST0
#define BD_LR_BURST0 0u       /* 2026-11-23: 0 (as BD_LR_BURST). Was 246. tenths of us: the same fit's constant, once for a sound that has a COMB voice (3.4 points = 24.6 us; one core 1.6, two cores 4.1) */
#endif
#define BD_LR_J1 710u           /* 1/100 %: the steady peak over the average, ONE core: mean of peak less average of the clean runs of #16 / #14 / #06 with 2 or more keys (25 rows, runs.csv): 3.77 points, 2.1 .. 5.1 */
#ifndef BD_LR_IMB
#define BD_LR_IMB 0u           /* (fit: 0) percent of a voice's audio: what the two-core split leaves unbalanced (2026-11-23 fit) */
#endif
#ifndef BD_LR_MXPK0
#define BD_LR_MXPK0 300u
#endif
#ifndef BD_LR_MXPK
#define BD_LR_MXPK 60u          /* 2026-11-23 fit: 0.6 points a voice when the matrix is in use (MATRIX4 and MATRIX8 spike alike, not by slot); 1/100 %: the matrix's peak spikes, a voice and a slot (2026-11-23: MATRIX4, two cores, peak over average 12 to 27 points from 2 to 12 keys against 6 without the matrix) */
#endif
#ifndef BD_LR_KX
#define BD_LR_KX 400u           /* 1/100 %: each note past the third (2026-12-02 refit, owner "Let's refit them"; bench 1202Z, LRRY-KEYS: three light KEYS patches, 4 to 8 keys, MORPH and six
                                 * knobs turning, limit on). Light voices let the counter offer 6 or 7 notes, and there the unit peaked 5 to 14 points over this model (the average was right):
                                 * every note sounding and moving at once adds peak the model's steady terms (BD_LR_J2, BD_LR_MXPK) do not hold. With the effects at their measured cost (above)
                                 * the model was 4 to 6 points short at 6 and 7 notes; with the gate at 95 % (LRRY_CP_TOP) 4 points a note past the third gives the counts that played clean (ROYAL LEECH 5, PAGAN CREED 5,
                                 * GILT MOLAR 6; #84 QUOTA 4, its 5 missed halves; GILT MOLAR's 7 peaked at 88.6 to 90.3). Up to 3 notes it adds nothing: the heavy patches (2 to 4 notes) are held by
                                 * the gate alone. Measured to 7 notes only: past the seventh it stays at 16 points (not measured there).
                                 * Two cores only (where it was measured): the one-core numbers (core 1 paused, and the Force) keep their own fit */
#endif
#ifndef BD_LR_CHORDPK
#define BD_LR_CHORDPK 250u      /* 1/100 %: CHORD keys on (one key plays a chord; 2026-12-02 refit, bench 1202T, limit on): with more keys held than notes, every key steals voices for a
                                 * whole chord at once. #97 WATCHTOWER (DIA7) 3 notes missed a half at 89.4 % predicted, where plain patches played clean up to 91.4; #11 ONE WITNESS (MIN7)
                                 * 3 notes played clean at 88.2 (bench 1202S). 2.5 points keeps both on what they played. One case each way: thin, to be checked with more chord patches */
#endif
#ifndef BD_LR_J2
#define BD_LR_J2 400u           /* 2026-11-23 fit (181 two-core tests, bench 1123, 1123B, 1123C; checked on 1123C): 4.0 with the smooth two-core rule; was 820. .. two cores (29 rows, runs.csv): 5.36 points, 4.4 .. 6.5 */
#endif
#define BD_LR_FBMOD 5u          /* filter B's modulation (KEY TRK 2, ENV 2, LFO 1, LFO 2, a matrix route): measured +0.5 us, +0.6 for the route (feat.csv 'B LP + mod ENV2+LFO1', 'B LP + route CUT2'; was 20) */
static uint32_t bd_lr_osc(const int16_t *x, uint32_t o)   /* oscillator o (0, 1): its model's cost over a SAW */
{
    uint32_t m = (uint32_t)clamp(x[o ? X_O2MODEL : X_O1MODEL], 0, 7), n;
    if (m != 5u)
        return BD_LR_MODEL[m];
    n = 1u + (((uint32_t)clamp(x[(o ? X_O2P2 : X_O1P2)], 0, 127) * 6u + 63u) / 127u);
    return 76u * n - 20u;                               /* SUPER: 2026-11-23 refit (bench 1123, LRRY-VOICES one core, keys 1 / 4 / 8, the slope of the average; LRRY/working docs/reports/voice-count-bench_2026-11-23.md): +28.4 us at the test's 4 saws, 76 a saw less 20 (was 85). Before: measured 3 saws +23.5 us, 7 saws +56.8 (feat.csv 'O1 SUPER3', 'O1 SUPER7'): 85 a saw less 20 (was 90 a saw less 70) */
}
/* one voice of the part from its values p (the live ones: the L/RRY has no MORPH tags yet, ext.h); sl: filter A's slope as bd_slope has it (0 not run, 1 12 dB, 2 24 dB) */
static uint32_t bd_lrry_voice(const int16_t *p, uint32_t sl)
{
    uint32_t bd_dry_a, bd_dry_b;
    const int16_t *x = &p[XW_BASE];
    uint32_t c = BD_LR_BASE, o2 = x[X_O2LVL] > 0 || x[X_RGLVL] > 0, ty = (uint32_t)clamp(p[P_TWTYPE], 0, 6), i;
    c += bd_lr_osc(x, 0);
    if (o2)
        c += BD_LR_OSC2 + bd_lr_osc(x, 1);
    c += x[X_NZLVL] > 0 ? BD_LR_NOISE : 0u;
    c += x[X_RGLVL] > 0 ? BD_LR_RING : 0u;
    c += sl == 2u ? BD_LR_FA24 : sl ? BD_LR_FA12 : 0u;
    c += sl && p[P_FREEC] != 0 ? BD_LR_FAMIX : 0u;
    if (ty) {
        c += ty == 5u ? BD_LR_FB_LAD : ty == 6u ? BD_LR_FB_COMB : BD_LR_FB_SVF[ty];
        c += p[P_BGUARD] && ty == 5u ? BD_LR_BK_LAD : p[P_BGUARD] && ty == 6u ? BD_LR_BK_COMB : 0u;   /* BASS GUARD's makeup */
        if (x[X_KTRK2] || x[X_ENV2] || x[X_LFO1] || x[X_LFO2])
            c += BD_LR_FBMOD;
        for (i = 0; i < NMSLOT; i++)
            if (p[MSLOT_ID(i)] && p[MSLOT_DST(i)] == MD_CUT2 && p[MSLOT_AMT(i)]) {
                c += BD_LR_FBMOD;
                break;
            }
    }
    c += BD_LR_DIRT[clamp(x[X_DATYPE], 0, 5)];
    c += p[P_BGUARD] && x[X_DATYPE] == 3 ? BD_LR_BK_FOLD : 0u;   /* (BASS GUARD on FOLD) */
    {   /* DIRT A / B DRY (owner 2026-11-25): the clean input kept and added back, when DRY is above 0 or the matrix moves it */
        uint32_t ra = 0, rb = 0;
        for (i = 0; i < NMSLOT; i++)
            if (p[MSLOT_ID(i)] && p[MSLOT_AMT(i)]) {
                ra |= p[MSLOT_DST(i)] == MD_DADRY;
                rb |= p[MSLOT_DST(i)] == MD_DBDRY;
            }
        bd_dry_a = x[X_DATYPE] && (p[P_DADRY] > 0 || ra);
        bd_dry_b = x[X_DBTYPE] && (p[P_DBDRY] > 0 || rb);
    }
    c += bd_dry_a ? BD_LR_DRY : 0u;
    {   /* DIRT B (2026-11-23 refit): lrry_voice.c runs a DIRT unit only on a buffer that holds something. In DRIVE IN, CROSS, LANES and 3>FLT DIRT B sits on bus B, which is silent when filter B
         * is off and no source reaches it (every sounding source's BAL + BLEND at -63 or lower, no matrix slot on BLEND); then it costs nothing. In the other layouts it is always charged */
        uint32_t ly = (uint32_t)clamp(x[X_ROUTE], 0, 8), bq = 0;
        static const uint8_t lvl[4] = {X_O1LVL, X_O2LVL, X_NZLVL, X_RGLVL}, bal[4] = {X_O1BAL, X_O2BAL, X_NZBAL, X_RGBAL};
        (void)lvl; (void)bal;
        if (ty == 0u && (ly == 0u || ly == 2u || ly == 3u || ly == 7u))
            bq = 0;                                     /* (MEASURED 2026-11-23: DIRT A + B in DRIVE IN with filter B off, the sources at BAL 0, cost exactly what DIRT A alone did, one core and two cores, two runs) */
        else
            bq = 1;
        c += bq ? BD_LR_DIRT[clamp(x[X_DBTYPE], 0, 5)] : 0u;
        c += bq && p[P_BGUARD] && x[X_DBTYPE] == 3 ? BD_LR_BK_FOLD : 0u;   /* (BASS GUARD on FOLD) */
        c += bq && bd_dry_b ? BD_LR_DRY : 0u;           /* (its DRY: only where DIRT B runs) */
    }
    {   /* the pans (2026-11-23 refit: STEREO PAN, four pans off centre on filter A, filter B, DIRT A and OSC 1, measured 14 us a voice over its stages' rows): 3.5 us for each pan
         * off centre on a source or stage that runs */
        uint32_t np = (x[X_O1PAN] != 0) + (o2 && x[X_O2PAN] != 0) + (x[X_NZLVL] > 0 && x[X_NZPAN] != 0) + (x[X_RGLVL] > 0 && x[X_RGPAN] != 0) + (x[X_SUBLVL] > 0 && x[X_SUBPAN] != 0) +
                      (sl && x[X_FAPAN] != 0) + (ty && x[X_FBPAN] != 0) + (x[X_DATYPE] > 0 && x[X_DAPAN] != 0) + (x[X_DBTYPE] > 0 && x[X_DBPAN] != 0);
        c += np * BD_LR_PAN;
    }
    {
        uint32_t ns = 0;
        for (i = 0; i < NMSLOT; i++)
            ns += p[MSLOT_ID(i)] && p[MSLOT_DST(i)] && p[MSLOT_AMT(i)];
        c += ns ? BD_LR_MXV0 + ns * BD_LR_SLOTV : 0u;
    }
    c += x[X_SUBLVL] > 0 ? BD_LR_SUB : 0u;
    {   /* the LAYOUT (X_ROUTE, 2026-11-22): the step list of lrry_voice.c, plus the lane copies and sums of 3+1, 3>FLT and FOUR. ESTIMATED from the Mac render (8 notes: +3 to +7 %
         * a voice), not measured on the unit: refit after the next unit run */
        static const uint8_t BD_LR_LAYOUT[9] = {20, 0, 20, 20, 0, 0, 100, 120, 160};   /* tenths of us a voice. 2026-11-23 refit (bench 1123, LRRY-VOICES one core, keys 1 / 4 / 8, the slope of the average; LRRY/working docs/reports/voice-count-bench_2026-11-23.md), the same voice in every LAYOUT against DRIVE IN: SANDWICH -4.6, CROSS 0, LANES 0, FLT>DIRT -2.6, CHAIN -4.6, 3+1 +8.2, 3>FLT +9.9, FOUR +13.7 us (charged never below 0); was {20, 20, 20, 20, 20, 20, 30, 30, 40}, an estimate */
        c += BD_LR_LAYOUT[clamp(x[X_ROUTE], 0, 8)];
    }
    return BD_LR_T(c);
}
static void bd_part(const track_t *t, bd_part_t *r)
{
    const int16_t *p = t->p;
    uint32_t i, sl, lf = 0;
    memset(r, 0, sizeof *r);
    r->cap = NOTES_MAX;
    r->cap = r->cap < NVOICE ? r->cap : NVOICE;
    if (p[P_VOICE] == V_MONO || p[P_VOICE] == V_LEGATO)
        r->cap = 1;                                     /* MONO and LEGATO play one voice (measured: #28, #11, #03 mono, no miss to 12 keys on either core mode) */
    if (p[P_MUTE])
        return;                                         /* a muted part costs nothing */
    r->on = 1;
    sl = bd_slope(p);
    if (mph.nid && !morph_stale(t, &mph)) {   /* the MORPH on this part: each end as morph.c morph_apply plays it (item 142) */
        const morph_part_t *mp = &mph;
        int16_t q[EXT_P_LEN], d0 = 0;                   /* (one end at a time: End A's slope and SLOPE are kept for the comparison with End B) */
        uint32_t s0 = 0, s1, k;
        for (k = 0; k < 2u; k++) {
            const int16_t *v = q;
            if (!k && !memcmp(morph_cur(mp, 0), mp->base, P_COUNT) && !memcmp(morph_curx(mp, 0), mp->base + XW_BASE, NX))
                v = p;                                  /* End A is the Original (every load; a ROLL of B only): at the A end morph_apply gives the live values back (each kind at w 0 with A = the
                                                         * Original; only its range clamp could differ, for a live value already out of range). One blend less: tcr_deadline runs this at block 0 */
            else
                bd_end(t, mp, k, q);
            s1 = bd_slope(v);
            if (!k)
                s0 = s1, d0 = v[P_FREED];
        }
        sl = s0 > sl ? s0 : sl;
        sl = s1 > sl ? s1 : sl;
        if (s0 && s1 && d0 != q[P_FREED])
            sl = 2;                                     /* (the slopes cross-fade: both stages run) */
        r->ext += BD_MORPH;
    }
    r->filt = sl == 2u ? BD_F24 : sl ? BD_F12 : 0;
    r->misc = sl && p[P_KTRK] ? BD_KTRK : 0;
    for (i = 0; i < NMSLOT; i++) {
        const int16_t q[3] = {p[MSLOT_ID(i)], p[MSLOT_DST(i)], p[MSLOT_AMT(i)]};   /* (2026-12-01: slot 12's ids are not in a row) */
        if (q[0] && q[1] && q[2]) {
            r->misc += BD_MX_SLOT;
            r->mxs++;
            lf |= (q[0] == MS_LFO ? 1u : 0u) | (q[0] == MS_LFO2 ? 2u : 0u);
        }
    }
    r->misc += ((lf & 1u) + (lf >> 1)) * BD_LFO;
    r->misc += arp_mode(t) ? BD_ARP : 0;                /* (item 125: the arp as it plays now: MODULES' ARP OFF costs nothing; was p[P_AMODE]) */
    r->base = BD_PART_ON;
    /* L/RRY 4.3a: the stereo voice is the one source; the part's effects (SAT, INSERT, EQ, DUCK: OFF, not run) are not charged. CYCLE is */
    r->eng = bd_lrry_voice(p, bd_slope(p));
    r->filt = 0;
    r->ext = mph.nid ? BD_MORPH : 0u;
    r->chpk = p[P_CHRD] ? BD_LR_CHORDPK : 0u;
    r->bst = clamp(p[P_TWTYPE], 0, 6) == 6 ? BD_LR_T(BD_LR_BURST) : 0u;   /* COMB on filter B: the note-on burst (BD_LR_BURST) */
    r->bst0 = clamp(p[P_TWTYPE], 0, 6) == 6 ? BD_LR_T(BD_LR_BURST0) : 0u;
    for (i = 0; i < NMSLOT; i++)
        if (p[MSLOT_ID(i)] == MS_CYCLE && p[MSLOT_DST(i)] && p[MSLOT_AMT(i)]) {
            r->ext += BD_CYCLE;
            break;
        }
}

static uint32_t part_cost(const track_t *t)
{
    bd_part_t r;
    bd_part(t, &r);
    return BD_U(r.eng + r.filt + r.ext);
}
static uint32_t part_fixed(const track_t *t)
{
    bd_part_t r;
    bd_part(t, &r);
    return BD_U(r.misc + r.base);
}
static void part_dl(const track_t *t, uint32_t *fixed, uint32_t *voice)   /* item 137: the deadline's figures, BUDGET_DL_MARGIN (= part_fixed / part_cost of before item 137 bit for bit);
                                                         * item 142: both from ONE bd_part */
{
    bd_part_t r;
    bd_part(t, &r);
    *fixed = BD_UDL(r.misc + r.base);
    *voice = BD_UDL(r.eng + r.filt + r.ext);
}

/* ----------------------------------------------------------------- the globals --- */
static uint8_t bd_lr_sends;     /* (L/RRY: the send effects run and a part sends to one of them: budget_solve2's LRRY_FXCAP) */
static void bd_global(uint32_t *idle, uint32_t *fx)     /* host instructions a sample: the idle mix, and what the sends and the master stages add */
{
    uint32_t m = 0u /* (L/RRY: always the STEREO column) */, dm = dly_mode_run(), rt = rtype_run(song.g[G_RTYPE]), cho = 0, dly = 0, rev = 0;
    int32_t t = 0, lrb = 0;
    *idle = BD_IDLE[m];
    uint32_t drun = !(dly_idle && (trk.p[P_DLY] == 0 || (byp_sh & BYS_DLY))),   /* (only a rest the player set, MIX 0 or BYPASS: a rest in silence while the MIX is up */
             rrun = !(rev_resting() && (trk.p[P_REV] == 0 || (byp_sh & BYS_REV)));   /* wakes with the next note, so it is not given back) */   /* (owner 2026-12-02: a delay or reverb at MIX 0 or bypassed stops once its tail is gone: fx.c dly_idle, rev_idle, fx_bus.c rev_byp) */
    cho |= !trk.p[P_MUTE] && trk.p[P_CHOR] != 0 && !(byp_sh & BYS_CHO), dly |= !trk.p[P_MUTE] && trk.p[P_DLY] != 0 && drun, rev |= !trk.p[P_MUTE] && trk.p[P_REV] != 0 && rrun;
    bd_lr_sends = LRRY_FX_SENDS && !(mods_off & MODS_SENDS) && (cho | dly | rev);
    if (LRRY_FX_SENDS && !(mods_off & MODS_SENDS)) {   /* (core.h LRRY_FX_SENDS 0: no buses compiled in, nothing charged: the idle mix and the master stages below only) */                     /* (SENDS OFF: the buses do not run) */
        {   /* (L/RRY: the unit's measured rows of 2026-12-02, BD_LR_SENDS_ON above; the Mac rows are not used). SENDS ON's idle cost split by what runs (owner 2026-12-02:
             * "if I bypass the fx or put the mix on 0 ... the voice number doesn't grow"): the delay's and the reverb's shares come off while they rest */
            lrb = (int32_t)BD_LR_SENDS_ON - (drun ? 0 : (int32_t)BD_LR_DLY_IDLE) - (rrun ? 0 : (int32_t)BD_LR_REV_IDLE) +
                  (rev ? (int32_t)BD_LR_REVF[rt] : 0) + (dly ? (int32_t)BD_LR_DLYF[dm] : 0) + (cho ? (int32_t)BD_LR_CHOF : 0);
            t = 0;
        }
    }
    if (!m) {                                           /* the master stages */
        t += wd_sel != 100u && !(byp_sh & BYS_MST) ? (int32_t)BD_WIDTH : 0;
        t += bm_sel && !(byp_sh & BYS_MST) ? (int32_t)BD_BMONO : 0;
    }
#if LRRY_VELO
    t += sense_running() ? 57 : 0;                      /* KEY SENSE (after Velo's method; est.: the key scan is not on the CPU bar): a fixed core-0 load of 2 % after the margin, 57 host instructions a sample, not measured */
#endif
    *idle = BD_LR_T(BD_LR_GLOBAL);                      /* the unit's measured fixed work a block (BD_LR_GLOBAL: 94.5 us + the part's 17.0 = 111.5 us with the sends compiled out; the old Mac idle row is not used) */
    t = (t * (int32_t)BD_LR_FIXED_PCT + 50) / 100 + lrb;   /* (lrb: the buses, measured, already in host instructions) */
    if (!m)                                             /* (2026-11-12: WIDTH and BASS MONO at their unit measurement, in place of the Mac rows at 71 %; COMP only when LRRY_COMP builds it back) */
        t += (wd_sel != 100u && !(byp_sh & BYS_MST) ? (int32_t)BD_LR_WIDTH - ((int32_t)BD_WIDTH * (int32_t)BD_LR_FIXED_PCT + 50) / 100 : 0) +
             (bm_sel && !(byp_sh & BYS_MST) ? (int32_t)BD_LR_BMONO - ((int32_t)BD_BMONO * (int32_t)BD_LR_FIXED_PCT + 50) / 100 : 0) +
             (aw_sel ? (int32_t)BD_LR_WARM : 0);   /* (2026-12-04: the STEREO bypass no longer stops ANALOG WARMTH) */       /* what is left of t: the buses (only with LRRY_FX_SENDS 1) and COMP / WIDTH / BASS MONO / KEY SENSE, the old Mac rows at 71 %: ESTIMATES, not measured on the unit */
    *fx = (uint32_t)t;
}
static uint32_t global_cost(void)
{
    uint32_t i, f;
    bd_global(&i, &f);
    return BD_U(i + f);
}
static uint32_t global_cost_dl(void)
{
    uint32_t i, f;
    bd_global(&i, &f);
    return BD_UDL(i + f);
}

/* ----------------------------------------------------------------- the pair --- */
static void bd_build(bd_t *b)
{
    bd_global(&b->idle, &b->fx);
    b->p = (bd_part_t){0};
    bd_part(&trk, &b->p);
}
/* L/RRY 4.9 (owner, lrry-0.1.0-test1: two voices shown, the second held note cut after a second or two), reworked by budget-real (owner: "show the maximum": the counter is the TRUE MAXIMUM of voices the unit
 * plays without a missed half, one core and two cores). Fitted to PHASE62_VOICE_COST_REPORT.md section 10 and bench_runs/2026-11-01-NOLIM1/runs.csv (the load of a 725 us block, average and peak, missed halves).
 * What the data say: misses follow the PEAK load, not the average (clean runs peaked at 83.1 % or less, first misses at 87.1 % or more on one core, 83.1 % on two cores).
 *   average   two cores  A(k) = G + F + min(k x c, HO0 + k x cc + max(n0 x a, HO1 + n1 x a))     n1 = floor(k / 2) voices on core 1, n0 = k - n1 (core 0 waits for core 1: its half is the critical path); k = 1: one core's rule
 *             (cores-balance: the runner splits only when the split costs less than one core, voice.c lrry_cost: the min. Cheap voices stay on core 0 up to 3 plain SAW voices; from 4 on, and always for a typical
 *             128 voice, the split is the smaller term, so the counter's numbers at the limit are those of the formula as before. The shares: balanced by cost, floor(k / 2) of equal voices on core 1)
 *             one core   A(k) = G + F + k x c
 *   peak      P(k) = A(k) + J + (the sound has a COMB voice ? BURST0 + BURST x (voices the core plays: k on one core, n0 on two) : 0)
 * G the globals (BD_LR_GLOBAL), F the part's fixed work, c a voice (bd_lrry_voice: the measured feature rows, tenths of us, BD_LR_T), cc its control share (BD_LR_CTL, core 0's before the post), a = c - cc its audio;
 * c, cc, a, HO0, HO1 and the burst taken at the unit's dev (bd_dev_pct, 1.00 until the measured voice says dearer). J = LRRY_J1 / LRRY_J2 (BD_LR_J1, BD_LR_J2: the steady peak over the average).
 * THE GATE: the shown number is the largest k (never below 1: one note always plays) with
 *   one core   P(k) <= LRRY_CP_LIM1 = 85.1 %   = the lowest first-miss peak of one core in runs.csv (87.1 %: #07 COMB PLUCK 8 keys, first sweep, 3 missed halves) less LRRY_MARGIN
 *   two cores  P(k) <= LRRY_CP_LIM  = 81.1 %   = the lowest first-miss peak of two cores in runs.csv (83.1 %: #07 COMB PLUCK 12 keys, repeat 2, 1 missed half) less LRRY_MARGIN
 * LRRY_MARGIN = 2 points: the report (section 10.2, 2) says the average repeats within 0.1 point and the PEAK varies by up to 2 points between repeats of the same step (#07 one core 8 keys: 87.1, 89.8, 88.1,
 * of which two missed and one was clean); nothing else is added, so the counter is as high as the data allow. Not yet verified on the unit with the 128 sounds */
/* cores-pipeline (LRRY_PIPELINE, twocore_run.c): the two cores work side by side the whole block, so the two-core model changes (the rule value TWO = 2 in bd_lr_peak / budget_solve2 / bd_measure; 1 is the plain
 * runner above, kept for LRRY_PIPELINE 0 and compared by tests/lrry_budget_test.c, which compiles both with BD_BOTH_MODELS):
 *   core 0 a block   W0 = G + F + HO0 + k x cc + n0 x a      (the idle mix and the part's fixed work, the hand-over, every voice's control, its own voices' audio: the mix, master and DAC write of the block
 *                                                             before run here while core 1 renders this block's voices, and the control of the next block follows)
 *   core 1 a block   W1 = HO1 + n1 x a
 *   the block        max(W0, W1)      (the longer core is the cycle; there is no wait inside it: core 1's job runs through core 0's mix, master and DAC write and the control of the next block, the chooser,
 *                                      voice.c lrry_split_choose, takes n1 as large as balances them, at most LRRY_C1_MAX)
 *   the runner splits only when that is below one core (G + F + k x c); k = 1: one core's rule. The peak adds J2 and the COMB burst as before. Not refitted to single patches: the rows are those of the plain model.
 * Predicted voices (this model, NOT measured on the unit): c = 165 us 5 (plain 4), c = 124 us 6 (plain 5), c = 91 us 9 (plain 8); eight voices fit up to c = 116 us (plain: 91) (tests/lrry_budget_test.c 5) */
#if !defined(BD_BOTH_MODELS)
#define BD_BOTH_MODELS 0
#endif
#define BD_PIPE_CODE (LRRY_PIPELINE || BD_BOTH_MODELS)
#if LRRY_PIPELINE
#define BD_TWO_NOW() (bd_two_now() ? 2u : 0u)            /* the rule the runner is in: 2 = two cores, pipelined */
#else
#define BD_TWO_NOW() bd_two_now()                       /* (the plain build: as it was, byte for byte) */
#endif
#define LRRY_DEV_PCT 100u       /* the rows are the unit's own measurement (PHASE62_VOICE_COST_REPORT.md), so no extra margin (was 125 on the old Mac estimate); a unit dearer than the rows still raises it (bd_measure) */
#define LRRY_MARGIN 500u        /* 1/100 %: 5 points. 2026-11-13 (owner: the users "can go to the wildest fucking settings and it still should work"): was 2 points, taken from the spread of
                                 * the runs that fitted the gates. Two runs of the same eleven tests on the same build (bench 1113C and 1113D) moved a peak by up to 2.9 points (#047 MOLTEN PAD 83.0 then
                                 * 85.9), which is more than the margin covered, and a voice is shed from about 84 % up: MOLTEN PAD and SAW BASS shed in the run where they crossed it and stayed clean in the
                                 * other. 5 points covers that spread and keeps the heaviest patches' measured peak under 84 % */
#ifndef LRRY_CP_TOP
#define LRRY_CP_TOP 9650u       /* 2026-12-02 refit (owner "Let's refit them"): 96.5 % less the margin = 91.5 % (was 90 % less it = 85 %). The effects are now charged at their measured cost
                                 * (BD_LR_SENDS_ON: 5 to 9 points more than before) and every note past the third 4 points (BD_LR_KX). Fitted on the unit's own figures (bench notesdbg; the host
                                 * model plus KEY SENSE's 1.2 points gives the same g). Bench 1202R (limit off) and 1202S (limit on), MORPH and six knobs turning, recorded: every case predicted at
                                 * 91.4 % or under played clean (#9 FIST STATUE 4 keys 91.4, #36 CURFEW 3 90.5, #80 GRID FAILURE 3 90.2, #10 PANOPTICON 4 89.6, #25 ASHFALL 3, #7 PIN DOLL 3,
                                 * #11 ONE WITNESS 3, #127 COMPANY TOWN 3, #96 POCKET FROG 4, #62 UNDERTOW 3, the KEYS ROYAL LEECH 5, PAGAN CREED 5, GILT MOLAR 6); the lowest that did not:
                                 * PAGAN CREED 6 at 93.0 (the overload guard once), ROYAL LEECH 6 at 94.7, #84 QUOTA 5 at 97.2 (3 missed halves), #96 POCKET FROG 5 at 104.0 (535) */
#endif
#define LRRY_CP_LIM (LRRY_CP_TOP - LRRY_MARGIN)    /* 2026-12-01 (owner: "the voice number as high as possible ... it doesn't crackle"; bench 1201N, LRRY-NOTES-REAL: 12 real patches, 2 to 5 keys, MORPH and six
                                     * knobs turning, recorded): every test whose predicted peak (this model) was 91.7 % or under played clean (no missed half, no click, no shed voice, no LIGHT FX); the lowest
                                     * predicted peak that missed is 92.3 % (#96 POCKET FROG 5 keys). 90 % less the margin = 85.0 %. The measured peaks of the counts this admits: at most 85.1 % (#10 PANOPTICON
                                     * 4 keys), clean; the guard's LIGHT FX first at 91.7 %. The counter was fitted on 2026-11-11, before the 27 Nov speed-ups (the exact split, the tables in RAM, COMB in 32 bits).
                                     * Before: 7750 - margin. 2026-11-11 (owner yes): two cores: 77.5 % = the lowest two-core peak at which the overload guard engaged (LRRY-RANDOM seed 1771, 5 keys, bench 1111H; the
                                     * highest clean one 78.5 %) less the margin = 75.5 %. Was 8640 - margin (84.4 %): the screen showed 6 where 4 played clean. Before: budget-real2: two cores: 80.1 % = the lowest first-miss peak of two cores in bench_runs/2026-11-02-B17/sounds.csv (#66 WARM BLANKET 3 keys, 1 late half: 74.1 / 80.1) less the margin = 78.1 %; was 83.1 (NOLIM1 #07) */
#define LRRY_CP_LIM_OLD2 (8310u - LRRY_MARGIN)    /* two cores: 83.1 % (runs.csv, #07 two cores 12 keys, repeat 2) less the margin = 81.1 % */
#define LRRY_CP_LIM1 (8060u - LRRY_MARGIN)   /* 2026-11-11: one core: 80.6 % = the lowest peak at which the overload guard engaged in the refit runs (DIRT A+B SERIAL 8 keys, scratch run clk2; the same
                                     * row stayed clean at 80.3 % in run cost) less the margin = 78.6 %. Was 7500 - margin: budget-real2: one core: 79.5 % = the lowest first-miss peak of one core in bench_runs/2026-11-02-B17/sounds.csv (#117 RISER SAW 2 keys, 1 late half: 75.8 / 79.5) less the margin = 77.5 %; was 87.1 (NOLIM1 #07) */
#define LRRY_CP_LIM1_OLD (8710u - LRRY_MARGIN)   /* one core: 87.1 % (runs.csv, #07 one core 8 keys, first sweep) less the margin = 85.1 % */
/* L/RRY phase 56 (owner, lrry-0.1.0-test2: "#08 CLAVINET: one note held, a second note cuts the first off, the screen says voices are still free"). The host model holds two CLAVINET notes up to
 * a unit 1.45 x dearer than the estimate; a dearer unit sheds the first one (audio.c shed_voice: two halves over 85 %), and the screen's number, the estimate's, stayed 2. THE MEASURED VOICE: while the
 * same sound plays (the key: its estimated voice and fixed costs) with the same number of voices for MEAS_MS, budget_poll reads the audio meter (song.cpu_q8, the render's share of a half,
 * core 0's wait for core 1 included) and works out how much dearer the unit is than this model: dev = (measured - G - F) / (the voices' share at 1.00), the same formula as below. The largest
 * dev seen for the sound is kept (it only rises; another sound starts again) and the numbers use it in place of LRRY_DEV_PCT when it is higher. So after one note has been held for MEAS_MS the
 * number is the unit's own, and a second note the unit cannot hold is not offered (the allocator gives it the first note's voice, as at any number). Nothing is stored */
#define LRRY_MEAS_MS 200u       /* a steady voice count this long before the meter is read (the meter averages ~93 ms, audio.c CPU_AVG) */
static uint32_t bd_meas_key, bd_meas_t;
static uint16_t bd_meas_pct;    /* the measured dev of the sound, percent; 0 = none yet */
static uint8_t bd_meas_n;       /* the voices sounding at bd_meas_t */
/* (2026-11-11, owner: SPACE CHORD showed 2 voices, "a stupid low number for a chord patch". The dev only rose and kept readings taken in an overload, so one bad moment
 * held the number down for the whole sound. Now: a reading is taken only from a clean window (the meter under LRRY_MEAS_OK, the overload guard neither engaged nor
 * tripped during it), the last LRRY_MEAS_N clean readings are kept and the dev is the largest of them: it follows the sound up at once and comes down again after
 * LRRY_MEAS_N clean windows that say it is cheaper) */
#define LRRY_MEAS_N 4u
#define LRRY_MEAS_OK 8500u      /* 1/100 %: 85 %, the overload rule's line (audio.c shed_check): a window at or above it measures the overload, not the voices */
static uint16_t bd_meas_ring[LRRY_MEAS_N];
static uint8_t bd_meas_w;
static uint32_t bd_meas_ovl;    /* the overload guard's count at bd_meas_t (fx.c ovl_count) */
/* 2026-11-12 (bench 1112C, the limit ON): the measured dev OFF for the numbers. It charges the part's whole fixed work (decode, control, the pipeline's hand-over, all left out of
 * G + F) to the voices, so with 2 voices it read the unit as about 2 x dearer than the rows: the number fell to the one-core size (random patches: the screen 2 where 4 play
 * clean, DIRT FOLD 6 where 10 do) and, measured again at that low count, never came back. The rows and gates alone were checked on the unit the same night (LRRY-CHECK,
 * 6 new random patches, everything on: the number never above what plays clean, 5 exact, 1 one under); the overload rule (audio.c shed_check) stays as the safety net.
 * LRRY_MEAS_GATE 1 brings the measured dev back */
#ifndef LRRY_MEAS_GATE
#define LRRY_MEAS_GATE 0
#endif
static uint32_t bd_dev_pct(void) { return LRRY_MEAS_GATE && bd_meas_pct > LRRY_DEV_PCT ? bd_meas_pct : LRRY_DEV_PCT; }
/* budget-real: the predicted peak load (1/100 % of a 725 us block) of k voices of the part r, at dev percent (bd_dev_pct): the model of the comment above. g: the globals (BD_U(idle + fx)). two: the two-core rule */
static uint32_t bd_lr_peak(const bd_part_t *r, uint32_t g, uint32_t k, uint32_t two, uint32_t dev)
{
    uint32_t c = BD_U(r->eng + r->filt + r->ext), fx = BD_U(r->misc + r->base);
    uint32_t cu = (c * dev + 99u) / 100u, ccu = BD_U(BD_LR_T(BD_LR_CTL)) < cu ? BD_U(BD_LR_T(BD_LR_CTL)) : cu, au = cu - ccu;
    uint32_t bu = (BD_U(r->bst) * dev + 99u) / 100u, b0 = (BD_U(r->bst0) * dev + 99u) / 100u, cp, nb = k;
    uint32_t n1 = k / 2u, n0 = k - n1, h0 = (BD_U(BD_LR_HO0) * dev + 99u) / 100u, h1 = (BD_U(BD_LR_HO1) * dev + 99u) / 100u;
    uint32_t mf0 = 0, mb = 0;
#if LRRY_PIPELINE
    /* MEASURED COST (owner 2026-11-26, voice.c lrry_meas_block): where the unit has measured the sound that plays, a settled voice's audio counts when it is dearer than the table's (au).
     * The number can only come down from the table's, never go up. (Core 0's measured work and a new voice's dearer first blocks are NOT used here yet: the gates below were fitted to
     * the table's figures, and with those added the number fell to 1 where 2 to 3 notes played clean on the unit, bench 1126-i; they steer the split, voice.c) */
#define LRRY_M_U(tk) (((tk) * 147u + 128u) >> 8)           /* ticks a block -> 1/100 % of the block (1 us = 24 ticks = 13.78) */
    if (lrry_h_set) {
        uint32_t am = LRRY_M_U(lrry_h_set);           /* (the held figure, voice.c: the number does not flicker) */
        if (am > au) {
            au = am;
            cu = au + ccu;
        }
    }
#endif
    uint32_t cs = h0 + k * ccu + (n0 * au > h1 + n1 * au ? n0 * au : h1 + n1 * au);   /* the split: hand-over, every voice's control, then the longer side (core 0 waits for core 1 before the part's rest and the globals) */
#if BD_PIPE_CODE
    if (two == 2u && k >= 2u) {                          /* the pipelined runner (above). 2026-11-23 (owner: "We must have accurate numbers"; four unit runs, 163 two-core tests): the unit shares the work
                                                         * between the cores more evenly than whole voices: the block is the balanced share of all the work, (core 0's fixed work + every voice + core 1's head) / 2,
                                                         * while core 1 is under LRRY_C1_MAX voices, plus BD_LR_IMB of a voice for what the split cannot balance; past LRRY_C1_MAX core 0 takes the rest whole */
        uint32_t f0 = g + fx + h0 + k * ccu, lim1 = k < LRRY_C1_MAX ? k : LRRY_C1_MAX, best, nbest;
        f0 = mf0 > f0 ? mf0 : f0;                       /* (MEASURED COST) */
        uint32_t tot = f0 + k * au + h1;
        if (2u * (h1 + lim1 * au) >= tot) {             /* (core 1 can take its half) */
            best = (tot + 1u) / 2u;
            nbest = k / 2u;
        } else {
            best = f0 + (k - lim1) * au;
            nbest = k - lim1;
        }
        best += (au * BD_LR_IMB + 50u) / 100u;
        if (best < g + fx + k * cu) {
            cp = best + BD_LR_J2;
            nb = nbest;
        } else
            cp = g + fx + k * cu + BD_LR_J2;
        return cp + b0 + nb * bu + mb + (r->mxs ? BD_LR_MXPK0 + k * BD_LR_MXPK : 0u) + (k > 3u ? ((k < 7u ? k : 7u) - 3u) * BD_LR_KX : 0u) + r->chpk;
    }
#endif
    if (two && k >= 2u && cs < k * cu) {                 /* (one voice: the split posts nothing, lrry_sp_t min_total. cores-balance: and the runner splits only when that costs less than one core: voice.c lrry_cost) */
        cp = g + fx + cs + BD_LR_J2;
        nb = n0;
    } else
        cp = g + fx + k * cu + (two ? BD_LR_J2 : BD_LR_J1);
    return cp + b0 + nb * bu + mb + (r->mxs ? BD_LR_MXPK0 + k * BD_LR_MXPK : 0u) + (two && k > 3u ? ((k < 7u ? k : 7u) - 3u) * BD_LR_KX : 0u) + (two && k >= 2u ? r->chpk : 0u);
}
/* 2026-11-12 (owner: "Yes, fit and check"; bench 1112N MEASURE-FIT, 1112O RECHECK-O): with the send effects running, the voices' total audio work k x au (au: bd_lr_peak's, a voice less its
 * control share) decides the chord start on two cores: every sound that played its number clean was at or under 72.6 points (M1 8 keys 7264, M2 5 keys 7040, SBX 3 keys 6876, A12 11, OPEN 13), the ones that
 * shed a voice at the chord start over it (#03 SAW BASS poly 4 keys 7400: one run of two, M1 9 keys 8172: both). No split helps them: core 0's 15 points outside core 1's window (voice.c LRRY_SP ho1).
 * Effects OFF the same sounds played clean up to 9080 (M1 10 keys), so the cap is for the sends only */
#define LRRY_FXCAP 11200u        /* 2026-12-02 refit: 112 (was 110): #80 GRID FAILURE 3 keys played clean at 110.0 on the unit (bench 1202R, its au as the unit measured it). 2026-12-01 (bench 1201N, LRRY-NOTES-REAL, every patch with its effects on): clean up to k x au = 126.8 points (#62 UNDERTOW 4 keys), the lowest that missed 117.5 (#96 POCKET FROG
                                  * 5 keys, which the peak gate stops first); 110 keeps 7.5 points under it. Was 7300 (2026-11-12, the firmware of then): it held the heavy patches at 1 note where 2 played clean */
static uint32_t bd_lr_au(const bd_part_t *r)
{
    uint32_t cu = (BD_U(r->eng + r->filt + r->ext) * bd_dev_pct() + 99u) / 100u, ccu = BD_U(BD_LR_T(BD_LR_CTL));
    return cu > ccu ? cu - ccu : 0u;
}
/* lower): the worst case of that pair, whatever way the shared pool is split, stays under the limit. So a pair (a, b) from here always fits: with a >= b,
 * the pair (a, min(a, cap of the other)) is the one a was checked with and b is not above it. Each number depends on the settings only (never on what
 * plays, on the order of the calls or on the other number), and switching an item on in a part can only lower the numbers: its stages and voices
 * make the pair dearer. Never below 1. */
static void budget_solve2(const bd_t *b, uint32_t *out, uint32_t two)
{
    uint32_t g = BD_U(b->idle + b->fx), k;
    /* L/RRY budget-real: the shown number is the most notes whose predicted peak stays under the gate (LRRY_CP_LIM / LRRY_CP_LIM1, above) */
    if (!b->p.on) {
        *out = b->p.cap;
        return;
    }
    for (k = b->p.cap; k > 1u; k--)
        if (bd_lr_peak(&b->p, g, k, two, bd_dev_pct()) <= (two ? LRRY_CP_LIM : LRRY_CP_LIM1) && !(two && bd_lr_sends && k * bd_lr_au(&b->p) > LRRY_FXCAP))
            break;
    *out = k;
}
static void budget_solve(const bd_t *b, uint32_t *out) { budget_solve2(b, out, BD_TWO_NOW()); }   /* the rule in force (2 for the pipelined runner) */

/* the two-core rule is in force: core 1 answered at power-on, has not failed, its jobs are not paused (a flash park is short: the runner trims to the one-core numbers for it) */
static uint32_t bd_two_now(void)
{
#if LRRY_TWOCORE
    return tc.up && !tc.failed && !tcr.paused TCR_AND_NOT_NOCORE1;   /* (the bench word `core1 off`; the macro is empty outside the bench) */
#else
    return 0;
#endif
}

static uint32_t part_notes(void)
{
    bd_t b;
    uint32_t n;
    bd_build(&b);
    budget_solve(&b, &n);
    return n;
}
static uint8_t part_notes_shown(void)             /* the number the header shows (2026-11-12: the gate's own, bnotes, which budget_poll left; part_notes is the model without the runner's state) */
{
    if (bnotes)
        return bnotes;
    return (uint8_t)part_notes();
}

/* what limits part p: the item whose removal gives it the most notes (ties: the dearer item) */
static uint8_t part_notes_reason(void)
{
    bd_t b, q;
    uint32_t n, m, k, best = 0, gain = 0, bcost = 0;
    static const uint8_t WHY[3] = {NR_FILTER, NR_FX, NR_MISC};
    bd_build(&b);
    budget_solve(&b, &n);
    for (k = 0; k < 3u; k++) {
        uint32_t cost = 0;
        q = b;
        switch (k) {
        case 0: cost = q.p.filt > BD_F12 ? q.p.filt - BD_F12 : 0, q.p.filt = BD_F12 * (q.p.filt != 0); break;   /* (the 24 dB slope: down to 12 dB) */
        case 1: cost = q.fx, q.fx = 0; break;
        default: cost = q.p.misc + q.p.ext, q.p.misc = q.p.ext = 0; break;
        }
        if (!cost)
            continue;
        budget_solve(&q, &m);
        if (m > n && (m - n > gain || (m - n == gain && cost > bcost))) {
            gain = m - n;
            bcost = cost;
            best = WHY[k];
        }
    }
    if (best)
        return (uint8_t)best;
    if (n >= b.p.cap)                       /* it has all it can have: the pool or NOTES_MAX */
        return b.p.cap < NOTES_MAX && b.p.cap < NVOICE ? NR_ENGINE : NR_NONE;
    return NR_ENGINE;                                   /* the voice's own limit is what is left */
}

/* phase 56: the measured voice (above budget_solve2). n voices of part 0 sound (active, not fading out); two: the two-core rule is in force. dev at 1.00 x the rows:
 *   one core (or fewer than two voices: the split posts nothing, lrry_sp_t min_total)  m = G + F + dev x n x c
 *   two cores                                                                         m = G + F + dev x (HO0 + n x cc + max(n0 x a, HO1 + n1 x a))    n1 = floor(n / 2) */
static void bd_measure(const bd_t *b, uint32_t two)
{
    const bd_part_t *r = &b->p;
    uint32_t key, n = 0, i, c, cc, a, g, fx, x, m, dev;
    if (!r->on)
        return;
    c = BD_U(r->eng + r->filt + r->ext);
    fx = BD_U(r->misc + r->base);
    g = BD_U(b->idle + b->fx);
    key = c * 2654435761u ^ fx * 40503u ^ g;
    if (key != bd_meas_key) {                           /* another sound (or a change of its cost): start again */
        bd_meas_key = key;
        bd_meas_pct = 0;
        bd_meas_n = 0xFFu;
        memset(bd_meas_ring, 0, sizeof bd_meas_ring);
        bd_meas_w = 0;
    }
    for (i = 0; i < NVOICE; i++)
        n += trk.v[i].active && trk.v[i].stage != 4u;
    if (n != bd_meas_n || ovl_lite || ovl_count != bd_meas_ovl) {   /* (a new count, or the overload guard engaged / tripped: the window starts again) */
        bd_meas_n = (uint8_t)n;
        bd_meas_t = fm1_ms;
        bd_meas_ovl = ovl_count;
        return;
    }
    if (!n || fm1_ms - bd_meas_t < LRRY_MEAS_MS)
        return;
    bd_meas_t = fm1_ms;                                 /* (the next reading is a new window of LRRY_MEAS_MS) */
    cc = BD_U(BD_LR_T(BD_LR_CTL)) < c ? BD_U(BD_LR_T(BD_LR_CTL)) : c;   /* (budget-real: in the table's unit, 1/100 %: the host-instruction figure was used as if it were that, 3.5 x too small) */
    a = c - cc;
    if (two && n >= 2u) {
        uint32_t n1 = n / 2u, n0 = n - n1;
        x = BD_U(BD_LR_HO0) + n * cc + (n0 * a > BD_U(BD_LR_HO1) + n1 * a ? n0 * a : BD_U(BD_LR_HO1) + n1 * a);
#if BD_PIPE_CODE
        if (two == 2u) {                                /* the pipelined runner: the longer core's work less the globals and the part's fixed work, as bd_lr_peak */
            uint32_t best = 0xFFFFFFFFu, nn, w0, w1, m, lim1 = n < LRRY_C1_MAX ? n : LRRY_C1_MAX;
            for (nn = 1; nn <= lim1; nn++) {
                w0 = g + fx + BD_U(BD_LR_HO0) + n * cc + (n - nn) * a;
                w1 = BD_U(BD_LR_HO1) + nn * a;
                m = w0 > w1 ? w0 : w1;
                best = m < best ? m : best;
            }
            x = best > g + fx ? best - g - fx : 0u;
        }
#endif
        if (x > n * c)
            x = n * c;                                  /* (cores-balance: the runner does not split when that costs more than one core) */
    } else
        x = n * c;
    m = song.cpu_q8 * 10000u / 256u;                    /* (1/100 % of a half, the rows' unit) */
    if (!x || m <= g + fx || m >= LRRY_MEAS_OK)
        return;                                         /* (an overloaded window measures the overload: not taken) */
    dev = (m - g - fx) * 100u / x;
    if (dev > 400u)
        dev = 400u;                                     /* (a meter spike, a flash write's wait: at most 4 x) */
    bd_meas_ring[bd_meas_w] = (uint16_t)dev;            /* the last LRRY_MEAS_N clean readings; the dev is their largest */
    bd_meas_w = (uint8_t)((bd_meas_w + 1u) % LRRY_MEAS_N);
    for (i = 0, dev = 0; i < LRRY_MEAS_N; i++)
        dev = bd_meas_ring[i] > dev ? bd_meas_ring[i] : dev;
    bd_meas_pct = (uint16_t)dev;
}
static void budget_poll(void)                           /* main loop, every frame (main.c, beside vcap_poll) */
{
    bd_t b;
    uint32_t n;
    /* (2026-11-11, owner: the screen said 12 on a bench build while 3 voices overloaded the unit. LRRY_NOLIMIT keeps the gate open, voice.c trk_nvoice ignores these numbers,
     * but they are worked out as in every build, so the header shows the real number: voice.c trk_nvoice_shown) */
#if LRRY_BENCH
    if (bench_bopen) {                                 /* (bench builds: a cost row of src/bench.c holds the budget open: no numbers, every voice the
                                                        * VOICE CAP and the pool give, as the bench of 0.2.25 measured) */
        bnotes = bnotes1 = 0;
        return;
    }
#endif
    bd_build(&b);
    lrry_sp_gx = (uint16_t)(b.fx < 65535u ? b.fx : 65535u);   /* (the voice split's view of core 0's effects and master stages: voice.c lrry_sp_gx) */
    bd_measure(&b, BD_TWO_NOW());                       /* (phase 56: the unit's own voice cost, before the numbers) */
    budget_solve2(&b, &n, 0);
    bnotes1 = (uint8_t)n;                     /* the one-core numbers, always (the runner falls back to them at once) */
    if (bd_two_now())
        budget_solve2(&b, &n, BD_TWO_NOW());             /* (2026-11-12, bench 1112D: this said 1, the old non-pipelined split with its 42 us hand-over and a half-and-half split, while the runner is
                                                         * pipelined (2) and the header's model (part_notes) used 2: the gate gave 2 notes where the pipelined model, checked on the unit (LRRY-CHECK), gives 4) */
    bnotes = (uint8_t)n;
}
