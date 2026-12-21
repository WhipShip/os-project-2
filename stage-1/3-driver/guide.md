# Member 3 · Linux kernel driver

**Your result** — Load `cartap.ko` in Ubuntu, attach it to a serial port, create a Controller Area Network (CAN) interface and deliver validated frames to standard socket readers. You own the kernel integration and the live demonstration of the device's lifetime.

> **First success without the board** — Load and unload a logging module. Then register your line discipline and see it in `/proc/tty/ldiscs`. A physical port is required to demonstrate attachment in this project. An idle ESP32 on Universal Serial Bus (USB) is enough for that step. Frame delivery needs the parser and replay firmware.

| You own | Already supplied | You deliberately leave out |
|---|---|---|
| `module/driver.c` and `module/Makefile`, Ubuntu setup, attach and cleanup | [wire.h](../shared/wire.h) has Member 2's function declaration and state layout. | Timers, custom device files, manual reader queues, watchdogs, status handling and any serial writes |

All commands assume a fresh project named `cartap-mini`. Leave the previous CarTap project intact. The snippets show interfaces or individual steps. Comments indicate work for you to implement. The checks use ordinary function calls or captured files. No virtual CAN device or laptop playback program is needed.

## 1 · Understand what runs where

A normal application runs in userspace and asks Linux to perform operations through system calls. A kernel module runs inside the kernel with access to its internal objects. A bad pointer in your module can crash the whole guest. Keep the vehicle connector unplugged and power the ESP32 only by USB. Use the Ubuntu virtual machine (VM), save a snapshot and back up source outside the guest before loading your first build.

A callback is a function you register for Linux to call later. A structure of function pointers is an operations table. Your module registers two different kinds of operations.

| Layer | Responsibility |
|---|---|
| USB and `cp210x` | Linux already drives the Silicon Labs CP2102 bridge and exposes a serial port, usually `/dev/ttyUSB0`. You do not write a USB driver. |
| Terminal layer, historically teletype (TTY) | A line discipline selects how bytes from that port are handled. Your `.receive_buf` gets arbitrary chunks directly from this layer. |
| Your `cartap.ko` kernel object | Register the discipline, create a device per attached port, call the parser and submit valid packets. |
| SocketCAN | Linux's CAN networking subsystem distributes received frames to sockets. A socket is an endpoint from which a process can read messages. Each reader has its own queue. |

**Why kernel space?** The arithmetic of parsing could run in an ordinary application. The TTY receive hook, network device registration and packet submission are kernel callbacks and operations. `ldattach` selects your handler and holds the port. There is no process forwarding bytes into a second device. Your instructor can see the resulting interface with `ip` and use an unmodified `candump` reader.

## 2 · Prepare the exact guest

In the VM, run these commands from [stage-1/shared](../shared/) in your clone or the extracted member ZIP. Keep kernel sources in the Linux home directory. A shared Windows folder can have incompatible filesystem behavior.

```bash
mkdir -p ~/cartap-mini/module
cp wire.h ~/cartap-mini/module/
cd ~/cartap-mini
uname -r
sudo apt update
sudo apt install build-essential linux-headers-$(uname -r) can-utils iproute2 util-linux-extra usbutils
test -f /lib/modules/$(uname -r)/build/Makefile && echo headers-found
test -f /lib/modules/$(uname -r)/build/include/linux/tty_ldisc.h && echo tty-header-found
command -v ldattach
cat /proc/tty/ldiscs
lsmod | grep cartap
systemctl list-units 'cartap@*' --all
```

Expect `7.0.0-44-generic` and `headers-found`. Headers describe the kernel functions and types your compiler must use. Always target the running guest. An existing `build` directory alone is insufficient. If the Makefile is missing or you get “No rule to make target modules”, check `apt-cache policy linux-headers-$(uname -r)` in the guest. Install the matching headers before building. Ubuntu may keep common headers in another directory, so if only the TTY check is missing, locate it with `find /usr/src -name tty_ldisc.h` and confirm a matching version. If `ldattach` is missing check `apt-cache policy util-linux util-linux-extra`.

