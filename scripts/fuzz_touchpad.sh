#!/usr/bin/env bash
# Project: Haiku Terra Touchpad Port
# File: fuzz_touchpad.sh
# Purpose: run the production parser through libFuzzer, ASan and UBSan.
# Responsibilities: seed valid reports and retain reproducing crash inputs.
# This does not touch hardware, build a Haiku add-on or change driver source.
set -euo pipefail
SCRIPT_DIR="$(cd -- "$(dirname -- "$0")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
CXX="${CXX:-clang++}"
BUILD="${FUZZ_DIR:-${REPO_ROOT}/out/fuzz-touchpad}"
mkdir -p "${BUILD}/corpus" "${BUILD}/artifacts"
SANITIZERS=(-fsanitize=fuzzer,address,undefined)
LIBRARIES=()
if [[ -n "${FUZZER_LIBRARY:-}" ]]; then
	# Some MinGW Clang builds ship libFuzzer but omit the -fsanitize=fuzzer
	# driver shortcut. The library supplies main; coverage uses Clang's API.
	SANITIZERS=(-fsanitize=address,undefined -fsanitize-coverage=inline-8bit-counters,pc-table,trace-cmp)
	LIBRARIES+=("${FUZZER_LIBRARY}" -lws2_32)
	if [[ -n "${FUZZER_CXX_LIBRARY:-}" ]]; then LIBRARIES+=("${FUZZER_CXX_LIBRARY}"); fi
fi
FLAGS=(-std=c++17 -g -O1 -Wall -Wextra -Werror "${SANITIZERS[@]}"
	-fno-omit-frame-pointer -I "${REPO_ROOT}/src/add-ons/kernel/drivers/input/i2c_elan")
if [[ -n "${SANITIZER_RESOURCE_DIR:-}" ]]; then
	FLAGS+=(-isystem "$("${CXX}" -print-resource-dir)/include" -resource-dir "${SANITIZER_RESOURCE_DIR}")
fi
if [[ -n "${LINKER:-}" ]]; then FLAGS+=("--ld-path=${LINKER}"); fi
"${CXX}" "${FLAGS[@]}" "${REPO_ROOT}/tests/FuzzELANReport.cpp" \
	"${REPO_ROOT}/src/add-ons/kernel/drivers/input/i2c_elan/ELANReport.cpp" "${LIBRARIES[@]}" -o "${BUILD}/fuzz_touchpad"
if [[ ! -e "${BUILD}/corpus/contact" ]]; then
	# 34-byte standard frame: one contact at x=308, y=598, pressure=32.
	{ printf '\x22\x00\x5d\x08\x12\x34\x56\x44\x20';
		for ((i=0; i<25; i++)); do printf '\x00'; done; } > "${BUILD}/corpus/contact"
fi
result=0
"${BUILD}/fuzz_touchpad" "${BUILD}/corpus" -max_len=512 -timeout=5 \
	-max_total_time="${FUZZ_SECONDS:-30}" -artifact_prefix="${BUILD}/artifacts/" \
	> "${BUILD}/fuzz.log" 2>&1 || result=$?
tail -n 15 "${BUILD}/fuzz.log"
exit "${result}"
# end of fuzz_touchpad.sh
