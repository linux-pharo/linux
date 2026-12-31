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

/* Stop the machine. Does not return. */
void pharo_host_halt(int code) __noreturn;

#endif
