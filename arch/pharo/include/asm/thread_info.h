/* SPDX-License-Identifier: GPL-2.0 */
/* One CPU, no preemption: the minimum the generic headers ask of an architecture.
 * The thread_info lives in the task_struct (CONFIG_THREAD_INFO_IN_TASK). */
#ifndef _ASM_PHARO_THREAD_INFO_H
#define _ASM_PHARO_THREAD_INFO_H

#include <asm/page.h>

#define THREAD_SIZE_ORDER	1
#define THREAD_SIZE		(PAGE_SIZE << THREAD_SIZE_ORDER)

#ifndef __ASSEMBLY__
struct thread_info {
	unsigned long flags;
	unsigned long syscall_work;
	int preempt_count;
};

#define INIT_THREAD_INFO(tsk) { .flags = 0, .preempt_count = INIT_PREEMPT_COUNT }

#endif

/*
 * The flags are the kernel's common ones (CONFIG_HAVE_GENERIC_TIF_BITS),
 * which is what the generic entry code is written against. Bits 16 and up
 * belong to the architecture.
 */
#define HAVE_TIF_RESTORE_SIGMASK

#include <asm-generic/thread_info_tif.h>

/* execve() succeeded: enter the new program on the way out. */
#define TIF_START_PROGRAM	16
#define _TIF_START_PROGRAM	BIT(TIF_START_PROGRAM)

#endif
