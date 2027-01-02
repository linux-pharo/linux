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

/*
 * Where the child of a clone from user mode starts: on the way out of
 * the system call that made it. What this returns is what the system
 * call returns in the child, and the host continues the child's copy of
 * the program's calls with it.
 */
static long pharo_clone_entry(void *arg)
{
	schedule_tail(pharo_last_task);
	return pharo_ret_to_user();
}

int copy_thread(struct task_struct *p, const struct kernel_clone_args *args)
{
	struct pt_regs *regs = (struct pt_regs *)((unsigned long)task_stack_page(p) +
						  THREAD_SIZE) - 1;

	p->thread.regs = regs;
	if (args->fn) {
		/* Room for the state of a user program, should it become one. */
		memset(regs, 0, sizeof(*regs));
		p->thread.fn = args->fn;
		p->thread.fn_arg = args->fn_arg;
		p->thread.host = pharo_host_task_create(pharo_task_entry, p,
							(unsigned long)regs);
		return 0;
	}

	/*
	 * From user mode. A program's calls are not in memory, so the host
	 * gives the child a copy of them. Its variables and its stack are
	 * in the memory of the process. The child of fork() has a memory
	 * of its own by now, a copy that was made with its address space
	 * (init_new_context()). The child of vfork() shares the parent's
	 * memory while the parent waits for it.
	 *
	 * A child with a stack of its own, as every thread is, gets no copy:
	 * it starts in the function that the word at its stack pointer
	 * names. It runs in the memory of its mm, the parent's or a copy.
	 *
	 * What shares the memory needs one or the other. And the thread
	 * pointer is the host's, which has one for the child only when the
	 * child does not borrow the program of its parent.
	 */
	if ((args->flags & CLONE_VM) && !args->stack &&
	    (!(args->flags & CLONE_VFORK) || (args->flags & CLONE_SETTLS)))
		return -EINVAL;

	*regs = *current_pt_regs();
	regs->ret = 0;
	regs->frame = 0;
	p->thread.fn = NULL;
	p->thread.fn_arg = NULL;
	if (args->stack) {
		regs->sp = args->stack;
		p->thread.host = pharo_host_task_thread(pharo_clone_entry, p,
							(unsigned long)regs,
							p->mm->context.user,
							args->stack);
	} else if (args->flags & CLONE_VM)
		p->thread.host = pharo_host_task_clone(pharo_clone_entry, p,
						       (unsigned long)regs);
	else
		p->thread.host = pharo_host_task_fork(pharo_clone_entry, p,
						      (unsigned long)regs,
						      p->mm->context.user);
	if (args->flags & CLONE_SETTLS)
		pharo_host_task_tls(p->thread.host, args->tls);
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

/*
 * A new task starts as a copy of the one that makes it, and a copy must
 * not name the maker's host task: when fork() fails before copy_thread()
 * has given the new task one of its own, the copy is released, and
 * arch_release_task_struct() would end the host task of the maker.
 */
int arch_dup_task_struct(struct task_struct *dst, struct task_struct *src)
{
	*dst = *src;
	dst->thread.host = 0;
	return 0;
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
