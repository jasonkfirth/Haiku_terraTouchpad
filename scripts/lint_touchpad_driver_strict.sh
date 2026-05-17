#!/usr/bin/env bash

#
#     Project: Haiku Terra Touchpad Port
#     ----------------------------------
#
#     File: lint_touchpad_driver_strict.sh
#
#     Purpose:
#
#         Run a strict compile-focused lint pass on the Haiku i2c_elan
#         touchpad source files using the local MSYS2 clang toolchain.
#
#     Responsibilities:
#
#         - resolve the local source root
#         - run a strict syntax-only compile over Driver.cpp and ELANDevice.cpp
#         - fail on any remaining actionable warnings
#
#     This file intentionally does not build binaries or run runtime tests.
#

set -euo pipefail
SCRIPT_DIR="$(cd -- "$(dirname -- "$0")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"

CLANG="${CLANG:-C:/msys64/usr/bin/clang++.exe}"
MSYS_STUB_ROOT="${MSYS_STUB_ROOT:-C:/msys64/tmp/haiku_touchpad_stubs}"

STRICT_FLAGS=(
	-std=c++17
	-fsyntax-only
	-Wall
	-Wextra
	-Wpedantic
	-Wconversion
	-Wsign-conversion
	-Wsign-compare
	-Wvla
	-Wuninitialized
	-Wconversion-null
	-Wold-style-cast
	-Wcast-qual
	-Wshadow
	-Wformat=2
	-Werror
	-Werror=implicit-int-conversion
	-Werror=implicit-float-conversion
	-Werror=implicit-int-float-conversion
	-Werror=sign-conversion
	-Werror=conversion
	-Werror=return-type
	-Wno-unused-parameter
)

INCLUDES=(
	-I "${MSYS_STUB_ROOT}"
	-I "${REPO_ROOT}/third_party/upstream/haiku/src/add-ons/kernel/drivers/input/i2c_elan"
	-I "${REPO_ROOT}/third_party/upstream/haiku/src/add-ons/kernel/drivers/input/i2c_hid"
	-I "${REPO_ROOT}/third_party/upstream/haiku/src/add-ons/kernel/drivers/input/hid_shared"
	-I "${REPO_ROOT}/third_party/upstream/haiku/src/add-ons/kernel/bus_managers/i2c"
	-I "${REPO_ROOT}/third_party/upstream/haiku/src/add-ons/kernel/bus_managers"
)

SOURCES=(
	"${REPO_ROOT}/third_party/upstream/haiku/src/add-ons/kernel/drivers/input/i2c_elan/Driver.cpp"
	"${REPO_ROOT}/third_party/upstream/haiku/src/add-ons/kernel/drivers/input/i2c_elan/ELANDevice.cpp"
)

"${CLANG}" "${STRICT_FLAGS[@]}" "${INCLUDES[@]}" "${SOURCES[@]}"

