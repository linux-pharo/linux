// SPDX-License-Identifier: GPL-2.0
/*
 * /dev/rtc0: the host's date. Programs read it as on a computer with a
 * battery; nobody sets it, because it belongs to the host.
 */
#include <linux/err.h>
#include <linux/init.h>
#include <linux/platform_device.h>
#include <linux/rtc.h>
#include <linux/time64.h>

#include <asm/host.h>

static int pharo_rtc_read_time(struct device *dev, struct rtc_time *tm)
{
	rtc_time64_to_tm(div_u64(pharo_host_date_ns(), NSEC_PER_SEC), tm);
	return 0;
}

static const struct rtc_class_ops pharo_rtc_ops = {
	.read_time	= pharo_rtc_read_time,
};

static int __init pharo_rtc_init(void)
{
	struct platform_device *pdev;
	struct rtc_device *rtc;

	pdev = platform_device_register_simple("rtc-pharo", -1, NULL, 0);
	if (IS_ERR(pdev))
		return PTR_ERR(pdev);
	rtc = devm_rtc_device_register(&pdev->dev, "pharo", &pharo_rtc_ops,
				       THIS_MODULE);
	if (IS_ERR(rtc)) {
		platform_device_unregister(pdev);
		return PTR_ERR(rtc);
	}
	return 0;
}
device_initcall(pharo_rtc_init);
