# Terra Touchpad Driver Notes

<!--
    Project: Haiku Terra Touchpad Port
    ----------------------------------

    File: terra_touchpad_driver_notes.md

    Purpose:

        Record the source-backed hardware facts for the Asus C202S/C202SA
        touchpad before changing any Haiku driver code.

    Responsibilities:

        - identify the ChromeOS board and touchpad bus path
        - identify the Linux and ChromeOS driver family used for the device
        - map those findings onto the Haiku drivers already present upstream
        - preserve bring-up checks for real hardware

    This file intentionally does NOT contain:

        - unrelated input implementation notes
        - reverse engineered guesses not backed by source or hardware logs
        - firmware update procedure for the touchpad
-->

## Short Result

The C202S/C202SA touchpad path should be treated as an ELAN I2C touchpad.

The ChromeOS coreboot sources for the `google/cyan` family define the Terra
variant and publish the touchpad ACPI device as:

```text
\_SB.PCI0.I2C6.ETPA
_HID = ELAN0000
I2C slave address = 0x15
I2C speed = 400000
GPIO interrupt = level, active-low, shared and wake-capable
```

Linux and ChromeOS handle this hardware through the `elan_i2c` driver family.
The Haiku tree already contains the two important pieces for first bring-up:

- `pch_i2c`, the Intel PCH/LPSS I2C bus driver
- `i2c_elan`, the ELAN I2C input driver

That means the first milestone is confirming that Haiku enumerates PCI
`8086:22c6`, registers the ACPI child with HID `ELAN0000`, and lets
`i2c_elan` bind to the resulting I2C device.

## Board And ACPI Evidence

ChromeOS coreboot identifies `BOARD_GOOGLE_TERRA` as a variant of the
`google/cyan` Braswell baseboard. The shared `cyan` devicetree enables the
touchpad path through the Intel LPSS I2C controller area.

There is one numbering wrinkle worth keeping visible:

- the silicon configuration line says `PcdEnableI2C5 = 1` for the touchpad
- the PCI device list labels `pci 18.6` / `8086:22c6` as `I2C Port 6:
  Touchpad`
- the ACPI touchpad ASL places the ELAN device under `\_SB.PCI0.I2C6`

For Haiku driver binding, the ACPI namespace and `_CRS` resource are the facts
that matter.

The touchpad ASL contains:

```text
Scope (\_SB.PCI0.I2C6)
Device (ETPA)
Name (_HID, "ELAN0000")
Name (_DDN, "Elan Touchpad")
I2cSerialBus (0x15, ControllerInitiated, 400000, AddressingMode7Bit,
    "\\_SB.PCI0.I2C6")
GpioInt (Level, ActiveLow, SharedAndWake, PullDefault, "\\_SB.GPNC")
```

The `_STA` method returns present only when the board-specific enable value is
set. If Haiku does not see the device, ACPI visibility should be checked before
assuming a driver protocol problem.

## Linux And ChromeOS Driver Behavior

The upstream Linux driver name is `elan_i2c`.

Important behavior to mirror or audit in Haiku:

- `ELAN0000` is in the Linux ACPI ID list.
- The probe path prefers the direct I2C transport when the adapter supports
  normal I2C transfers.
- The ELAN direct I2C transport reads registers by writing a little-endian
  16-bit register number and then reading the response.
- The reset sequence writes command register `0x0005` with value `0x0100`,
  waits, then reads a two-byte reset acknowledgement.
- Report data is read with a plain I2C receive after the interrupt, not through
  a generic I2C-HID `GET_REPORT` command.
- Standard reports are 34 bytes. High precision reports are 39 bytes.
- The absolute touch reports use report IDs `0x5d` and `0x60`.
- The Linux parser treats the report ID as byte 2, touch/button info as byte 3,
  and finger data as byte 4.

The older ChromeOS 3.18 `elan_i2c` driver has the same overall direct I2C
shape and also matches `ELAN0000`. That is a useful cross-check because it is
closer to the age of the Braswell Chromebook generation than current mainline.

## Haiku Mapping

The local Haiku tree already has these relevant files:

```text
third_party/upstream/haiku/src/add-ons/kernel/busses/i2c/pch/
third_party/upstream/haiku/src/add-ons/kernel/drivers/input/i2c_elan/
```

The current Haiku package manifest already includes both pieces:

```text
AddFilesToPackage add-ons kernel busses i2c :
    pch_i2c@x86,x86_64

AddNewDriversToPackage input :
    i2c_elan
```

The Haiku `pch_i2c` bus driver already recognizes Braswell PCI device IDs
`0x22c1` through `0x22c7`, including `0x22c6`, the touchpad controller shown
by coreboot.

On the tested Haiku laptop, the I2C controllers appeared through ACPI as
`808622C1`. The local Haiku source needed that ACPI HID added to
`src/add-ons/kernel/busses/i2c/pch/pch_i2c_acpi.cpp` so `pch_i2c` could bind
to the ACPI nodes.

The Haiku `i2c_elan` driver already matches `ELAN0000`, which is the HID in
Terra's ACPI table.

