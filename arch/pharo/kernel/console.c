// SPDX-License-Identifier: GPL-2.0
/*
 * The console writes to the standard output of the image. It is
 * registered from setup_arch(), so that everything printed since the
 * first printk() comes out there.
 */
#include <linux/console.h>
#include <linux/init.h>

#include <asm/host.h>
#include <asm/setup.h>

static void pharo_console_write(struct console *con, const char *s,
				unsigned int count)
{
	pharo_host_console_write(s, count);
}

static struct console pharo_console = {
	.name	= "pharo",
	.write	= pharo_console_write,
	.flags	= CON_PRINTBUFFER,
	.index	= -1,
};

void __init pharo_console_init(void)
{
	register_console(&pharo_console);
}
