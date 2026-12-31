/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_PHARO_STRING_H
#define _ASM_PHARO_STRING_H

/*
 * The image moves memory in blocks. Like the functions of asm/host.h,
 * these have no body in the kernel: a call of one is a message to the
 * image, which answers what the C function returns.
 */
#define __HAVE_ARCH_MEMCPY
void *memcpy(void *dest, const void *src, size_t count);

#define __HAVE_ARCH_MEMMOVE
void *memmove(void *dest, const void *src, size_t count);

#define __HAVE_ARCH_MEMSET
void *memset(void *s, int c, size_t count);

#endif
