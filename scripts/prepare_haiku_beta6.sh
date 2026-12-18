#!/usr/bin/env bash
# Project: Haiku Terra Touchpad Port
# File: prepare_haiku_beta6.sh
# Purpose: copy the maintained overlay into the pinned Haiku source tree.
# Responsibilities: preflight every target and refuse conflicting local edits.
# This does not compile, install packages or touch a running system.
set -euo pipefail
SCRIPT_DIR="$(cd -- "$(dirname -- "$0")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
source "${REPO_ROOT}/config/haiku_revision.sh"
HAIKU_TOP="${HAIKU_TOP:-${REPO_ROOT}/third_party/upstream/haiku-beta6}"
bash "${SCRIPT_DIR}/clone_haiku_sources.sh"
bash "${SCRIPT_DIR}/generate_patch.sh" --check
command -v sha256sum >/dev/null
MANIFEST="${HAIKU_TOP}/.terra-touchpad-overlay.sha256"
cd "${REPO_ROOT}"
mapfile -d '' -t FILES < <(git ls-files -z --cached --others --exclude-standard -- src headers | LC_ALL=C sort -zu)
for file in "${FILES[@]}"; do
	if [[ -e "${HAIKU_TOP}/${file}" ]]; then
		cmp -s "${file}" "${HAIKU_TOP}/${file}" && continue
		# Refresh our own previous copy, but never discard a downstream edit.
		installed="$(cd "${HAIKU_TOP}"; sha256sum "${file}")"
		if [[ -f "${MANIFEST}" ]] && grep -Fxq -- "${installed}" "${MANIFEST}"; then
			continue
		fi
		if ! git -C "${HAIKU_TOP}" cat-file -e "${HAIKU_REVISION}:${file}" 2>/dev/null \
			|| ! git -C "${HAIKU_TOP}" diff --quiet HEAD -- "${file}"; then
			printf 'Conflicting local changes: %s\n' "${HAIKU_TOP}/${file}" >&2
			exit 1
		fi
	elif ! git -C "${HAIKU_TOP}" diff --quiet HEAD -- "${file}" \
		|| { [[ -f "${MANIFEST}" ]] && grep -Fq -- "  ${file}" "${MANIFEST}"; }; then
		printf 'Locally deleted overlay target: %s\n' "${HAIKU_TOP}/${file}" >&2
		exit 1
	fi
done
for file in "${FILES[@]}"; do
	mkdir -p "${HAIKU_TOP}/$(dirname "${file}")"
	cp -- "${file}" "${HAIKU_TOP}/${file}"
done
sha256sum "${FILES[@]}" > "${MANIFEST}"
printf 'Beta 6 source overlay prepared.\n'
# end of prepare_haiku_beta6.sh
