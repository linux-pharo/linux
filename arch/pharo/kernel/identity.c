// SPDX-License-Identifier: GPL-2.0
/*
 * /sys/devices/soc0: what this computer is. A PC tells its maker and model
 * in tables of its firmware, others in a device tree; this one is a Pharo
 * virtual machine and says so.
 */
#include <linux/err.h>
#include <linux/init.h>
#include <linux/slab.h>
#include <linux/sys_soc.h>

#include <asm/host.h>

static char revision[64];

static int __init pharo_identity_init(void)
{
	struct soc_device_attribute *attributes;
	struct soc_device *soc;

	attributes = kzalloc(sizeof(*attributes), GFP_KERNEL);
	if (!attributes)
		return -ENOMEM;
	pharo_host_describe(PHARO_DESCRIBE_VM, revision, sizeof(revision));
	attributes->machine = "Pharo virtual machine";
	attributes->family = "Pharo";
	attributes->revision = revision;
	soc = soc_device_register(attributes);
	if (IS_ERR(soc)) {
		kfree(attributes);
		return PTR_ERR(soc);
	}
	return 0;
}
device_initcall(pharo_identity_init);
