// SPDX-License-Identifier: GPL-2.0
/*
 * The clock and the timer of the image: a clocksource that reads
 * nanoseconds, and a one-shot clock event that asks for an interrupt
 * some nanoseconds from now.
 */
#include <linux/clockchips.h>
#include <linux/clocksource.h>
#include <linux/init.h>
#include <linux/interrupt.h>
#include <linux/time.h>
#include <linux/timekeeping.h>

#include <asm/host.h>

static u64 pharo_clock_read(struct clocksource *cs)
{
	return pharo_host_clock_ns();
}

static struct clocksource pharo_clocksource = {
	.name	= "pharo",
	.rating	= 300,
	.read	= pharo_clock_read,
	.mask	= CLOCKSOURCE_MASK(64),
	.flags	= CLOCK_SOURCE_IS_CONTINUOUS,
};

static int pharo_timer_set_next_event(unsigned long delta,
				      struct clock_event_device *evt)
{
	pharo_host_timer_arm(delta);
	return 0;
}

static int pharo_timer_shutdown(struct clock_event_device *evt)
{
	pharo_host_timer_cancel();
	return 0;
}

static struct clock_event_device pharo_clockevent = {
	.name			= "pharo",
	.features		= CLOCK_EVT_FEAT_ONESHOT,
	.rating			= 300,
	.set_next_event		= pharo_timer_set_next_event,
	.set_state_shutdown	= pharo_timer_shutdown,
};

static irqreturn_t pharo_timer_interrupt(int irq, void *dev_id)
{
	pharo_clockevent.event_handler(&pharo_clockevent);
	return IRQ_HANDLED;
}

void read_persistent_clock64(struct timespec64 *ts)
{
	*ts = ns_to_timespec64(pharo_host_date_ns());
}

void __init time_init(void)
{
	if (request_irq(PHARO_IRQ_TIMER, pharo_timer_interrupt, IRQF_TIMER,
			"timer", NULL))
		panic("pharo: no timer interrupt");

	clocksource_register_hz(&pharo_clocksource, NSEC_PER_SEC);

	/* One tick of the device is one nanosecond. */
	pharo_clockevent.cpumask = cpumask_of(0);
	clockevents_config_and_register(&pharo_clockevent, NSEC_PER_SEC,
					1000, ULONG_MAX);
}
