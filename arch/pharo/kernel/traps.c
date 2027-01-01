// SPDX-License-Identifier: GPL-2.0
/*
 * Errors in user code.
 *
 * There is no trap here either. A load or store outside of the program's
 * memory, a call of a function that does not exist, a division by zero:
 * each is an error in the image, in the process that runs the task. The
 * image calls pharo_user_fault() on top of the place where it happened,
 * and the program gets the signal it would get on any machine.
 */
#include <linux/entry-common.h>
#include <linux/printk.h>
#include <linux/sched.h>
#include <linux/sched/signal.h>
#include <linux/signal.h>

#include <asm/host.h>
#include <asm/syscall.h>

static const struct {
	int sig;
	int code;
	const char *name;
} faults[] = {
	[PHARO_FAULT_ADDRESS]	= { SIGSEGV, SEGV_MAPERR, "segfault" },
	[PHARO_FAULT_DIVISION]	= { SIGFPE, FPE_INTDIV, "division by zero" },
	[PHARO_FAULT_CODE]	= { SIGILL, ILL_ILLOPC, "no such code" },
};

/* Whether to say so in the log: /proc/sys/debug/exception-trace */
int show_unhandled_signals = 1;

/* One line for a program that is about to end, as on x86. */
static void show_fault(const char *name, unsigned long address)
{
	char function[64];

	pharo_host_fault_function(function, sizeof(function));
	pr_info("%s[%d]: %s at %lx in %s\n", current->comm,
		task_pid_nr(current), name, address, function);
}

/**
 * pharo_user_fault - user code did something that cannot be done
 * @sp: the program's stack pointer, where a signal frame would go
 * @fault: what it did, one of PHARO_FAULT_*
 * @address: the address it used, which siginfo has as si_addr
 *
 * Does not return when the signal ends the program. It returns when the
 * program has a handler: the image then runs it (pharo_signal_frame()),
 * and when the handler returns, does again what failed, as a processor
 * goes back to the instruction. force_sig_fault() sees to a program that
 * blocks or ignores the signal, or whose handler fails the same way: it
 * ends.
 */
void pharo_user_fault(unsigned long sp, unsigned int fault,
		      unsigned long address)
{
	struct pt_regs *regs = current_pt_regs();

	if (fault >= ARRAY_SIZE(faults))
		fault = PHARO_FAULT_CODE;

	regs->sp = sp;
	local_irq_disable();
	irqentry_enter_from_user_mode(regs);
	local_irq_enable();

	if (show_unhandled_signals &&
	    unhandled_signal(current, faults[fault].sig) &&
	    printk_ratelimit())
		show_fault(faults[fault].name, address);
	force_sig_fault(faults[fault].sig, faults[fault].code,
			(void __user *)address);

	local_irq_disable();
	irqentry_exit_to_user_mode(regs);
	local_irq_enable();
}
