// SPDX-License-Identifier: GPL-2.0
/*
 * The console writes to the standard output of the image. It is
 * registered from setup_arch(), so that everything printed since the
 * first printk() comes out there. With CONFIG_TTY it is a terminal too,
 * which is what /dev/console opens: the standard output of init.
 */
#include <linux/console.h>
#include <linux/err.h>
#include <linux/init.h>
#include <linux/tty.h>
#include <linux/tty_driver.h>

#include <asm/host.h>
#include <asm/setup.h>

static void pharo_console_write(struct console *con, const char *s,
				unsigned int count)
{
	pharo_host_console_write(s, count);
}

#ifdef CONFIG_TTY
static struct tty_port pharo_tty_port;
static struct tty_driver *pharo_tty_driver;

static struct tty_driver *pharo_console_device(struct console *con, int *index)
{
	*index = 0;
	return pharo_tty_driver;
}

static int pharo_tty_open(struct tty_struct *tty, struct file *filp)
{
	return 0;
}

static void pharo_tty_close(struct tty_struct *tty, struct file *filp)
{
}

static ssize_t pharo_tty_write(struct tty_struct *tty, const u8 *buf,
			       size_t count)
{
	pharo_host_console_write(buf, count);
	return count;
}

/* The image takes whatever it is given, at once. */
static unsigned int pharo_tty_write_room(struct tty_struct *tty)
{
	return PAGE_SIZE;
}

static const struct tty_operations pharo_tty_ops = {
	.open		= pharo_tty_open,
	.close		= pharo_tty_close,
	.write		= pharo_tty_write,
	.write_room	= pharo_tty_write_room,
};

static int __init pharo_tty_init(void)
{
	struct tty_driver *driver;
	int err;

	driver = tty_alloc_driver(1, TTY_DRIVER_REAL_RAW);
	if (IS_ERR(driver))
		return PTR_ERR(driver);

	tty_port_init(&pharo_tty_port);

	driver->driver_name = "pharo";
	driver->name = "ttyPharo";
	driver->type = TTY_DRIVER_TYPE_SYSTEM;
	driver->subtype = SYSTEM_TYPE_TTY;
	driver->init_termios = tty_std_termios;
	/* Whatever shows the image's standard output ends the lines. */
	driver->init_termios.c_oflag &= ~OPOST;

	tty_set_operations(driver, &pharo_tty_ops);
	tty_port_link_device(&pharo_tty_port, driver, 0);
	err = tty_register_driver(driver);
	if (err) {
		tty_driver_kref_put(driver);
		tty_port_destroy(&pharo_tty_port);
		return err;
	}

	pharo_tty_driver = driver;
	return 0;
}
device_initcall(pharo_tty_init);
#endif

static struct console pharo_console = {
	.name	= "pharo",
	.write	= pharo_console_write,
#ifdef CONFIG_TTY
	.device	= pharo_console_device,
#endif
	.flags	= CON_PRINTBUFFER,
	.index	= -1,
};

void __init pharo_console_init(void)
{
	register_console(&pharo_console);
}
