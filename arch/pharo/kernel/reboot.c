// SPDX-License-Identifier: GPL-2.0
#include <linux/init.h>
#include <linux/notifier.h>
#include <linux/panic_notifier.h>
#include <linux/pm.h>
#include <linux/reboot.h>

#include <asm/host.h>

void machine_restart(char *cmd)
{
	pharo_host_halt(PHARO_HALT_RESTART);
}

void machine_halt(void)
{
	pharo_host_halt(PHARO_HALT_OFF);
}

void machine_power_off(void)
{
	pharo_host_halt(PHARO_HALT_OFF);
}

/* Set, so that the kernel knows a way to switch off and does not halt instead. */
void (*pm_power_off)(void) = machine_power_off;

/*
 * A panic ends in a loop that waits for someone to look at the machine.
 * Hand the message to the image instead; it stops the kernel there.
 */
static int pharo_panic(struct notifier_block *nb, unsigned long event,
		       void *message)
{
	pharo_host_panic(message);
	return NOTIFY_DONE;
}

static struct notifier_block pharo_panic_notifier = {
	.notifier_call	= pharo_panic,
	.priority	= INT_MIN,
};

static int __init pharo_panic_setup(void)
{
	atomic_notifier_chain_register(&panic_notifier_list,
				       &pharo_panic_notifier);
	return 0;
}
early_initcall(pharo_panic_setup);
