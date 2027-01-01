/* SPDX-License-Identifier: GPL-2.0 */
/* See asm-generic/syscall.h for what each of these has to do. */
#ifndef _ASM_PHARO_SYSCALL_H
#define _ASM_PHARO_SYSCALL_H

#include <linux/elf-em.h>
#include <linux/err.h>
#include <linux/sched.h>
#include <linux/string.h>
#include <uapi/linux/audit.h>

#include <asm/ptrace.h>

/* No ELF machine number stands for this machine. */
#define AUDIT_ARCH_PHARO	(EM_NONE | __AUDIT_ARCH_LE)

typedef long (*syscall_t)(const struct pt_regs *);
extern const syscall_t sys_call_table[];

static inline int syscall_get_nr(struct task_struct *task,
				 struct pt_regs *regs)
{
	return regs->syscall_nr;
}

static inline void syscall_set_nr(struct task_struct *task,
				  struct pt_regs *regs, int nr)
{
	regs->syscall_nr = nr;
}

/* The arguments are never overwritten, so there is nothing to put back. */
static inline void syscall_rollback(struct task_struct *task,
				    struct pt_regs *regs)
{
}

static inline long syscall_get_error(struct task_struct *task,
				     struct pt_regs *regs)
{
	return IS_ERR_VALUE(regs->ret) ? regs->ret : 0;
}

static inline long syscall_get_return_value(struct task_struct *task,
					    struct pt_regs *regs)
{
	return regs->ret;
}

static inline void syscall_set_return_value(struct task_struct *task,
					    struct pt_regs *regs,
					    int error, long val)
{
	regs->ret = (long)error ?: val;
}

static inline void syscall_get_arguments(struct task_struct *task,
					 struct pt_regs *regs,
					 unsigned long *args)
{
	memcpy(args, regs->args, sizeof(regs->args));
}

static inline void syscall_set_arguments(struct task_struct *task,
					 struct pt_regs *regs,
					 const unsigned long *args)
{
	memcpy(regs->args, args, sizeof(regs->args));
}

static inline int syscall_get_arch(struct task_struct *task)
{
	return AUDIT_ARCH_PHARO;
}

static inline bool arch_syscall_is_vdso_sigreturn(struct pt_regs *regs)
{
	return false;
}

/*
 * The system call entry, called by user code as a function; the way to
 * user code for a task that did not come through it; and what the image
 * calls when a program's _start() returned (kernel/syscall.c) and when
 * its code did something that cannot be done (kernel/traps.c).
 */
long pharo_syscall(unsigned long sp, long nr, unsigned long a0,
		   unsigned long a1, unsigned long a2, unsigned long a3,
		   unsigned long a4, unsigned long a5);
long pharo_ret_to_user(void);
void pharo_user_interrupt(unsigned long sp);
void pharo_user_returned(void);
void pharo_user_fault(unsigned long sp, unsigned int fault,
		      unsigned long address);
unsigned long pharo_signal_frame(void);

#endif
