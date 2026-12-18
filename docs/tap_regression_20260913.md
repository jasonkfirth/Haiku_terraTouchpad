<!--
    Project: Haiku Terra Touchpad Port
    File: tap_regression_20260913.md
    Purpose: record the continuous-motion false-drag investigation after 0.2.1.
    Responsibilities: reproduction, scoped correction and deployment evidence.
    This does not certify physical acceptance or change controller/audio policy.
-->
# Continuous-motion false drag, September 13, 2026

The user reports brief unintended drags while a finger stays continuously on
the pad. Physical-button dragging appears improved. At inspection the machine
had rebooted into eMMC Beta 6, with both installed 0.2.1 hashes matching the
prior deployment record. This was not the earlier mixed old-kernel/new-mouse
state. The recurring kernel report-rejection logs remain present.

Current status: 0.2.3 is installed and its mouse add-on has reloaded. Terra
tap-to-click and tap-drag are deliberately disabled pending reliable contact
lifetimes. Physical button behavior is retained. The first correction below
did not resolve the user's physical symptom; the field trace explains why.

## First reproduction and correction (0.2.2)

The new parser-to-ioctl-to-movement regression sends one contact at width 4,
moves it, changes its width to 8, then returns to width 4 without lifting.
Every kernel button value is zero. Before the correction, the width-8 sample
causes the mouse layer to output button 1. The test fails at the assertion
that ordinary motion must leave buttons clear.

The shared movement code uses the same no-touch path for actual lift and for
a contact it rejects because of width, pressure or coordinates. That path
commits a pending tap and holds a synthetic left button for tap dragging.
Consequently, filtering a still-present ELAN contact can create a false click.
This reproduces the reported class of symptom, but is not a captured raw
hardware trace of the user's particular gesture.

The correction uses ELAN's explicit contact bitmap to cancel a tap on a
rejected contact. A latch prevents re-arming until a zero-contact frame.
Contact replacement, multiple fingers and physical-button activity also make
that contact sequence ineligible for a synthetic tap. Crossing the existing
tap movement threshold cancels immediately, even if the finger later moves
back to its original position. Genuine stationary taps and deliberate
tap-drag remain supported. Untagged legacy touchpads retain their previous
contact interpretation.

No ELAN kernel parser, I2C controller, firmware, keyboard, sound driver, or
saved touchpad preferences changed in this correction. Physical drag button
mapping and the previous thumb/pointer behavior remain intact.

## Diagnostics and remaining uncertainty

The mouse reader logs at most 64 ELAN button transitions per reader lifetime,
using its existing centralized logging path. Each entry distinguishes the
kernel's mapped button mask from the mouse output, and records contact mask,
width, pressure and whether it repeated a timed-out/rejected read. It does not
log continuous motion or pointer coordinates. Set `kElanButtonTraceLimit` to
zero to disable these field diagnostics.

This can distinguish a remaining kernel button assertion from a synthesized
tap without opening the exclusive touchpad device or stealing input reports.
The historical noisy physical-switch bit is not assumed fixed by this change.
Neither the kernel's report bounds nor its release deadlines were relaxed.

## Validation

- New continuous-motion regression failed on the preceding source, then passed.
- Host suite: 101,063 assertions passed (including 100,000 malformed packets).
- AddressSanitizer and UndefinedBehaviorSanitizer: the same suite passed.
- Strict Beta 6 header compilation, Clang analysis, Cppcheck and patch parity passed.
- Installer transaction tests and ShellCheck passed, including mouse-only mode.

Positive and negative gesture tests cover width/pressure/coordinate rejection,
recovery without a new tap, out-and-back motion, contact replacement, genuine
tap-drag, tapping disabled, old/new ELAN tags, and the earlier physical-drag
pipeline regressions. These are host tests, not physical acceptance.

Source patch SHA-256:
`ea04c3dba8f65b9644566b38a1d7e4bcaec2e6dea3bff97e734b5916df347694`.

## First deployment, 0.2.2

Native build and symbol validation succeeded (110 mouse imports resolved).
The mouse-only installer dry run and installation returned success. Its
independent hash readback matched, and input_server team 143 automatically
reloaded the mouse image from 7726 to 17766. Its fd 13 points to device 2,
inode 184, matching the sole ELAN touchpad node. No reboot was needed.

```text
New mouse: efddadefd53532ac4a43afd376194f21c3a9bb0af6b24576479fef6cf72f2a1f
Backup mouse: 169c890a5b37fcdc8a7544e313788b63944703b9dbe74cf60aa0108e50a02454
Unchanged ELAN: b67cdbe45be0327d8904a6c7029c46253d02d5bd19e91dc62440a406b12c31d1
Source archive: cf32bb5384bc84c03c364aadca37f315f4f3b3419363c3bfe5a0c7ab34695eb1
Installer: a9fd9248934c5fc1218cae2bd4d7d7681a5590f344b3687de6fad79385caf73d
HPKG: 428b5020d2b3bf05f51e15ea5309e944fef9352e0ececddde894ad3e58ecda7e
Returned records: b0186ac2643aea10f45f45f5ee25cc89f4c4cac74820ae442377035da18ce53f
```

