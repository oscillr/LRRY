/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#pragma once

#define FM1_INLINE static inline __attribute__((always_inline))

#define FM1_HIDE(x) __asm__("" : "+r"(x))
