#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
FIXTURES_DIR="${1:-}"
TEST_BINARY="${2:-${REPO_ROOT}/build/amll_parser_test}"
UPSTREAM_REPO="${UPSTREAM_REPO:-https://github.com/amll-dev/applemusic-like-lyrics.git}"
UPSTREAM_COMMIT="${UPSTREAM_COMMIT:-0349d693}"

if [[ ! -x "${TEST_BINARY}" ]]; then
    echo "Test binary not found or not executable: ${TEST_BINARY}" >&2
    exit 1
fi

TEMP_DIR=""
cleanup() {
    if [[ -n "${TEMP_DIR}" && -d "${TEMP_DIR}" ]]; then
        rm -rf "${TEMP_DIR}"
    fi
}
trap cleanup EXIT

if [[ -z "${FIXTURES_DIR}" ]]; then
    TEMP_DIR="$(mktemp -d)"
    git clone --filter=blob:none --no-checkout "${UPSTREAM_REPO}" "${TEMP_DIR}"
    git -C "${TEMP_DIR}" sparse-checkout init --cone
    git -C "${TEMP_DIR}" sparse-checkout set packages/ttml/tests/fixtures
    git -C "${TEMP_DIR}" checkout "${UPSTREAM_COMMIT}"
    FIXTURES_DIR="${TEMP_DIR}/packages/ttml/tests/fixtures"
fi

echo "Running upstream fixture verification against: ${FIXTURES_DIR}"
"${TEST_BINARY}" --upstream-fixtures "${FIXTURES_DIR}"
