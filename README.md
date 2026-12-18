<!--
    Project: Haiku Terra Touchpad Port
    File: README.md
    Purpose: identify the supported hardware, source baseline and build workflow.
    Responsibilities: distinguish source validation from a tested binary release.
    This file does not contain deployment credentials or unrelated board support.
-->
# Haiku Beta 6 touchpad driver for Asus C202S / C202SA Terra

This is a Haiku ELAN I2C touchpad driver port for the Terra Chromebook, not a
ChromeOS embedded-controller driver. It combines Haiku's `pch_i2c` bus driver,
`i2c_elan` touchpad driver and input-server `mouse` add-on.

The maintained source now targets **Haiku R1/beta6 x86_64**, pinned to commit
`c7bb70de354d1d816785909391e86b349ae5a3b6` on Haiku's `r1beta6` branch.

## Release status

Version 0.2.3 is a source preview. Native Haiku builds and host validation
succeeded. The latest mouse add-on reloaded on the test Chromebook, and
physical acceptance of ordinary motion, clicking and dragging is still
pending. Terra tap-to-click and tap-drag are disabled in this build because
the polling path can report false contact lifts. Physical clicking and
button-held dragging remain enabled.

See the [tap regression record](docs/tap_regression_20260913.md) and
[package checksums](dist/README.md) for the results of each test build.

## What changed

- Checked packet lengths, descriptors, coordinates and user-memory copies.
- Serialized device lifetime, exclusive open, close/free and power transitions.
- Removed the synchronous transport's unnecessary callback/wait machinery.
- Preserved Terra click filtering while fixing click-up and drag latching.
- Prevented transient errors and suspend from terminating the input reader.
- Initialized movement state and restricted pinch interpretation to tagged ELAN
  samples, without changing Haiku's touchpad structure layout.
- Added reproducible checks and build/package provenance safeguards.
- Fixed contact-loss right-clicks, thumb-held drags, pointer jumps on contact
  changes, pressed-finger width stalls, and extra taps on physical release.
  Terra maps its physical click once; the shared mouse layer does not remap it.
- Prevented rejected but still-present ELAN contacts from generating synthetic
  taps, and kept rejected contact sequences ineligible until actual lift.

See [Beta 6 hardening and validation](docs/beta6_hardening.md) for the design,
test results, limitations and hardware acceptance checklist.

## Hardware and source layout

The original Terra probe identified `ELAN0000` at I2C address `0x15`, under ACPI
`\_SB.PCI0.I2C6`, on Intel LPSS/PCH I2C. Historical evidence is in
[the hardware notes](docs/terra_touchpad_driver_notes.md).

`src/` and `headers/` are the maintained source overlay. Edit these files, not
the local upstream checkout at `third_party/upstream/haiku-beta6`. The
distribution patch is generated from the overlay against the pinned revision.
The overlay tools use Git to select the public source files.

## Validate

From a Git checkout of this repository, with Bash, Git, Clang and Cppcheck
available:

```sh
bash scripts/clone_haiku_sources.sh
bash scripts/lint_touchpad_driver_strict.sh
```

Strict lint runs target-header compilation, Clang static analysis, host tests,
Cppcheck on the independent parser, shell syntax checks and source/patch parity.
The kernel core uses conversion, sign-conversion, shadow, format and cast
warnings as errors. Shared Haiku files retain upstream style and use
`-Wall -Wextra -Werror`, excluding existing unused parameters.

On a host with the corresponding Clang sanitizer runtimes:

```sh
SANITIZE=1 bash scripts/test_touchpad.sh
bash scripts/fuzz_touchpad.sh
```

Fuzzing defaults to 30 seconds and retains its corpus and log in
`out/fuzz-touchpad`. `SANITIZE=trap` runs the regression suite with UBSan traps
when sanitizer runtime libraries are unavailable. See the validation notes for
Windows toolchain details and the distinction between host models and real
Haiku headers.

After editing maintained source, refresh the distribution patch:

```sh
bash scripts/generate_patch.sh
bash scripts/lint_touchpad_driver_strict.sh
```

## Build and package on Haiku

Use Haiku R1/beta6 x86_64 with the Haiku development tools and Haiku's Jam
installed. A complete configured build environment is required; the host lint
compiler is not a substitute.

```sh
bash scripts/build_haiku_touchpad_driver.sh --configure
bash scripts/create_haiku_touchpad_hpkg.sh --skip-build
```

The build prepares the source overlay, then builds `pch_i2c`, `i2c_elan` and
`<input>mouse` using Haiku's own rules. For an existing configured build, omit
`--configure`. Cross-building additionally requires a real Haiku cross-toolchain
and `CROSS_TOOLS_PREFIX`; Windows host test tools alone cannot link these add-ons.

Builds default to `out/haiku-touchpad-driver`. Use a fresh `ARTIFACT_DIR` for each
rebuild, and pass the same value to the package script. Neither script overwrites
an existing release output. `HAIKU_TOP` and `BUILD_DIR` can select another pinned
checkout and configured build directory.

Packaging verifies the source revision, patch digest and all three binary
hashes. The default version is `0.2.3-1`. Packages are generated locally in
`dist/`. Native packages have been produced,
but the latest physical acceptance is still pending. This package includes
shared bus and mouse add-ons, so other pointing devices must also be tested
and a bootable rollback option kept available. The focused installed update
replaced only `i2c_elan` and `mouse`, not the unchanged bus manager.

The port and the Haiku-derived overlay are distributed under the
[MIT license](LICENSE).

<!-- end of README.md -->
