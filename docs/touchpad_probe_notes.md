# Touchpad Probe Notes

<!--
    Project: Haiku Terra Touchpad Port
    ----------------------------------

    File: touchpad_probe_notes.md

    Purpose:

        Keep generic probe commands and decision points for Chromebook
        touchpad hardware.

    Responsibilities:

        - list the identifiers needed before changing driver code
        - provide Linux commands for collecting hardware evidence
        - point the Terra-specific work at the source-backed ELAN notes

    This file intentionally does NOT contain:

        - unrelated input device implementation notes
        - guessed hardware IDs
        - board audio, storage, or wireless bring-up notes
-->

## Terra Result

For the Asus C202S/C202SA Terra machine, the source-backed path is documented
in `docs/terra_touchpad_driver_notes.md`.

The short version:

- ACPI HID: `ELAN0000`
- bus path: Intel LPSS I2C, ACPI scope `\_SB.PCI0.I2C6`
- I2C address: `0x15`
- Linux and ChromeOS driver family: `elan_i2c`
- Haiku drivers to build first: `pch_i2c` and `i2c_elan`

## What To Identify On Real Hardware

Before changing any driver code for a new board, identify:

1. the ACPI HID or compatible string for the touchpad
2. the bus used by the touchpad
3. the I2C address, if the device is I2C attached
4. the interrupt resource and trigger mode
5. whether Linux binds `i2c-hid`, `hid-multitouch`, `elan_i2c`, `cyapa`, or
   another driver

## Linux Commands To Run On The Target Chromebook

When Linux is available on the same machine, collect:

```text
dmesg | grep -i -E "touchpad|trackpad|i2c|hid|elan|cyapa|goodix"
grep . /sys/bus/i2c/devices/*/name
grep . /sys/bus/acpi/devices/*/hid
grep . /sys/bus/acpi/devices/*/status
```

If `libinput` is available, also capture:

```text
libinput list-devices
```

## What To Look For

Common signs:

- `PNP0C50` usually points at an I2C HID path
- `ELAN*` identifiers usually point at an ELAN path
- `CYAP*` or Cypress naming usually points at `cyapa`

## Haiku Port Consequence

Use the hardware ID and Linux driver binding to choose the Haiku path. For
Terra, the first path to exercise is the existing Haiku `pch_i2c` bus driver
plus the existing Haiku `i2c_elan` input driver.

<!-- end of touchpad_probe_notes.md -->
