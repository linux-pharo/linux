// SPDX-License-Identifier: GPL-2.0
/*
 * Interrupts come from the image. It marks one as pending, and when the
 * kernel enables interrupts it calls pharo_do_irq() for each, as an
 * ordinary function call on top of whatever the kernel was doing.
 */
#include <linux/hardirq.h>
#include <linux/hrtimer_rearm.h>
#include <linux/init.h>
#include <linux/interrupt.h>
#include <linux/irq.h>

#include <asm/host.h>
#include <asm/irq_regs.h>
#include <asm/ptrace.h>

#define PHARO_NR_HOST_IRQS	32

/* An interrupt never arrives from user mode: user code is called, too. */
static struct pt_regs pharo_irq_regs;

void pharo_do_irq(unsigned int irq)
{
	struct pt_regs *old_regs = set_irq_regs(&pharo_irq_regs);

	irq_enter();
	generic_handle_irq(irq);
	irq_exit();
	/*
	 * The timer interrupt leaves arming the timer again to the common
	 * code for interrupt entry, which is not used here.
	 */
	hrtimer_rearm_deferred();

	set_irq_regs(old_regs);
}

void __init init_IRQ(void)
{
	unsigned int irq;

	for (irq = 0; irq < PHARO_NR_HOST_IRQS; irq++)
		irq_set_chip_and_handler(irq, &dummy_irq_chip, handle_simple_irq);
}
