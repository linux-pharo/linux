// SPDX-License-Identifier: GPL-2.0
/*
 * The image calls start_kernel() as an ordinary function, on a machine
 * that is already running: there is no boot loader and no entry code.
 */
#include <linux/init.h>
#include <linux/init_syscalls.h>
#include <linux/init_task.h>
#include <linux/initrd.h>
#include <linux/kdev_t.h>
#include <linux/memblock.h>
#include <linux/mm.h>
#include <linux/sched.h>
#include <linux/sched/task.h>
#include <linux/seq_file.h>
#include <linux/stat.h>
#include <linux/string.h>

#include <asm/host.h>
#include <asm/sections.h>
#include <asm/setup.h>

/* The running task (asm/current.h). */
struct task_struct *pharo_current_task = &init_task;

/*
 * The in-memory stack of the first task. Linker scripts make room for it
 * with INIT_TASK_DATA(); here it is a variable like any other.
 */
unsigned long init_stack[THREAD_SIZE / sizeof(unsigned long)] __aligned(THREAD_SIZE);

static char command_line[COMMAND_LINE_SIZE] __initdata;

#ifdef CONFIG_BLK_DEV_INITRD
/*
 * No initramfs is part of the kernel: usr/initramfs_data.S is assembler,
 * and the kernel is bitcode. The image hands one over as an initrd.
 */
char __initramfs_start[1] __initdata;
unsigned long __initramfs_size __initdata;

/* Take the initrd from the image and keep it just below @top. */
static void __init setup_initrd(unsigned long top)
{
	unsigned long size = pharo_host_initrd_size();
	unsigned long start = round_down(top - size, PAGE_SIZE);

	if (!size)
		return;
	if (size > top || start < PAGE_ALIGN((unsigned long)_end)) {
		pr_err("initrd: %lu bytes do not fit into memory\n", size);
		return;
	}

	pharo_host_initrd_read((void *)start);
	phys_initrd_start = start;
	phys_initrd_size = size;
	reserve_initrd_mem();
}

/*
 * Without an initrd the root is on a disk. Elsewhere the archive that is
 * part of every kernel holds what is needed until it is mounted.
 */
static int __init pharo_default_rootfs(void)
{
	int err;

	if (pharo_host_initrd_size())
		return 0;
	err = init_mkdir("/dev", 0755);
	if (!err)
		err = init_mknod("/dev/console", S_IFCHR | 0600,
				 new_encode_dev(MKDEV(5, 1)));
	if (!err)
		err = init_mkdir("/root", 0700);
	if (err)
		pr_warn("rootfs: no /dev and /root: %d\n", err);
	return err;
}
rootfs_initcall(pharo_default_rootfs);
#else
static inline void setup_initrd(unsigned long top) { }
#endif

static void __init setup_memory(void)
{
	unsigned long size = pharo_host_memory_size();
	unsigned long kernel_end = PAGE_ALIGN((unsigned long)_end);

	/* The top belongs to the stack that translated code keeps there. */
	size -= CONFIG_PHARO_STACK_RESERVE_MB << 20;
	size &= PAGE_MASK;

	memblock_add(0, size);
	/* The page at address 0 is never handed out; neither is the kernel. */
	memblock_reserve(0, kernel_end);

	min_low_pfn = 0;
	max_low_pfn = PFN_DOWN(size);
	max_pfn = max_low_pfn;

	setup_initrd(size);
}

void __init setup_arch(char **cmdline_p)
{
	pharo_console_init();

	pharo_host_command_line(boot_command_line, COMMAND_LINE_SIZE);
	strscpy(command_line, boot_command_line, COMMAND_LINE_SIZE);
	*cmdline_p = command_line;

	parse_early_param();

	setup_initial_init_mm(NULL, NULL, _edata, _end);
	setup_memory();
}

static int show_cpuinfo(struct seq_file *m, void *v)
{
	char vm[64], host[32];

	pharo_host_describe(PHARO_DESCRIBE_VM, vm, sizeof(vm));
	pharo_host_describe(PHARO_DESCRIBE_HOST, host, sizeof(host));
	seq_printf(m, "processor\t: 0\n"
		   "model name\t: Pharo virtual machine\n"
		   "version\t\t: %s\n"
		   "host\t\t: %s\n"
		   "address sizes\t: 32 bits, no MMU\n\n", vm, host);
	return 0;
}

static void *c_start(struct seq_file *m, loff_t *pos)
{
	return *pos < 1 ? (void *)1 : NULL;
}

static void *c_next(struct seq_file *m, void *v, loff_t *pos)
{
	++*pos;
	return NULL;
}

static void c_stop(struct seq_file *m, void *v)
{
}

const struct seq_operations cpuinfo_op = {
	.start	= c_start,
	.next	= c_next,
	.stop	= c_stop,
	.show	= show_cpuinfo,
};
