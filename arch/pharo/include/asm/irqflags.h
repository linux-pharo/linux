/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_PHARO_IRQFLAGS_H
#define _ASM_PHARO_IRQFLAGS_H

/*
 * The flag that enables interrupts is kept by the image, not in memory:
 * one message reads or changes it, and the image is where interrupts
 * become pending. Nothing interrupts the kernel between two
 * instructions; a pending interrupt is handled when the flag is set
 * again (asm/host.h).
 */
unsigned long pharo_host_irq_save(void);
void pharo_host_irq_restore(unsigned long flags);
unsigned long pharo_host_irq_flags(void);

#define ARCH_IRQ_DISABLED	0
#define ARCH_IRQ_ENABLED	1

static inline unsigned long arch_local_save_flags(void)
{
	return pharo_host_irq_flags();
}

static inline void arch_local_irq_restore(unsigned long flags)
{
	pharo_host_irq_restore(flags);
}

#define arch_local_irq_save arch_local_irq_save
static inline unsigned long arch_local_irq_save(void)
{
	return pharo_host_irq_save();
}

#include <asm-generic/irqflags.h>

#endif
