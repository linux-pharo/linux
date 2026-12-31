/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Every system call takes the saved arguments, not the arguments.
 *
 * A function pointer on this machine is a number in a table of methods,
 * and a method can only be called with the number of arguments it has.
 * A table of handlers that take between none and six arguments could
 * not be called through one type, so they all get the same one:
 *
 *	long __pharo_sys_read(const struct pt_regs *regs);
 *
 * Based on arch/arm64/include/asm/syscall_wrapper.h.
 */
#ifndef _ASM_PHARO_SYSCALL_WRAPPER_H
#define _ASM_PHARO_SYSCALL_WRAPPER_H

#include <asm/ptrace.h>

#define SC_PHARO_REGS_TO_ARGS(x, ...)				\
	__MAP(x,__SC_ARGS					\
	      ,,regs->args[0],,regs->args[1],,regs->args[2]	\
	      ,,regs->args[3],,regs->args[4],,regs->args[5])

#define __SYSCALL_DEFINEx(x, name, ...)						\
	long __pharo_sys##name(const struct pt_regs *regs);			\
	ALLOW_ERROR_INJECTION(__pharo_sys##name, ERRNO);			\
	static long __se_sys##name(__MAP(x,__SC_LONG,__VA_ARGS__));		\
	static inline long __do_sys##name(__MAP(x,__SC_DECL,__VA_ARGS__));	\
	long __pharo_sys##name(const struct pt_regs *regs)			\
	{									\
		return __se_sys##name(SC_PHARO_REGS_TO_ARGS(x,__VA_ARGS__));	\
	}									\
	static long __se_sys##name(__MAP(x,__SC_LONG,__VA_ARGS__))		\
	{									\
		long ret = __do_sys##name(__MAP(x,__SC_CAST,__VA_ARGS__));	\
		__MAP(x,__SC_TEST,__VA_ARGS__);					\
		__PROTECT(x, ret,__MAP(x,__SC_ARGS,__VA_ARGS__));		\
		return ret;							\
	}									\
	static inline long __do_sys##name(__MAP(x,__SC_DECL,__VA_ARGS__))

#define SYSCALL_DEFINE0(sname)							\
	SYSCALL_METADATA(_##sname, 0);						\
	long __pharo_sys_##sname(const struct pt_regs *__unused);		\
	ALLOW_ERROR_INJECTION(__pharo_sys_##sname, ERRNO);			\
	long __pharo_sys_##sname(const struct pt_regs *__unused)

/*
 * A system call that the configuration leaves out. The generic form is
 * an assembler alias, which bitcode cannot carry; a weak function is
 * replaced by the real one when the objects are joined.
 */
#define COND_SYSCALL(name)							\
	long __pharo_sys_##name(const struct pt_regs *regs);			\
	long __weak __pharo_sys_##name(const struct pt_regs *regs)		\
	{									\
		return sys_ni_syscall();					\
	}

/* No second set of system calls for programs of another word size. */
#define COND_SYSCALL_COMPAT(name)

/* linux/syscalls.h leaves this out when system calls are wrapped. */
asmlinkage long sys_ni_syscall(void);

long __pharo_sys_ni_syscall(const struct pt_regs *__unused);

#endif
