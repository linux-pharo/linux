/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_PHARO_HOST_H
#define _ASM_PHARO_HOST_H

/*
 * What the kernel asks of the Pharo image it runs in. These functions
 * have no body in the kernel: the translator turns a call of one into a
 * message send, and the image answers it. Addresses are offsets into the
 * kernel's linear memory, except where a function says that one is an
 * address of a user program.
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

/*
 * Disks. @dev counts the machine's disks from 0; a sector is 512 bytes.
 *
 * pharo_host_disk_config() describes the disk at @config, up to @size
 * bytes, and answers how many bytes it wrote: 0 when there is no such
 * disk.
 *
 * pharo_host_disk_read() and pharo_host_disk_write() move @len bytes, a
 * multiple of 512, that begin at @sector, and answer 0 or a negative error
 * number. A later read sees what was written. A power failure may lose any
 * part of it, in any order, until pharo_host_disk_flush() has answered 0:
 * what was written before that call is there at the next start.
 */
#define PHARO_DISK_READ_ONLY	1

struct pharo_disk_config {
	unsigned long long sectors;
	unsigned int flags;
	unsigned int reserved;
};

unsigned int pharo_host_disk_config(unsigned int dev,
				    struct pharo_disk_config *config,
				    unsigned int size);
int pharo_host_disk_read(unsigned int dev, unsigned long long sector,
			 void *buf, unsigned int len);
int pharo_host_disk_write(unsigned int dev, unsigned long long sector,
			  const void *buf, unsigned int len);
int pharo_host_disk_flush(unsigned int dev);

/*
 * Virtual machines of the host's KVM. A handle, above 0, names what one
 * file descriptor of KVM stands for: /dev/kvm opened once, a machine or a
 * processor. Addresses and the arguments of requests are those of the
 * running program.
 *
 * pharo_host_kvm_present() answers whether the image passes the host's
 * /dev/kvm on. pharo_host_kvm_open() opens it and answers a handle.
 * pharo_host_kvm_ioctl() makes a request and answers what the host does,
 * except that KVM_CREATE_VM and KVM_CREATE_VCPU answer a handle. -EIO when
 * another memory is in use than when the device was opened.
 * pharo_host_kvm_map() copies a processor's struct kvm_run, and what the
 * host has behind it, to @address, up to @len bytes, and from then on
 * whenever the guest has run. pharo_host_kvm_close() drops a handle.
 *
 * pharo_host_kvm_start() lets a processor run and returns at once. When
 * the guest has stopped, the image raises PHARO_IRQ_KVM,
 * pharo_host_kvm_stopped() answers 1, and pharo_host_kvm_finish() answers
 * what KVM_RUN did. pharo_host_kvm_kick() makes a running guest stop with
 * -EINTR.
 *
 * All but the first, _close, _stopped and _kick answer a negative error
 * number when they fail.
 */
#define PHARO_IRQ_KVM	3
int pharo_host_kvm_present(void);
long pharo_host_kvm_open(void);
long pharo_host_kvm_ioctl(long handle, unsigned int cmd, unsigned long arg);
long pharo_host_kvm_map(long handle, unsigned long address, unsigned long len);
void pharo_host_kvm_close(long handle);
long pharo_host_kvm_start(long handle);
int pharo_host_kvm_stopped(long handle);
long pharo_host_kvm_finish(long handle);
void pharo_host_kvm_kick(long handle);

/* Copy the kernel command line, NUL-terminated, to @buf of @size bytes. */
void pharo_host_command_line(char *buf, unsigned int size);

/*
 * What the machine is, in words for people: writes a text, NUL-terminated
 * and cut to @size bytes, to @buf.
 */
#define PHARO_DESCRIBE_VM	0	/* the version of the virtual machine */
#define PHARO_DESCRIBE_HOST	1	/* the processor it runs on */
void pharo_host_describe(unsigned int what, char *buf, unsigned int size);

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
 *
 * pharo_host_task_fork() does the same for a child that has a memory of
 * its own, @user, which holds a copy of the parent's
 * (pharo_host_user_copy()): the child of fork().
 *
 * pharo_host_task_thread() makes a task that runs the same program from a
 * function of its own: after @entry(@arg) the task calls the function that
 * the word at @sp names, with @sp as its argument and as its stack pointer.
 * It runs in the memory @user, which is the caller's own for a thread.
 *
 * pharo_host_task_tls() sets the thread pointer of a task that one of the
 * last two has made and that has not run yet.
 */
unsigned long pharo_host_task_create(void (*entry)(void *), void *arg,
				     unsigned long stack_top);
unsigned long pharo_host_task_clone(long (*entry)(void *), void *arg,
				    unsigned long stack_top);
unsigned long pharo_host_task_fork(long (*entry)(void *), void *arg,
				   unsigned long stack_top, long user);
unsigned long pharo_host_task_thread(long (*entry)(void *), void *arg,
				     unsigned long stack_top, long user,
				     unsigned long sp);
void pharo_host_task_tls(unsigned long handle, unsigned long tp);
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
 * The date: nanoseconds since 1970 in UTC, as the host has it. The kernel
 * asks when it starts, as others ask a clock with a battery.
 */
