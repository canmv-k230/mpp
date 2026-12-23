# Sensor bridges

In `make menuconfig`, open **MPP Configuration > Sensor Configuration**.
Enable **Sensor bridges** and choose a driver. Under **Enable CSI0**,
**Enable CSI1** or **Enable CSI2**, turn on **Use sensor bridge** for each
connected port. Driver selection does not change these switches. Direct
ports skip bridge detection. If no driver supports or detects a bridge
on a requested port, that port probes sensors directly. A detected bridge
keeps its ports even if a link fails to come up; those ports get no sensor.

All bridge options are off by default. The Rev C GMSL2 receiver accepts
any one or two CSI ports. The lowest selected CSI number supplies the
shared I2C bus and uses link A; the other uses link B. Enable **Assign
link B to the first selected CSI port** to reverse the order or use B
alone. **Swap receiver outputs A and B** routes coax A to output B and
coax B to output A without changing which CSI receives each camera.

## GMSL2

The driver follows the Linux `maxim-serdes` drivers, adapted to this
framework: `gmsl2/gmsl2.c` is the bridge core, `gmsl2/max9296a.c`
describes both receivers (MAX9296A and MAX96716A share a register map)
and `gmsl2/max96717.c` the serializer. Unlike Linux it discovers two
serializers that power up at the same address, and gives each camera a
virtual I2C bus instead of an I2C address translator device.

The receiver and MAX96717/F serializers share one host I2C controller.
Set the receiver and serializer addresses to match the straps. Reserve
the serializer address and its successor, plus four consecutive camera
aliases for the MAX9296A (two per link). Do not use addresses occupied
by other devices on the host bus. The aliases reach both cameras, so no
camera-side device may use one either; the default 0x32-0x35 avoids
common sensors (OV5647 0x36, GC2093 0x37). The camera driver continues
to use its native address.

**GMSL2 board wiring** holds the cable type, the lane order and polarity
of the receiver outputs and the camera CSI-2 input, the serializer MFP
wired to the camera reset, and the MAX96716A pins carrying each FFC's
CAM_IO0. The defaults are the Rev C boards.

The driver sets the receiver to coax and ignores its CFG1 strap: the same
low strap means coax on the MAX9296A but twisted pair on the MAX96716A.
Enable **Shielded twisted-pair (STP) cable** for STP wiring. The
serializer keeps its own strap setting, which must match the cable.

Set `MPP_SENSOR_BRIDGE_GMSL2_I2C_WRITE_DELAY_MS` to 1 if consecutive
remote camera writes reset the serializer. The default is 0 (disabled);
that reset was seen once on Rev C and not again in 6 MAX9296A cold boots
with dual preview at 0.
This is a workaround, not a datasheet requirement: the MAX96717 resets
only on power loss, PWDNB or RESET_ALL, so check the camera supply.
Setting a sensor mode reports a serializer that lost its setup.
The delay applies once per successful write transfer, not per byte.
It also affects runtime exposure and focus writes. Reads, including
repeated-start register reads, and the other link are not held up.
At 0 the driver still waits 10 us after each configuration write, such
as a translator or link gate change, as the SerDes guides require.

- MAX96716A uses CSI-2 tunnel mode and gates the reverse control channels.
  The default tries 3 Gbit/s then 6 Gbit/s independently on each link.
  Each camera's reset follows the host CAM_IO0 of its FFC. Receiver MFP0
  (FSYNC) is not forwarded, because it would share the reset's GPIO ID.
- MAX9296A uses pixel mode with a shared link rate. At startup it tries
  each link up to three times. Between retries it switches back to the
  working link if available, keeping its rate. The final retry waits
  one second. It checks each link's lock separately during selection
  and after switching to splitter mode: CTRL3 LOCKED must be set and
  the link's SYNC_LOCKED bit in RX3 identifies which coax locked. If one
  link still fails, only the working link is exposed to sensor drivers.
  If both cameras work alone but not together, it keeps one of them.
  Each serializer has two translator slots, so a sensor and its focus
  motor keep their routes; a third device takes the least recently used
  slot. A repeated-start group must target one device. The serializer
  pulses the camera reset at startup.
  Set continuous CSI clock separately for each physical coax link: on for
  IMX335, IMX290 and GC2093, off (the default) for OV5647, which stops its
  clock between packets. The wrong setting can give no frames.
  One source VC per link is mapped to VC0 on its own output. Supported
  data types are RAW8/10/12/14/16 and YUV422 8-bit.
  A link's video pipe is on only while its sensor streams. Both CSI-2
  output clocks run while either pipe has video, so start the second
  camera's capture setup before the first camera streams.
- MPP supplies 1, 2 or 4 data lanes from the selected sensor mode. The
  K230 port, FFC wiring and sensor must support that lane count.
