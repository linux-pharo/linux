/* SPDX-License-Identifier: GPL-2.0 */
/*
 * The layout of the kernel's data in the linear memory. This table does
 * for the translator what a linker script does for a linker:
 *
 *	sec <glob>	place here, in link order, the variables of the
 *			sections whose name matches
 *	sym <name>	give the address reached so far to the variable
 *			that the kernel declares but nothing defines
 *	align <n>	round the address up
 *	alias <a> <b>	give the declared variable <a> the address of <b>
 *
 * A variable without a section counts as .rodata when it is constant, .bss when it
 * starts as zero, and .data otherwise.
 *
 * Functions are not in memory; a function pointer is a number. The
 * symbols that bound code are all placed at one address, below every
 * variable: each range of code is empty.
 *
 * The order and the names follow include/asm-generic/vmlinux.lds.h.
 */

/* The table holds plain numbers: this is PAGE_SIZE. */
#define PAGE	4096

/*
 * A table that the kernel walks as an array starts at an aligned address,
 * as an output section of its own would.
 */
#define BOUNDED(section, name)		\
	align 8;			\
	sym __start_##name;		\
	sec section;			\
	sym __stop_##name

/* The same with names that follow no rule */
#define BETWEEN(section, start, end)	\
	align 8;			\
	sym start;			\
	sec section;			\
	sym end

/* Code */
align PAGE
sym _text
sym _stext
sym __sched_text_start
sym __sched_text_end
sym __cpuidle_text_start
sym __cpuidle_text_end
sym __lock_text_start
sym __lock_text_end
sym __kprobes_text_start
sym __kprobes_text_end
sym __entry_text_start
sym __entry_text_end
sym __irqentry_text_start
sym __irqentry_text_end
sym __softirqentry_text_start
sym __softirqentry_text_end
sym __noinstr_text_start
sym __noinstr_text_end
sym _sinittext
sym _einittext
sym __exittext_begin
sym __exittext_end
sym _etext

/* Read-only data */
sym __start_rodata
sec .rodata
sec .rodata.*
sec .srodata*
align PAGE
sym __start_ro_after_init
sec .data..ro_after_init
sym __end_ro_after_init
BOUNDED(__param, __param)
BOUNDED(__modver, __modver)
BOUNDED(__ex_table, __ex_table)
sym __start_notes
sec .note.*
sym __stop_notes
align PAGE
sym __end_rodata

/* Data */
align PAGE
sym _sdata
sec .data..page_aligned
sec .data..cacheline_aligned
sec .data..read_mostly
sec .data
sec .data.*
sec .ref.data
sec .sdata*
sym __start_once
sec .data..once
sym __end_once
BOUNDED(__bug_table, __bug_table)
/* Tables of optional features; empty when nothing fills them */
BOUNDED(__dyndbg_classes, __dyndbg_classes)
BOUNDED(__dyndbg, __dyndbg)
BOUNDED(__tracepoints_ptrs, __tracepoints_ptrs)
BOUNDED(__trace_printk_fmt, __trace_bprintk_fmt)
BOUNDED(__tracepoint_str, __tracepoint_str)
BOUNDED(__bpf_raw_tp_map, _bpf_raw_tp)
BOUNDED(.printk_index, printk_index)
BETWEEN(.builtin_fw, __start_builtin_fw, __end_builtin_fw)

/* The scheduling classes, from the highest priority to the lowest */
align 32
sym __sched_class_highest
sec __stop_sched_class
sec __dl_sched_class
sec __rt_sched_class
sec __fair_sched_class
sec __ext_sched_class
sec __idle_sched_class
sym __sched_class_lowest

/* One CPU: per-CPU variables are ordinary variables in .data */
sym __per_cpu_load
sym __per_cpu_start
sym __per_cpu_end
sym _edata

/* Used only while booting */
align PAGE
sym __init_begin
sec .init.data
sec .init.data.*
sec .init.rodata
sec .init.rodata.*
align 16
sym __setup_start
sec .init.setup
sym __setup_end

#define INITCALLS(level)		\
	sym __initcall##level##_start;	\
	sec .initcall##level.init;	\
	sec .initcall##level##s.init

align 8
sym __initcall_start
sec .initcallearly.init
INITCALLS(0)
INITCALLS(1)
INITCALLS(2)
INITCALLS(3)
INITCALLS(4)
INITCALLS(5)
INITCALLS(rootfs)
INITCALLS(6)
INITCALLS(7)
sym __initcall_end

align 8
sym __con_initcall_start
sec .con_initcall.init
sym __con_initcall_end

BOUNDED(_ftrace_events, ftrace_events)
BOUNDED(_ftrace_eval_map, ftrace_eval_maps)
BOUNDED(__syscalls_metadata, syscalls_metadata)
BETWEEN(__earlycon_table, __earlycon_table, __earlycon_table_end)
BETWEEN(__governor_thermal_table, __governor_thermal_table, __governor_thermal_table_end)
BETWEEN(.lsm_info.init, __start_lsm_info, __end_lsm_info)
BETWEEN(.early_lsm_info.init, __start_early_lsm_info, __end_early_lsm_info)

sec .exit.data
sec .exit.data.*
align PAGE
sym __init_end

/* Zero at boot */
sym __bss_start
sec .bss..page_aligned
sec .bss
sec .bss.*
sec .sbss*
sym __bss_stop

/* Whatever no rule above has placed must still lie below _end */
sec *

align PAGE
sym _end

/* jiffies is the low half of jiffies_64 */
alias jiffies jiffies_64
