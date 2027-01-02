// SPDX-License-Identifier: GPL-2.0
/*
 * /dev/kvm: virtual machines that the KVM of the image's host runs.
 *
 * The interface is the one of Documentation/virt/kvm/api.rst for the
 * host's architecture. Every request goes to the image as it comes from
 * the program, with its argument unread: the image knows the structures,
 * checks them, and holds the host's file descriptors, which are never
 * visible here. What is left for the kernel is what belongs to files and
 * tasks: a descriptor for each machine and each processor, one request at
 * a time for a processor, and a task that sleeps while its guest runs.
 *
 * A guest's memory is memory of the program that made it, so only tasks
 * of that address space can use the machine. The image answers -EIO to
 * others, as KVM does.
 *
 * The exception is KVM_IOEVENTFD, which names a descriptor of this kernel
 * and is answered here: when the guest has stopped at a write that one of
 * them waits for, its counter goes up and the guest goes on, without the
 * program.
 */
#include <linux/anon_inodes.h>
#include <linux/eventfd.h>
#include <linux/file.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/interrupt.h>
#include <linux/list.h>
#include <linux/log2.h>
#include <linux/miscdevice.h>
#include <linux/mm.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/wait.h>

#include <asm/host.h>
#include <asm/kvm_map.h>

/* From linux/kvm.h, which needs the structures of an architecture with KVM. */
#define KVMIO			0xAE
#define KVM_CREATE_VM		_IO(KVMIO, 0x01)
#define KVM_CREATE_VCPU		_IO(KVMIO, 0x41)
#define KVM_CHECK_EXTENSION	_IO(KVMIO, 0x03)
#define KVM_RUN			_IO(KVMIO, 0x80)
#define KVM_CAP_IOEVENTFD	36

struct kvm_ioeventfd {
	__u64 datamatch;
	__u64 addr;
	__u32 len;
	__s32 fd;
	__u32 flags;
	__u8  pad[36];
};
#define KVM_IOEVENTFD		_IOW(KVMIO, 0x79, struct kvm_ioeventfd)
#define KVM_IOEVENTFD_FLAG_DATAMATCH	1
#define KVM_IOEVENTFD_FLAG_PIO		2
#define KVM_IOEVENTFD_FLAG_DEASSIGN	4

/* The beginning of struct kvm_run, as far as a write of the guest needs it. */
struct pharo_kvm_exit {
	__u64 entry;
	__u32 reason;
	__u32 flags;
	__u64 cr8;
	__u64 apic_base;
	union {
		struct {
			__u8 direction;
			__u8 size;
			__u16 port;
			__u32 count;
			__u64 data_offset;
		} io;
		struct {
			__u64 addr;
			__u8 data[8];
			__u32 len;
			__u8 is_write;
		} mmio;
	};
};
#define KVM_EXIT_IO		2
#define KVM_EXIT_MMIO		6
#define KVM_EXIT_IO_OUT		1

struct pharo_kvm {
	long handle;		/* the image's name for it */
	struct mutex lock;	/* one request at a time */
	struct file *vm;	/* of a processor: the machine it belongs to */
	unsigned long run;	/* of a processor: its mapped struct kvm_run */
	unsigned long run_size;
	struct mutex events_lock;	/* of a machine, for: */
	struct list_head events;
};

/* A write of the guest that makes the counter of an eventfd go up. */
struct pharo_kvm_event {
	struct list_head list;
	struct eventfd_ctx *eventfd;
	u64 addr;
	u64 data;
	u32 len;		/* 0 for any */
	bool any_data;
	bool pio;
};

/* Woken when any guest of this kernel has stopped. */
static DECLARE_WAIT_QUEUE_HEAD(pharo_kvm_wait);

static const struct file_operations pharo_kvm_vm_fops;
static const struct file_operations pharo_kvm_vcpu_fops;

