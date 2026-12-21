#include <linux/init.h>
#include <linux/module.h>
#include <linux/tty.h>
#include <linux/tty_ldisc.h>
#include <linux/errno.h>
#include <linux/capability.h>
#include <linux/string.h>
#include <linux/netdevice.h>
#include <linux/can/dev.h>
#include <linux/can/skb.h>

#include "wire.h"

struct port {
    struct can_priv can;
    struct line_state rx;
};

static int link_up(struct net_device *dev)
{
    struct port *p = netdev_priv(dev);
    int err;

    err = open_candev(dev);
    if (err)
        return err;

    p->can.state = CAN_STATE_ERROR_ACTIVE;
    netif_start_queue(dev);

    return 0;
}

static int link_down(struct net_device *dev)
{
    struct port *p = netdev_priv(dev);

    netif_stop_queue(dev);
    close_candev(dev);
    p->can.state = CAN_STATE_STOPPED;

    return 0;
}

static netdev_tx_t drop_tx(struct sk_buff *skb, struct net_device *dev)
{
    dev->stats.tx_dropped++;
    dev_kfree_skb_any(skb);

    return NETDEV_TX_OK;
}

static const struct net_device_ops network_ops = {
    .ndo_open = link_up,
    .ndo_stop = link_down,
    .ndo_start_xmit = drop_tx,
};

static int attach(struct tty_struct *tty)
{
    struct net_device *dev;
    struct port *p;
    int err;

    if (!capable(CAP_NET_ADMIN))
        return -EPERM;

    tty->disc_data = NULL;

    dev = alloc_candev(sizeof(struct port), 0);
    if (!dev)
        return -ENOMEM;

    p = netdev_priv(dev);
    memset(&p->rx, 0, sizeof(p->rx));

    dev->netdev_ops = &network_ops;
    p->can.bittiming.bitrate = 500000;

    err = can_set_static_ctrlmode(dev, CAN_CTRLMODE_LISTENONLY);
    if (err)
        goto free_device;

    tty->receive_room = 65536;
    tty->disc_data = dev;

    err = register_candev(dev);
    if (err) {
        tty->disc_data = NULL;
        goto free_device;
    }

    return 0;

free_device:
    free_candev(dev);
    return err;
}

static void detach(struct tty_struct *tty)
{
    struct net_device *dev = tty->disc_data;

    if (!dev)
        return;

    tty->disc_data = NULL;
    unregister_candev(dev);
    free_candev(dev);
}

static void receive(struct tty_struct *tty, const u8 *bytes,
                    const u8 *flags, size_t count)
{
    struct net_device *dev = tty->disc_data;
    struct port *p;

    if (!dev)
        return;

    p = netdev_priv(dev);

    for (size_t i = 0; i < count; ++i) {
        struct can_frame frame;
        struct can_frame *dst;
        struct sk_buff *packet;
        bool bad = flags && flags[i] != TTY_NORMAL;

        if (!feed_byte(&p->rx, bytes[i], bad, &frame))
            continue;

        if (!netif_running(dev))
            continue;

        packet = alloc_can_skb(dev, &dst);

        if (!packet) {
            dev->stats.rx_dropped++;
            continue;
        }

        *dst = frame;
        dev->stats.rx_packets++;
        dev->stats.rx_bytes += frame.len;

        netif_rx(packet);
    }
}

static struct tty_ldisc_ops discipline = {
    .owner = THIS_MODULE,
    .num = N_DEVELOPMENT,
    .name = "cartap",
    .open = attach,
    .close = detach,
    .receive_buf = receive,
};

static int __init ct_init(void)
{
    pr_info("CarTap: registering line discipline\n");
    return tty_register_ldisc(&discipline);
}

static void __exit ct_exit(void)
{
    tty_unregister_ldisc(&discipline);
    pr_info("CarTap: line discipline unregistered\n");
}

module_init(ct_init);
module_exit(ct_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("CarTap Team");
MODULE_DESCRIPTION("CarTap CAN line discipline driver");
