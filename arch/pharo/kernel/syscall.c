// SPDX-License-Identifier: GPL-2.0
/*
 * System calls.
 *
 * The machine has no trap. User code calls a function that it declares
 * and does not define, the image passes the call on with the caller's
 * stack pointer in front, and it arrives here as an ordinary call of
 * pharo_syscall(). What returns is what the system call returns.
 */
#include <linux/entry-common.h>
#include <linux/errno.h>
#include <linux/nospec.h>
#include <linux/sched.h>
#include <linux/sched/task.h>
#include <linux/signal.h>
#include <linux/syscalls.h>

#include <asm/host.h>
#include <asm/syscall.h>

/*
 * A 64-bit argument does not fit the saved arguments, which are as wide
 * as a pointer. It is passed as two of them, the low half first, and the
 * system calls that take one are replaced by these.
 */
#define PHARO_U64(lo, hi)	(((u64)(hi) << 32) | (u32)(lo))

SYSCALL_DEFINE3(pharo_truncate64, const char __user *, path,
		u32, length_lo, u32, length_hi)
{
	return ksys_truncate(path, PHARO_U64(length_lo, length_hi));
}

SYSCALL_DEFINE3(pharo_ftruncate64, unsigned int, fd,
		u32, length_lo, u32, length_hi)
{
	return ksys_ftruncate(fd, PHARO_U64(length_lo, length_hi),
			      FTRUNCATE_LFS);
}

SYSCALL_DEFINE5(pharo_pread64, unsigned int, fd, char __user *, buf,
		size_t, count, u32, pos_lo, u32, pos_hi)
{
	return ksys_pread64(fd, buf, count, PHARO_U64(pos_lo, pos_hi));
}

SYSCALL_DEFINE5(pharo_pwrite64, unsigned int, fd, const char __user *, buf,
		size_t, count, u32, pos_lo, u32, pos_hi)
{
	return ksys_pwrite64(fd, buf, count, PHARO_U64(pos_lo, pos_hi));
}

SYSCALL_DEFINE4(pharo_readahead, int, fd, u32, offset_lo, u32, offset_hi,
		size_t, count)
{
	return ksys_readahead(fd, PHARO_U64(offset_lo, offset_hi), count);
}

SYSCALL_DEFINE6(pharo_fadvise64_64, int, fd, u32, offset_lo, u32, offset_hi,
		u32, len_lo, u32, len_hi, int, advice)
{
	return ksys_fadvise64_64(fd, PHARO_U64(offset_lo, offset_hi),
				 PHARO_U64(len_lo, len_hi), advice);
}

SYSCALL_DEFINE6(pharo_fallocate, int, fd, int, mode,
		u32, offset_lo, u32, offset_hi, u32, len_lo, u32, len_hi)
{
	return ksys_fallocate(fd, mode, PHARO_U64(offset_lo, offset_hi),
			      PHARO_U64(len_lo, len_hi));
}

SYSCALL_DEFINE6(pharo_sync_file_range, int, fd,
		u32, offset_lo, u32, offset_hi, u32, nbytes_lo, u32, nbytes_hi,
		unsigned int, flags)
{
	return ksys_sync_file_range(fd, PHARO_U64(offset_lo, offset_hi),
				    PHARO_U64(nbytes_lo, nbytes_hi), flags);
}

/* The offset counts units of 4096 bytes, which is the size of a page. */
SYSCALL_DEFINE6(mmap2, unsigned long, addr, unsigned long, len,
		unsigned long, prot, unsigned long, flags,
		unsigned long, fd, unsigned long, pgoff)
{
	return ksys_mmap_pgoff(addr, len, prot, flags, fd,
			       pgoff >> (PAGE_SHIFT - 12));
}

long __pharo_sys_ni_syscall(const struct pt_regs *__unused)
{
	return sys_ni_syscall();
}

#define __pharo_sys_truncate64		__pharo_sys_pharo_truncate64
#define __pharo_sys_ftruncate64		__pharo_sys_pharo_ftruncate64
#define __pharo_sys_pread64		__pharo_sys_pharo_pread64
#define __pharo_sys_pwrite64		__pharo_sys_pharo_pwrite64
#define __pharo_sys_readahead		__pharo_sys_pharo_readahead
#define __pharo_sys_fadvise64_64	__pharo_sys_pharo_fadvise64_64
#define __pharo_sys_fallocate		__pharo_sys_pharo_fallocate
#define __pharo_sys_sync_file_range	__pharo_sys_pharo_sync_file_range

#define __SYSCALL_WITH_COMPAT(nr, native, compat)	__SYSCALL(nr, native)

