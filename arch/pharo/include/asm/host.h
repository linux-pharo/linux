/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_PHARO_HOST_H
#define _ASM_PHARO_HOST_H

/*
 * What the kernel asks of the Pharo image it runs in. These functions
 * have no body in the kernel: the translator turns a call of one into a
 * message send, and the image answers it. Addresses are offsets into the
 * linear memory.
 */

/* Write @len characters at @s to the image's standard output. */
void pharo_host_console_write(const char *s, unsigned int len);

/*
 * What was typed. The image raises PHARO_IRQ_CONSOLE when there is
 * something; pharo_host_console_read() moves up to @size characters to
 * @buf, in the order they were typed, and answers how many. What is not
 * taken stays in the image, and no further interrupt comes for it.
 */
#define PHARO_IRQ_CONSOLE	1
unsigned int pharo_host_console_read(char *buf, unsigned int size);

/*
 * The network. A device carries whole Ethernet frames, without the frame
 * check sequence; @dev counts the machine's devices from 0.
 *
 * pharo_host_net_config() describes the device at @config, up to @size
 * bytes, and answers how many bytes it wrote: 0 when there is no such
 * device.
 *
 * pharo_host_net_write() sends the frame of @len bytes at @frame. It
 * answers nothing: a frame that cannot go anywhere is lost, as on a wire.
 *
 * The image raises PHARO_IRQ_NET when a frame has arrived.
 * pharo_host_net_read() moves the oldest one to @buf and answers its
 * length, or 0 when none is waiting. A frame longer than @size is lost
 * and the next one taken in its place. What is not taken stays in the
 * image, and no further interrupt comes for it.
 */
#define PHARO_IRQ_NET	2

struct pharo_net_config {
	unsigned int mtu;	/* to begin with */
	unsigned int max_mtu;	/* the largest that can be set */
	unsigned char mac[6];
	unsigned char reserved[2];
};

unsigned int pharo_host_net_config(unsigned int dev,
				   struct pharo_net_config *config,
				   unsigned int size);
void pharo_host_net_write(unsigned int dev, const void *frame,
			  unsigned int len);
unsigned int pharo_host_net_read(unsigned int dev, void *buf,
				 unsigned int size);

/* Copy the kernel command line, NUL-terminated, to @buf of @size bytes. */
void pharo_host_command_line(char *buf, unsigned int size);

/* Size of the linear memory in bytes. */
unsigned long pharo_host_memory_size(void);

/*
 * The initial RAM file system, a cpio archive the image holds. Its size
 * in bytes is 0 when there is none; pharo_host_initrd_read() copies all
 * of it to @to.
 */
unsigned long pharo_host_initrd_size(void);
void pharo_host_initrd_read(void *to);

/*
 * Tasks. Each task is a process of the host that runs only while it is
 * the current task. A handle names it; the task that called
 * start_kernel() has the handle 0.
 *
 * pharo_host_task_create() makes a task that, when first switched to,
 * calls @entry(@arg) with the in-memory stack at @stack_top; @entry does
 * not return. pharo_host_task_switch() lets @next run and returns when
 * something switches back to @prev. pharo_host_task_free() ends a task
 * that will never run again.
 *
 * pharo_host_task_clone() is called in a system call of a user program.
 * It makes a task that has a copy of the calls the program is in, down
 * from the system call. When first switched to, the task calls
 * @entry(@arg) like the other kind, and then the copy goes on as if its
 * system call had returned what @entry returned. The copy runs the same
 * program in the same memory, with the same stack pointer.
 */
unsigned long pharo_host_task_create(void (*entry)(void *), void *arg,
				     unsigned long stack_top);
unsigned long pharo_host_task_clone(long (*entry)(void *), void *arg,
				    unsigned long stack_top);
void pharo_host_task_switch(unsigned long prev, unsigned long next);
void pharo_host_task_free(unsigned long handle);

/*
 * Interrupts. The image keeps the flag that enables them: 1 enabled, 0
 * disabled. An interrupt raised while they are disabled stays pending.
 * When pharo_host_irq_restore() enables interrupts and some are pending,
 * the image calls pharo_do_irq() for each, with interrupts disabled, and
 * enables them when the last call has returned.
 */
unsigned long pharo_host_irq_save(void);
void pharo_host_irq_restore(unsigned long flags);
unsigned long pharo_host_irq_flags(void);
void pharo_host_irq_raise(unsigned int irq);
void pharo_do_irq(unsigned int irq);

/*
 * Time. The clock counts nanoseconds, never goes back, and does not count
 * while the image is saved and closed. The timer raises PHARO_IRQ_TIMER
 * once when the time has passed; arming it again replaces what was armed.
 */
#define PHARO_IRQ_TIMER	0
unsigned long long pharo_host_clock_ns(void);
void pharo_host_timer_arm(unsigned long long ns_from_now);
void pharo_host_timer_cancel(void);

/*
 * Wait, without using the CPU, until an interrupt is pending. Called with
 * interrupts disabled; the interrupt is delivered when they are enabled.
 */
void pharo_host_idle(void);

/*
 * Executables. Only the image knows which files it can turn into the
 * methods of a program, so the loader (kernel/binfmt.c) asks.
 *
 * pharo_host_exec_probe() is shown the first @len bytes of a file and
 * answers whether the image can load a file that starts like this.
 * pharo_host_exec_load() is given the whole file; it answers a handle
 * for the program, above 0, and fills in what memory its variables
 * need, or a negative error number. pharo_host_exec_place() is told
 * where the kernel allocated that memory and writes the variables'
 * initial contents there. pharo_host_enter_user() drops whatever the
 * current task was running and calls the program's _start() with the
 * in-memory stack at @sp; it does not return.
 */
struct pharo_exec {
	unsigned long data_size;	/* bytes, initialized or not */
	unsigned long data_align;	/* a power of two */
};

int pharo_host_exec_probe(const void *head, unsigned int len);
long pharo_host_exec_load(const void *file, unsigned long size,
			  struct pharo_exec *info);
int pharo_host_exec_place(long handle, unsigned long data);
void pharo_host_enter_user(long handle, unsigned long sp) __noreturn;

/*
 * Stopping. None of these returns. Halt hands @code to whoever started
 * the kernel; panic hands over @message as an error.
 */
void pharo_host_halt(int code) __noreturn;
void pharo_host_panic(const char *message) __noreturn;

#endif
