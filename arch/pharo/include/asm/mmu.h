/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_PHARO_MMU_H
#define _ASM_PHARO_MMU_H

/*
 * There is no MMU, and still every process has an address space of its
 * own: the image keeps the memory of a process apart from the kernel's,
 * and @user is the image's handle for it (asm/host.h). 0 while the
 * address space has no memory yet, which is between mm_alloc() and the
 * loader of executables.
 */
typedef struct {
	unsigned long		end_brk;
	long			user;
} mm_context_t;

#endif
