// SPDX-License-Identifier: GPL-2.0
/*
 * Tasks. A task is a process of the host; exactly one of them runs, the
 * others wait until they are switched to. No registers are saved: a
 * task's C call stack is its host process, and the host keeps each
 * task's in-memory stack pointer.
 */
#include <linux/cpu.h>
#include <linux/errno.h>
#include <linux/panic.h>
#include <linux/printk.h>
#include <linux/sched.h>
#include <linux/sched/debug.h>
#include <linux/sched/task.h>
#include <linux/sched/task_stack.h>
#include <linux/string.h>

#include <asm/host.h>
#include <asm/switch_to.h>
#include <asm/syscall.h>

/* The task that ran before the one running now. */
static struct task_struct *pharo_last_task;

/*
 * Called with interrupts disabled, and returns with them disabled. The
 * host waits until an interrupt is pending; enabling interrupts once is
 * where it is handled.
 */
void arch_cpu_idle(void)
{
	pharo_host_idle();
	raw_local_irq_enable();
	raw_local_irq_disable();
}

/* Where a new task starts when it is switched to for the first time. */
static void pharo_task_entry(void *arg)
{
	struct task_struct *p = arg;

	schedule_tail(pharo_last_task);
	p->thread.fn(p->thread.fn_arg);

	/*
	 * A kernel thread's function returns only after it has made the
	 * task a user program with execve(), and then this enters it.
	 */
	pharo_ret_to_user();
	panic("pharo: a kernel thread returned without a program to run");
}

int copy_thread(struct task_struct *p, const struct kernel_clone_args *args)
{
	/* Only kernel threads so far: nothing can fork from user mode. */
	if (!args->fn)
		return -ENOSYS;

	/* Room for the saved state of a user program, should it become one. */
	p->thread.regs = (struct pt_regs *)((unsigned long)task_stack_page(p) +
					    THREAD_SIZE) - 1;
	memset(p->thread.regs, 0, sizeof(*p->thread.regs));
	p->thread.fn = args->fn;
	p->thread.fn_arg = args->fn_arg;
	p->thread.host = pharo_host_task_create(pharo_task_entry, p,
			(unsigned long)p->thread.regs);
	return 0;
}

struct task_struct *__switch_to(struct task_struct *prev,
				struct task_struct *next)
{
	pharo_last_task = prev;
	pharo_current_task = next;
	pharo_host_task_switch(prev->thread.host, next->thread.host);

	/* Running again: someone switched back, and noted who they were. */
	return pharo_last_task;
}

void arch_release_task_struct(struct task_struct *tsk)
{
	if (tsk->thread.host)
		pharo_host_task_free(tsk->thread.host);
}

unsigned long __get_wchan(struct task_struct *p)
{
	return 0;
}

void flush_thread(void)
{
}

/*
 * The current task becomes the program @program. Nothing changes until
 * the task is on its way to user mode, where the host enters the program
 * (pharo_ret_to_user() and pharo_syscall() in syscall.c).
 */
void start_thread(struct pt_regs *regs, unsigned long program,
		  unsigned long sp)
{
	memset(regs, 0, sizeof(*regs));
	regs->ip = program;
	regs->sp = sp;
	regs->user = 1;
	regs->syscall_nr = -1;
	set_thread_flag(TIF_START_PROGRAM);
}

void show_regs(struct pt_regs *regs)
{
	pr_info("ip: %08lx sp: %08lx\n", regs->ip, regs->sp);
}

void show_stack(struct task_struct *task, unsigned long *sp,
		const char *loglvl)
{
}
