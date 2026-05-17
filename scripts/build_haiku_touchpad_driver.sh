#!/usr/bin/env bash

#
#     Project: Haiku Terra Touchpad Port
#     ----------------------------------
#
#     File: build_haiku_touchpad_driver.sh
#
#     Purpose:
#
#         Build the Haiku add-ons needed for the Asus C202S/C202SA Terra
#         touchpad path.
#
#     Responsibilities:
#
#         - optionally run Haiku's configure step for cross-tools
#         - locate a usable jam binary
#         - invoke jam for the `pch_i2c`, `i2c_elan`, and input `mouse` targets
#         - copy the linked add-ons to a touchpad artifact directory
#
#     This file intentionally does NOT contain:
#
#         - unrelated input driver staging
#         - package installation
#         - runtime driver deployment onto a Haiku system
#

set -euo pipefail
IFS=$'\n\t'


# --------------------------------------------------------------------------- #
# Configuration                                                               #
# --------------------------------------------------------------------------- #

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"

HAIKU_TOP="${HAIKU_TOP:-${REPO_ROOT}/third_party/upstream/haiku}"
BUILDTOOLS_TOP="${BUILDTOOLS_TOP:-${REPO_ROOT}/third_party/upstream/buildtools}"
TARGET_ARCH="${TARGET_ARCH:-x86_64}"
ARTIFACT_DIR="${ARTIFACT_DIR:-${REPO_ROOT}/out/haiku-touchpad-driver}"

DO_CONFIGURE=0


# --------------------------------------------------------------------------- #
# Logging                                                                     #
# --------------------------------------------------------------------------- #

log()
{
	printf '[build-touchpad] %s\n' "$*"
}


die()
{
	printf '[build-touchpad] error: %s\n' "$*" >&2
	exit 1
}


# --------------------------------------------------------------------------- #
# Utility helpers                                                             #
# --------------------------------------------------------------------------- #

check_zstd_dependency()
{
	if [[ "${HAIKU_DISABLE_ZSTD:-}" == "1" ]]; then
		return 0
	fi

	if [[ -f /usr/include/zstd.h ]] || [[ -f /usr/local/include/zstd.h ]]; then
		return 0
	fi

	if command -v pkg-config >/dev/null 2>&1 && pkg-config --exists --silence-errors libzstd; then
		return 0
	fi

	if command -v dpkg-query >/dev/null 2>&1 && \
		dpkg-query -W -f='${Status}\n' libzstd-dev 2>/dev/null | \
		grep -q 'install ok installed'; then
		return 0
	fi

	die "Missing zstd development package (libzstd-dev).
Install it first:
  sudo apt-get update && sudo apt-get install -y libzstd-dev
or for Haiku hosts:
  pkgman install -y devel:libzstd"
}


clean_source_root_build_leftovers()
{
	local found
	local leftover

	found=0
	while IFS= read -r -d '' leftover; do
		if [[ "${found}" -eq 0 ]]; then
			log "Removing stale source-root Haiku build leftovers"
			found=1
		fi

		rm -f -- "${leftover}"
	done < <(
		find "${HAIKU_TOP}" -maxdepth 1 -type f \
			\( -name 'pch_i2c' -o -name 'i2c_elan' \) \
			-print0
	)
}


copy_kernel_addon_artifact()
{
	local target="$1"
	local generated_subdir="$2"
	local artifact_name="$3"
	local candidate
	local addon_path
	local generated_addon_path

	generated_addon_path="${HAIKU_TOP}/generated/objects/haiku/${TARGET_ARCH}/release"
	generated_addon_path="${generated_addon_path}/${generated_subdir}/${target}"

	addon_path=""
	for candidate in \
		"${HAIKU_TOP}/${target}" \
		"${generated_addon_path}"; do
		if [[ -f "${candidate}" ]]; then
			addon_path="${candidate}"
			break
		fi
	done

	if [[ ! -f "${addon_path}" ]]; then
		die "${target} was not produced at a known Haiku build path"
	fi

	mkdir -p "${ARTIFACT_DIR}"
	cp -f "${addon_path}" "${ARTIFACT_DIR}/${artifact_name}"
	chmod 0755 "${ARTIFACT_DIR}/${artifact_name}"
	log "Addon artifact: ${ARTIFACT_DIR}/${artifact_name}"
}


