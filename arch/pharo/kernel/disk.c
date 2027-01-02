// SPDX-License-Identifier: GPL-2.0
/*
 * The disks: blocks that the image keeps in a file of its host, so that
 * they outlast the machine. A request is done when the call of the image
 * returns; there is no queue and no interrupt.
 *
 * What was written is in the image's hands, not on the host's disk, until
 * pharo_host_disk_flush() has returned. So the device says that it has a
 * write cache, and file systems ask for a flush where the order matters to
 * them.
 */
#include <linux/bio.h>
#include <linux/blkdev.h>
#include <linux/init.h>

#include <asm/host.h>

/* Minor numbers for one disk: itself and 15 partitions. */
#define PHARO_DISK_MINORS	16
#define PHARO_DISK_MAX		26

static int pharo_disk_major;

static void pharo_disk_submit_bio(struct bio *bio)
{
	struct gendisk *disk = bio->bi_bdev->bd_disk;
	unsigned int dev = disk->first_minor / PHARO_DISK_MINORS;
	sector_t sector = bio->bi_iter.bi_sector;
	bool write = op_is_write(bio_op(bio));
	unsigned long start = bio_start_io_acct(bio);
	struct bvec_iter iter;
	struct bio_vec bv;
	int err = 0;

	/* Before the data: everything that was written earlier. */
	if (bio->bi_opf & REQ_PREFLUSH)
		err = pharo_host_disk_flush(dev);

	bio_for_each_bvec(bv, bio, iter) {
		if (err)
			break;
		if (write)
			err = pharo_host_disk_write(dev, sector,
						    bvec_virt(&bv), bv.bv_len);
		else
			err = pharo_host_disk_read(dev, sector,
						   bvec_virt(&bv), bv.bv_len);
		sector += bv.bv_len >> SECTOR_SHIFT;
	}

	/* And with REQ_FUA the data itself, before this is called done. */
	if (!err && (bio->bi_opf & REQ_FUA))
		err = pharo_host_disk_flush(dev);

	if (err)
		bio->bi_status = errno_to_blk_status(err);
	bio_end_io_acct(bio, start);
	bio_endio(bio);
}

static const struct block_device_operations pharo_disk_fops = {
	.owner		= THIS_MODULE,
	.submit_bio	= pharo_disk_submit_bio,
};

static int __init pharo_disk_add(unsigned int dev,
				 const struct pharo_disk_config *config)
{
	struct queue_limits lim = {
		.physical_block_size	= PAGE_SIZE,
		.features		= BLK_FEAT_WRITE_CACHE | BLK_FEAT_FUA |
					  BLK_FEAT_SYNCHRONOUS,
	};
	struct gendisk *disk;
	int err;

	disk = blk_alloc_disk(&lim, NUMA_NO_NODE);
	if (IS_ERR(disk))
		return PTR_ERR(disk);
	disk->major = pharo_disk_major;
	disk->first_minor = dev * PHARO_DISK_MINORS;
	disk->minors = PHARO_DISK_MINORS;
	disk->fops = &pharo_disk_fops;
	snprintf(disk->disk_name, DISK_NAME_LEN, "pd%c", 'a' + dev);
	set_capacity(disk, config->sectors);
	set_disk_ro(disk, config->flags & PHARO_DISK_READ_ONLY);

	err = add_disk(disk);
	if (err) {
		put_disk(disk);
		return err;
	}
	pr_info("%s: %llu sectors of 512 bytes%s\n", disk->disk_name,
		config->sectors, get_disk_ro(disk) ? ", read only" : "");
	return 0;
}

static int __init pharo_disk_init(void)
{
	struct pharo_disk_config config;
	unsigned int dev;
	int err;

	for (dev = 0; dev < PHARO_DISK_MAX; dev++) {
		if (pharo_host_disk_config(dev, &config, sizeof(config)) <
		    sizeof(config))
			break;		/* This machine has no more of them. */
		if (!pharo_disk_major) {
			pharo_disk_major = register_blkdev(0, "pd");
			if (pharo_disk_major < 0)
				return pharo_disk_major;
		}
		err = pharo_disk_add(dev, &config);
		if (err)
			return err;
	}
	return 0;
}
device_initcall(pharo_disk_init);
