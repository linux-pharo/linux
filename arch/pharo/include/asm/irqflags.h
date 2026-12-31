/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_PHARO_IRQFLAGS_H
#define _ASM_PHARO_IRQFLAGS_H

/*
 * Interrupts are enabled or disabled by a variable. Nothing interrupts
 * the kernel between two instructions: the host only marks an interrupt
 * as pending, and the kernel runs its handler at the points where it
 * enables interrupts again.
 */
extern unsigned long pharo_irqs_enabled;

static inline unsigned long arch_local_save_flags(void)
{
	return pharo_irqs_enabled;
}

static inline void arch_local_irq_restore(unsigned long flags)
{
	pharo_irqs_enabled = flags;
}

#define ARCH_IRQ_DISABLED	0
#define ARCH_IRQ_ENABLED	1

#include <asm-generic/irqflags.h>

#endif
