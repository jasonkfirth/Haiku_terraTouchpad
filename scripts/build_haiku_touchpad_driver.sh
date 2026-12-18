#!/usr/bin/env bash
# Project: Haiku Terra Touchpad Port
# File: build_haiku_touchpad_driver.sh
# Purpose: build the Beta 6 x86_64 add-ons with Haiku's native Jam rules.
# Responsibilities: source pinning, overlay verification and artifact provenance.
# This does not install packages, change running drivers or build firmware.
set -euo pipefail
SCRIPT_DIR="$(cd -- "$(dirname -- "$0")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
source "${REPO_ROOT}/config/haiku_revision.sh"
HAIKU_TOP="${HAIKU_TOP:-${REPO_ROOT}/third_party/upstream/haiku-beta6}"
BUILD_DIR="${BUILD_DIR:-${HAIKU_TOP}/generated}"
ARTIFACT_DIR="${ARTIFACT_DIR:-${REPO_ROOT}/out/haiku-touchpad-driver}"
TARGET_ARCH="${TARGET_ARCH:-x86_64}"
[[ "${TARGET_ARCH}" == x86_64 ]] || { printf 'This release targets Beta 6 x86_64.\n' >&2; exit 1; }
[[ "${1:-}" == "" || "${1:-}" == --configure ]] || { printf 'Usage: %s [--configure]\n' "$0" >&2; exit 1; }
command -v jam >/dev/null || { printf 'Haiku jam is required.\n' >&2; exit 1; }
[[ ! -e "${ARTIFACT_DIR}" ]] || {
	printf 'Artifact directory exists; choose a new ARTIFACT_DIR: %s\n' "${ARTIFACT_DIR}" >&2
	exit 1
}
bash "${SCRIPT_DIR}/prepare_haiku_beta6.sh"
mkdir -p "${BUILD_DIR}"
if [[ "${1:-}" == --configure ]]; then
	if [[ "$(uname -s)" == Haiku ]]; then
		(cd "${BUILD_DIR}"; bash "${HAIKU_TOP}/configure" --target-arch x86_64)
	elif [[ -n "${CROSS_TOOLS_PREFIX:-}" ]]; then
		(cd "${BUILD_DIR}"; bash "${HAIKU_TOP}/configure" --cross-tools-prefix "${CROSS_TOOLS_PREFIX}")
	else
		printf 'Configure on Haiku, or set CROSS_TOOLS_PREFIX to an existing Haiku toolchain.\n' >&2
		exit 1
	fi
fi
[[ -f "${BUILD_DIR}/build/BuildConfig" ]] || {
	printf 'Missing configured Haiku build: %s (use --configure)\n' "${BUILD_DIR}" >&2; exit 1;
}
(
	cd "${BUILD_DIR}"
	# Jam establishes its own relative HAIKU_TOP from the generated Jamfile.
	# The absolute shell path is for these wrapper scripts only.
	unset HAIKU_TOP
	jam -q -j"${JOBS:-2}" pch_i2c i2c_elan '<input>mouse'
)

# A fresh artifact directory prevents a mixed old/new package after failure.
mkdir -p "${ARTIFACT_DIR}"
OBJECTS="${BUILD_DIR}/objects/haiku/x86_64/release"
for mapping in 'kernel/busses/i2c/pch:pch_i2c' 'kernel/drivers/input/i2c_elan:i2c_elan' 'input_server/devices/mouse:mouse'; do
	subdir="${mapping%:*}"
	name="${mapping#*:}"
	file="${OBJECTS}/add-ons/${subdir}/${name}"
	[[ -f "${file}" ]] || { printf 'Missing Jam output: %s\n' "${file}" >&2; exit 1; }
	cp -- "${file}" "${ARTIFACT_DIR}/${name}"
done
(cd "${ARTIFACT_DIR}"; sha256sum pch_i2c i2c_elan mouse > SHA256SUMS)
printf '%s\n' "${HAIKU_REVISION}" > "${ARTIFACT_DIR}/HAIKU_REVISION"
sha256sum "${REPO_ROOT}/patches/haiku-terra-touchpad.patch" | cut -d ' ' -f 1 > "${ARTIFACT_DIR}/PATCH_SHA256"
printf 'Beta 6 add-ons built: %s\n' "${ARTIFACT_DIR}"
# end of build_haiku_touchpad_driver.sh