#undef __SYSCALL
#define __SYSCALL(nr, call)	long __pharo_##call(const struct pt_regs *);
#include <asm/syscall_table_32.h>

#undef __SYSCALL
#define __SYSCALL(nr, call)	[nr] = __pharo_##call,

const syscall_t sys_call_table[__NR_syscalls] = {
	[0 ... __NR_syscalls - 1] = __pharo_sys_ni_syscall,
#include <asm/syscall_table_32.h>
};

/*
 * Whether a system call that was interrupted has to be called again,
 * and under which number. Called after the work on the way out, which
 * has turned the cases that must not be restarted into EINTR.
 */
static bool pharo_syscall_restarts(struct pt_regs *regs, long *nr)
{
	switch ((long)regs->ret) {
	case -ERESTART_RESTARTBLOCK:
		*nr = __NR_restart_syscall;
		return true;
	case -ERESTARTNOHAND:
	case -ERESTARTSYS:
	case -ERESTARTNOINTR:
		return true;
	}
	return false;
}

/*
 * After execve() the caller is gone: the image drops what the task was
 * running and calls the new program's _start. Does not return then.
 */
static void pharo_start_program(struct pt_regs *regs)
{
	if (test_and_clear_thread_flag(TIF_START_PROGRAM))
		pharo_host_enter_user(regs->ip, regs->sp);
}

/**
 * pharo_syscall - the system call entry
 * @sp: the caller's stack pointer, where a signal frame would go
 * @nr: the number of the system call
 * @a0: its arguments; those it does not take are ignored
 *
 * Nothing can rewind user code to the call, so restarting happens here.
 * When no handler runs, the system call is called again at once. When a
 * handler has to run first, the restart code itself is returned: the
 * image runs the handlers (pharo_signal_frame()) and then makes the same
 * call again, or restart_syscall() for ERESTART_RESTARTBLOCK. User code
 * never sees those codes.
 */
long pharo_syscall(unsigned long sp, long nr, unsigned long a0,
		   unsigned long a1, unsigned long a2, unsigned long a3,
		   unsigned long a4, unsigned long a5)
{
	struct pt_regs *regs = current_pt_regs();

	regs->sp = sp;
	regs->args[0] = a0;
	regs->args[1] = a1;
	regs->args[2] = a2;
	regs->args[3] = a3;
	regs->args[4] = a4;
	regs->args[5] = a5;

	do {
		regs->syscall_nr = nr;
		regs->ret = -ENOSYS;

		local_irq_disable();
		if (syscall_enter_from_user_mode_randomize_stack(regs, &nr) &&
		    nr >= 0 && nr < __NR_syscalls) {
			nr = array_index_nospec(nr, __NR_syscalls);
			regs->ret = sys_call_table[nr](regs);
		}
		syscall_exit_to_user_mode(regs);
		local_irq_enable();
	} while (!regs->frame && pharo_syscall_restarts(regs, &nr));

	regs->syscall_nr = -1;
	pharo_start_program(regs);
	return regs->ret;
}

/**
 * pharo_ret_to_user - the way to user code that is not a return from
 *		       pharo_syscall()
 *
 * For a kernel thread whose function returned after execve(), which
 * does not return from here, and for the child of a clone, where the
 * result is what the child's copy of the system call returns.
 */
long pharo_ret_to_user(void)
{
	struct pt_regs *regs = current_pt_regs();

	local_irq_disable();
	syscall_exit_to_user_mode(regs);
	local_irq_enable();

	regs->syscall_nr = -1;
	pharo_start_program(regs);
	return regs->ret;
}

/**
 * pharo_user_interrupt - an interrupt for a task that runs user code
 * @sp: the program's stack pointer, where a signal frame would go
 *
 * User code never enables interrupts, because it never disables them, so
 * a program that makes no system call would keep the machine. When an
 * interrupt is pending for such a task, the image calls this on top of
 * whatever the program was doing. Enabling interrupts once is where the
 * image delivers what is pending; the way out reschedules and sets up
 * signal frames exactly as the way out of a system call does, and the
 * image runs their handlers (pharo_signal_frame()) before the program
 * goes on.
 */
void pharo_user_interrupt(unsigned long sp)
{
	struct pt_regs *regs = current_pt_regs();

	regs->sp = sp;
	local_irq_disable();
	irqentry_enter_from_user_mode(regs);
	local_irq_enable();
	local_irq_disable();
	irqentry_exit_to_user_mode(regs);
	local_irq_enable();
}

/**
 * pharo_user_returned - the program's _start() returned
 *
 * Called by the image. There is nothing to return to, as after a jump to
 * an address that holds no code; the process ends the way that ends.
 */
void pharo_user_returned(void)
{
	do_group_exit(SIGILL);
}
