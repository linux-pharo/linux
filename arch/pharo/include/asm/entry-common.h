/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_PHARO_ENTRY_COMMON_H
#define _ASM_PHARO_ENTRY_COMMON_H

#include <asm/ptrace.h>

/*
 * A handler only ever runs at a point where interrupts were being
 * enabled (asm/irqflags.h), and user code never runs with them disabled.
 */
static inline bool regs_irqs_disabled(struct pt_regs *regs)
{
	return false;
}

/* Interrupts have no stack of their own: the image calls the handler. */
static inline bool on_thread_stack(void)
{
	return true;
}

#endif