The earlier project can attach automatically. Check for its running service and any manually started `ldattach`. For the identified old service only, for example, run `sudo systemctl stop cartap@ttyUSB0.service`. Interrupt an old manual session in its own terminal. Unload the old `cartap` only after detaching. Check again after a replug. Never overwrite another registered discipline. Linux reserves [number 29](https://github.com/torvalds/linux/blob/v7.0/include/uapi/linux/tty.h), `N_DEVELOPMENT`, for manual testing. It must be free before you register.

## 3 · Checkpoint A · Build, load and unload

A Makefile tells the [Linux kernel build system](https://docs.kernel.org/kbuild/modules.html) what to compile. An object file represents one compiled source. Your final module combines two objects. Start with one. Put these lines in `module/Makefile`.

```makefile
obj-m := cartap.o
cartap-y := driver.o
```

In `module/driver.c` start with this outline. `__init` marks setup code. `__exit` marks cleanup code. `module_init` and `module_exit` nominate the entry points. A successful initialization returns zero. Negative error codes tell Linux to abandon loading.

```c
#include <linux/init.h>
#include <linux/module.h>

static int __init ct_init(void) {
    /* Call pr_info with a unique message ending in \n. */
    return 0;
}
static void __exit ct_exit(void) {
    /* Log the corresponding unload message. */
}
module_init(ct_init);
module_exit(ct_exit);
MODULE_LICENSE("GPL");
```

This assumes the team releases its module under the GNU General Public License (GPL). Some CAN helpers are restricted to compatible modules. The declaration must describe the actual license. Watch `sudo dmesg -w` in a separate terminal. In your working terminal run each command separately from `~/cartap-mini`.

```bash
make -C /lib/modules/$(uname -r)/build M="$PWD/module" W=1 modules
modinfo -F vermagic module/cartap.ko
sudo insmod module/cartap.ko
lsmod | grep '^cartap'
sudo rmmod cartap
```

`-C` selects the guest kernel build directory. `M=` supplies the absolute path to the external module. `W=1` requests extra warnings. `insmod` loads your specific file. `rmmod` takes the module name. Confirm the log shows exactly one load and one unload message. **Do not go further until this works.**

## 4 · Checkpoint B · Register a TTY discipline

Add these headers. Read the actual [Linux 7.0 callback declarations](https://github.com/torvalds/linux/blob/v7.0/include/linux/tty_ldisc.h). The installed VM headers take precedence if patched.

```c
#include <linux/tty.h>
#include <linux/tty_ldisc.h>
#include <linux/capability.h>
#include <linux/netdevice.h>
#include <linux/can/dev.h>
#include <linux/can/skb.h>
#include "wire.h"
```

Define the following callbacks **before** the operations table. For this registration-only checkpoint let `attach` return `-EOPNOTSUPP`, meaning this operation is not ready. Leave `detach` and `receive` empty. Do not use `ldattach` yet.

```c
static int attach(struct tty_struct *tty);
static void detach(struct tty_struct *tty);
static void receive(struct tty_struct *tty, const u8 *bytes,
                    const u8 *flags, size_t count);

static struct tty_ldisc_ops discipline = {
    .owner = THIS_MODULE, .num = N_DEVELOPMENT, .name = "cartap",
    .open = attach, .close = detach, .receive_buf = receive,
};
```

The semicolon-only function lines are prototypes. They also need bodies. `u8` is an unsigned byte. `size_t` holds a byte count. `.owner` keeps the module referenced while in use. Static lifetime keeps the table valid after initialization returns.

1. Change `ct_init` to return `tty_register_ldisc(&discipline)`. Registration can fail. Do not replace that result with zero. Do not print a success message before checking it.
2. In `ct_exit` call `tty_unregister_ldisc(&discipline)`. Rebuild as in checkpoint A. Before insertion load dependencies with `sudo modprobe -a can can_raw can_dev`.
3. Insert the module. Run `grep cartap /proc/tty/ldiscs`. Expect `cartap` with 29. No network device has been created. Unload. The entry must disappear. Repeat once.

You have now proved registration without firmware or a parser implementation. Linux may call a registered handler immediately, so every registered callback must already be safe. See [TTY lifetime documentation](https://docs.kernel.org/driver-api/tty/tty_ldisc.html).

## 5 · Checkpoint C · Create and remove a CAN device

Use one allocation per attachment. A private region belongs to a network device and is retrieved through `netdev_priv`. Make `struct can_priv` the first field because Linux CAN helpers expect it at the start. Keep the parser state in this region so ports cannot share partial input.

```c
struct port {
    struct can_priv can;
    struct line_state rx;
};
```

Choose one pointer convention. `tty->disc_data` stores the `struct net_device *`. Given that pointer, `struct port *p = netdev_priv(dev);` retrieves your state. These pointers have different types. Do not swap them or free `p` separately.

### Implement the three network operations

The network device has its own operations table. Its open event means someone enabled the interface. That happens **after** the serial attachment.

```c
static int link_up(struct net_device *dev);
static int link_down(struct net_device *dev);
static netdev_tx_t drop_tx(struct sk_buff *skb, struct net_device *dev);

static const struct net_device_ops network_ops = {
    .ndo_open = link_up,
    .ndo_stop = link_down,
    .ndo_start_xmit = drop_tx,
};
```

| Callback | Body to write |
|---|---|
| `link_up` | Call `open_candev(dev)`. Return any error. On success set `p->can.state = CAN_STATE_ERROR_ACTIVE` as local bookkeeping, call `netif_start_queue(dev)` and return 0. This state is not evidence of a live car. |
| `link_down` | Call `netif_stop_queue(dev)` then `close_candev(dev)`. Set local state to `CAN_STATE_STOPPED`. Return 0. Leave parser memory to the receive callback. |
| `drop_tx` | Transmit (TX) requests must be consumed safely. Increase `dev->stats.tx_dropped`, free the supplied packet once with `dev_kfree_skb_any(skb)` and return `NETDEV_TX_OK`, which means the packet was consumed. Never call a serial write function. Do not test with send tools. |

### Replace the temporary attach and detach bodies

Follow the [CAN device helper definitions](https://github.com/torvalds/linux/blob/v7.0/drivers/net/can/dev/dev.c). A successful registration makes an object visible to other code, so initialize it first.

1. Require network administration privilege with `capable(CAP_NET_ADMIN)`. Return `-EPERM` if denied. Start with no attached pointer.
2. Allocate `dev = alloc_candev(sizeof(struct port), 0)`. Zero echo slots are needed. On null return `-ENOMEM`. Get `p`, zero its `rx` member, and leave the CAN core's initialized fields intact.
3. Assign `dev->netdev_ops = &network_ops` and `p->can.bittiming.bitrate = 500000`. This reports the reference setting and allows `open_candev` to succeed. The actual serial speed is independent. Check the return of `can_set_static_ctrlmode(dev, CAN_CTRLMODE_LISTENONLY)`.
4. Set `tty->receive_room = 65536`. This is the chunk size the handler is willing to consume. It does not change the 33-byte line buffer. Store `dev` in `tty->disc_data` and call `register_candev(dev)`. Return zero on success.
5. On any failure **after allocation but before successful registration**, clear the TTY pointer, call `free_candev(dev)` once and return the original error. Do not unregister a failed registration.
6. On normal `detach`, retrieve `dev`, ignore a null pointer, clear `tty->disc_data`, unregister using `unregister_candev(dev)`, then call `free_candev(dev)`. There is one release path. No asynchronous tasks or timers need to outlive the callback.

### Test with the desk board alone

Leave `receive` empty. Keep `wire.o` out of the build. Rebuild and follow the run sequence below with the ESP32 connected by USB alone. It can be idle. Verify a new device exists, comes up and disappears on detach. **Zero incoming packets are expected here.** If the board is in use by Member 1, finish the build and defer only the physical attachment check. Never attach to a random serial device.

## 6 · Checkpoint D · Publish complete frames

After Member 2 hands you `module/wire.c`, change the second Makefile line to `cartap-y := driver.o wire.o`. Add the receive loop. The TTY layer supplies an array of bytes and sometimes an array of error indicators. Preserve `p->rx` across callbacks. A line can span several calls. Never retain the input pointers.

```c
struct net_device *dev = tty->disc_data;
/* Return if dev is null. Get p via netdev_priv(dev). */
for (size_t i = 0; i < count; ++i) {
    struct can_frame f;
    bool bad = flags && flags[i] != TTY_NORMAL;
    /* Call feed_byte(&p->rx, bytes[i], bad, &f). */
    /* Only on true and netif_running(dev), submit this frame. */
}
```

A socket buffer (`struct sk_buff`) is packet storage owned first by your code and then by Linux. Implement a separate delivery helper. `alloc_can_skb` returns that storage and sets a pointer to its CAN frame. The parser supplies a fully initialized structure. Do not pass a pointer to stack memory into the network queue.

```c
struct can_frame *dst;
struct sk_buff *packet = alloc_can_skb(dev, &dst);
/* Null packet: count rx_dropped, return from this helper. */
/* Copy the validated frame into *dst. Count rx_packets and rx_bytes. */
/* Call netif_rx(packet) once. Ownership transfers to Linux. */
```

Count only useful data bytes using `f.len` when `f` is a structure. The receive (RX) packet has a separate lifetime from the input bytes. After submission never inspect or free `packet` or `dst`. Free the packet yourself only if you abandon it before submission. Keep receive work synchronous, bounded and free from sleeping or per-byte logging. Keeping parser changes inside this one callback avoids another source of concurrent writes. See [kernel networking functions](https://docs.kernel.org/networking/kapi.html).

## Run and stop in this order

For the submitted source, start at the repository root and use `cd stage-1/3-driver/cartap-mini` instead of `cd ~/cartap-mini` below. See the [short run instructions](README.md).

Use a clean guest terminal for each column of activity. At the desk close Windows monitors, select **VirtualBox → Devices → USB → Silicon Labs CP2102**, and close all guest raw serial readers. Check the current port each time. These steps retain the [reference attachment settings](https://github.com/WhipShip/os-project/blob/main/run-with-esp32.md). Ensure the old module is unloaded before rebuilding.

**Terminal A · build and hold the port**

```bash
cd ~/cartap-mini
lsusb -d 10c4:ea60
ls -l /dev/ttyUSB*
make -C /lib/modules/$(uname -r)/build M="$PWD/module" W=1 modules
sudo modprobe -a can can_raw can_dev
sudo insmod module/cartap.ko
grep cartap /proc/tty/ldiscs
sudo ldattach -d -s 921600 29 /dev/ttyUSB0
```

[ldattach](https://man7.org/linux/man-pages/man8/ldattach.8.html) stays in the foreground with `-d`. If it exits, check the error. A new interface should appear only after this step. **Terminal B** inspects and enables the actual new name, usually `can0`.

```bash
ip -br link
sudo ip link set can0 up
ip -details -statistics link show can0
```

Expect `LISTEN-ONLY`. At checkpoint D use `candump -n 49 can0`. Check the statistics twice and watch received packets increase. A full uninterrupted loop has 49 frames and 389 useful bytes. The loop can start anywhere. No translator is required for this check.

**Cleanup** — Stop all readers. In B run `sudo ip link set can0 down`. In A press Ctrl+C once. Verify `ip link show can0` reports that the previously created device is gone. Run `sudo rmmod cartap`, check `/proc/tty/ldiscs` and inspect `sudo dmesg | tail -40`. Repeat from insertion once.

## Debug and hand off

| Symptom | First check |
|---|---|
| Wrong module format or unknown symbol | Compare `uname -r` to `modinfo -F vermagic module/cartap.ko`. Load CAN dependencies and rebuild against guest headers. |
| Key rejected | Check the guest's [Ubuntu Secure Boot policy](https://documentation.ubuntu.com/security/security-features/platform-protections/secure-boot/). Use the lab's approved signing procedure. Never force-load. |
| No interface | Check `ldattach`, discipline 29, `register_candev` result, USB ownership and the actual interface name. |
| Interface exists but remains quiet at D | Verify the final Makefile, nonempty callback, `receive_room`, link up and successful parser output. Temporarily add `pr_info_ratelimited` at a single boundary. |
| Module in use | Stop the matching attachment and service. Check `lsmod`. Never force-unload. |
| Kernel warning or crash | Stop. Preserve the first call trace. Restore the clean VM, inspect pointer types, return values, use after free and close order. Rebuild the last passing checkpoint. |

- [ ] Without a board, A and B pass twice. With the desk board, C creates and removes a device safely.
- [ ] With the parser and replay, D delivers frames to `candump`. No new crash trace or unexpected warning.
- [ ] Tell Members 2 and 4 the actual interface name. Save exact guest kernel version, working build commands and cleanup order.

**Explain aloud** — “Inserting the module registers a handler. Attaching the handler allocates the device. Bringing it up enables delivery. Detaching removes the device. Unloading removes the handler.”

## Final team check

Keep the car disconnected. Use the physical ESP32 playing the embedded recording. Member 1 closes all serial monitors and passes the Silicon Labs CP2102 to Ubuntu. Member 3 loads the **combined** module, attaches it to the actual port and brings up the resulting interface. Member 2 starts `candump can0`. Member 4 starts `./translate can0 --toyota-example` from the project root in a second reader terminal. Substitute the actual interface name.

Wait for the unique five-byte marker. Both readers can join midway through the loop. Compare the same three consecutive frames in each window.

```text
247  [5]  0C 17 32 00 00            raw
1C4  [8]  06 76 00 00 00 00 00 49   1292.19 rpm
0B4  [8]  00 00 00 00 A9 0B C0 30   30.08 km/h
```

The last column belongs to the translator. These values are example interpretations in revolutions per minute and kilometres per hour using the [reference Corolla signal map](https://github.com/WhipShip/os-project/blob/main/code/dashboard/dbc/toyota_corolla_opendbc.dbc). The [recording comes from a Prius](https://github.com/Tombasium/OBD2-Prius3-Python/blob/master/candump-2019-10-04_125707%20-%20Copy.log), lines 40000–40549, selecting the first marker and the two signal identifiers. It has 49 frames at a deliberately slowed pace. It does not establish the mapping for your car.

Stop the translator. Raw reception should continue. Stop the raw reader, then Member 3 brings the link down, detaches and unloads. **This is the kernel demonstration.** The kernel owns the serial receive callback, creates a network device and distributes validated frames to independent sockets. Computing the numbers alone would not require kernel space.
