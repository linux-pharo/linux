// SPDX-License-Identifier: GPL-2.0
/*
 * The network device: Ethernet frames that the image carries, one call
 * for each. A frame that arrives waits in the image and raises an
 * interrupt; the handler takes what is there and hands it to the stack.
 *
 * Nothing on the way from one machine to another can damage a frame, so
 * the device says that it computes checksums and that it has verified
 * them. Nobody does: the checksum in a frame of TCP or UDP covers only
 * the pseudo header. Whoever carries frames out of the image has to
 * finish it.
 */
#include <linux/etherdevice.h>
#include <linux/if_vlan.h>
#include <linux/init.h>
#include <linux/interrupt.h>
#include <linux/netdevice.h>
#include <linux/skbuff.h>
#include <linux/slab.h>

#include <asm/host.h>

/* How many frames one interrupt takes before the stack gets its turn. */
#define PHARO_NET_BUDGET	64

struct pharo_net {
	unsigned int dev;	/* the number the image knows it by */
	unsigned int room;	/* bytes in each of the buffers */
	void *rx;		/* the length is not known before the frame is here */
	void *tx;		/* the image takes a frame in one piece */
};

static netdev_tx_t pharo_net_start_xmit(struct sk_buff *skb,
					struct net_device *ndev)
{
	struct pharo_net *pn = netdev_priv(ndev);
	const void *frame = skb->data;

	if (skb_is_nonlinear(skb)) {
		if (WARN_ON_ONCE(skb->len > pn->room) ||
		    skb_copy_bits(skb, 0, pn->tx, skb->len)) {
			DEV_STATS_INC(ndev, tx_dropped);
			goto out;
		}
		frame = pn->tx;
	}
	pharo_host_net_write(pn->dev, frame, skb->len);
	dev_sw_netstats_tx_add(ndev, 1, skb->len);
out:
	dev_consume_skb_any(skb);
	return NETDEV_TX_OK;
}

static void pharo_net_receive(struct net_device *ndev, unsigned int len)
{
	struct pharo_net *pn = netdev_priv(ndev);
	struct sk_buff *skb;

	if (len < ETH_HLEN) {
		DEV_STATS_INC(ndev, rx_length_errors);
		return;
	}
	skb = netdev_alloc_skb_ip_align(ndev, len);
	if (!skb) {
		DEV_STATS_INC(ndev, rx_dropped);
		return;
	}
	skb_put_data(skb, pn->rx, len);
	skb->protocol = eth_type_trans(skb, ndev);
	skb->ip_summed = CHECKSUM_UNNECESSARY;
	dev_sw_netstats_rx_add(ndev, len);
	netif_rx(skb);
}

static irqreturn_t pharo_net_interrupt(int irq, void *dev_id)
{
	struct net_device *ndev = dev_id;
	struct pharo_net *pn = netdev_priv(ndev);
	unsigned int budget, len;

	for (budget = PHARO_NET_BUDGET; budget; budget--) {
		len = pharo_host_net_read(pn->dev, pn->rx, pn->room);
		if (!len)
			return IRQ_HANDLED;
		pharo_net_receive(ndev, len);
	}
	/* There may be more: come back after the softirqs have run. */
	pharo_host_irq_raise(irq);
	return IRQ_HANDLED;
}

/* The buffers take the largest frame the image will ever hand over. */
static int pharo_net_open(struct net_device *ndev)
{
	struct pharo_net *pn = netdev_priv(ndev);
	int err;

	pn->rx = kvmalloc(pn->room, GFP_KERNEL);
	pn->tx = kvmalloc(pn->room, GFP_KERNEL);
	if (!pn->rx || !pn->tx) {
		err = -ENOMEM;
		goto free;
	}
	/* What arrived while the device was down is lost, as on any other. */
	while (pharo_host_net_read(pn->dev, pn->rx, pn->room))
		;
	err = request_irq(PHARO_IRQ_NET, pharo_net_interrupt, 0, ndev->name,
			  ndev);
	if (err)
		goto free;
	netif_start_queue(ndev);
	return 0;
free:
	kvfree(pn->rx);
	kvfree(pn->tx);
	return err;
}

static int pharo_net_stop(struct net_device *ndev)
{
	struct pharo_net *pn = netdev_priv(ndev);

	netif_stop_queue(ndev);
	free_irq(PHARO_IRQ_NET, ndev);
	kvfree(pn->rx);
	kvfree(pn->tx);
	return 0;
}

static const struct net_device_ops pharo_net_ops = {
	.ndo_open		= pharo_net_open,
	.ndo_stop		= pharo_net_stop,
	.ndo_start_xmit		= pharo_net_start_xmit,
	.ndo_set_mac_address	= eth_mac_addr,
	.ndo_validate_addr	= eth_validate_addr,
};

static int __init pharo_net_init(void)
{
	struct pharo_net_config config = { };
	struct net_device *ndev;
	struct pharo_net *pn;
	int err;

	if (pharo_host_net_config(0, &config, sizeof(config)) < sizeof(config))
		return 0;	/* The image has no device for this machine. */

	ndev = alloc_etherdev(sizeof(*pn));
	if (!ndev)
		return -ENOMEM;
	pn = netdev_priv(ndev);
	pn->dev = 0;
	pn->room = config.max_mtu + VLAN_ETH_HLEN;

	ndev->netdev_ops = &pharo_net_ops;
	ndev->min_mtu = ETH_MIN_MTU;
	ndev->max_mtu = config.max_mtu;
	ndev->mtu = config.mtu;
	ndev->pcpu_stat_type = NETDEV_PCPU_STAT_TSTATS;
	ndev->hw_features = NETIF_F_SG | NETIF_F_HW_CSUM;
	ndev->features = ndev->hw_features;
	ndev->vlan_features = ndev->hw_features;
	eth_hw_addr_set(ndev, config.mac);

	err = register_netdev(ndev);
	if (err) {
		free_netdev(ndev);
		return err;
	}
	netdev_info(ndev, "pharo network device, MAC %pM, MTU %u\n",
		    ndev->dev_addr, ndev->mtu);
	return 0;
}
device_initcall(pharo_net_init);
