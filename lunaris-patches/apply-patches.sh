#!/usr/bin/env bash
set -euo pipefail

# Apply Xiaomi 15T Pro (klimt) Lunaris AOSP 16.2 ROM-side patches & localization files.
# Run from the root of your Lunaris AOSP source tree:
#   bash device/xiaomi/klimt/lunaris-patches/apply-patches.sh

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROM_ROOT="$(cd "${SCRIPT_DIR}/../../../.." && pwd)"

echo "==> ROM root: ${ROM_ROOT}"

apply_patch() {
    local repo_rel="$1"
    local patch_file="$2"
    local repo_dir="${ROM_ROOT}/${repo_rel}"

    if [ ! -d "${repo_dir}" ]; then
        echo "[SKIP] Missing repo: ${repo_rel}"
        return 0
    fi

    if git -C "${repo_dir}" apply --reverse --check "${patch_file}" 2>/dev/null; then
        echo "[OK]   Already applied: ${repo_rel}"
    else
        echo "[APPLY] ${repo_rel} <- $(basename "${patch_file}")"
        git -C "${repo_dir}" apply --whitespace=nowarn "${patch_file}"
    fi
}

apply_patch "build/soong"            "${SCRIPT_DIR}/build_soong.patch"
apply_patch "frameworks/av"          "${SCRIPT_DIR}/frameworks_av.patch"
apply_patch "frameworks/base"        "${SCRIPT_DIR}/frameworks_base.patch"
apply_patch "frameworks/native"      "${SCRIPT_DIR}/frameworks_native.patch"
apply_patch "packages/apps/Settings" "${SCRIPT_DIR}/packages_apps_Settings.patch"

if [ -d "${SCRIPT_DIR}/files" ]; then
    echo "[COPY] Installing extra localization & device card files..."
    cp -a "${SCRIPT_DIR}/files/." "${ROM_ROOT}/"
fi

echo "==> Done! All klimt Lunaris patches are applied."
