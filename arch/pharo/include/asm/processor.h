/* SPDX-License-Identifier: GPL-2.0 */
/* The processor is the Pharo VM: no registers to save, nothing to relax. */
#ifndef _ASM_PHARO_PROCESSOR_H
#define _ASM_PHARO_PROCESSOR_H

#include <asm/page.h>

struct task_struct;

struct pt_regs;

struct thread_struct {
	struct pt_regs *regs;
	/* The host's handle of this task; 0 for the first one. */
	unsigned long host;
	/* What a kernel thread runs. */
	int (*fn)(void *);
	void *fn_arg;
};

#define INIT_THREAD { }

#define TASK_SIZE		(0xffffffffUL)
#define STACK_TOP		TASK_SIZE
#define STACK_TOP_MAX		TASK_SIZE

#define cpu_relax()		barrier()
#define task_pt_regs(task)	((task)->thread.regs)
#define KSTK_EIP(task)		(0UL)
#define KSTK_ESP(task)		(0UL)

unsigned long __get_wchan(struct task_struct *p);

/* @program is the handle the host gave for the loaded executable. */
void start_thread(struct pt_regs *regs, unsigned long program,
		  unsigned long sp);

static inline void prefetch(const void *address) { }
static inline void prefetchw(const void *address) { }

#endif