# --------------------------------------------------------------------------- #
# Argument parsing                                                            #
# --------------------------------------------------------------------------- #

usage()
{
	cat <<'EOF'
Usage:
  scripts/build_haiku_touchpad_driver.sh [--configure]

Options:
  --configure
      Run Haiku's configure script for the selected target architecture before
      invoking jam.

Environment:
  HAIKU_TOP, BUILDTOOLS_TOP, TARGET_ARCH, ARTIFACT_DIR
EOF
}


parse_arguments()
{
	while [[ $# -gt 0 ]]; do
		case "$1" in
			--configure)
				DO_CONFIGURE=1
				;;
			--help|-h)
				usage
				exit 0
				;;
			*)
				die "unknown argument: $1"
				;;
		esac
		shift
	done
}


# --------------------------------------------------------------------------- #
# Haiku build helpers                                                         #
# --------------------------------------------------------------------------- #

find_jam()
{
	if command -v jam >/dev/null 2>&1; then
		command -v jam
		return 0
	fi

	local candidate
	candidate="$(
		find "${BUILDTOOLS_TOP}/jam" "${HAIKU_TOP}" \
			-type f \( -name 'jam' -o -name 'jam.exe' -o -name 'jam0' -o -name 'jam0.exe' \) \
			2>/dev/null | head -n 1 || true
	)"

	if [[ -n "${candidate}" ]]; then
		printf '%s\n' "${candidate}"
		return 0
	fi

	return 1
}


configure_haiku_tree()
{
	if [[ ! -x "${HAIKU_TOP}/configure" ]]; then
		die "missing Haiku configure script: ${HAIKU_TOP}/configure"
	fi

	if [[ ! -d "${BUILDTOOLS_TOP}" ]]; then
		die "missing buildtools tree: ${BUILDTOOLS_TOP}"
	fi

	log "Running Haiku configure for ${TARGET_ARCH}"
	(
		cd "${HAIKU_TOP}"
		./configure --cross-tools-source "${BUILDTOOLS_TOP}" --build-cross-tools "${TARGET_ARCH}"
	)
}


# --------------------------------------------------------------------------- #
# Main                                                                        #
# --------------------------------------------------------------------------- #

main()
{
	parse_arguments "$@"

	if [[ ! -d "${HAIKU_TOP}" ]]; then
		die "Haiku source tree not found: ${HAIKU_TOP}"
	fi

	if [[ "${DO_CONFIGURE}" -eq 1 ]]; then
		configure_haiku_tree
	fi

	local jam_binary
	jam_binary="$(find_jam)" || die "could not locate a jam binary"

	check_zstd_dependency
	clean_source_root_build_leftovers

	log "Building pch_i2c, i2c_elan, and input mouse with ${jam_binary}"
	export PATH="${HAIKU_TOP}:${HAIKU_TOP}/generated/objects/linux/${TARGET_ARCH}/common/tools/rc:${HAIKU_TOP}/generated/objects/linux/${TARGET_ARCH}/common/tools:${PATH}"
	(
		cd "${HAIKU_TOP}"
		[[ -x "${jam_binary}" ]] || die "jam binary is not executable: ${jam_binary}"
		"${jam_binary}" -q -sDONT_USE_BEOS_RULES=1 \
			pch_i2c i2c_elan '<input>mouse'
	)

	copy_kernel_addon_artifact \
		"pch_i2c" \
		"add-ons/kernel/busses/i2c/pch" \
		"pch_i2c"

	copy_kernel_addon_artifact \
		"i2c_elan" \
		"add-ons/kernel/drivers/input/i2c_elan" \
		"i2c_elan"

	copy_kernel_addon_artifact \
		"mouse" \
		"add-ons/input_server/devices/mouse" \
		"mouse"
}


main "$@"

# end of build_haiku_touchpad_driver.sh
