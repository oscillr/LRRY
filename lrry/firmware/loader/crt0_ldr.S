/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* the update loader entry. The SPL decompresses the loader to its load
 * address (0x01C0A800) and calls its first byte. Interrupts off,
 * our own stacks, clear .bss, then C. Never returns. */
	.section .text.crt0,"ax",@progbits
	.globl _start
_start:
	goto 1f
	.ascii "FELUCCA-LOADER-1"	/* 16 bytes: the shared FM-1 loader marker. The firmware (ota.c) and the Firmware Hub recognise the update
				 * loader in a package by it; the Hub lists only packages with Felucca's or M-VAVE's loader (2026-11-29).
				 * 0.2.0's first package said "L/RRY LOADER 1.0" and the Hub left it out. */
	.balign 2
1:	cli
	sp = _stack_top
	ssp = _sstack_top
	call ldr_cstart
	goto .
