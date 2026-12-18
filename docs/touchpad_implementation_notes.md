# Terra Touchpad Implementation Notes

<!--
    Project: Haiku Terra Touchpad Port
    ----------------------------------

    File: touchpad_implementation_notes.md

    Purpose:

        Explain the driver changes that make the Asus C202S/C202SA Terra
        ELAN I2C touchpad usable on Haiku.

    Responsibilities:

        - summarize the hardware and source evidence
        - describe how the Haiku implementation changed
        - compare the local behavior with Linux, ChromeOS, and stock Haiku
        - record packaging and maintenance notes for distribution

    This file intentionally does NOT contain:

        - private machine names, network addresses, usernames, or passwords
        - unrelated embedded controller keyboard work
        - audio, storage, wireless, or other board bring-up notes
-->

## Result

Historical note: this document describes the earlier hardware-tested port and
the `0.1.0-1` package. The maintained Beta 6 source, new build workflow and
current validation limits are documented in [Beta 6 hardening](beta6_hardening.md).
The success statements below do not certify the new source revision on hardware.

The Asus C202S/C202SA Terra touchpad now works through Haiku's normal input
stack. The working path uses the existing Haiku Intel PCH I2C bus driver, the
existing Haiku ELAN I2C input driver, and the existing input-server mouse add-on
with focused changes for Terra's report format and clickpad behavior.

The practical result is:

- pointer movement
- left click
- right click through clickpad position mapping
- two-finger scrolling
- pinch-distance reporting mapped into wheel-style zoom movement

## Hardware Findings

ChromeOS coreboot identifies Terra as part of the `google/cyan` family. The
touchpad ACPI device is:

```text
\_SB.PCI0.I2C6.ETPA
_HID = ELAN0000
I2C address = 0x15
I2C speed = 400000
interrupt = GPIO level, active-low, shared and wake-capable
```

Linux and ChromeOS bind this class of hardware through the `elan_i2c` driver
family. That was the main reason to work from Haiku's `i2c_elan` driver rather
than treating the device as generic I2C-HID multitouch hardware.

## Stock Haiku Differences

Stock Haiku already had most of the right architecture:

- `pch_i2c` supports the Intel LPSS/PCH I2C controller family used by Terra.
- `i2c_elan` matches `ELAN0000`.
- the input-server `mouse` add-on already understands Haiku's
  `touchpad_movement` structure.

The missing pieces were in the details:

- Terra's ACPI-visible I2C controller needed the observed ACPI HID added to
  the PCH I2C binding path.
- The ELAN report parser treated finger records as if inactive logical finger
  IDs reserved empty record slots. Linux and ChromeOS treat the records as a
  packed list.
- Terra's raw clickpad bit reports "the pad is clicked", not "left" or
  "right".
- The raw clickpad bit can drop briefly during a held physical click.
- ELAN width values needed normalization before being passed into Haiku's
  Synaptics-oriented movement code.
- Pinch distance needed to be carried through the driver without using
  floating-point math in the kernel add-on.

## Report Parsing

Linux and ChromeOS parse ELAN reports as a contact bitmap plus packed finger
records. The bitmap identifies which logical finger IDs are active, but the
packet body contains only records for active contacts.

The Haiku parser was changed to follow that packed layout. This fixed weak and
intermittent motion because the old parser could read the wrong five-byte
record when the first active logical finger was not the first possible slot.

The high precision report path was also bounds-checked. Width bytes are indexed
by packed contact index, and short packets now stop parsing instead of reading
past valid report data.

## Clickpad Mapping

Terra behaves like a single-button clickpad. The packet carries a raw click
state, but it does not provide separate reliable left and right button bits.

The driver maps that one raw click bit by contact position:

- contact on the left half becomes button 1
- contact on the right half becomes button 2

The mapping is only applied in an outer Y-axis click band. This avoids turning
ordinary central motion into a drag when the raw click bit is noisy.

Held physical clicks occasionally miss the raw click bit while coordinates are
still present. After a click starts, the driver keeps the last mapped button as
long as one finger remains active, so a long drag does not time out just because
the noisy raw click bit vanished.

The button band is only used to start a click. After the click has started,
the held button follows the dragging finger anywhere on the pad. This matters
for dragging windows and files, because a drag naturally moves the finger away
from the bottom click band.

There is also a short contact-loss grace while a button is held. Some reports
briefly show no valid finger contact even though the click is still physically
down. Holding the button through that very small gap prevents Haiku from seeing
a release and a new press, which would otherwise turn a drag into a double
click.

## Movement And Gestures

Haiku's input-server touchpad logic was originally tuned around Synaptics-style
width and pressure semantics. Terra's ELAN widths are much smaller, so ordinary
contacts are normalized before reaching the shared movement layer.

Two-finger scrolling continues to use Haiku's existing scrolling path. Pinch
distance is computed in the ELAN driver and carried in `wheel_zdelta`; the
input-server mouse add-on translates that distance delta into wheel-style
movement. The kernel driver uses an integer square-root helper rather than
`sqrtf`, because kernel add-ons are linked without the normal math library.

The kernel-side changes intentionally avoid STL containers, C++ algorithms,
exceptions, RTTI, and floating-point helpers. The driver stays with C headers,
fixed-size buffers, Haiku kernel allocation patterns, and integer arithmetic so
it does not pull unexpected C++ runtime or libm dependencies into kernel space.

The report reader also treats the device's length field as untrusted. I2C HID
reports are copied only up to the number of bytes requested into the transfer
buffer, even if the report header advertises a larger payload. That keeps a bad
or surprising device packet from turning into an out-of-bounds kernel copy.

## Differences From Linux And ChromeOS

The protocol interpretation follows Linux and ChromeOS:

- `ELAN0000` identifies the device family.
- standard and high precision ELAN reports are handled separately.
- finger data is packed.
- the clickpad's raw click state is not trusted as a full button map.

The user-facing integration differs because Haiku's input stack is different:

- Linux exposes multitouch through the evdev/libinput model.
- Haiku's existing mouse input add-on receives a summarized
  `touchpad_movement` structure.
- Pinch is therefore translated into Haiku's available wheel-style movement
  path rather than reported as an evdev-style multitouch gesture.

## Packaging Notes

The package contains:

```text
add-ons/kernel/busses/i2c/pch_i2c
add-ons/kernel/drivers/input/i2c_elan
add-ons/input_server/devices/mouse
```

The package metadata declares that it freshens `haiku`, because these files
replace behavior supplied by the base system. Reboot after installing so the
kernel add-ons and input-server add-on are reloaded.

## Maintenance Notes

Keep the changes focused on Terra's ELAN path. The embedded controller keyboard
work belongs in a separate tree.

Before changing parsing again, compare against Linux `elan_i2c_core.c`,
Linux `elan_i2c_i2c.c`, and the older ChromeOS 3.18 driver. The packed report
layout is the most important thing to preserve.

<!-- end of touchpad_implementation_notes.md -->
