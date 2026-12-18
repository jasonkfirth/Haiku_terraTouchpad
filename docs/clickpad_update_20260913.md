<!--
    Project: Haiku Terra Touchpad Port
    File: clickpad_update_20260913.md
    Purpose: record the implemented click/drag correction and eMMC deployment.
    Responsibilities: behavior, validation, provenance, rollback and activation status.
    This file does not certify physical behavior or describe audio/browser changes.
-->
# Clickpad update 0.2.1, September 13, 2026

Subsequent status: the user rebooted and reported false drags during continuous
motion. A mouse-only 0.2.2 correction follows in the
[tap regression record](tap_regression_20260913.md). The activation status below
describes the end of the original 0.2.1 deployment, not the current machine.

Native Beta 6 build and installation succeeded. No reboot was run.
The kernel-side fixes are installed on disk but are not active in the currently
loaded old kernel module. Physical acceptance remains pending.

## Behavior changes

- Tagged ELAN reports use the actual contact bitmap. An empty contact no longer
  becomes a two-finger right-click because its width is zero.
- Terra's selected physical button survives additional fingers, brief contact
  loss, and movement across button regions. The consumer does not apply its
  separate clickfinger or software-area mapping to an already-mapped click.
- Right click is selected only in the bottom-right band. Other accepted edge
  presses select left. Raw ELAN Y is bottom-origin; do not apply Linux's
  top-origin coordinate convention to Haiku's existing movement conversion.
- A thumb may hold the switch while a second finger moves. During a drag, an
  actual logical contact supplies the pointer, rather than the contact centroid.
  Motion is rebased when that pointer contact changes, avoiding a coordinate jump.
- During an active physical drag, a spreading fingertip is normalized to a
  valid Synaptics-style movement width. Non-click width/palm filtering is retained.
- A physical hold does not start a separate tap gesture; release cannot produce
  the extra synthetic tap found by the new pipeline test.
- Contact loss cannot refresh the hold indefinitely merely because a stray
  raw button bit remains set. Existing 40 ms click-up and 80 ms contact-loss
  deadlines, packet bounds, and transport failure handling remain in place.

The historical central noisy-click filter remains: a physical click starts in
an outer Y band, then may move anywhere. This release does not claim normal
physical-click initiation at every point of the pad. Tap-to-click still follows
Haiku's preferences. Persistent rejected reports require a separate transport
investigation; no bounds checks were removed to conceal them.

## Private event contract

The existing `touchpad_movement` structure layout is unchanged. The new
`ELAN_CLICKPAD_EVENT_MARKER` in `wheel_wdelta` identifies Terra reports whose
buttons are already mapped. `wheel_xdelta` then carries a logical pointer slot
plus one, or zero without a selected pointer. `wheel_zdelta` retains pinch
distance change. The mouse reader preserves pointer identity when repeating a
timed-out sample, while still clearing actual relative wheel deltas.

The new consumer recognizes the old ELAN marker too, including the zero-contact
fix, so automatic mouse reload before kernel activation does not introduce a
new ABI mismatch. Other touchpads retain the legacy width-only finger encoding.
Non-Terra ELAN devices retain raw button decoding and their existing mouse policy.

## Verification

| Check | Result |
| --- | --- |
| Strict Beta 6 header compilation | Passed, all six production translation units |
| Clang static analysis and Cppcheck | Passed |
| Host regression suite | 100,696 assertions passed, including 100,000 deterministic malformed inputs |
| AddressSanitizer and UndefinedBehaviorSanitizer | Regression suite passed |
| Parser fuzzing | 2,105,347 runs in 31 seconds, no sanitizer finding |
| Distribution patch parity/application | Passed against pinned Beta 6 revision |
| Installer ShellCheck and shell syntax | Passed |
| Installer host transaction tests | Dry run, exact backups, stale artifact, user-edited target, and rollback all passed |
| Native Haiku Jam build | Exit 0 |
| Installed-system ELF imports | ELAN 13 and mouse 110 required symbols resolved |
| Native installer dry run | `TOUCHPAD_UPDATE_DRY_RUN_OK` |
| Native installation | Exit 0, `TOUCHPAD_UPDATE_INSTALLED` |
| Independent installed hash readback | Matches both new artifacts |