Rollback file: `installed-backup/mouse` in the deployment directory. Local artifacts and logs:
`out/native-beta6-tapfix-20260913/`. This stage's dated installer targets the
previous pair and is not a generic rollback script.

The user retested and reported that accidental dragging remained. Thus 0.2.2
fixes a demonstrated bug but did not pass physical acceptance.

## Field trace and second correction, 0.2.3

The 64-entry bounded trace contains repeated `kernel=0 output=1` transitions,
including zero-contact frames and subsequent one-contact frames. The user
reported moving continuously without pressing. The trace also contains one
`kernel=1` sample; it does not establish that every possible physical-switch
noise problem is resolved. The trace is retained in the local deployment records.

The initial width-rejection fix cannot solve zero-contact reports: the
existing consumer interprets them as real lifts and commits a synthetic tap.
A new regression alternates present/zero-contact samples while moving with
all physical buttons clear. It fails on 0.2.2.

Rather than choose an unmeasured lift debounce interval, 0.2.3 suppresses
synthetic tap-to-click and tap-drag specifically for `ELAN_CLICKPAD_EVENT_MARKER`,
which the current kernel emits for Terra. It cancels any pending synthetic
tap and prevents re-arming, regardless of the saved tap sensitivity. Physical
clicks, physical-button drags, scrolling and ordinary motion remain enabled.
Legacy ELAN tapping is preserved. This is an explicit temporary functionality
restriction until the transport produces trustworthy contact lifetimes, not
a claim that the GET_REPORT transport is repaired. The user was told of this
tradeoff before implementation.

At the user's suggestion, loaded components were checked again. input_server
had one mouse image, the non-packaged override; the packaged mouse file on
disk was not loaded. There was one loaded i2c_elan module and one ELAN fd.
`/dev/input` contained only the keyboard and the single ELAN touchpad node.
Other generic input add-ons (keyboard, tablet, virtio, wacom and standard
filters) were loaded, but there was no evidence of a second touchpad reader.
No stock files or unrelated add-ons were deleted or disabled.

The updated regression suite passes 103,063 assertions, including 1,000
alternating contact-gap samples. Strict checks, sanitizers, patch parity and
installer transaction tests also pass. The native build and 110-import symbol
check succeeded. The guarded mouse-only dry run and installation both
succeeded, with an independent matching installed hash readback. input_server
remains team 143; its mouse image changed from 17766 to 30106 automatically.
The ELAN kernel hash remains identical and that file was not replaced.

0.2.3 source patch:
`0d01e35c60ce3652cfc014126a224906e9d886634342ce982e94e4466c318def`.

```text
New mouse: 2332bb44a650cc5b99f66eaa9ce4a0fad9fde14aa590ee1cef00f7ee567d1a8c
Backup mouse: efddadefd53532ac4a43afd376194f21c3a9bb0af6b24576479fef6cf72f2a1f
Source archive: fcb3157daf3706e5be48e5d9fe388ef43e4b6f4f05d3f48e7c67b50fd0476ac1
Installer: 6863083b46e52ec9ef9bbadc3050caf7c89667218aa23718d8248c14287f21e7
HPKG: 007394b5e0ea0d2235d27ce02f6c9ae02c6b5e28897a1d1d402229e96ba8638a
Returned records: 143519baeebba143b6e2a201b0551162de34dcdc0388a6833ccedd0608176411
```

Local package: `dist/haiku_terra_touchpad-0.2.3-1-x86_64.hpkg`. Native binaries,
logs, the 0.2.2 field trace, backup and installed-state receipts are retained
under `out/native-beta6-tapguard-20260913/`. The source archives precede the
final documentation updates; the patch digest binds the binaries to source.

The old mouse is preserved in this stage's `installed-backup/mouse`. To roll
back, validate that hash and the current installed hash, stage a copy outside
the watched add-on directories on the same BFS volume, then atomically rename
it onto the mouse target. Do not overwrite an executable in place. There is
no kernel replacement to undo, and no reboot or explicit service restart was
performed during either mouse-only update.

At the final build check, input_server still had the sole ELAN fd 13 (device 2,
inode 184), and the remote shell was responsive at 24 minutes uptime. The user
was asked to retest ordinary movement and physical-button dragging. Acceptance
of 0.2.3 remains pending; successful installation is not proof of that behavior.

<!-- end of tap_regression_20260913.md -->
