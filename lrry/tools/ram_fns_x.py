# SPDX-License-Identifier: GPL-3.0-only
import os

NAMES = ["lrry_svf_coef"]
C1_NAMES = ["fm1_c1_main"]
ELF_NAMES = NAMES + (C1_NAMES if os.environ.get("LRRY_TWOCORE") == "1" else [])
LO, HI = 0x01C00000, 0x01C07F00
