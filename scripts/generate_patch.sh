#!/usr/bin/env bash
# Project: Haiku Terra Touchpad Port
# File: generate_patch.sh
# Purpose: produce the distribution patch from maintained source, against Beta 6.
# Responsibilities: preserve upstream licensing and check for a stale patch.
# This does not change the Haiku checkout or install the overlay.
set -euo pipefail
SCRIPT_DIR="$(cd -- "$(dirname -- "$0")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
source "${REPO_ROOT}/config/haiku_revision.sh"
HAIKU_TOP="${HAIKU_TOP:-${REPO_ROOT}/third_party/upstream/haiku-beta6}"
[[ "${1:-}" == "" || "${1:-}" == --check ]] || { printf 'Usage: %s [--check]\n' "$0" >&2; exit 1; }
[[ "$(git -C "${HAIKU_TOP}" rev-parse HEAD)" == "${HAIKU_REVISION}" ]]
TEMP="$(mktemp -d "${TMPDIR:-/tmp}/terra-patch.XXXXXXXX")"
trap 'rm -rf -- "${TEMP}"' EXIT
mkdir "${TEMP}/old" "${TEMP}/new"
cd "${REPO_ROOT}"
while IFS= read -r -d '' file; do
	mkdir -p "${TEMP}/old/$(dirname "${file}")" "${TEMP}/new/$(dirname "${file}")"
	if git -C "${HAIKU_TOP}" cat-file -e "${HAIKU_REVISION}:${file}" 2>/dev/null; then
		git -C "${HAIKU_TOP}" show "${HAIKU_REVISION}:${file}" > "${TEMP}/old/${file}"
	fi
	cp -- "${file}" "${TEMP}/new/${file}"
done < <(git ls-files -z --cached --others --exclude-standard -- src headers | LC_ALL=C sort -zu)
result=0
(cd "${TEMP}"; git -c core.autocrlf=false diff --no-index --no-ext-diff old new) > "${TEMP}/raw.patch" || result=$?
[[ "${result}" -le 1 ]] || exit "${result}"
sed -e 's,a/old/,a/,g' -e 's,b/new/,b/,g' -e 's,a/new/,a/,g' \
	"${TEMP}/raw.patch" > "${TEMP}/touchpad.patch"
# Check added source whitespace and applicability against an untouched baseline,
# even when the user's Haiku checkout already contains the overlay.
git -C "${TEMP}/old" apply --check --whitespace=error-all "${TEMP}/touchpad.patch"
PATCH="${REPO_ROOT}/patches/haiku-terra-touchpad.patch"
if [[ "${1:-}" == --check ]]; then
	cmp -- "${TEMP}/touchpad.patch" "${PATCH}" || {
		printf 'Distribution patch is stale; run scripts/generate_patch.sh\n' >&2; exit 1;
	}
else
	cp -- "${TEMP}/touchpad.patch" "${PATCH}"
fi
printf 'Beta 6 distribution patch verified.\n'
# end of generate_patch.sh
