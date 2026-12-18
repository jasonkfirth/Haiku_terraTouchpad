#!/usr/bin/env bash
# Project: Haiku Terra Touchpad Port
# File: test_touchpad.sh
# Purpose: compile and run host regression tests against production source.
# Responsibilities: strict core warnings, fault injection and malformed packets.
# This does not build or install a Haiku kernel module.
set -euo pipefail
SCRIPT_DIR="$(cd -- "$(dirname -- "$0")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
HAIKU_TOP="${HAIKU_TOP:-${REPO_ROOT}/third_party/upstream/haiku-beta6}"
CXX="${CXX:-clang++}"
command -v "${CXX}" >/dev/null
BUILD="$(mktemp -d "${TMPDIR:-/tmp}/terra-tests.XXXXXXXX")"
trap 'rm -rf -- "${BUILD}"' EXIT
CORE="${REPO_ROOT}/src/add-ons/kernel/drivers/input/i2c_elan"
MOUSE="${REPO_ROOT}/src/add-ons/input_server/devices/mouse"
INCLUDES=(-I "${REPO_ROOT}/tests/host" -I "${CORE}" -I "${MOUSE}"
	-I "${REPO_ROOT}/headers/private/input"
	-isystem "${HAIKU_TOP}/headers/private/input"
	-isystem "${HAIKU_TOP}/headers/private/shared"
	-isystem "${HAIKU_TOP}/headers/private")
FLAGS=(-std=c++17 -Wall -Wextra -Werror -g)
if [[ -n "${SANITIZER_RESOURCE_DIR:-}" ]]; then
	FLAGS+=(-isystem "$("${CXX}" -print-resource-dir)/include"
		-resource-dir "${SANITIZER_RESOURCE_DIR}")
fi
if [[ "${SANITIZE:-0}" == 1 ]]; then
	FLAGS+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
elif [[ "${SANITIZE:-0}" == trap ]]; then
	# Clang can trap undefined behavior even without installed sanitizer DLLs.
	FLAGS+=(-fsanitize=undefined -fsanitize-trap=all -fno-omit-frame-pointer)
fi
STRICT=(-Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wformat=2 -Wcast-qual -Wold-style-cast)
LINK_FLAGS=()
if [[ -n "${LINKER:-}" ]]; then LINK_FLAGS+=("--ld-path=${LINKER}"); fi
for file in ELANReport ELANDevice; do
	"${CXX}" "${FLAGS[@]}" "${STRICT[@]}" "${INCLUDES[@]}" -c "${CORE}/${file}.cpp" -o "${BUILD}/${file}.o"
done
# Shared Haiku movement code retains its established casts and GNU debug macros.
"${CXX}" "${FLAGS[@]}" "${INCLUDES[@]}" -c "${MOUSE}/movement_maker.cpp" -o "${BUILD}/movement.o"
"${CXX}" "${FLAGS[@]}" "${STRICT[@]}" "${INCLUDES[@]}" "${LINK_FLAGS[@]}" \
	"${REPO_ROOT}/tests/TouchpadTests.cpp" "${BUILD}"/*.o -o "${BUILD}/touchpad_tests"
"${BUILD}/touchpad_tests"
# end of test_touchpad.sh
