// SPDX-License-Identifier: GPL-2.0
/*
 * The image calls start_kernel() as an ordinary function, on a machine
 * that is already running: there is no boot loader and no entry code.
 */
#include <linux/init.h>
#include <linux/init_task.h>
#include <linux/memblock.h>
#include <linux/mm.h>
#include <linux/sched.h>
#include <linux/sched/task.h>
#include <linux/seq_file.h>
#include <linux/string.h>

#include <asm/host.h>
#include <asm/sections.h>
#include <asm/setup.h>

/* The running task (asm/current.h) and the interrupt flag (asm/irqflags.h). */
struct task_struct *pharo_current_task = &init_task;
unsigned long pharo_irqs_enabled;

/*
 * The in-memory stack of the first task. Linker scripts make room for it
 * with INIT_TASK_DATA(); here it is a variable like any other.
 */
unsigned long init_stack[THREAD_SIZE / sizeof(unsigned long)] __aligned(THREAD_SIZE);

static char command_line[COMMAND_LINE_SIZE] __initdata;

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
	seq_puts(m, "processor\t: 0\nmodel name\t: Pharo virtual machine\n");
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
