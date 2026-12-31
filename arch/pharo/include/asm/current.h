/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_PHARO_CURRENT_H
#define _ASM_PHARO_CURRENT_H

#ifndef __ASSEMBLY__
struct task_struct;

/* There is one CPU and no register to keep the running task in. */
extern struct task_struct *pharo_current_task;

static __always_inline struct task_struct *get_current(void)
{
	return pharo_current_task;
}
#define current get_current()
#endif

#endif