static irqreturn_t pharo_kvm_interrupt(int irq, void *dev_id)
{
	wake_up_all(&pharo_kvm_wait);
	return IRQ_HANDLED;
}

static struct pharo_kvm *pharo_kvm_alloc(long handle, struct file *vm)
{
	struct pharo_kvm *kvm = kzalloc(sizeof(*kvm), GFP_KERNEL);

	if (!kvm)
		return NULL;
	kvm->handle = handle;
	kvm->vm = vm ? get_file(vm) : NULL;
	mutex_init(&kvm->lock);
	mutex_init(&kvm->events_lock);
	INIT_LIST_HEAD(&kvm->events);
	return kvm;
}

static void pharo_kvm_free_event(struct pharo_kvm_event *event)
{
	list_del(&event->list);
	eventfd_ctx_put(event->eventfd);
	kfree(event);
}

static void pharo_kvm_free(struct pharo_kvm *kvm)
{
	struct pharo_kvm_event *event, *next;

	list_for_each_entry_safe(event, next, &kvm->events, list)
		pharo_kvm_free_event(event);
	pharo_host_kvm_close(kvm->handle);
	if (kvm->vm)
		fput(kvm->vm);
	kfree(kvm);
}

/* A file descriptor for a machine or a processor that the image has made. */
static int pharo_kvm_new_fd(const char *name, const struct file_operations *fops,
			    long handle, struct file *vm)
{
	struct pharo_kvm *kvm = pharo_kvm_alloc(handle, vm);
	int fd;

	if (!kvm) {
		pharo_host_kvm_close(handle);
		return -ENOMEM;
	}
	fd = anon_inode_getfd(name, fops, kvm, O_RDWR | O_CLOEXEC);
	if (fd < 0)
		pharo_kvm_free(kvm);
	return fd;
}

static bool pharo_kvm_same_event(struct pharo_kvm_event *a,
				 struct pharo_kvm_event *b)
{
	return a->addr == b->addr && a->pio == b->pio &&
	       (!a->len || !b->len || a->len == b->len) &&
	       (a->any_data || b->any_data || a->data == b->data);
}

static long pharo_kvm_ioeventfd(struct pharo_kvm *vm, void __user *from)
{
	struct kvm_ioeventfd args;
	struct pharo_kvm_event *event, *other, *next;
	long ret = 0;

	if (copy_from_user(&args, from, sizeof(args)))
		return -EFAULT;
	if (args.flags & ~(KVM_IOEVENTFD_FLAG_DATAMATCH |
			   KVM_IOEVENTFD_FLAG_PIO |
			   KVM_IOEVENTFD_FLAG_DEASSIGN))
		return -EINVAL;
	if (args.len > 8 || (args.len && !is_power_of_2(args.len)))
		return -EINVAL;
	if (args.addr + args.len < args.addr)
		return -EINVAL;
	if (!args.len && (args.flags & KVM_IOEVENTFD_FLAG_DATAMATCH))
		return -EINVAL;

	event = kzalloc(sizeof(*event), GFP_KERNEL);
	if (!event)
		return -ENOMEM;
	event->addr = args.addr;
	event->len = args.len;
	event->pio = args.flags & KVM_IOEVENTFD_FLAG_PIO;
	event->any_data = !(args.flags & KVM_IOEVENTFD_FLAG_DATAMATCH);
	event->data = args.datamatch;
	event->eventfd = eventfd_ctx_fdget(args.fd);
	if (IS_ERR(event->eventfd)) {
		ret = PTR_ERR(event->eventfd);
		kfree(event);
		return ret;
	}

	mutex_lock(&vm->events_lock);
	if (args.flags & KVM_IOEVENTFD_FLAG_DEASSIGN) {
		ret = -ENOENT;
		list_for_each_entry_safe(other, next, &vm->events, list) {
			if (other->eventfd != event->eventfd ||
			    other->addr != event->addr ||
			    other->len != event->len ||
			    other->pio != event->pio ||
			    other->any_data != event->any_data ||
			    (!other->any_data && other->data != event->data))
				continue;
			pharo_kvm_free_event(other);
			ret = 0;
			break;
		}
	} else {
		list_for_each_entry(other, &vm->events, list)
			if (pharo_kvm_same_event(other, event))
				ret = -EEXIST;
		if (!ret) {
			list_add_tail(&event->list, &vm->events);
			event = NULL;
		}
	}
	mutex_unlock(&vm->events_lock);

	if (event) {
		eventfd_ctx_put(event->eventfd);
		kfree(event);
	}
	return ret;
}

