#!/usr/bin/env bash

#
#     Project: Haiku Terra Touchpad Port
#     ----------------------------------
#
#     File: create_haiku_touchpad_hpkg.sh
#
#     Purpose:
#
#         Create a distributable Haiku package for the Asus C202S/C202SA
#         Terra touchpad driver work.
#
#     Responsibilities:
#
#         - optionally build the touchpad driver artifacts
#         - stage the add-ons in Haiku package layout
#         - write package metadata without local machine details
#         - invoke Haiku's `package` tool to create an hpkg file
#
#     This file intentionally does NOT contain:
#
#         - remote deployment credentials
#         - machine-specific network addresses
#         - unrelated embedded controller keyboard packaging
#

set -euo pipefail
IFS=$'\n\t'


# --------------------------------------------------------------------------- #
# Configuration                                                               #
# --------------------------------------------------------------------------- #

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
source "${REPO_ROOT}/config/haiku_revision.sh"

PACKAGE_NAME="${PACKAGE_NAME:-haiku_terra_touchpad}"
PACKAGE_VERSION="${PACKAGE_VERSION:-0.2.3-1}"
PACKAGE_ARCH="${PACKAGE_ARCH:-x86_64}"
ARTIFACT_DIR="${ARTIFACT_DIR:-${REPO_ROOT}/out/haiku-touchpad-driver}"
DIST_DIR="${DIST_DIR:-${REPO_ROOT}/dist}"
STAGING_DIR="${STAGING_DIR:-}"
PACKAGE_FILE="${PACKAGE_FILE:-${DIST_DIR}/${PACKAGE_NAME}-${PACKAGE_VERSION}-${PACKAGE_ARCH}.hpkg}"

DO_BUILD=1


# --------------------------------------------------------------------------- #
# Logging                                                                     #
# --------------------------------------------------------------------------- #

log()
{
	printf '[package-touchpad] %s\n' "$*"
}


die()
{
	printf '[package-touchpad] error: %s\n' "$*" >&2
	exit 1
}


# --------------------------------------------------------------------------- #
# Argument parsing                                                            #
# --------------------------------------------------------------------------- #

usage()
{
	cat <<'EOF'
Usage:
  scripts/create_haiku_touchpad_hpkg.sh [--skip-build]

Options:
  --skip-build
      Use existing files from ARTIFACT_DIR instead of invoking the build script.

Environment:
  PACKAGE_NAME, PACKAGE_VERSION, PACKAGE_ARCH, ARTIFACT_DIR, DIST_DIR,
  STAGING_DIR, PACKAGE_FILE
EOF
}


