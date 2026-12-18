<!--
    Project: Haiku Terra Touchpad Port
    File: dist/README.md
    Purpose: record package checksums and hardware test results.
-->
# Distribution Artifacts

This directory holds local package build outputs. Git tracks this record.
Use the [native build instructions](../README.md#build-and-package-on-haiku)
to generate a package.

The package `haiku_terra_touchpad-0.1.0-1-x86_64.hpkg` is the historical release.
It does not contain the Beta 6 hardening changes and is not a verified Beta 6
build. The file remains in the historical Git revision.

The updated packaging script defaults to `0.2.3-1`, verifies native build
provenance, and refuses to overwrite a package. The native Beta 6 package
`haiku_terra_touchpad-0.2.0-1-x86_64.hpkg` was built on September 12, 2026.
Its SHA-256 is `b1b71b5729d44869b1a4bc2c4dd70d21eff68e94aa51b4e752886aca325effd8`.
Its three components were installed as replacements for the Chromebook's
existing non-packaged overrides, not as an additional shadowed package.
It loaded after reboot but failed physical click/drag acceptance. See the
[installation record](../docs/native_beta6_install_20260912.md).

The previous package is `haiku_terra_touchpad-0.2.1-1-x86_64.hpkg`, built natively
on September 13, 2026. SHA-256:
`161d2061750666a2609a841ea5af463598efe48f7fe5cb59e7262c462b2ccb5e`.
It loaded after reboot, but the user reported false drags during ordinary motion.
See the [clickpad update record](../docs/clickpad_update_20260913.md).

The intermediate package is `haiku_terra_touchpad-0.2.2-1-x86_64.hpkg`, built natively
on September 13, 2026. SHA-256:
`428b5020d2b3bf05f51e15ea5309e944fef9352e0ececddde894ad3e58ecda7e`.
Only its mouse add-on was installed and automatically reloaded. Physical
retesting still showed false drags.

The current package is `haiku_terra_touchpad-0.2.3-1-x86_64.hpkg`, built natively
on September 13, 2026. SHA-256:
`007394b5e0ea0d2235d27ce02f6c9ae02c6b5e28897a1d1d402229e96ba8638a`.
Its mouse-only update disables synthetic tapping for Terra's unreliable
contact-lift stream, retaining physical button dragging. The ELAN and PCH
kernel components match 0.2.1 exactly and were not replaced. Physical acceptance
remains pending; see the [tap regression record](../docs/tap_regression_20260913.md).

<!-- end of dist/README.md -->
