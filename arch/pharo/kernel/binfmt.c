// SPDX-License-Identifier: GPL-2.0
/*
 * The loader of executables.
 *
 * A program's code is not bytes in memory: it is methods in the image,
 * and only the image knows which files it can turn into methods. So the
 * loader does not read the format. It shows the file to the image,
 * asks for a memory that holds the program's stack and its variables,
 * and writes the arguments. Whether the file holds finished methods or
 * LLVM bitcode that the image translates is not visible from here.
 * A file that was started before, and not written since, is not read
 * again: the image finds its program by a few numbers.
 *
 * The layout of the stack follows fs/binfmt_flat.c and the loader of
 * Linux on WebAssembly (fs/binfmt_wasm.c in its tree).
 */
#include <linux/auxvec.h>
#include <linux/binfmts.h>
#include <linux/cred.h>
#include <linux/errno.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/magic.h>
#include <linux/mm.h>
#include <linux/personality.h>
#include <linux/random.h>
#include <linux/sched.h>
#include <linux/slab.h>
#include <linux/timekeeping.h>
#include <linux/uaccess.h>

#include <asm/host.h>
#include <asm/processor.h>

/*
 * Only objects whose address is taken are on this stack; calls and most
 * values are not. It does not grow.
 */
#define PHARO_USER_STACK_SIZE	((unsigned long)CONFIG_PHARO_USER_STACK_KB << 10)
#define PHARO_STACK_ALIGN	16UL

/* The largest file read into memory to show it to the image. */
#define PHARO_EXEC_MAX_SIZE	(64UL << 20)

#define PHARO_AUX_ENTRIES	10

/*
 * Write what the program finds at its stack pointer: argc, the pointers
 * to the arguments and to the environment, and the auxiliary vector.
 * The strings are already above @strings.
 */
static int create_pharo_tables(struct linux_binprm *bprm,
			       unsigned long strings)
{
	struct mm_struct *mm = current->mm;
	const struct cred *cred = current_cred();
	unsigned long aux[2 * PHARO_AUX_ENTRIES];
	char __user *p = (char __user *)strings;
	unsigned long __user *sp;
	unsigned long random, words;
	u8 random_bytes[16];
	int n = 0;
	long len;
	int i;

	random = strings - sizeof(random_bytes);
	get_random_bytes(random_bytes, sizeof(random_bytes));
	if (copy_to_user((void __user *)random, random_bytes,
			 sizeof(random_bytes)))
		return -EFAULT;

#define PHARO_AUX(id, value)			\
	do {					\
		aux[n++] = (id);		\
		aux[n++] = (value);		\
	} while (0)
	PHARO_AUX(AT_PAGESZ, PAGE_SIZE);
	PHARO_AUX(AT_CLKTCK, CLOCKS_PER_SEC);
	PHARO_AUX(AT_UID, from_kuid_munged(cred->user_ns, cred->uid));
	PHARO_AUX(AT_EUID, from_kuid_munged(cred->user_ns, cred->euid));
	PHARO_AUX(AT_GID, from_kgid_munged(cred->user_ns, cred->gid));
	PHARO_AUX(AT_EGID, from_kgid_munged(cred->user_ns, cred->egid));
	PHARO_AUX(AT_SECURE, bprm->secureexec);
	PHARO_AUX(AT_RANDOM, random);
	PHARO_AUX(AT_EXECFN, bprm->exec);
	PHARO_AUX(AT_NULL, 0);
#undef PHARO_AUX
	BUILD_BUG_ON(sizeof(aux) > sizeof(mm->saved_auxv));
	memcpy(mm->saved_auxv, aux, sizeof(aux));

	words = 1 + bprm->argc + 1 + bprm->envc + 1 + n;
	sp = (unsigned long __user *)ALIGN_DOWN(random -
						words * sizeof(*sp),
						PHARO_STACK_ALIGN);
	mm->start_stack = (unsigned long)sp;

	if (put_user(bprm->argc, sp++))
		return -EFAULT;

	mm->arg_start = (unsigned long)p;
	for (i = bprm->argc; i > 0; i--) {
		if (put_user((unsigned long)p, sp++))
			return -EFAULT;
		len = strnlen_user(p, MAX_ARG_STRLEN);
		if (!len || len > MAX_ARG_STRLEN)
			return -EINVAL;
		p += len;
	}
	if (put_user(0, sp++))
		return -EFAULT;
	mm->arg_end = (unsigned long)p;

	mm->env_start = (unsigned long)p;
	for (i = bprm->envc; i > 0; i--) {
		if (put_user((unsigned long)p, sp++))
			return -EFAULT;
		len = strnlen_user(p, MAX_ARG_STRLEN);
		if (!len || len > MAX_ARG_STRLEN)
			return -EINVAL;
		p += len;
	}
	if (put_user(0, sp++))
		return -EFAULT;
	mm->env_end = (unsigned long)p;

	if (copy_to_user(sp, aux, sizeof(aux)))
		return -EFAULT;
	return 0;
}