unsigned long long pharo_host_date_ns(void);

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
 * where in the program's memory the kernel put the variables and writes
 * their initial contents there. pharo_host_enter_user() drops whatever the
 * current task was running and calls the program's _start() with the
 * in-memory stack at @sp; it does not return. Both addresses are the
 * program's own: they lie in the memory of the running task
 * (pharo_host_user_switch()).
 *
 * A file that was started before need not be read again. struct
 * pharo_exec_file says which file it is and which contents it has, in
 * numbers; the image compares its bytes and nothing else.
 * pharo_host_exec_known() answers what pharo_host_exec_load() would, or 0
 * when the image does not know the file. pharo_host_exec_remember() tells
 * it which program @handle, just loaded, belongs to the file. When two
 * files with different contents would get the same numbers, the kernel
 * must not call either of the two (kernel/binfmt.c).
 */
struct pharo_exec_file {
	unsigned long long inode;
	unsigned long long ctime;	/* nanoseconds */
	unsigned long long clock;	/* changes when somebody sets the clock */
	unsigned int device;
	unsigned int size;
};

struct pharo_exec {
	unsigned long data_size;	/* bytes, initialized or not */
	unsigned long data_align;	/* a power of two */
};

int pharo_host_exec_probe(const void *head, unsigned int len);
long pharo_host_exec_load(const void *file, unsigned long size,
			  struct pharo_exec *info);
long pharo_host_exec_known(const struct pharo_exec_file *file,
			   struct pharo_exec *info);
void pharo_host_exec_remember(long handle,
			      const struct pharo_exec_file *file);
int pharo_host_exec_place(long handle, unsigned long data);
void pharo_host_enter_user(long handle, unsigned long sp) __noreturn;

/*
 * The memory of user programs. Every process has a memory of its own,
 * which the image keeps outside of the kernel's linear memory; a handle,
 * above 0, names one. An address of a program is an offset into the
 * memory of its process.
 *
 * pharo_host_user_create() makes a memory of @size bytes, all zero.
 * pharo_host_user_copy() makes one with the contents of another, for
 * fork. Both answer the new handle, or a negative error number when the
 * image does not grant the memory. pharo_host_user_free() drops one.
 * pharo_host_user_switch() says which memory the running task uses;
 * every function below means that one. 0 means none, and then every
 * access fails.
 *
 * pharo_host_user_read(), pharo_host_user_write() and
 * pharo_host_user_clear() move @n bytes between the kernel's memory and
 * the program's, or write zeros, and answer how many bytes they did not
 * move: 0, or @n when the range does not lie inside the program's
 * memory. pharo_host_user_string() copies a string with its final zero
 * and answers its length without the zero; @count when there is no zero
 * within @count bytes, which are then copied; -EFAULT when the string
 * leaves the program's memory. pharo_host_user_strnlen() answers the
 * length with the final zero; more than @count when there is no zero
 * within @count bytes; 0 for an address outside.
 *
 * pharo_host_user_map() adds @len bytes of zeros to the program's
 * memory and answers their address, or a negative error number.
 * pharo_host_user_unmap() gives a range back, all of which must have
 * come from pharo_host_user_map(); @len and the addresses are multiples
 * of the page size.
 */
long pharo_host_user_create(unsigned long size);
long pharo_host_user_copy(long handle);
void pharo_host_user_free(long handle);
void pharo_host_user_switch(long handle);
unsigned long pharo_host_user_read(void *to, unsigned long from,
				   unsigned long n);
unsigned long pharo_host_user_write(unsigned long to, const void *from,
				    unsigned long n);
unsigned long pharo_host_user_clear(unsigned long to, unsigned long n);
long pharo_host_user_string(char *to, unsigned long from, long count);
long pharo_host_user_strnlen(unsigned long from, long count);
unsigned long pharo_host_user_map(unsigned long len);
int pharo_host_user_unmap(unsigned long address, unsigned long len);

/*
 * Errors in user code. The image calls pharo_user_fault() with one of
 * these when the running program did what cannot be done: used an address
 * outside of its memory or a function pointer that names no function,
 * divided by zero, or got to code that is none (a place the compiler
 * was told is never reached, a function that is not defined, an
 * instruction that could not be translated).
 * During that call pharo_host_fault_function() writes the name of the C
 * function it happened in to @buf of @size bytes, NUL-terminated.
 */
#define PHARO_FAULT_ADDRESS	0
#define PHARO_FAULT_DIVISION	1
#define PHARO_FAULT_CODE	2
void pharo_host_fault_function(char *buf, unsigned int size);

/*
 * Stopping. None of these returns. Halt hands @code to whoever started
 * the kernel: PHARO_HALT_RESTART asks for another start of the same
 * machine, with the same disks. Panic hands over @message as an error.
 */
#define PHARO_HALT_OFF		0
#define PHARO_HALT_RESTART	1
void pharo_host_halt(int code) __noreturn;
void pharo_host_panic(const char *message) __noreturn;

#endif
