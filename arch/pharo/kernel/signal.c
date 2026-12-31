// SPDX-License-Identifier: GPL-2.0
/*
 * Signal handlers.
 *
 * The kernel cannot make user code continue somewhere else: there is no
 * instruction pointer to rewrite. It writes a frame to the user stack
 * and remembers it. The image asks for the frame whenever a task is
 * about to continue in user code (pharo_signal_frame()), calls the
 * handler as an ordinary function on top of what was running, and then
 * makes the rt_sigreturn() system call with the stack pointer at the
 * frame. The same holds for Linux on WebAssembly, whose signal.c was
 * read for this.
 */
#include <linux/entry-common.h>
#include <linux/errno.h>
#include <linux/resume_user_mode.h>
#include <linux/signal.h>
#include <linux/syscalls.h>
#include <linux/uaccess.h>

#include <asm/syscall.h>
#include <asm/ucontext.h>

/*
 * The first four words are what the image reads. The handler is a number
 * in the program's own table of functions; the kernel never calls it.
 * The image passes the handler as many of (sig, info, uc) as the function
 * takes, so the C library needs no trampoline and no restorer.
 */
struct rt_sigframe {
	unsigned long handler;
	unsigned long sig;
	unsigned long info_p;
	unsigned long uc_p;
	struct siginfo info;
	struct ucontext uc;
};

SYSCALL_DEFINE0(rt_sigreturn)
{
	struct pt_regs *regs = current_pt_regs();
	struct rt_sigframe __user *frame = (void __user *)regs->sp;
	struct pt_regs saved;
	sigset_t set;

	/* Always make any pending restarted system calls return -EINTR */
	current->restart_block.fn = do_no_restart_syscall;

	if (!access_ok(frame, sizeof(*frame)))
		goto badframe;
	if (__copy_from_user(&set, &frame->uc.uc_sigmask, sizeof(set)))
		goto badframe;
	if (__copy_from_user(&saved, &frame->uc.uc_mcontext.regs,
			     sizeof(saved)))
		goto badframe;

	set_current_blocked(&set);

	/* A frame that was waiting when this one was written waits again. */
	regs->sp = saved.sp;
	regs->frame = saved.frame;

	if (restore_altstack(&frame->uc.uc_stack))
		goto badframe;

	/*
	 * The result of the interrupted system call is with the image,
	 * which also restarts it; a restart code must not come from here.
	 */
	return 0;

badframe:
	force_sig(SIGSEGV);
	return 0;
}

static int setup_rt_frame(struct ksignal *ksig, sigset_t *set,
			  struct pt_regs *regs)
{
	struct rt_sigframe __user *frame;
	unsigned long sp = sigsp(regs->sp, ksig);
	long err = 0;

	sp = ALIGN_DOWN(sp - sizeof(*frame), 16);
	frame = (struct rt_sigframe __user *)sp;
	if (!access_ok(frame, sizeof(*frame)))
		return -EFAULT;

	err |= copy_siginfo_to_user(&frame->info, &ksig->info);

	err |= __put_user(0, &frame->uc.uc_flags);
	err |= __put_user(NULL, &frame->uc.uc_link);
	err |= __save_altstack(&frame->uc.uc_stack, regs->sp);
	err |= __copy_to_user(&frame->uc.uc_mcontext.regs, regs,
			      sizeof(*regs));
	err |= __copy_to_user(&frame->uc.uc_sigmask, set, sizeof(*set));

	err |= __put_user((unsigned long)ksig->ka.sa.sa_handler,
			  &frame->handler);
	err |= __put_user(ksig->sig, &frame->sig);
	err |= __put_user((unsigned long)&frame->info, &frame->info_p);
	err |= __put_user((unsigned long)&frame->uc, &frame->uc_p);
	if (err)
		return -EFAULT;

	regs->sp = sp;
	regs->frame = sp;
	return 0;
}

static void handle_signal(struct ksignal *ksig, struct pt_regs *regs)
{
	sigset_t *oldset = sigmask_to_save();
	int ret;

	/* In a system call: is it called again after the handler? */
	if ((long)regs->syscall_nr >= 0) {
		switch ((long)regs->ret) {
		case -ERESTART_RESTARTBLOCK:
		case -ERESTARTNOHAND:
			regs->ret = -EINTR;
			break;
		case -ERESTARTSYS:
			if (!(ksig->ka.sa.sa_flags & SA_RESTART))
				regs->ret = -EINTR;
			break;
		}
	}

	ret = setup_rt_frame(ksig, oldset, regs);
	signal_setup_done(ret, ksig, 0);
}

void arch_do_signal_or_restart(struct pt_regs *regs)
{
	struct ksignal ksig;

	if (get_signal(&ksig)) {
		handle_signal(&ksig, regs);
		return;
	}

	/*
	 * No handler. A system call that asked to be restarted is called
	 * again by pharo_syscall(); here only the signal mask is put back.
	 */
	restore_saved_sigmask();
}

/**
 * pharo_signal_frame - the frame whose handler has to run now
 *
 * Called by the image before user code continues: after every system
 * call, and again after every handler. Answers the address of the frame
 * and forgets it, or 0.
 */
unsigned long pharo_signal_frame(void)
{
	struct pt_regs *regs = current_pt_regs();
	unsigned long frame = regs->frame;

	regs->frame = 0;
	return frame;
}
