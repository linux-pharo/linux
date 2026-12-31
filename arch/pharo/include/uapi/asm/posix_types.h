/* SPDX-License-Identifier: GPL-2.0 WITH Linux-syscall-note */
#ifndef _UAPI_ASM_PHARO_POSIX_TYPES_H
#define _UAPI_ASM_PHARO_POSIX_TYPES_H

/*
 * The compiler's size_t for the borrowed triple is unsigned long, not the
 * unsigned int that asm-generic assumes for 32 bits.
 */
typedef unsigned long	__kernel_size_t;
typedef long		__kernel_ssize_t;
typedef long		__kernel_ptrdiff_t;
#define __kernel_size_t __kernel_size_t

#include <asm-generic/posix_types.h>

#endif