/*
 * Whether the guest has stopped at a write that an eventfd waits for, which
 * is done with that. struct kvm_run is read where the program has it, which
 * is where the image has just copied it.
 */
static bool pharo_kvm_event_happened(struct pharo_kvm *kvm)
{
	struct pharo_kvm *vm = kvm->vm->private_data;
	struct pharo_kvm_exit exit;
	struct pharo_kvm_event *event, write = {};
	bool happened = false;

	if (list_empty(&vm->events) || kvm->run_size < sizeof(exit))
		return false;
	if (copy_from_user(&exit, (void __user *)kvm->run, sizeof(exit)))
		return false;
	if (exit.reason == KVM_EXIT_IO) {
		if (exit.io.direction != KVM_EXIT_IO_OUT ||
		    exit.io.count != 1 || exit.io.size > 4 ||
		    exit.io.data_offset > kvm->run_size - sizeof(write.data))
			return false;
		write.pio = true;
		write.addr = exit.io.port;
		write.len = exit.io.size;
		if (copy_from_user(&write.data,
				   (void __user *)(kvm->run +
						   (unsigned long)exit.io.data_offset),
				   write.len))
			return false;
	} else if (exit.reason == KVM_EXIT_MMIO) {
		if (!exit.mmio.is_write || exit.mmio.len > 8)
			return false;
		write.addr = exit.mmio.addr;
		write.len = exit.mmio.len;
		memcpy(&write.data, exit.mmio.data, write.len);
	} else {
		return false;
	}

	mutex_lock(&vm->events_lock);
	list_for_each_entry(event, &vm->events, list)
		if (pharo_kvm_same_event(event, &write)) {
			eventfd_signal(event->eventfd);
			happened = true;
			break;
		}
	mutex_unlock(&vm->events_lock);
	return happened;
}

/*
 * The image goes on while the guest runs, and so does every other task.
 * A signal stops the guest; like KVM this answers -EINTR then and is not
 * restarted, because the program has to look at what it was told.
 */
static long pharo_kvm_run(struct pharo_kvm *kvm)
{
	long ret;

	do {
		ret = pharo_host_kvm_start(kvm->handle);
		if (ret)
			return ret;
		if (wait_event_interruptible(pharo_kvm_wait,
					     pharo_host_kvm_stopped(kvm->handle))) {
			pharo_host_kvm_kick(kvm->handle);
			wait_event(pharo_kvm_wait,
				   pharo_host_kvm_stopped(kvm->handle));
		}
		ret = pharo_host_kvm_finish(kvm->handle);
	} while (!ret && pharo_kvm_event_happened(kvm));
	return ret;
}

