# Haiku Touchpad Driver For Asus C202S / C202SA Terra

This project ports the Asus Chromebook C202S/C202SA "Terra" touchpad path to
Haiku. The machine exposes an ELAN I2C clickpad, and the working Haiku build
uses Haiku's existing `pch_i2c`, `i2c_elan`, and input-server mouse layers with
Terra-specific fixes.

Current status:

- cursor movement works
- left click and right click work on the clickpad
- two-finger scrolling works
- pinch movement is translated into wheel-style zoom input for applications
  that consume that event path

## Hardware Summary

The source-backed hardware finding is:

- model family: Asus C202S / C202SA Chromebook, board name Terra
- ACPI HID: `ELAN0000`
- ACPI scope: `\_SB.PCI0.I2C6`
- I2C address: `0x15`
- bus path: Intel LPSS/PCH I2C
- Linux and ChromeOS driver family: `elan_i2c`
- Haiku components: `pch_i2c`, `i2c_elan`, and input-server `mouse`

## Repository Map

Start with these files:

```text
docs/terra_touchpad_driver_notes.md
docs/touchpad_implementation_notes.md
docs/touchpad_probe_notes.md
patches/haiku-terra-touchpad.patch
scripts/build_haiku_touchpad_driver.sh
scripts/create_haiku_touchpad_hpkg.sh
```

The patch is kept as a distribution artifact because the Haiku source tree is
checked out under `third_party/upstream/haiku`. Apply it to a matching Haiku
tree or inspect it directly to see the driver changes.

## Building

On a Haiku machine with the Haiku source tree configured:

```sh
scripts/build_haiku_touchpad_driver.sh
scripts/create_haiku_touchpad_hpkg.sh --skip-build
```

Without `--skip-build`, the package script first invokes the build script and
then stages an `.hpkg`.

## Package

A prebuilt package is stored under `dist/` when produced. It installs the
touchpad driver files into the normal Haiku package paths and declares that it
freshens the base Haiku package. Reboot after installing so the kernel driver
and input-server add-on are reloaded.

## Source Basis

This work was guided by:

- ChromeOS coreboot Terra/Cyan ACPI sources
- Linux mainline `elan_i2c`
- ChromeOS 3.18 `elan_i2c`
- Haiku's existing `pch_i2c`, `i2c_elan`, and input-server mouse code

The detailed comparison is in
`docs/touchpad_implementation_notes.md`.

<!-- end of README.md -->
