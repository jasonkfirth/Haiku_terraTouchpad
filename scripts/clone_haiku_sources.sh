#!/usr/bin/env bash
# Project: Haiku Terra Touchpad Port
# File: clone_haiku_sources.sh
# Purpose: obtain the exact Beta 6 source used by the maintained overlay.
# Responsibilities: pin revision and preserve existing source checkouts.
# This does not install compilers, modify existing checkouts or deploy drivers.
set -euo pipefail
SCRIPT_DIR="$(cd -- "$(dirname -- "$0")" && pwd)"
REPO_ROOT="$(cd -- "${SCRIPT_DIR}/.." && pwd)"
source "${REPO_ROOT}/config/haiku_revision.sh"
HAIKU_TOP="${HAIKU_TOP:-${REPO_ROOT}/third_party/upstream/haiku-beta6}"
command -v git >/dev/null
if [[ ! -e "${HAIKU_TOP}" ]]; then
	git clone --filter=blob:none --no-checkout --single-branch --branch "${HAIKU_BRANCH}" \
		"${HAIKU_REMOTE_URL:-https://github.com/haiku/haiku.git}" "${HAIKU_TOP}"
	git -C "${HAIKU_TOP}" -c core.autocrlf=false checkout --detach "${HAIKU_REVISION}"
fi
[[ -d "${HAIKU_TOP}/.git" || -f "${HAIKU_TOP}/.git" ]] || {
	printf 'Expected a Haiku Git checkout: %s\n' "${HAIKU_TOP}" >&2; exit 1;
}
[[ "$(git -C "${HAIKU_TOP}" rev-parse HEAD)" == "${HAIKU_REVISION}" ]] || {
	printf 'Existing checkout is not the pinned Beta 6 revision: %s\n' "${HAIKU_TOP}" >&2
	exit 1
}
printf 'Haiku Beta 6 source: %s (%s)\n' "${HAIKU_TOP}" "${HAIKU_REVISION}"
# end of clone_haiku_sources.sh
