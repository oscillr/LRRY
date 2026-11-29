/* SPDX-License-Identifier: GPL-3.0-only */
/* L/RRY: THE SOUND BANK and the ARP RECALL.
 * 1. For every browse slot k the sound is loaded through the firmware (sl_load, as PATCHES loads it) and saved through the firmware (up_patch_save_part, as SAVE does:
 *    End B block, extension block, arp / keys block); every slot must load and store.
 * 2. The arp recall: a patch saved with the arp OFF turns the arp OFF when it is loaded after one with the arp ON; a patch with an arp brings it back (all eight values);
 *    a sound without an arp turns an arp off; the chord keys the same; a record without the block (written before 1.0) loads as arp OFF, keys at their
 *    defaults; the global MODULES switch still kills the arp.
 *   build/host/bank_test          (LRRY/host_tests.sh "bank") */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int bad;
static void ck(const char *what, int ok)
{
    printf("bank: %-120s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}
static uint8_t got[128][PT_WORST + 8];
static uint32_t gn[128];
typedef struct { ak_t a; } dec_t;

static void set_arp(track_t *t, int on)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        t->p[P_AMODE + i] = TP[P_AMODE + i].def;
    if (on) {
        t->p[P_AMODE] = 3;      /* UPDN */
        t->p[P_ARATE] = 5;
        t->p[P_AOCT] = 2;
        t->p[P_AGATE] = 77;
        t->p[P_ASWING] = 61;   /* (L/RRY: SWING 50 .. 75) */
        t->p[P_APROB] = 100;
        t->p[P_AHOLD] = 1;
        t->p[P_AORDER] = 1;
    }
}
static int arp_equal(const track_t *t, const int16_t *v)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        if (t->p[P_AMODE + i] != v[i])
            return 0;
    return 1;
}

int main(void)
{
    uint32_t n_ok = 0, k, i;
    static dec_t dg;
    ui_power_on();
    frame();
    song.playing = 0;
    /* pass 1: every sound through the firmware's load and save */
    for (k = 0; k < 128u; k++) {
        sl_load((k + 61u) % UP_SLOTS);                    /* another sound first: nothing of the one before may leak into this one */
        sl_load(k);
        if (up_patch_save_part(k) != 0 || !up_used(k) || !(gn[k] = up_raw_get(k, got[k]))) {
            printf("bank: #%u: the firmware did not store it\n", k + 1u);
            bad++;
            continue;
        }
        n_ok++;
    }
    ck("all 128 slots load and store through the firmware", n_ok == 128u);
    for (k = 0; k < 128u; k++)
        sl_restore(k);

    /* 2. the arp recall */
    {
        track_t *t = &trk;
        int16_t on[8], off[8];
        uint32_t a_on = 0, a_off = 0, s;
        uint8_t rec[PT_WORST + 8];
        uint32_t rn;
        for (i = 0; i < 8u; i++)
            off[i] = TP[P_AMODE + i].def;
        /* find an L/RRY sound with no arp (the bank has several arp sounds: ARP BASS, ARP PLUCK ..) and one that has one */
        for (s = 0; s < 128u; s++) {
            uint32_t fk;
            if (!sl_snd(s, &fk))
                continue;
            if (DS_SOUNDS[fk].flags & DSF_ARP) {
                if (!a_on)
                    a_on = s + 1u;
            } else if (!a_off)
                a_off = s + 1u;
        }
        ck("the bank has a sound with an arp and one without", a_on && a_off);
        set_arp(t, 1);
        for (i = 0; i < 8u; i++)
            on[i] = t->p[P_AMODE + i];
        /* slot 10: stored with the arp OFF, slot 11: stored with the arp ON, both from the same sound */
        sl_load(30u);
        set_arp(t, 0);
        ck("save slot 10 with the arp OFF", up_patch_save_part(10u) == 0);
        set_arp(t, 1);
        ck("save slot 11 with the arp ON", up_patch_save_part(11u) == 0);
        ck("  both records carry the arp block (the OFF one too)", ak_get(10u, &dg.a) && (dg.a.g & AK_ARP) && ak_get(11u, &dg.a) && (dg.a.g & AK_ARP) && (dg.a.g & AK_KEYS));
        sl_load(11u);
        ck("load the arp ON patch: its arp is back, all eight values", arp_equal(t, on));
        sl_load(10u);
        ck("load the arp OFF patch after it: the arp is OFF (it used to stay ON)", arp_equal(t, off));
        sl_load(11u);
        sl_load(a_off - 1u);
        ck("an L/RRY sound without an arp, loaded after an arp patch: the arp is OFF", arp_equal(t, off));
        sl_load(11u);
        set_arp(t, 0);
        t->p[P_ARATE] = 7;                                  /* the player changed one value of the lent arp, then: */
        sl_load(10u);
        ck("a load sets the patch's own arp even after the player changed it", arp_equal(t, off));
        sl_load(a_on - 1u);
        ck("an L/RRY sound with an arp sets it", t->p[P_AMODE] != 0);
        sl_load(10u);
        ck("  and the next patch (arp OFF) takes it away again", arp_equal(t, off));
        /* the chord keys */
        sl_load(30u);
        set_arp(t, 0);
        t->p[P_CHRD] = 4;
        t->p[P_VOIC] = 2;
        ck("save slot 12 with chord keys", up_patch_save_part(12u) == 0);
        t->p[P_CHRD] = TP[P_CHRD].def;
        t->p[P_VOIC] = TP[P_VOIC].def;
        ck("save slot 13 without", up_patch_save_part(13u) == 0);
        sl_load(12u);
        ck("load the patch with chord keys: they are back", t->p[P_CHRD] == 4 && t->p[P_VOIC] == 2);
        sl_load(13u);
        ck("load the patch without: the keys are at their defaults (they stayed before)", t->p[P_CHRD] == TP[P_CHRD].def && t->p[P_VOIC] == TP[P_VOIC].def);
        /* a record written before 1.0: no block at all = arp OFF, keys default */
        rn = up_raw_get(11u, rec);
        {
            uint32_t xbo, pr, pat, ak;
            pt_layout_x(rec, &xbo, &pr, &pat, &ak);
            ck("the arp ON record has its block last", (rec[4] & PTF_AK) && ak + 2u + pt_rd16(rec + ak) == rn);
            /* the same record with the arp values among its pairs and no block: the pairs are ignored (param_kept), the block's absence means OFF */
            rec[4] &= (uint8_t)~PTF_AK;
            rn = ak;
            rec[0] = (uint8_t)rn;
            rec[1] = (uint8_t)(rn >> 8);
        }
        ck("a record without the block is taken by the store", up_put_raw(14u, rec, rn) == 0 || up_put_raw(14u, rec, rn) == 3);
        sl_load(11u);
        sl_load(14u);
        ck("a record without the arp block (written before 1.0): the arp is OFF, not the previous patch's", arp_equal(t, off));
        /* the MODULES switch still kills every arp */
        sl_load(11u);
        mods_off |= MODS_ARP;
        ck("GLO > MODULES ARP off: the patch's arp is stored but plays as OFF", arp_mode(t) == 0 && arp_equal(t, on));
        mods_off &= (uint8_t)~MODS_ARP;
        ck("  and on again", arp_mode(t) == 3);
    }
    printf("bank: %s\n", bad ? "FAIL" : "PASS");
    return bad ? 1 : 0;
}