The pipeline regressions exercise production `ELANDevice::Control()` with a
fake bus, then production `TouchpadMovement::EventToMovement()`. They cover
contact loss, two-contact press and drag, sparse IDs, pointer replacement,
thumb motion, width changes, real release, stuck-bit expiry, and legacy tagging.
They are not real-kernel scheduling or physical gesture tests.

The initial sanitizer invocation selected the generic `lld` frontend and failed
before running tests. Selecting the matching `ld.lld.exe` corrected the tool
invocation. All sanitizer results above refer to the successful subsequent run.

## Build and deployment provenance

Target: Haiku R1~beta6 hrev59866+79 x86_64, BFS eMMC
`/dev/disk/mmc/0/2`. Source revision:
`c7bb70de354d1d816785909391e86b349ae5a3b6`.

The native build reused the pinned source and configured Jam tree.

Only these two installed files were atomically replaced:

```text
/boot/home/config/non-packaged/add-ons/kernel/drivers/input/i2c_elan
/boot/system/non-packaged/add-ons/input_server/devices/mouse
```

Backups are outside all add-on search paths.
The installer refuses unexpected prior hashes and preserves the old inodes
backing loaded images. It does not truncate a running executable in place.

```text
New i2c_elan: b67cdbe45be0327d8904a6c7029c46253d02d5bd19e91dc62440a406b12c31d1
New mouse:   169c890a5b37fcdc8a7544e313788b63944703b9dbe74cf60aa0108e50a02454
Old i2c_elan: 325de621bc5f6a0f8aa15fb4a34146e16bdc2a46c9b51d599c13f49201026557
Old mouse:   4dcea77d1917bf843476f9fac5c378d422a8d74ed98039a4decd40c18d2c43e3
Unchanged pch_i2c: 83a8d13a67752c2fdaac0b3a6cde64d642f38ba23a551a08fb18747345f4899f
Unchanged ps2: 7b939d031d64f3d38bd2b2892c6b851018eedeeede8013ec3e5125f64003294f
Source patch: c246f5306128e4142b33754d4712470a73b8d8c810820917bc85fea20e2b305e
Transfer archive: 289a875d3baf85809f15ebe3e2b7461d001a23d811a1fc66757507b9165d65c8
Installer: 787d6db9be70595267ef60a88696eb200481084b2d9dbf9a6781b7b8ac93c941
HPKG: 161d2061750666a2609a841ea5af463598efe48f7fe5cb59e7262c462b2ccb5e
Returned records archive: 71bd55f0be423fc7303aa236429f0b6ae138375fc7ec9faf9f99c97897e99431
```

Local native binaries, logs, provenance and old binaries are retained in
`out/native-beta6-clickfix-20260913/`. The package is
`dist/haiku_terra_touchpad-0.2.1-1-x86_64.hpkg`. The source transfer predates the
later installer host-test file and final documentation. Packaging explicitly
selected version 0.2.1-1; the local packaging default was then updated to match.
The returned binary hashes and patch digest bind this record to the code built.

## Activation and remaining acceptance

After installation, input_server remained team 143 and its mouse image changed
from 7737 to 26629, indicating automatic add-on reload. Its touchpad fd is now
12, device 2 inode 184, matching `/dev/input/touchpad/i2c_elan/0`. Its keyboard
fd 4 remains device 2 inode 206, matching `/dev/input/keyboard/at/0`.

The ELAN kernel image remains 4070, loaded before this installation. Its old
`B_BAD_DATA` reports continue. A mouse-reader `Bad file descriptor` message was
observed during reload; a replacement reader has the touchpad node open.
No explicit input_server restart was performed. The remote shell remained
responsive at 48 minutes uptime.

After a reboot, verify eMMC boot and the installed hashes again, then check
left/right press, same-finger drag, thumb-held drag, release without extra taps,
tap-drag, and scrolling after drag. Until then, do not present the installed
kernel changes as active or the physical touchpad as fixed.

Rollback requires restoring the verified old pair by same-volume atomic rename
from staging outside watched directories, then rebooting for kernel activation.
Do not overwrite either loaded image in place. The dated installer is not a
general rollback command and intentionally refuses a second installation.

<!-- end of clickpad_update_20260913.md -->
