// SPDX-License-Identifier: GPL-2.0
#include <linux/pm.h>
#include <linux/reboot.h>

#include <asm/host.h>

void machine_restart(char *cmd)
{
	pharo_host_halt(1);
}

void machine_halt(void)
{
	pharo_host_halt(0);
}

void machine_power_off(void)
{
	pharo_host_halt(0);
}

void (*pm_power_off)(void);