- Choose the CSI-2 output lane rate (800, 1200 or 1500 Mbit/s, default
  1200) in Kconfig. Both receiver outputs use it, and VICAP receives
  bridged ports at the matching K230 PHY band instead of the sensor's.
  The receiver sends each line at this rate, so a line that takes longer
  than the sensor's line period loses frames without an error: IMX335
  2-lane 1080p30 (1188 Mbit/s) gets no frames at 800. Pick a rate at or
  above the sensor's own lane rate; VICAP prints a warning when the
  sensor's band is faster. Setting a mode fails with `-ENOTSUP` if its
  average pixel rate exceeds the lane count times this rate, or the GMSL
  payload (about 2.6 Gbit/s at 3 Gbit/s, 5.2 Gbit/s at 6 Gbit/s).
  At 1500 the receiver also sends an initial D-PHY deskew burst for the
  K230 1500M band. Two 1080p30 sensors streamed at 1500 with it through
  both receivers.
- The default leaves the remote clock off. For an externally clocked
  module wired to serializer MFP4, choose the module's clock frequency
  and disable the sensor's host MCLK option. Do not drive an existing
  oscillator. See the [MAX96717 register reference](https://www.analog.com/media/en/technical-documentation/data-sheets/max96717.pdf#page=186).

Use `gmsl2_status` in the RT-Smart shell to inspect link lock, video
lock, rates and whether each serializer still holds its setup. Video
lock is expected only while the sensor streams. While the links are still
being brought up at boot, it says so and reads nothing.

## Peripheral forwarding

**Keep forwarding disabled on the supplied Rev C boards.** The receiver
uses MFP0 for FSYNC, and camera MFP0 and MFP7 are wired for reset and
frame sync. The camera FFC does not expose a complete UART or SPI port.

On a custom board, select one CSI port and choose **Peripheral forwarding**
under GMSL2. Use **Assign link B to the first selected CSI port** for B.
Two selected ports are rejected before receiver setup. Match I/O voltage
levels and keep the CFG pins at their required strap levels during boot.
Power-cycle both endpoints after changing modes, including a return to
disabled: camera power may survive a K230 reset.

| Mode | Receiver / host end | MAX96717/F / camera end |
| --- | --- | --- |
| UART1 | MFP0 RX, MFP1 TX (replaces LOCK) | MFP7 RX, MFP8 TX |
| SPI | MFP0 SCLK, MFP5 MOSI, MFP6 MISO, MFP7 RO, MFP2 BNE | MFP0 SCLK, MFP7 MOSI, MFP8 MISO, MFP1 SS1 |

The driver programs the SerDes endpoints, not K230 pinmux or RT-Smart
peripheral devices. Use the board's UART with matching serial settings.
SPI uses mode 0 with active-low remote SS1. Provide independent camera
reset and disconnect host CAM_IO0. The host drives RO and monitors BNE
to separate commands, writes and buffered reads; this is not a transparent
full-duplex `spi_transfer`. See the [GMSL2 SPI protocol](https://www.analog.com/media/en/technical-documentation/user-guides/gmsl2-general-user-guide.pdf#page=165)
and [MAX96716A configuration guide](https://www.analog.com/media/en/technical-documentation/user-guides/max96716a-max96716f-user-guide.pdf#page=39).

## Capture limitations

- K230 CSI RX uses D-PHY. Do not select C-PHY at the receiver.
- VICAP uses multiple VC IDs for HDR exposures. Independent cameras on
  one CSI port need additional capture routing and sensor registration.
- The MAX9296A runs in pixel mode and forwards one VC per link, so HDR
  modes and multi-channel decoder modes are refused with `-ENOTSUP`. The
  MAX96716A tunnels every packet and does not have this limit.
- External frame synchronization needs a trigger-capable sensor mode
  and matching receiver and serializer GPIO routing. It is not enabled.
- Detection runs at boot. Restoring a powered-down camera also requires
  restoring its serializer, I2C translation, sensor mode and stream state.
  There is no automatic hot-plug recovery.

## Tests

The host register tests are in `unit_test/sensor`; see
[unit_test/README.md](../../../unit_test/README.md#sensor-bridge-tests).
They do not validate the physical serial signals.

## Adding a driver

1. Put the implementation and Kconfig in a subdirectory here. Source its
   Kconfig, add the conditional source to this Makefile, and register its
   `sensor_bridge_driver` in `sensor_bridge.c`. Registry order breaks ties
   when multiple drivers can detect hardware on the same ports.
2. Set the driver's `csi_mask` to its supported ports. The core calls
   `detect` only for the intersection of that mask and the requested
   ports still available. Index `ports` by CSI number.
   Identify hardware without programming it. Return `-ENODEV` only for
   absence: the next driver may try, then the direct sensor path.
3. Optionally restrict eligible sensors with `supports`. Shared `init` runs
   once only if an enabled sensor is supported. An identified bridge
   retains its ports on failure to prevent raw I2C probes on shared links.
4. In `attach`, set the port's sensor-facing I2C bus and GPIOs. Return
   zero on success or a negative error for that port only. Keep bus names
   and bus devices alive for the lifetime of the sensor.
5. Optionally implement `set_mode`. MPP resolves the requested sensor type
   against the probed driver's mode table before calling it. Update only
   the endpoint identified by the camera bus.
6. Optionally implement `set_stream`. MPP calls it before the sensor starts
   and after it stops. A bridge whose CSI-2 clock can outlast the sensor's
   stream must stop it here: the K230 PHY gets no frames if the clock
   already runs when the next stream is set up.