## First Code Audit Target

The Haiku `i2c_elan` driver looks close enough to build and probe first, but
there is one protocol detail to keep an eye on if the hardware does not move:

Linux and ChromeOS read touch reports with a direct I2C receive after IRQ. The
current Haiku driver fetches reports using an I2C-HID style `GET_REPORT`
command assembled from the HID descriptor. That may work for some ELAN parts,
but it is not the path used by the Linux `elan_i2c_i2c` transport for this
class of device.

So the first failure split should be:

1. `pch_i2c` does not enumerate PCI `8086:22c6`
2. ACPI child `ELAN0000` does not register below the I2C bus
3. `i2c_elan` binds but init register reads fail
4. init succeeds but report reads fail because the report path needs to follow
   the direct Linux/ChromeOS protocol

## Current Test Patch

On May 16, 2026 the target reached a working input node: the pointer moved,
but motion was weak and intermittent, and the primary button often appeared
pressed while moving.

The Linux and ChromeOS parsers both treat the 5-byte ELAN finger records as a
packed list. The contact bitmap preserves the logical finger id, but inactive
ids do not reserve empty 5-byte records in the packet. The current Haiku test
build changes `ELANDevice::_ReadAndParseReport()` to follow that packed layout.

This test build intentionally leaves the raw button bits unchanged. The left
corner click appears to carry a real signal, even if it is not stable yet, so
button filtering should be handled as a separate change after this movement
fix is tested.

The next test build keeps the packed finger-record fix and adds two
driver-local translations before handing data to Haiku's shared touchpad
movement layer:

- Valid ELAN contacts with small trace widths are normalized to width `4`,
  because `movement_maker.cpp` treats widths below the Synaptics normal range
  as special cases and may reject ordinary one-finger motion.
- The raw clickpad button bit is only forwarded when the contact is in an
  outer Y-axis band. The bit appears noisy during central motion on Terra, and
  forwarding it everywhere turns pointer motion into a drag.

The follow-up hardening pass maps Terra's single clickpad button by finger
position: left half reports button `1`, right half reports button `2`. It also
holds the last mapped button through a short run of missing raw click reports,
because held clicks can otherwise flicker into release/press pairs. Separately,
the pass makes ELAN high-precision width reads bounds-checked and fixes
`_ExecCommand()` to honor its requested I2C operation instead of always issuing
a read operation.

## Haiku Bring-Up Checks

On the target Haiku install, collect:

```text
listdev | grep -i -E "22c6|i2c|elan|touch"
ls -l /dev/input/mouse
ls -l /dev/input/mouse/i2c*
syslog | grep -i -E "pch_i2c|i2c_elan|elan|i2c6|22c6"
```

If the driver node appears, test through the normal Haiku mouse/input path
before adding custom diagnostics.

If the driver node does not appear, gather ACPI and PCI evidence first.

## Linux Evidence To Capture From The Same Machine

If Linux can be booted on the C202S/C202SA, save:

```text
dmesg | grep -i -E "elan|touchpad|i2c|22c6|ELAN0000"
grep . /sys/bus/i2c/devices/*/name
grep . /sys/bus/acpi/devices/*/hid
grep . /sys/bus/acpi/devices/*/status
libinput list-devices
```

The expected Linux driver line should look like an `elan_i2c` device bound to
an ACPI-backed I2C client, commonly named along the lines of
`i2c-ELAN0000:00`.

## Source Links

- ChromeOS coreboot Terra/Cyan board selection:
  https://chromium.googlesource.com/chromiumos/third_party/coreboot/+/HEAD/src/mainboard/google/cyan/Kconfig
- ChromeOS coreboot Cyan devicetree:
  https://chromium.googlesource.com/chromiumos/third_party/coreboot/+/HEAD/src/mainboard/google/cyan/devicetree.cb
- ChromeOS coreboot ELAN touchpad ACPI:
  https://chromium.googlesource.com/chromiumos/third_party/coreboot/+/HEAD/src/mainboard/google/cyan/acpi/trackpad_elan.asl
- Linux mainline ELAN I2C core:
  https://github.com/torvalds/linux/blob/master/drivers/input/mouse/elan_i2c_core.c
- Linux mainline direct I2C transport:
  https://github.com/torvalds/linux/blob/master/drivers/input/mouse/elan_i2c_i2c.c
- Linux mainline ELAN report layout:
  https://github.com/torvalds/linux/blob/master/drivers/input/mouse/elan_i2c.h
- Linux mainline ELAN ACPI IDs:
  https://github.com/torvalds/linux/blob/master/include/linux/input/elan-i2c-ids.h
- ChromeOS 3.18 ELAN I2C core:
  https://chromium.googlesource.com/chromiumos/third_party/kernel/+/refs/heads/chromeos-3.18/drivers/input/mouse/elan_i2c_core.c
- ChromeOS 3.18 direct I2C transport:
  https://chromium.googlesource.com/chromiumos/third_party/kernel/+/refs/heads/chromeos-3.18/drivers/input/mouse/elan_i2c_i2c.c

<!-- end of terra_touchpad_driver_notes.md -->
