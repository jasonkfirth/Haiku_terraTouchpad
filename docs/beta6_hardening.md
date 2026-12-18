<!--
    Project: Haiku Terra Touchpad Port
    File: beta6_hardening.md
    Purpose: record the Beta 6 hardening design and its actual validation status.
    Responsibilities: source provenance, boundaries, reproducible checks and release gates.
    This file does not claim unperformed hardware tests or contain deployment secrets.
-->
# Beta 6 hardening and validation

This is the September 11 design/validation record for the initial candidate.
It is not the current deployment status. The subsequent build was installed
and failed physical click/drag acceptance; the corrected source and deployment
are documented in the [September 13 update](clickpad_update_20260913.md).

## Scope and release status

Target: Asus C202S/C202SA Terra, ELAN I2C clickpad, Haiku R1/beta6 x86_64.
Baseline: `c7bb70de354d1d816785909391e86b349ae5a3b6`, pinned in
`config/haiku_revision.sh`. This is a revision on the official `r1beta6` branch,
not an assumption that current master has the same private interfaces.
The [pinned Haiku source](https://github.com/haiku/haiku/tree/c7bb70de354d1d816785909391e86b349ae5a3b6)
is the API reference for this work.

This revision is a source-level hardening candidate. No new native linked
add-ons or HPKG have been produced, installed or hardware-tested. The available
Windows host has no configured Haiku cross-toolchain or Haiku Jam, and the
Chromebook's SSH endpoint did not respond. Existing hardware success reports
and the `0.1.0-1` binary concern the earlier implementation only.

## Architecture and ownership

`pch_i2c_acpi.cpp` adds Terra's controller ID and validates required memory and
IRQ resources before publication. Empty interrupt arrays and failed parent
lookups are rejected. This is focused ACPI hardening, not a rewrite or full
audit of the PCH controller driver.

`Driver.cpp` owns the device-manager binding and publication. It uses the
device manager's driver cookie directly instead of maintaining a second global
path-to-device registry. Failed initialization and publication unwind allocations
and path IDs. The manager keeps the device and its parent bus alive until file
references drain; `B_KEEP_DRIVER_LOADED` preserves the published path between
opens.

Devices are published under `/dev/input/touchpad/i2c_elan/<id>`. Generic I2C HID
mice use their own allocator in `/dev/input/mouse/i2c`; sharing that directory
could cause an ID collision. The touchpad directory also lets Beta 6 name the
device as a touchpad before opening it. This path/name change may require
reapplying the previous device's input preferences after installation.

`ELANDevice.cpp` owns transport and power. One mutex serializes I2C operations,
parser state and power transitions. Only one input stream may be opened. The
exclusive claim is released at `free`, not `close`, so an old file cookie cannot
reset a newly opened device. Removal first sets an atomic flag, allowing an
in-progress polling loop to notice removal before the remover acquires the lock.

The transport remains synchronous HID GET_REPORT polling at 100 Hz, as in the
earlier Terra port. There are no pretend asynchronous completions, condition
variables or busy-reader counters. Each read has a local polling budget of at
most 100 ms; an individual bus operation still depends on the controller's own
timeout. This is not a guaranteed 100 ms wall-clock bound during a bus stall.

Reset powers the device on, waits for reset completion and restores ELAN
absolute mode. Open and resume propagate initialization errors. Suspended reads
return a bounded, neutral sample without I2C traffic, preserving the input reader
and releasing stale contacts. Resume leaves the device suspended if reset fails,
so it can be retried without reporting invented movement.

## Protocol and memory safety

The driver reads and explicitly decodes the 30-byte little-endian I2C-HID
descriptor. It checks version, vendor, command/data registers and supported
transfer lengths. Dimensions must be nonzero. No native C++ struct is overlaid
on descriptor bytes.

The independent `ELANReport` parser has no Haiku dependency, allocation, I2C
access or floating-point arithmetic. Standard reports are 34 bytes with 12-bit
coordinates; precision reports are 39 bytes with 16-bit coordinates. Both
include the length prefix and report ID. Active five-byte contact records are
packed, but precision widths are indexed by logical finger ID. The parser
validates the entire report before changing state, including every coordinate
against the advertised dimensions. Hover frames do not synthesize touch.

Packet facts were checked against the primary Linux implementation:
[ELAN transport](https://github.com/torvalds/linux/blob/master/drivers/input/mouse/elan_i2c_i2c.c),
[contact decoding](https://github.com/torvalds/linux/blob/master/drivers/input/mouse/elan_i2c_core.c)
and [protocol definitions](https://github.com/torvalds/linux/blob/master/drivers/input/mouse/elan_i2c.h).
No Linux implementation code was copied into this MIT-licensed port.

All ioctl buffers have their address range and size checked. Only the timeout
is copied in for a read. The entire output record, including padding and unused
fields, is initialized. No report is copied back after a failed read. Bus
acquisition/release stays balanced on command failure.

Three consecutive malformed reports or transport errors end the current read
with `B_BAD_DATA`, which Beta 6's mouse reader retries. Errors are logged at most
once every five seconds. Empty reports time out. Corrupt or missing frames
cannot indefinitely preserve a held physical button: expiry emits a neutral
release sample. Removal uses a terminal error rather than retrying a dead device.

## Click and gesture behavior

The `ELAN0000` quirk retains the earlier port's outer-fifth click filtering.
A click starts with one contact in that band. Once pressed, its selected button
is retained across movement and the left/right split. Only a real raw click
refreshes the latch: release with a resting finger expires after 40 ms, and
contact loss after 80 ms. Multi-contact frames end the Terra physical-click
latch. Other matched ELAN IDs keep direct button decoding. `ELAN0000` is the
quirk selector, not a comprehensive board identity check; other machines with
that ID are not certified by this work.

Pinch distance uses bounded integer square root and only compares the same
logical contact pair. The largest possible 16-bit coordinate distance is within
32-bit range; squared distance uses 64-bit arithmetic.

The existing touchpad ABI layout is unchanged. A private marker in `wheel_wdelta`
identifies ELAN pinch samples, with distance delta in `wheel_zdelta`. The mouse
add-on recognizes only this marker, so unrelated touchpad reports do not acquire
pinch behavior. Pinch is translated into wheel input, not a new native zoom
gesture API. Application behavior depends on how that application handles wheel
events. After 80 ms without meaningful pinch change, two-finger scrolling can
resume without lifting both fingers.

Movement state is initialized before the first event. Coordinate spans handle
the full 16-bit range and malformed zero spans. Numeric conversions are bounded;
an invalid pressure calibration disables tap initiation rather than dividing by
zero. The input reader initializes its first fallback sample, skips interrupted
or unknown events and never replays wheel deltas on timeout.

## Completed validation

Validation recorded on 2026-09-11:

| Check | Result and scope |
| --- | --- |
| Real Beta 6 headers | All six modified production translation units pass Clang 22.1.7 checks for `x86_64-unknown-haiku`. |
| Strict core warnings | `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wformat=2 -Wcast-qual -Wold-style-cast -Werror`; kernel exceptions and RTTI disabled. |
| Shared Haiku files | `-Wall -Wextra -Werror -Wno-unused-parameter`; existing GNU macros and casts retained. |
| Static analysis | Clang analyzer clean on all six units, with analyzer results treated as errors; Cppcheck 2.21.0 checks the independent parser. |
| Host regression suite | 100,438 passing assertions, including 100,000 deterministic malformed-packet inputs. This count is not a count of independently designed test cases. |
| Sanitizers | Final regression suite passes AddressSanitizer and UndefinedBehaviorSanitizer. An earlier suite also passed UBSan trap mode. |
| Parser fuzzing | 1,428,398 runs in 31 seconds, then 273,297 runs in 6 seconds while verifying log capture; no crash or sanitizer finding. |
| Distribution patch | Generated from maintained source; applies cleanly to the pinned tree with strict whitespace checking. |
| Overlay preparation | Initial application, repeat application and refresh of a previous copy pass; an injected local edit is rejected before copying any updated files. |

Target-header validation uses actual Haiku C, kernel and input headers, not the
test shims. On Windows it borrows host C++ library declarations for headers such
as `<new>`. It is a compile/static-analysis check, not a linked ABI or runtime
test. Host regression tests compile the production parser, transport and movement
code against small test-only OS/I2C/mutex/user-copy models and Haiku's input
record declarations. Those models enable fault injection but cannot prove the
real kernel's scheduling, user-address validation or device-manager lifecycle.

Regression coverage includes truncated and all-ones frames, sparse finger IDs,
precision widths, hover, maximum coordinates, click-up with a resting finger,
dragging across the button split, bus/reset failures, invalid user copies,
exclusive concurrent opens, close/free gaps, removal, suspend/resume and
pinch-to-scroll transitions. The fuzz target exercises sequences of packets up
to 512 bytes and checks output bounds.

Reproduce normal checks with the commands in the README. For Windows sanitizer
runs, the local validation used matching MSYS2 Clang/LLD/compiler-rt 22.1.7,
plus libc++ and libunwind. These tools were extracted under ignored
`out/tool-cache`, not installed system-wide or shipped in the driver.
`SANITIZER_RESOURCE_DIR`, `LINKER` and a runtime DLL directory on `PATH` select
those dependencies. Some MinGW Clang builds need `FUZZER_LIBRARY` and
`FUZZER_CXX_LIBRARY` because they lack the `-fsanitize=fuzzer` driver shortcut.
On a standard Linux Clang installation with matching runtimes, the simple
`SANITIZE=1` and fuzz commands should suffice. Missing tooling is a failed or
blocked check, never a pass.

## Reproducible build and package boundaries

The source checkout must be at the pinned revision. Fetching never resets an
existing tree. Overlay preparation first checks all destinations, refuses
conflicting local edits/deletions, and remembers hashes of its own previous
copies so a later source update can safely refresh them. The old unversioned
Haiku checkout is not used by the new scripts.

Jam builds all three components together into a fresh artifact directory.
The artifact set records the Haiku revision, source-patch digest and SHA-256
hashes of the three binaries. Packaging verifies that set and refuses existing
package/staging destinations. This prevents accidental packaging of the old
binaries with the new source patch; it is provenance checking, not a
cryptographically signed or reproducible-binary release claim.

## Hardware acceptance still required

Before publishing the new HPKG:

1. Build and link all three add-ons on Beta 6 x86_64, package them, and retain a
   known bootable fallback. Check module loading and ACPI/controller binding.
2. Cold boot several times. Check pointer range, corner movement, pressure/palm
   behavior, left/right click and click-up while a finger remains on the pad.
3. Hold a drag across the left/right split and the center, then release and
   briefly lift/recontact. Confirm no stuck button or unexpected button change.
4. Test vertical/horizontal two-finger scrolling, pinch followed by scrolling,
   tap/tap-drag preferences and other pointing devices using the shared mouse
   add-on. Check actual application wheel behavior rather than assuming zoom.
5. Exercise repeated suspend/resume, including a held contact before suspend.
   Confirm absolute mode, input-thread survival and recovery after resume.
6. With suitable test instrumentation, inject I2C timeouts and verify bounded
   retry/logging, neutral button release and resumed input after transport
   recovery. Measure idle CPU, bus traffic and input latency under load.
7. Test close/reopen, driver removal and failure unwinding on Haiku itself;
   check for leaks or stale cookies. Verify removal/rollback of the package.

High-precision packets are covered synthetically, but selecting report ID from
the descriptor length needs validation on actual high-precision hardware.
Interrupt-driven operation, automatic controller recovery after persistent bus
failure, broader ELAN model certification and comprehensive gesture tuning
remain future work. They should follow measurements on real hardware, not be
enabled speculatively in this Terra release.

<!-- end of beta6_hardening.md -->
