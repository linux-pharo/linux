/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_PHARO_UACCESS_H
#define _ASM_PHARO_UACCESS_H

/*
 * The memory of a user program is not part of the kernel's memory: the
 * image keeps one memory per process (asm/mmu.h). An address that comes
 * from a program is an offset into the memory of the running task, and
 * the kernel reads and writes there by asking the image. Nothing else
 * may follow a __user pointer. The same holds on the machines that
 * select ALTERNATE_USER_ADDRESS_SPACE, where an instruction of its own
 * moves data between the two address spaces.
 *
 * The image checks the address against the size of the program's memory
 * and answers the bytes it did not move, so there are no faults to fix
 * up and no exception table.
 */
#include <linux/string.h>
#include <linux/unaligned.h>

#include <asm/host.h>

static inline __must_check unsigned long
raw_copy_from_user(void *to, const void __user *from, unsigned long n)
{
	return pharo_host_user_read(to, (unsigned long)from, n);
}

static inline __must_check unsigned long
raw_copy_to_user(void __user *to, const void *from, unsigned long n)
{
	return pharo_host_user_write((unsigned long)to, from, n);
}
#define INLINE_COPY_FROM_USER
#define INLINE_COPY_TO_USER

static inline __must_check unsigned long
__clear_user(void __user *to, unsigned long n)
{
	return pharo_host_user_clear((unsigned long)to, n);
}
#define __clear_user __clear_user

/* The kernel's own memory is read and written in place. */
#define __get_kernel_nofault(dst, src, type, err_label)			\
do {									\
	*((type *)dst) = get_unaligned((type *)(src));			\
	if (0) /* make sure the label looks used to the compiler */	\
		goto err_label;						\
} while (0)

#define __put_kernel_nofault(dst, src, type, err_label)			\
do {									\
	put_unaligned(*((type *)src), (type *)(dst));			\
	if (0) /* make sure the label looks used to the compiler */	\
		goto err_label;						\
} while (0)

#include <asm-generic/uaccess.h>

#endif
