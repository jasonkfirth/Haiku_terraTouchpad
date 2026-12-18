#!/usr/bin/env bash
# Project: Haiku Terra Touchpad Port
# File: check_haiku_beta6.sh
# Purpose: compile the overlay against the pinned Beta 6 headers with Clang.
# Responsibilities: verify the source revision and kernel/user include domains.
# This does not link a native Haiku add-on or prove hardware compatibility.
set -euo pipefail
SCRIPT_DIR="$(cd -- "$(dirname -- "$0")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
source "${REPO_ROOT}/config/haiku_revision.sh"
HAIKU_TOP="${HAIKU_TOP:-${REPO_ROOT}/third_party/upstream/haiku-beta6}"
CLANG="${CLANG:-clang++}"
command -v "${CLANG}" >/dev/null
[[ "$(git -C "${HAIKU_TOP}" rev-parse HEAD)" == "${HAIKU_REVISION}" ]] || {
	printf 'Expected pinned Haiku Beta 6 revision %s\n' "${HAIKU_REVISION}" >&2
	exit 1
}
ACTION=(-fsyntax-only)
if [[ "${ANALYZE:-0}" == 1 ]]; then
	ACTION=(--analyze -Xanalyzer -analyzer-output=text -Xanalyzer -analyzer-werror)
fi
FLAGS=(--target=x86_64-unknown-haiku -std=c++17 "${ACTION[@]}"
	-DHAIKU_TARGET_PLATFORM_HAIKU
	-nostdinc -nostdinc++ -fno-rtti -fno-exceptions
	-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow
	-Wformat=2 -Wcast-qual -Wold-style-cast -Werror)
INCLUDES=(-isystem "$("${CLANG}" -print-resource-dir)/include"
	-I "${REPO_ROOT}/headers/private/input"
	-isystem "${HAIKU_TOP}/headers/os/drivers"
	-isystem "${HAIKU_TOP}/build/config_headers")
# Private kernel debug.h must precede the public support/debug.h.
for dir in headers/private/kernel headers/private/kernel/arch/x86_64
do
	INCLUDES+=(-isystem "${HAIKU_TOP}/${dir}")
done
for dir in headers headers/os headers/posix headers/private
do
	INCLUDES+=(-isystem "${HAIKU_TOP}/${dir}")
done
for dir in "${HAIKU_TOP}"/headers/os/*/
do
	INCLUDES+=(-isystem "${dir}")
done
for dir in system system/arch/x86_64 kernel/arch/x86 shared drivers device i2c input
do
	INCLUDES+=(-isystem "${HAIKU_TOP}/headers/private/${dir}")
done
if [[ -n "${CXX_HEADERS:-}" ]]; then
	IFS=';' read -r -a cxx_dirs <<< "${CXX_HEADERS}"
	for dir in "${cxx_dirs[@]}"; do INCLUDES+=(-isystem "${dir}"); done
else
	# Only C++ library declarations are borrowed from the host toolchain. C and
	# Haiku headers always come from the pinned target source, never Windows.
	while IFS= read -r dir; do
		dir="${dir%$'\r'}"
		dir="${dir# }"
		if [[ -f "${dir}/new" || -f "${dir}/bits/c++config.h" ]]; then
			INCLUDES+=(-isystem "${dir}")
		fi
	done < <("${CLANG}" -E -x c++ -v /dev/null 2>&1 >/dev/null)
fi
"${CLANG}" "${FLAGS[@]}" "${INCLUDES[@]}" -D_KERNEL_MODE=1 -DKDEBUG=0 \
	"${REPO_ROOT}/src/add-ons/kernel/drivers/input/i2c_elan/Driver.cpp" \
	"${REPO_ROOT}/src/add-ons/kernel/drivers/input/i2c_elan/ELANDevice.cpp" \
	"${REPO_ROOT}/src/add-ons/kernel/drivers/input/i2c_elan/ELANReport.cpp"

# The shared upstream files retain their GNU macros and C-style casts.
SHARED_FLAGS=(--target=x86_64-unknown-haiku -std=c++17 "${ACTION[@]}"
	-DHAIKU_TARGET_PLATFORM_HAIKU
	-nostdinc -nostdinc++ -Wall -Wextra -Werror -Wno-unused-parameter)
"${CLANG}" "${SHARED_FLAGS[@]}" "${INCLUDES[@]}" \
	-I "${HAIKU_TOP}/src/add-ons/input_server/devices/mouse" \
	-isystem "${HAIKU_TOP}/headers/private/app" \
	-isystem "${HAIKU_TOP}/headers/os/add-ons/input_server" \
	-isystem "${HAIKU_TOP}/headers/private/interface" \
	"${REPO_ROOT}/src/add-ons/input_server/devices/mouse/movement_maker.cpp" \
	"${REPO_ROOT}/src/add-ons/input_server/devices/mouse/MouseInputDevice.cpp"
"${CLANG}" "${SHARED_FLAGS[@]}" -D_KERNEL_MODE=1 \
	-isystem "${HAIKU_TOP}/src/add-ons/kernel/bus_managers/acpi/acpica/include" \
	-isystem "${HAIKU_TOP}/src/add-ons/kernel/bus_managers/acpi/acpica/include/platform" \
	-isystem "${HAIKU_TOP}/src/add-ons/kernel/busses/i2c/pch" "${INCLUDES[@]}" \
	"${REPO_ROOT}/src/add-ons/kernel/busses/i2c/pch/pch_i2c_acpi.cpp"
# end of check_haiku_beta6.sh
