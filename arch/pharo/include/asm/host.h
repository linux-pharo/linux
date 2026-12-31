/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_PHARO_HOST_H
#define _ASM_PHARO_HOST_H

/*
 * What the kernel asks of the Pharo image it runs in. These functions
 * have no body in the kernel: the translator turns a call of one into a
 * message send, and the image answers it. Addresses are offsets into the
 * linear memory.
 */

/* Write @len characters at @s to the image's standard output. */
void pharo_host_console_write(const char *s, unsigned int len);

/* Copy the kernel command line, NUL-terminated, to @buf of @size bytes. */
void pharo_host_command_line(char *buf, unsigned int size);

/* Size of the linear memory in bytes. */
unsigned long pharo_host_memory_size(void);

/* Nanoseconds from a clock that never goes back. */
unsigned long long pharo_host_clock_ns(void);

/*
 * Tasks. Each task is a process of the host that runs only while it is
 * the current task. A handle names it; the task that called
 * start_kernel() has the handle 0.
 *
 * pharo_host_task_create() makes a task that, when first switched to,
 * calls @entry(@arg) with the in-memory stack at @stack_top; @entry does
 * not return. pharo_host_task_switch() lets @next run and returns when
 * something switches back to @prev. pharo_host_task_free() ends a task
 * that will never run again.
 */
unsigned long pharo_host_task_create(void (*entry)(void *), void *arg,
				     unsigned long stack_top);
void pharo_host_task_switch(unsigned long prev, unsigned long next);
void pharo_host_task_free(unsigned long handle);

/* Stop the machine. Does not return. */
void pharo_host_halt(int code) __noreturn;

#endif
