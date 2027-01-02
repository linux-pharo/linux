// SPDX-License-Identifier: GPL-2.0
/*
 * The memory of user programs.
 *
 * A process's memory is an object of the image, not pages of the kernel
 * (asm/mmu.h, asm/uaccess.h). So the kernel keeps no mappings for it:
 * the system calls that map and unmap memory are answered here by
 * asking the image, in place of those of mm/nommu.c, which hand out the
 * kernel's own pages.
 *
 * What a program can map is memory of its own: anonymous, or holding a
 * copy of a part of a file. Memory shared with another process, and a
 * file mapped so that writing to the memory writes to the file, need
 * pages that two address spaces hold at once, and there are none. The one
 * exception is a processor of a virtual machine (kernel/kvm.c), whose
 * mapping is a copy with fixed times at which it is made.
 */
#include <linux/errno.h>
#include <linux/export.h>
#include <linux/file.h>
#include <linux/mm.h>
#include <linux/mman.h>
#include <linux/sched.h>
#include <linux/syscalls.h>
#include <linux/uaccess.h>

#include <asm/host.h>
#include <asm/kvm_map.h>

static unsigned long map_shared(unsigned long fd, unsigned long len,
				unsigned long flags, unsigned long pgoff)
{
	CLASS(fd, f)(fd);

	if ((flags & MAP_TYPE) != MAP_SHARED || (flags & MAP_ANONYMOUS))
		return -ENODEV;
	if (fd_empty(f))
		return -EBADF;
	return pharo_kvm_map(fd_file(f), PAGE_ALIGN(len), pgoff);
}

/* The offset counts units of 4096 bytes, which is the size of a page. */
SYSCALL_DEFINE6(mmap2, unsigned long, addr, unsigned long, len,
		unsigned long, prot, unsigned long, flags,
		unsigned long, fd, unsigned long, pgoff)
{
	unsigned long where;
	long got;

	if (!len)
		return -EINVAL;
	if (len > TASK_SIZE - PAGE_SIZE)
		return -ENOMEM;
	/* The image says where memory goes; a program cannot. */
	if (flags & MAP_FIXED)
		return -EINVAL;
	if ((flags & MAP_TYPE) != MAP_PRIVATE)
		return map_shared(fd, len, flags, pgoff);

	len = PAGE_ALIGN(len);
	where = pharo_host_user_map(len);
	if (IS_ERR_VALUE(where) || (flags & MAP_ANONYMOUS))
		return where;

	/* A private mapping of a file is a copy of that part of the file. */
	got = ksys_pread64(fd, (char __user *)where, len, (loff_t)pgoff << 12);
	if (got < 0) {
		pharo_host_user_unmap(where, len);
		return got;
	}
	return where;
}

SYSCALL_DEFINE2(pharo_munmap, unsigned long, addr, size_t, len)
{
	if (!len || offset_in_page(addr))
		return -EINVAL;
	return pharo_host_user_unmap(addr, PAGE_ALIGN(len));
}

/* The C library then allocates anew and copies. */
SYSCALL_DEFINE5(pharo_mremap, unsigned long, addr, unsigned long, old_len,
		unsigned long, new_len, unsigned long, flags,
		unsigned long, new_addr)
{
	return -ENOMEM;
}

/* The break cannot move: a C library allocates with mmap(). */
SYSCALL_DEFINE1(pharo_brk, unsigned long, brk)
{
	return current->mm->brk;
}

long strncpy_from_user(char *dst, const char __user *src, long count)
{
	if (unlikely(count <= 0))
		return 0;
	return pharo_host_user_string(dst, (unsigned long)src, count);
}
EXPORT_SYMBOL(strncpy_from_user);

long strnlen_user(const char __user *src, long count)
{
	if (unlikely(count <= 0))
		return 0;
	return pharo_host_user_strnlen((unsigned long)src, count);
}
EXPORT_SYMBOL(strnlen_user);