/*
 * Fill in the numbers by which the image knows a file and its contents.
 * Answer whether they will do: no file with other contents may ever have
 * the same ones.
 *
 * Every change of a file, and its creation, sets its ctime to the time of
 * that moment, and no program can set a ctime. Nobody changes this file
 * now: a file that is being started cannot be open for writing, and no
 * program can map one shared on this machine (mm/user.c). So when
 * its ctime is earlier than the present, whatever is written later, or
 * created later with the number of an inode that is gone, gets a later
 * one. The clock used here is the one ctimes are taken from, which moves
 * once per tick: a file written in this very tick does not qualify yet.
 * When the clock is set, its distance to the monotonic clock changes, and
 * with it the numbers of every file.
 *
 * This holds for file systems that live in memory. One that comes from a
 * disk can bring old times with it.
 */
static bool pharo_identify_file(struct inode *inode,
				struct pharo_exec_file *id)
{
	unsigned long magic = inode->i_sb->s_magic;
	struct timespec64 ctime, now;

	if (magic != RAMFS_MAGIC && magic != TMPFS_MAGIC)
		return false;
	if (IS_NOCMTIME(inode))
		return false;

	ctime = inode_get_ctime(inode);
	id->inode = inode->i_ino;
	id->ctime = timespec64_to_ns(&ctime);
	id->clock = ktime_to_ns(ktime_mono_to_real(0));
	id->device = inode->i_sb->s_dev;
	id->size = i_size_read(inode);

	ktime_get_coarse_real_ts64(&now);
	return timespec64_compare(&ctime, &now) < 0;
}

/*
 * Read the whole file and hand it to the image, which answers a handle
 * for the program and what memory its variables need.
 */
static long pharo_show_file(struct linux_binprm *bprm,
			    struct pharo_exec *info)
{
	loff_t size = i_size_read(file_inode(bprm->file));
	loff_t pos = 0;
	ssize_t got;
	long handle;
	void *file;

	if (size <= 0 || size > PHARO_EXEC_MAX_SIZE)
		return -ENOEXEC;

	file = kvmalloc(size, GFP_KERNEL);
	if (!file)
		return -ENOMEM;

	got = kernel_read(bprm->file, file, size, &pos);
	if (got == size)
		handle = pharo_host_exec_load(file, size, info);
	else
		handle = got < 0 ? got : -EIO;

	kvfree(file);
	return handle;
}

static int load_pharo_binary(struct linux_binprm *bprm);

static struct linux_binfmt pharo_format = {
	.module		= THIS_MODULE,
	.load_binary	= load_pharo_binary,
};

static int load_pharo_binary(struct linux_binprm *bprm)
{
	struct pt_regs *regs = current_pt_regs();
	struct mm_struct *mm;
	struct pharo_exec info = { };
	struct pharo_exec_file id;
	unsigned long data, data_size, stack, stack_size;
	long handle = 0, user;
	bool identified;
	int ret;

	identified = pharo_identify_file(file_inode(bprm->file), &id);
	if (identified)
		handle = pharo_host_exec_known(&id, &info);
	if (!handle) {
		if (!pharo_host_exec_probe(bprm->buf, BINPRM_BUF_SIZE))
			return -ENOEXEC;
		handle = pharo_show_file(bprm, &info);
		if (handle > 0 && identified)
			pharo_host_exec_remember(handle, &id);
	}
	if (handle < 0)
		return handle;
	if (handle == 0 || info.data_align > PAGE_SIZE)
		return -ENOEXEC;

	/* The strings of the arguments are copied to the stack as well. */
	stack_size = PHARO_USER_STACK_SIZE;
	stack_size += PAGE_SIZE * MAX_ARG_PAGES - bprm->p;
	stack_size += (bprm->argc + 1) * sizeof(char *);
	stack_size += (bprm->envc + 1) * sizeof(char *);
	stack_size = PAGE_ALIGN(stack_size);

	ret = begin_new_exec(bprm);
	if (ret)
		return ret;

	set_personality(PER_LINUX);
	setup_new_exec(bprm);
	mm = current->mm;

	/*
	 * The process gets a memory of its own, all zero, which is right
	 * for the variables without initial contents. The stack comes
	 * first, above one page that stays unused, so that a stack that
	 * runs over does not reach the variables. What the program maps
	 * later goes above the variables.
	 */
	data_size = PAGE_ALIGN(info.data_size ?: 1);
	stack = PAGE_SIZE;
	data = stack + stack_size;
	user = pharo_host_user_create(data + data_size);
	if (user <= 0)
		return -ENOMEM;
	mm->context.user = user;
	pharo_host_user_switch(user);

	ret = pharo_host_exec_place(handle, data);
	if (ret)
		return ret;

	/* There is no code in memory, so the range of code is empty. */
	mm->start_code = data;
	mm->end_code = data;
	mm->start_data = data;
	mm->end_data = data + info.data_size;
	/* The break cannot move: a C library allocates with mmap(). */
	mm->start_brk = data + data_size;
	mm->brk = mm->start_brk;
	mm->context.end_brk = mm->start_brk;
	mm->start_stack = stack + stack_size;

	set_binfmt(&pharo_format);

	ret = transfer_args_to_stack(bprm, &mm->start_stack);
	if (!ret)
		ret = create_pharo_tables(bprm, mm->start_stack);
	if (ret)
		return ret;

	finalize_exec(bprm);
	start_thread(regs, handle, mm->start_stack);
	return 0;
}

static int __init init_pharo_binfmt(void)
{
	register_binfmt(&pharo_format);
	return 0;
}
core_initcall(init_pharo_binfmt);
