/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef LRRY_BUDGET_H
#define LRRY_BUDGET_H

#define BUDGET_LIMIT 84u
#define BUDGET_MARGIN 100u
#define BUDGET_DL_MARGIN 115u
#define NOTES_MAX NVOICE
#define BUDGET_HO 66u

enum { NR_NONE,
       NR_ENGINE,
       NR_FILTER,
       NR_FX,
       NR_MISC,
       NR_N };

static uint32_t part_cost(const track_t *t);
static uint32_t part_fixed(const track_t *t);
static uint32_t global_cost(void);
static void part_dl(const track_t *t, uint32_t *fixed, uint32_t *voice);
static uint32_t global_cost_dl(void);
static uint32_t part_notes(void);
static uint8_t part_notes_shown(void);
static uint8_t part_notes_reason(void);
static void budget_poll(void);
static uint32_t bd_two_now(void);

#endif
