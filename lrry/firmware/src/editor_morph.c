/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 L/RRY contributors */
/* The MORPH fader for the editor (web/EDITOR_PROTOCOL.md "MORPH fader"; INFO 5C 01 1, bit 0 = commands 90 and 91). Owner 2026-11-24: the editor's MORPH control in the
 * patch row, A and B at the fader's ends. The fader is the unit's own (morph.c mph.fader): the page's KNOB 1, CC 70, the MOD WHEEL and the MIDI MAP's target 256 move the
 * same one. Edits follow the unit's rule (ed_put): at 127 a value is set in End B, anywhere else in the patch (A).
 *   90 MORPH   (nothing)   -> fader 0..127
 *              fader 0..127 -> fader as held (set as the page's knob sets it: morph_do MQ_FADER; the pages, the header capsule and every pushed value follow)
 *              anything else: no reply
 *   91 MORPH_CHANGED (push, while watched, only after the editor has sent a MORPH): fader, when it moved on the unit (the knob, MIDI, a sound load); coalesced 20 ms */
enum { ED_MORPH = 90, ED_MORPH_CHANGED = 91 };
static struct { uint8_t on, sent; uint16_t t; } ed_mf;   /* on: the editor follows the fader; sent: the fader as it knows it */
static int ed_morph_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    if (cmd != ED_MORPH || n > 1u || (n == 1u && a[0] > 127u))
        return 0;
    if (n == 1u) {
        morph_do(MQ_FADER, a[0]);
        ui.force = 1;                                   /* (the page and the header capsule: A, or B at 127) */
    }
    ed_mf.on = 1;
    ed_mf.sent = (uint8_t)morph_fader_of();
    ed_b(ed_mf.sent);
    return 1;
}
/* ed_sync (main loop, while watched): the fader moved on the unit */
static void ed_morph_sync(uint32_t now)
{
    uint32_t f = morph_fader_of();
    if (!ed_mf.on || f == ed_mf.sent || (uint16_t)(now - ed_mf.t) < 20u || !ed_room())
        return;
    ed_mf.sent = (uint8_t)f;
    ed_mf.t = (uint16_t)now;
    ed_begin(ED_MORPH_CHANGED);
    ed_b(f);
    ed_send();
}
