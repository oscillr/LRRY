/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 L/RRY contributors */
enum { ED_MORPH = 90, ED_MORPH_CHANGED = 91 };
static struct { uint8_t on, sent; uint16_t t; } ed_mf;
static int ed_morph_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    if (cmd != ED_MORPH || n > 1u || (n == 1u && a[0] > 127u))
        return 0;
    if (n == 1u) {
        morph_do(MQ_FADER, a[0]);
        ui.force = 1;
    }
    ed_mf.on = 1;
    ed_mf.sent = (uint8_t)morph_fader_of();
    ed_b(ed_mf.sent);
    return 1;
}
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
enum { ED_LOUD = 92, ED_LOUD_CHANGED = 93 };
static struct { uint8_t sent; uint16_t t; } ed_ld;
static void ed_loud_off(void) { loud_on &= 1u; }
static int ed_loud_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    if (cmd != ED_LOUD || n != 1u || a[0] > 1u)
        return 0;
    if (a[0])
        loud_on |= 2u;
    else
        ed_loud_off();
    ed_ld.sent = (uint8_t)loud_steps();
    ed_b(ed_ld.sent);
    return 1;
}
static void ed_loud_sync(uint32_t now)
{
    uint32_t v;
    if (!(loud_on & 2u) || (uint16_t)(now - ed_ld.t) < 50u || (v = loud_steps()) == ed_ld.sent || !ed_room())
        return;
    ed_ld.sent = (uint8_t)v;
    ed_ld.t = (uint16_t)now;
    ed_begin(ED_LOUD_CHANGED);
    ed_b(v);
    ed_send();
}
