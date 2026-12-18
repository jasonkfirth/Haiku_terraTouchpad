<!--
    Project: Haiku Terra Touchpad Port
    File: clickpad_behavior_audit_20260913.md
    Purpose: explain the user's right-click and failed-drag report.
    Responsibilities: distinguish reproduced source defects from hardware hypotheses.
    This file does not claim a fixed, rebuilt, or deployed driver.
-->
# Clickpad behavior audit, September 13, 2026

The user reports that most of the pad produces right-clicks and that click-and-
drag does not work. The Beta 6 input installation therefore has failed physical
acceptance. Successful module loading and host safety tests are insufficient.

No production source, settings, installed add-ons, or services were changed in
this audit. No raw input device was opened. A local host-only diagnostic was
compiled and run against the maintained parser and mouse movement code.

## Reproduced left-to-right conversion

The kernel parser retains a held button briefly when finger contact disappears.
With no contacts, it leaves `fingers = 0` and `width = 0`, but can still correctly
retain `buttons = 1` during its contact-loss grace period.

The mouse add-on's `two_fingers()` helper accepts `fingerWidth == 0` as an
alternative to a two-bit contact mask. That is a legacy Synaptics encoding, not
valid evidence of two ELAN contacts in this case. `_ClickFingerButtonEmulator()`
then changes the retained left button to right button on the same report.

Host reproduction with the default touchpad preferences:

```text
Before brief contact loss: button=1
Contact-loss grace: fingers=0 width=0 kernel button=1 mouse button=2
```

This is a demonstrated source-level defect. How often it occurs during the
user's physical presses has not been captured. It plausibly contributes to the
reported widespread right-clicks, but the exact frequency is not established.

## Reproduced drag failure

The Terra branch in `ELANReport::Decode()` clears `fButtons` whenever there is
more than one contact, even if the physical button bit is still set. This
breaks pressing with a thumb and moving another finger. It also prevents
multi-finger physical clicks from reaching Haiku's clickfinger logic normally.

```text
Start left physical drag: button=1
Add moving finger while physical switch stays held: button=0
```

A same-finger drag with valid reports and a continuously held switch retains
button 1 across the left/right split. Thus not every possible drag sequence
fails synthetically. The user's precise drag method was requested separately.

## Other behavior requiring correction or measurement

- A physical press starting in the central 60 percent of the Y range is
  suppressed by the Terra edge-band filter. The filter accepts both outer
  fifths and uses an X-axis half split for left/right mapping. This is not the
  ordinary model of a main left-click area plus a bottom-right button region.
- If a valid contact's raw button bit disappears for 40 ms, the parser releases
  the click even while the finger remains down. Previous field notes report
  intermittent button bits. A 50 ms synthetic gap reproduces release. Do not
  solve this by allowing an indefinitely stuck button; transport reliability
  and genuine click-up must be distinguished.
- An ELAN width above 7 passes the parser, but the shared movement code rejects
  it as a normal single-finger contact. In the host replay, equal 500-unit
  movements produced `dx=34` at width 4 and `dx=0` at width 8 while button 1
  remained held. This shows a plausible pressure/width-related drag stall,
  not proof that the user's finger reaches that width. Preserve palm rejection
  while establishing a suitable ELAN-specific normalization.
- The existing recurring `B_BAD_DATA` reports remain unexplained. They need
  bounded diagnostics that distinguish malformed length/ID, coordinate bounds,
  and bus failure. There is no evidence here justifying removal of packet bounds
  checks or a speculative controller/firmware change.

## Live configuration observations

The same authenticated Telnet session was reused. `Touchpad_settings` does not
exist, so the source's startup path uses the default touchpad settings unless
changed in memory. Those defaults enable clickfinger and disable software
button areas. The left-to-right host reproduction uses those defaults.

The saved `Mouse_settings` contains entries for the old `I2C Mouse 1` name,
`USB Mouse 1`, and `Wacom Tablet`. The opaque button-map payload was not decoded;
the current new device's in-memory mapping was not queried. Do not claim that
all possible preference remapping has been ruled out.

## Linux/libinput comparison and repair direction

Linux's ELAN driver reports the physical button bits and multitouch contacts
separately. Its normal report path does not clear the physical button merely
because a second contact appears.
[Linux ELAN source](https://github.com/torvalds/linux/blob/master/drivers/input/mouse/elan_i2c_core.c).

Libinput distinguishes software button areas from clickfinger behavior and
accounts for a thumb holding the switch while another finger moves. These are
behavioral references, not code to copy directly into Haiku's different ABI.
[Libinput clickpad documentation](https://wayland.freedesktop.org/libinput/doc/latest/clickpad-softbuttons.html).

The next source changes should address the complete button lifecycle:

1. For explicitly tagged ELAN reports, use the contact bitmap rather than
   interpreting a neutral width as two fingers. Preserve legacy behavior for
   other drivers that actually rely on the Synaptics width encoding.
2. Select a logical button at press and retain it until release. Brief contact
   loss, crossing a region, or an additional finger must not silently change
   left to right or terminate a physical hold.
3. Support thumb-held dragging without averaging thumb and moving-finger
   positions into a misleading pointer trajectory. Keep scrolling separate
   from an active physical drag.
4. Establish one owner for click-region/clickfinger policy. Reconcile the
   historical noisy-bit workaround with reliable transport evidence rather
   than stacking independent mappings or simply extending timeouts.
5. Add end-to-end parser-to-movement regressions for these scenarios before
   rebuilding. Validate width handling and genuine release as well as drag.

## Validation and artifact

The existing suite was rerun unchanged: 100,438 assertions passed. Its click
tests exercise the parser separately, including an expectation that central
clicks are suppressed. The movement tests do not cover the retained-button,
zero-contact handoff. Passing this suite therefore does not contradict the
reproduced defects.

The diagnostic source is retained under ignored local output:
`out/clickpad-behavior-20260913.cpp`, with its host executable alongside it.
It prints current behavior and exits successfully when decoding and execution
succeed. Its exit status is not a claim that the behavior is correct. It uses
the existing host shims and compiles `ELANReport.cpp` and `movement_maker.cpp`
directly with Clang, C++17, `-Wall -Wextra -Werror`. It performs no I2C access.

At the end of this diagnostic pass, no production fix, native rebuild,
installation, or physical retest had occurred. The user subsequently requested
implementation and deployment; see the [update record](clickpad_update_20260913.md).

<!-- end of clickpad_behavior_audit_20260913.md -->
