/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#ifndef LRRY_EXT_H_CONST
#define LRRY_EXT_H_CONST

#define NX 64
#define XW_BASE 128
#define XWID(k) (XW_BASE + (k))
#define EXT_P_LEN (XW_BASE + NX)
#define XV(t, k) ((t)->p[XW_BASE + (k)])
#define MX_AMT(a) ((a) > 0 ? (a) + (((a) + 32) >> 6) : (a))
#define DEP_AMT(a) MX_AMT(a)

enum {
    X_ROUTE,
    X_LINK,
    X_TW_KTRK,
    X_TW_FE,
    X_TW_LFO1,
    X_TW_LFO2,
    X_SUBLVL,
    X_SUBOCT,
    X_SUBWAVE,
    X_SUBBUS,
    X_CYMODE,
    X_CYRISE,
    X_CYFALL,
    X_CYCURVE,
    X_CYSYNC,
    X_EDBDRV,
    X_FE_BLEND,
    X_FE_DADRV,
    X_FE_MF_RES,
    X_CY_TW_CUTOFF,
    X_CYPAN,
    X_CYPIT,
    X_L2_TW_RES,
    X_L2_MF_PAN,
    X_L2_BLEND,
    X_LFO1LVL,
    X_LFO2LVL,
    X_STRUM,
    X_O1MODEL,
    X_O1COARSE,
    X_O1FINE,
    X_O1LVL,
    X_O1PAN,
    X_O1BUS,
    X_O1P1, X_O1P2, X_O1P3,
    X_O2MODEL, X_O2COARSE, X_O2FINE, X_O2LVL, X_O2PAN, X_O2BUS, X_O2P1, X_O2P2, X_O2P3,
    X_NZLVL, X_NZPAN, X_NZBUS,
    X_RGLVL, X_RGPAN, X_RGBUS,
    X_MF_PAN, X_TW_PAN,
    X_DATYPE, X_DAPAN, X_DALVL,
    X_DBTYPE, X_DBDRV, X_DBPAN, X_DBLVL,
    X_FE_PIT,
    X_SUBPAN,
    X_NZTYPE
};
#define LAY_FSER(v) ((v) == 1 || (v) == 5)
#define LAY_DSER(v) ((v) == 4 || (v) == 5)

_Static_assert(X_CYSYNC == 14 && X_LFO2LVL == 26 && X_STRUM == 27 && X_NZTYPE == NX - 1 && X_SUBPAN == 62 && XWID(X_ROUTE) == 128 && XWID(X_STRUM) == 155 && XWID(X_NZTYPE) == 191, "ext slots: X0..X27 as L/RRY 1.1, X28..X63 the L/RRY voice, wide ids 128..191");

#define EXT_MD_CUT2   51
#define EXT_MD_RES2   52
#define EXT_MD_DRIVE  53
#define EXT_MD_BLEND  54
#define EXT_MD_SUBLVL 55
#define EXT_MS_CYCLE  14
#endif

#if defined(LRRY_EXT_TYPES_DONE) && !defined(LRRY_EXT_H_HOOKS)
#define LRRY_EXT_H_HOOKS

_Static_assert(P_TWTYPE == 43 && P_TW_CUTOFF == 106 && P_TW_RES == 25 && P_DA_DRIVE == 26 && P_BLEND == 101, "ext.h: the five TWIN ids");
int32_t cycle_value(track_t *t, voice_t *v);
int twin_on(const track_t *t);
void twin_link_set(track_t *t, int on);
void twin_type_set(track_t *t, int type);
int32_t twin_graph_db(const track_t *t, int which, uint32_t hz);
#endif
