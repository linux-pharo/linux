/* SPDX-License-Identifier: GPL-2.0 WITH Linux-syscall-note */
#ifndef _UAPI_ASM_PHARO_PTRACE_H
#define _UAPI_ASM_PHARO_PTRACE_H

/* The requests that every architecture numbers for itself. */
#define PTRACE_SYSEMU			31
#define PTRACE_SYSEMU_SINGLESTEP	32

#ifndef __ASSEMBLY__
/*
 * The machine has no registers. What a trap frame can record is where
 * the task was: a function number, its in-memory stack pointer, and
 * whether it was running user code.
 */
struct pt_regs {
	unsigned long ip;
	unsigned long sp;
	unsigned long user;
	unsigned long syscall_nr;
	unsigned long args[6];
	unsigned long ret;
	/* A signal frame whose handler runs before user code continues. */
	unsigned long frame;
};
#endif

#endif
