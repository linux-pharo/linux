/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_PHARO_MMU_CONTEXT_H
#define _ASM_PHARO_MMU_CONTEXT_H

#include <linux/errno.h>
#include <linux/mm_types.h>

#include <asm/host.h>
#include <asm-generic/mm_hooks.h>

/*
 * The memory of a process is an object of the image, apart from the
 * kernel's memory and from every other process's. The kernel does not
 * map it: it tells the image which one the running task uses, as
 * another machine would load the base of its page tables, and reads and
 * writes it through asm/uaccess.h.
 */

/*
 * dup_mm() hands over a copy of the parent's mm_struct, its context
 * included: then this is fork, and the child gets a copy of the
 * parent's memory. mm_alloc() hands over zeros: the memory comes when a
 * program is loaded (kernel/binfmt.c).
 */
static inline int init_new_context(struct task_struct *tsk,
				   struct mm_struct *mm)
{
	long copy;

	if (!mm->context.user)
		return 0;
	copy = pharo_host_user_copy(mm->context.user);
	mm->context.user = copy > 0 ? copy : 0;
	return copy > 0 ? 0 : -ENOMEM;
}
#define init_new_context init_new_context

static inline void destroy_context(struct mm_struct *mm)
{
	if (mm->context.user)
		pharo_host_user_free(mm->context.user);
	mm->context.user = 0;
}
#define destroy_context destroy_context

static inline void switch_mm(struct mm_struct *prev, struct mm_struct *next,
			     struct task_struct *tsk)
{
	if (prev != next)
		pharo_host_user_switch(next->context.user);
}

#include <asm-generic/mmu_context.h>

#endif
