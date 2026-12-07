#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Sync Apple Developer signing & notarization credentials from a local .env file
# into this repository's GitHub Actions Secrets via `gh secret set`.
# Secret values are piped directly to `gh` and NEVER echoed to stdout/stderr.
#
# Usage:
#   ./scripts/sync_github_secrets.sh /path/to/.env
#   ./scripts/sync_github_secrets.sh ../.env
set -euo pipefail

ENV_FILE="${1:-.env}"
if [[ ! -f "${ENV_FILE}" ]]; then
    echo "[ERROR] Environment file not found: ${ENV_FILE}" >&2
    exit 1
fi

if ! command -v gh >/dev/null 2>&1; then
    echo "[ERROR] GitHub CLI (gh) is not installed." >&2
    exit 1
fi

set -a
# shellcheck source=/dev/null
source "${ENV_FILE}"
set +a

require_var() {
    local name="$1"
    if [[ -z "${!name:-}" ]]; then
        echo "[ERROR] Missing required variable '${name}' in ${ENV_FILE}" >&2
        exit 1
    fi
}

require_var "APPLE_DEVELOPER_ID"
require_var "APPLE_TEAM_ID"
require_var "APPLE_ID"
require_var "APPLE_APP_SPECIFIC_PASSWORD"
require_var "APPLE_CERTIFICATE_PASSWORD"

if [[ -n "${APPLE_CERTIFICATE_PATH:-}" ]]; then
    if [[ ! -f "${APPLE_CERTIFICATE_PATH}" ]]; then
        echo "[ERROR] Certificate file not found at APPLE_CERTIFICATE_PATH" >&2
        exit 1
    fi
    base64 -i "${APPLE_CERTIFICATE_PATH}" | tr -d '\r\n' | gh secret set APPLE_CERTIFICATE_BASE64
elif [[ -n "${APPLE_CERTIFICATE_BASE64:-}" ]]; then
    printf '%s' "${APPLE_CERTIFICATE_BASE64}" | gh secret set APPLE_CERTIFICATE_BASE64
else
    echo "[ERROR] Set APPLE_CERTIFICATE_PATH or APPLE_CERTIFICATE_BASE64 in ${ENV_FILE}" >&2
    exit 1
fi

printf '%s' "${APPLE_CERTIFICATE_PASSWORD}" | gh secret set APPLE_CERTIFICATE_PASSWORD
printf '%s' "${APPLE_DEVELOPER_ID}"         | gh secret set APPLE_DEVELOPER_ID
printf '%s' "${APPLE_ID}"                   | gh secret set APPLE_ID
printf '%s' "${APPLE_APP_SPECIFIC_PASSWORD}" | gh secret set APPLE_APP_SPECIFIC_PASSWORD
printf '%s' "${APPLE_TEAM_ID}"              | gh secret set APPLE_TEAM_ID

# Optional Windows PFX signing secrets if present in the same .env
if [[ -n "${WINDOWS_CERT_PFX_PATH:-}" && -f "${WINDOWS_CERT_PFX_PATH}" && -n "${WINDOWS_CERT_PASSWORD:-}" ]]; then
    base64 -i "${WINDOWS_CERT_PFX_PATH}" | tr -d '\r\n' | gh secret set WINDOWS_CERT_PFX_BASE64
    printf '%s' "${WINDOWS_CERT_PASSWORD}" | gh secret set WINDOWS_CERT_PASSWORD
fi

echo "=== Synced signing secrets to GitHub Actions ==="
gh secret list