parse_arguments()
{
	while [[ $# -gt 0 ]]; do
		case "$1" in
			--skip-build)
				DO_BUILD=0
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
# Package staging                                                             #
# --------------------------------------------------------------------------- #

require_tool()
{
	local tool="$1"

	if ! command -v "${tool}" >/dev/null 2>&1; then
		die "missing required tool: ${tool}"
	fi
}


require_artifact()
{
	local artifact="$1"

	if [[ ! -f "${artifact}" ]]; then
		die "missing build artifact: ${artifact}"
	fi
}


stage_file()
{
	local source="$1"
	local target="$2"

	require_artifact "${source}"
	mkdir -p "$(dirname -- "${target}")"
	cp -f -- "${source}" "${target}"
	chmod 0755 "${target}"
}


write_package_info()
{
	cat > "${STAGING_DIR}/.PackageInfo" <<EOF
name			${PACKAGE_NAME}
version			${PACKAGE_VERSION}
architecture		${PACKAGE_ARCH}
summary			"ELAN I2C touchpad support for the Asus C202S/C202SA Terra Chromebook"
description		"Installs the Haiku add-ons needed for the Asus C202S/C202SA Terra ELAN I2C touchpad. The package contains the Intel PCH I2C bus add-on, the ELAN I2C input driver, and the input-server mouse add-on with Terra clickpad and gesture fixes."
packager		"Haiku Terra Touchpad Port"
vendor			"Haiku Terra Touchpad Port"
licenses {
	"MIT"
}
copyrights {
	"Copyright 2026 Haiku Terra Touchpad Port contributors"
}
provides {
	${PACKAGE_NAME} = ${PACKAGE_VERSION}
}
requires {
	haiku >= r1~beta6 base
}
freshens {
	haiku
}
EOF
}


stage_package()
{
	if [[ -z "${STAGING_DIR}" ]]; then
		mkdir -p "${REPO_ROOT}/out/hpkg-staging"
		STAGING_DIR="$(mktemp -d "${REPO_ROOT}/out/hpkg-staging/terra.XXXXXXXX")"
	else
		[[ ! -e "${STAGING_DIR}" ]] || die "staging directory already exists"
		mkdir -p "${STAGING_DIR}"
	fi

	stage_file \
		"${ARTIFACT_DIR}/pch_i2c" \
		"${STAGING_DIR}/add-ons/kernel/busses/i2c/pch_i2c"

	stage_file \
		"${ARTIFACT_DIR}/i2c_elan" \
		"${STAGING_DIR}/add-ons/kernel/drivers/input/i2c_elan"

	stage_file \
		"${ARTIFACT_DIR}/mouse" \
		"${STAGING_DIR}/add-ons/input_server/devices/mouse"

	write_package_info
	mkdir -p "${STAGING_DIR}/documentation/packages/${PACKAGE_NAME}"
	cp -- "${REPO_ROOT}/LICENSE" "${ARTIFACT_DIR}/HAIKU_REVISION" \
		"${ARTIFACT_DIR}/PATCH_SHA256" \
		"${ARTIFACT_DIR}/SHA256SUMS" "${STAGING_DIR}/documentation/packages/${PACKAGE_NAME}/"
}


create_package()
{
	require_tool package
	mkdir -p "${DIST_DIR}"
	[[ ! -e "${PACKAGE_FILE}" ]] || die "package file already exists"
	package create -C "${STAGING_DIR}" "${PACKAGE_FILE}"
	log "Package: ${PACKAGE_FILE}"
}


# --------------------------------------------------------------------------- #
# Main                                                                        #
# --------------------------------------------------------------------------- #

main()
{
	parse_arguments "$@"
	require_tool package
	require_tool sha256sum
	[[ "${PACKAGE_ARCH}" == x86_64 ]] || die "only Beta 6 x86_64 is supported"
	[[ "${PACKAGE_NAME}" =~ ^[a-z0-9_]+$ ]] || die "invalid package name"
	[[ "${PACKAGE_VERSION}" =~ ^[a-zA-Z0-9.~+_-]+$ ]] || die "invalid package version"
	[[ ! -e "${PACKAGE_FILE}" ]] || die "package file already exists"

	if [[ "${DO_BUILD}" -eq 1 ]]; then
		bash "${SCRIPT_DIR}/build_haiku_touchpad_driver.sh"
	fi
	require_artifact "${ARTIFACT_DIR}/HAIKU_REVISION"
	require_artifact "${ARTIFACT_DIR}/PATCH_SHA256"
	require_artifact "${ARTIFACT_DIR}/SHA256SUMS"
	[[ "$(< "${ARTIFACT_DIR}/HAIKU_REVISION")" == "${HAIKU_REVISION}" ]] \
		|| die "artifacts were not built against the pinned Beta 6 source"
	local patch_hash
	patch_hash="$(sha256sum "${REPO_ROOT}/patches/haiku-terra-touchpad.patch" | cut -d ' ' -f 1)"
	[[ "$(< "${ARTIFACT_DIR}/PATCH_SHA256")" == "${patch_hash}" ]] \
		|| die "artifacts do not match the current source patch"
	(cd "${ARTIFACT_DIR}"; sha256sum -c SHA256SUMS)
	bash "${SCRIPT_DIR}/generate_patch.sh" --check

	stage_package
	create_package
}


main "$@"

# end of create_haiku_touchpad_hpkg.sh
