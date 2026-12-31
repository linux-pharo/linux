// SPDX-License-Identifier: GPL-2.0
/*
 * Delays wait for the host's clock; nothing is calibrated.
 */
#include <linux/delay.h>
#include <linux/init.h>

#include <asm/host.h>

void __delay(unsigned long loops)
{
	__ndelay(loops);
}

void __ndelay(unsigned long nsecs)
{
	unsigned long long end = pharo_host_clock_ns() + nsecs;

	while (pharo_host_clock_ns() < end)
		cpu_relax();
}

void __udelay(unsigned long usecs)
{
	__ndelay(usecs * 1000);
}

void __const_udelay(unsigned long xloops)
{
	/* xloops is usecs * 2^32 / 1000000, rounded up. */
	__udelay(xloops / 0x10c7UL);
}

void calibrate_delay(void)
{
	loops_per_jiffy = NSEC_PER_SEC / HZ;
}
