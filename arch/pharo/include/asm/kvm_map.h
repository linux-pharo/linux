/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_PHARO_KVM_MAP_H
#define _ASM_PHARO_KVM_MAP_H

/*
 * mmap() of a processor of a virtual machine, the one file whose shared
 * mapping the kernel can give a program (mm/user.c). Answers the address
 * or a negative error number, -ENODEV for every other file.
 */
#include <linux/errno.h>

struct file;

#ifdef CONFIG_PHARO_KVM
unsigned long pharo_kvm_map(struct file *file, unsigned long len,
			    unsigned long pgoff);
#else
static inline unsigned long pharo_kvm_map(struct file *file, unsigned long len,
					  unsigned long pgoff)
{
	return -ENODEV;
}
#endif

#endif
