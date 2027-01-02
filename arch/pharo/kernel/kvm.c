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
 */
#include <linux/anon_inodes.h>
#include <linux/file.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/interrupt.h>
#include <linux/miscdevice.h>
#include <linux/mm.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/wait.h>

#include <asm/host.h>
#include <asm/kvm_map.h>

/* From linux/kvm.h, which needs the structures of an architecture with KVM. */
#define KVMIO			0xAE
#define KVM_CREATE_VM		_IO(KVMIO, 0x01)
#define KVM_CREATE_VCPU		_IO(KVMIO, 0x41)
#define KVM_RUN			_IO(KVMIO, 0x80)

struct pharo_kvm {
	long handle;		/* the image's name for it */
	struct mutex lock;	/* one request at a time */
	struct file *vm;	/* of a processor: the machine it belongs to */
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
	return kvm;
}

static void pharo_kvm_free(struct pharo_kvm *kvm)
{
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

/*
 * The image goes on while the guest runs, and so does every other task.
 * A signal stops the guest; like KVM this answers -EINTR then and is not
 * restarted, because the program has to look at what it was told.
 */
static long pharo_kvm_run(struct pharo_kvm *kvm)
{
	long ret = pharo_host_kvm_start(kvm->handle);

	if (ret)
		return ret;
	if (wait_event_interruptible(pharo_kvm_wait,
				     pharo_host_kvm_stopped(kvm->handle))) {
		pharo_host_kvm_kick(kvm->handle);
		wait_event(pharo_kvm_wait,
			   pharo_host_kvm_stopped(kvm->handle));
	}
	return pharo_host_kvm_finish(kvm->handle);
}

static long pharo_kvm_ioctl(struct file *file, unsigned int cmd,
			    unsigned long arg)
{
	struct pharo_kvm *kvm = file->private_data;
	bool is_vm = file->f_op == &pharo_kvm_vm_fops;
	bool is_vcpu = file->f_op == &pharo_kvm_vcpu_fops;
	long ret;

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
