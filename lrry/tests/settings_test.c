/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test of the settings record (settings_persist.c: PER4, the current record only): export / import round trips, a record of
 * another size or magic is refused, palette / HOLD / LEDS / CLICK fields kept, the MIDI map kept. Built on ui_test.c (no main).
 *   cc -O0 -w -DHOST_MIX_FOLLOWS_MASTER=1 -DLRRY_TEST_MODE=1 -Ibuild/host -Ibuild/gen_test -Ibuild/gen -Ifirmware/src -Itests '-DLRRY_VERSION_SHOWN="x"' -o build/host/settings_test tests/settings_test.c -lm */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <assert.h>

static persist_t rec, q;

int main(void)
{
    uint32_t i, m;
    ui_power_on();
    settings_init();
    /* a fresh export imports as the current record, and a second export is the same record */
    memset(&rec, 0, sizeof rec);
    settings_export(&rec);
    assert(rec.magic == PERSIST_MAGIC);
    q = rec;
    assert(settings_import(&q, sizeof q) == 1);
    settings_export(&q);
    assert(!memcmp(&q, &rec, sizeof q));
    /* refused: another size, another magic */
    q = rec;
    assert(settings_import(&q, 3) == 0 && settings_import(&q, -1) == 0 && settings_import(&q, sizeof q - 1) == 0);
    q.magic ^= 1u;
    assert(settings_import(&q, sizeof q) == 0);
    /* refused: DUELL's record ("PER4", the mark L/RRY shared up to 0.2.0): after DUELL, L/RRY starts as a new unit (owner 2026-11-30) */
    q = rec; q.magic = PERSIST_MAGIC_SHARED;
    assert(PERSIST_MAGIC != PERSIST_MAGIC_SHARED && settings_import(&q, sizeof q) == 0);
    /* palette: every palette id round trips, an unknown id reads as GREY */
    for (i = 0; i < NPALETTES; i++) {
        assert(palette_from_stored(palette_to_stored(i)) == i);
        settings.palette = i;
        settings_export(&q);
        assert(settings_import(&q, sizeof q) == 1 && settings.palette == i);
    }
    assert(palette_from_stored(40) == UI_GREY_INDEX && !palette_stored_ok(40));
    /* HOLD (in the bold field) */
    rec.bold = 0;
    assert(settings_import(&rec, sizeof rec) == 1 && settings_hold == HOLD_DEF);
    settings_hold = 3;
    settings_export(&rec);
    assert(hold_stored_ok(rec.bold));
    settings_hold = 0;
    assert(settings_import(&rec, sizeof rec) == 1 && settings_hold == 3u);
    assert(!hold_stored_ok(2u) && !hold_stored_ok(HOLD_TAG + 4u) && hold_stored_ok(HOLD_TAG | 2u));
    /* LEDS (in the zoom field): every mode saved and read back, twice the same */
    for (m = 0; m < LEDS_COUNT; m++) {
        settings_leds = (uint8_t)m;
        settings_export(&rec);
        assert(leds_stored_ok(rec.zoom));
        q = rec; settings_export(&q);
        assert(!memcmp(&q, &rec, sizeof q));
        settings_leds = (uint8_t)((m + 1u) % LEDS_COUNT);
        assert(settings_import(&rec, sizeof rec) == 1 && settings_leds == m);
    }
    assert(!leds_stored_ok(LEDS_TAG + 4u) && leds_from_stored(LEDS_TAG + 4u) == LEDS_DIM);
    /* CLICK / CLICK LEVEL / COUNT-IN: two bits each, 3 is no value and reads as 0; bits 6-7 kept; importing twice changes nothing */
    for (i = 0; i < 256u; i++) {
        uint32_t f, want = i;
        for (f = 0; f < 3u; f++)
            if (((i >> (2u * f)) & 3u) == 3u) want &= ~(3u << (2u * f));
        settings_export(&rec);
        rec.favorites.snd[15][28] = (uint8_t)i;
        assert(settings_import(&rec, sizeof rec) == 1 && rec.favorites.snd[15][28] == want);
        q = rec;
        assert(settings_import(&q, sizeof q) == 1 && !memcmp(&q, &rec, sizeof q));
    }
    /* the favorites record: starred patches and the filter survive an export / import */
    settings_export(&rec);
    rec.favorites.user = 1u << 31;
    rec.favorites.filter = 1;
    assert(settings_import(&rec, sizeof rec) == 1);
    memset(&q, 0, sizeof q);
    settings_export(&q);
    assert(q.favorites.user == (1u << 31) && q.favorites.filter == 1u);
    /* the MIDI map: kept as saved, made valid, an export writes the map's header */
    assert(q.favorites.snd[14][0] == MAP_REC_VER && !memcmp(q.map, midi_map, sizeof q.map));
    puts("Settings: current record round trip, refused sizes / magic, palette ids, HOLD, LEDS, CLICK / COUNT-IN, favorites and MIDI map header passed.");
    return 0;
}
