// SPDX-License-Identifier: GPL-2.0
/*
 * Tracing another task. Only the requests that need nothing from the
 * architecture: there are no registers to read or write and no way to
 * step, so the saved state of a task is not shown to a tracer yet.
 */
#include <linux/ptrace.h>
#include <linux/sched.h>

void ptrace_disable(struct task_struct *child)
{
}

long arch_ptrace(struct task_struct *child, long request,
		 unsigned long addr, unsigned long data)
{
	return ptrace_request(child, request, addr, data);
}
