<!--
    Project: Haiku Terra Touchpad Port
    File: native_beta6_install_20260912.md
    Purpose: record the native Beta 6 build and eMMC installation.
    Responsibilities: identify artifacts, backups and remaining runtime checks.
    This file does not certify hardware behavior or document unrelated drivers.
-->
# Native Beta 6 installation, September 12, 2026

The maintained `pch_i2c`, `i2c_elan` and input-server `mouse` components were
built successfully with native Haiku Jam on the Chromebook, against pinned
Beta 6 commit `c7bb70de354d1d816785909391e86b349ae5a3b6`. The target runs
R1~beta6 hrev59866+79 x86_64 from eMMC `/dev/disk/mmc/0/2`.

The build wrapper was corrected to keep its absolute `HAIKU_TOP` environment
variable from overriding Jam's build-relative variable. No additional driver
source change was required for the native link.

Artifacts and provenance are in `out/native-beta6-20260912`. The new package is
`dist/haiku_terra_touchpad-0.2.0-1-x86_64.hpkg`, SHA-256
`b1b71b5729d44869b1a4bc2c4dd70d21eff68e94aa51b4e752886aca325effd8`.
The previous 0.1.0 package is unchanged.

All three components and the updated PS/2 keyboard bus manager replaced the
old non-packaged overrides on eMMC. The original files are backed up outside
add-on search paths in the deployment backup.
Installed hashes were verified against the native artifacts. Kernel imports
and the mouse add-on's 110 strong imports resolve against the installed system.

The post-install loaded image IDs were unchanged. Reboot activation and
physical input tests remain pending; no working-keyboard or gesture claim is
made. No input_server restart, audio work or USB-volume deployment occurred.

## September 13 activation check

After the user's manual reboot, eMMC boot and all installed hashes were
confirmed. The updated kernel modules and mouse add-on loaded from the intended
paths. input_server holds `/dev/input/touchpad/i2c_elan/0` open at fd 13.

Repeated `report read failed: -2147483632` messages are `B_BAD_DATA`, not an
ELF loading failure. The reader retries these, but physical movement acceptance
is still pending. Do not describe the touchpad as fully working on the basis
of successful loading.

## September 13 physical acceptance failure

The user reports widespread right-clicks and inability to click-and-drag.
Physical acceptance has failed; the loaded add-ons are not a working release.
A read-only audit and host replay reproduced a retained left button being
remapped to right on contact loss, and physical drag release when a second
finger appears. See [the behavior audit](clickpad_behavior_audit_20260913.md).
The subsequent source correction and deployment are recorded in the
[September 13 clickpad update](clickpad_update_20260913.md).

<!-- end of native_beta6_install_20260912.md -->
