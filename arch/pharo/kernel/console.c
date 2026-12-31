// SPDX-License-Identifier: GPL-2.0
/*
 * The console writes to the standard output of the image. It is
 * registered from setup_arch(), so that everything printed since the
 * first printk() comes out there. With CONFIG_TTY it is a terminal too,
 * which is what /dev/console opens: the standard input and output of
 * init. What is typed arrives with an interrupt; the handler asks the
 * image for the characters.
 */
#include <linux/console.h>
#include <linux/err.h>
#include <linux/init.h>
#include <linux/interrupt.h>
#include <linux/tty.h>
#include <linux/tty_driver.h>
#include <linux/tty_flip.h>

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

/*
 * Characters are taken from the image only while the terminal is open
 * and has asked for them; until then the image keeps them.
 */
static bool pharo_tty_listening;

static irqreturn_t pharo_tty_interrupt(int irq, void *dev_id)
{
	struct tty_port *port = &pharo_tty_port;
	u8 buf[64];
	unsigned int count;

	while (pharo_tty_listening) {
		count = tty_buffer_request_room(port, sizeof(buf));
		if (!count)
			break;
		count = pharo_host_console_read(buf, count);
		if (!count)
			break;
		tty_insert_flip_string(port, buf, count);
	}
	tty_flip_buffer_push(port);
	return IRQ_HANDLED;
}

/* Take what was typed before anyone listened. */
static void pharo_tty_listen(void)
{
	pharo_tty_listening = true;
	pharo_host_irq_raise(PHARO_IRQ_CONSOLE);
}

static int pharo_tty_activate(struct tty_port *port, struct tty_struct *tty)
{
	pharo_tty_listen();
	return 0;
}

static void pharo_tty_shutdown(struct tty_port *port)
{
	pharo_tty_listening = false;
}

static const struct tty_port_operations pharo_tty_port_ops = {
	.activate	= pharo_tty_activate,
	.shutdown	= pharo_tty_shutdown,
};

static int pharo_tty_open(struct tty_struct *tty, struct file *filp)
{
	return tty_port_open(&pharo_tty_port, tty, filp);
}

static void pharo_tty_close(struct tty_struct *tty, struct file *filp)
{
	tty_port_close(&pharo_tty_port, tty, filp);
}

static void pharo_tty_hangup(struct tty_struct *tty)
{
	tty_port_hangup(&pharo_tty_port);
}

/* The line discipline has no room: leave what is typed in the image. */
static void pharo_tty_throttle(struct tty_struct *tty)
{
	pharo_tty_listening = false;
}

static void pharo_tty_unthrottle(struct tty_struct *tty)
{
	pharo_tty_listen();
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
	.hangup		= pharo_tty_hangup,
	.throttle	= pharo_tty_throttle,
	.unthrottle	= pharo_tty_unthrottle,
};

static int __init pharo_tty_init(void)
{
	struct tty_driver *driver;
	int err;

	driver = tty_alloc_driver(1, TTY_DRIVER_REAL_RAW);
	if (IS_ERR(driver))
		return PTR_ERR(driver);

	tty_port_init(&pharo_tty_port);
	pharo_tty_port.ops = &pharo_tty_port_ops;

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

	if (request_irq(PHARO_IRQ_CONSOLE, pharo_tty_interrupt, 0, "console",
			NULL))
		pr_warn("pharo: no console interrupt, so no input\n");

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
