// SPDX-License-Identifier: GPL-2.0
/*
 * Tasks. Only the first one exists so far: creating and switching tasks
 * will ask the host for a process and a semaphore each.
 */
#include <linux/cpu.h>
#include <linux/errno.h>
#include <linux/printk.h>
#include <linux/sched.h>
#include <linux/sched/debug.h>
#include <linux/sched/task.h>

#include <asm/switch_to.h>

/*
 * Called with interrupts disabled, and returns with them disabled. In
 * between they are enabled once, which is where a pending interrupt
 * will be handled.
 */
void arch_cpu_idle(void)
{
	raw_local_irq_enable();
	raw_local_irq_disable();
}

int copy_thread(struct task_struct *p, const struct kernel_clone_args *args)
{
	return -ENOSYS;
}

struct task_struct *__switch_to(struct task_struct *prev,
				struct task_struct *next)
{
	pharo_current_task = next;
	return prev;
}

unsigned long __get_wchan(struct task_struct *p)
{
	return 0;
}

void flush_thread(void)
{
}

void show_regs(struct pt_regs *regs)
{
	pr_info("ip: %08lx sp: %08lx\n", regs->ip, regs->sp);
}

void show_stack(struct task_struct *task, unsigned long *sp,
		const char *loglvl)
{
}
