#!/usr/bin/env bash
# Project: Haiku Terra Touchpad Port
# File: lint_touchpad_driver_strict.sh
# Purpose: run reproducible strict driver checks and host regression tests.
# Responsibilities: target headers, source/patch parity and static analysis.
# This does not install a driver or claim physical hardware validation.
set -euo pipefail
SCRIPT_DIR="$(cd -- "$(dirname -- "$0")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
bash "${SCRIPT_DIR}/check_haiku_beta6.sh"
ANALYZE=1 bash "${SCRIPT_DIR}/check_haiku_beta6.sh"
bash "${SCRIPT_DIR}/test_touchpad.sh"
bash "${SCRIPT_DIR}/generate_patch.sh" --check
command -v cppcheck >/dev/null || { printf 'cppcheck is required for strict lint.\n' >&2; exit 1; }
cppcheck --enable=warning,style,performance,portability --inconclusive --std=c++17 \
	--error-exitcode=1 --suppress=missingIncludeSystem --inline-suppr \
	-I "${REPO_ROOT}/src/add-ons/kernel/drivers/input/i2c_elan" \
	"${REPO_ROOT}/src/add-ons/kernel/drivers/input/i2c_elan/ELANReport.cpp"
for file in "${SCRIPT_DIR}"/*.sh "${REPO_ROOT}"/config/*.sh; do bash -n "${file}"; done
printf 'Strict driver validation passed.\n'
# end of lint_touchpad_driver_strict.sh