static long pharo_kvm_ioctl(struct file *file, unsigned int cmd,
			    unsigned long arg)
{
	struct pharo_kvm *kvm = file->private_data;
	bool is_vm = file->f_op == &pharo_kvm_vm_fops;
	bool is_vcpu = file->f_op == &pharo_kvm_vcpu_fops;
	long ret;

	if (is_vm && cmd == KVM_IOEVENTFD)
		return pharo_kvm_ioeventfd(kvm, (void __user *)arg);
	if (!is_vcpu && cmd == KVM_CHECK_EXTENSION && arg == KVM_CAP_IOEVENTFD)
		return IS_ENABLED(CONFIG_EVENTFD);

	if (mutex_lock_killable(&kvm->lock))
		return -EINTR;
	if (is_vcpu && cmd == KVM_RUN)
		ret = arg ? -EINVAL : pharo_kvm_run(kvm);
	else
		ret = pharo_host_kvm_ioctl(kvm->handle, cmd, arg);
	mutex_unlock(&kvm->lock);

	if (ret <= 0)
		return ret;
	if (!is_vm && !is_vcpu && cmd == KVM_CREATE_VM)
		return pharo_kvm_new_fd("kvm-vm", &pharo_kvm_vm_fops, ret, NULL);
	if (is_vm && cmd == KVM_CREATE_VCPU)
		return pharo_kvm_new_fd("kvm-vcpu", &pharo_kvm_vcpu_fops, ret,
					file);
	return ret;
}

static int pharo_kvm_release(struct inode *inode, struct file *file)
{
	pharo_kvm_free(file->private_data);
	return 0;
}

/*
 * struct kvm_run and the pages behind it. The program gets memory of its
 * own, which the image copies to the host before the guest runs and back
 * after it.
 */
unsigned long pharo_kvm_map(struct file *file, unsigned long len,
			    unsigned long pgoff)
{
	struct pharo_kvm *kvm = file->private_data;
	unsigned long where;
	long ret;

	if (file->f_op != &pharo_kvm_vcpu_fops)
		return -ENODEV;
	if (pgoff)
		return -EINVAL;
	where = pharo_host_user_map(len);
	if (IS_ERR_VALUE(where))
		return where;
	ret = pharo_host_kvm_map(kvm->handle, where, len);
	if (ret) {
		pharo_host_user_unmap(where, len);
		return ret;
	}
	kvm->run = where;
	kvm->run_size = len;
	return where;
}

static const struct file_operations pharo_kvm_vm_fops = {
	.owner		= THIS_MODULE,
	.unlocked_ioctl	= pharo_kvm_ioctl,
	.release	= pharo_kvm_release,
	.llseek		= noop_llseek,
};

static const struct file_operations pharo_kvm_vcpu_fops = {
	.owner		= THIS_MODULE,
	.unlocked_ioctl	= pharo_kvm_ioctl,
	.release	= pharo_kvm_release,
	.llseek		= noop_llseek,
};

static int pharo_kvm_open(struct inode *inode, struct file *file)
{
	long handle = pharo_host_kvm_open();
	struct pharo_kvm *kvm;

	if (handle < 0)
		return handle;
	kvm = pharo_kvm_alloc(handle, NULL);
	if (!kvm) {
		pharo_host_kvm_close(handle);
		return -ENOMEM;
	}
	file->private_data = kvm;
	return 0;
}

static const struct file_operations pharo_kvm_fops = {
	.owner		= THIS_MODULE,
	.open		= pharo_kvm_open,
	.unlocked_ioctl	= pharo_kvm_ioctl,
	.release	= pharo_kvm_release,
	.llseek		= noop_llseek,
};

static struct miscdevice pharo_kvm_dev = {
	.minor	= KVM_MINOR,
	.name	= "kvm",
	.fops	= &pharo_kvm_fops,
};

static int __init pharo_kvm_init(void)
{
	int err;

	if (!pharo_host_kvm_present())
		return 0;	/* The image does not pass the host's on. */
	err = request_irq(PHARO_IRQ_KVM, pharo_kvm_interrupt, 0, "kvm",
			  &pharo_kvm_dev);
	if (err)
		return err;
	err = misc_register(&pharo_kvm_dev);
	if (err) {
		free_irq(PHARO_IRQ_KVM, &pharo_kvm_dev);
		return err;
	}
	pr_info("kvm: virtual machines run on the host's /dev/kvm\n");
	return 0;
}
device_initcall(pharo_kvm_init);
