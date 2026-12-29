#!/usr/bin/env bash
# Saturn 16 - Copyright (C) 2026 freethinker AG
# SPDX-License-Identifier: AGPL-3.0-or-later
# Sign, notarise and staple the macOS release bundles, then rebuild the zip.
#
#   tools/release/macos_sign_notarize.sh <stage dir> <zip path>
#
# <stage dir> holds "Saturn 16.vst3", "Saturn 16.component" and "Saturn 16.app".
# Environment (GitHub secrets):
#   MACOS_CERT_P12       base64 of the Developer ID Application certificate (.p12)
#   MACOS_CERT_PASSWORD  the .p12 password
#   MACOS_TEAM_ID        10-character Apple team ID
#   ASC_KEY_P8           base64 of the App Store Connect team API key (.p8, Developer access)
#   ASC_KEY_ID           its Key ID
#   ASC_ISSUER_ID        its Issuer ID
set -euo pipefail

STAGE="$1"
ZIP="$2"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="${RUNNER_TEMP:-/tmp}/saturn16-sign"
KC="$WORK/signing.keychain-db"
rm -rf "$WORK" && mkdir -p "$WORK"

for v in MACOS_CERT_P12 MACOS_CERT_PASSWORD MACOS_TEAM_ID ASC_KEY_P8 ASC_KEY_ID ASC_ISSUER_ID; do
  [ -n "${!v:-}" ] || { echo "error: $v is not set"; exit 1; }
done

# Pasted secrets often end in a newline or space: strip it from the short values.
trim() { printf '%s' "$1" | tr -d '[:space:]'; }
MACOS_TEAM_ID="$(trim "$MACOS_TEAM_ID")"
ASC_KEY_ID="$(trim "$ASC_KEY_ID")"
ASC_ISSUER_ID="$(trim "$ASC_ISSUER_ID")"
[ "${#MACOS_TEAM_ID}" -eq 10 ] || echo "warning: MACOS_TEAM_ID has ${#MACOS_TEAM_ID} characters; a team ID has 10"

cleanup() {
  security delete-keychain "$KC" 2>/dev/null || true
  rm -rf "$WORK"
}
trap cleanup EXIT

# --- temporary keychain with the Developer ID certificate --------------------------------------
KC_PW="$(openssl rand -base64 24)"
printf '%s' "$MACOS_CERT_P12" | base64 --decode > "$WORK/cert.p12"
security create-keychain -p "$KC_PW" "$KC"
security set-keychain-settings -lut 3600 "$KC"
security unlock-keychain -p "$KC_PW" "$KC"
security import "$WORK/cert.p12" -k "$KC" -P "$MACOS_CERT_PASSWORD" -T /usr/bin/codesign > /dev/null
security set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$KC_PW" "$KC" > /dev/null
# shellcheck disable=SC2046
security list-keychains -d user -s "$KC" $(security list-keychains -d user | tr -d '"')
rm -f "$WORK/cert.p12"

# Apple's Developer ID intermediate certificates, so the identity validates on a fresh runner.
for ca in DeveloperIDG2CA DeveloperIDCA; do
  if curl -fsSL "https://www.apple.com/certificateauthority/$ca.cer" -o "$WORK/$ca.cer"; then
    security import "$WORK/$ca.cer" -k "$KC" > /dev/null 2>&1 || true
  fi
done

echo "Identities in the certificate (all, then valid for code signing):"
security find-identity -p codesigning "$KC" || true
IDENTITY="$(security find-identity -v -p codesigning "$KC" \
  | grep "Developer ID Application" | grep "($MACOS_TEAM_ID)" | head -1 | awk '{print $2}' || true)"
if [ -z "$IDENTITY" ]; then
  echo "error: no valid 'Developer ID Application: ... ($MACOS_TEAM_ID)' identity."
  echo "Check that MACOS_CERT_P12 is a Developer ID Application certificate exported WITH its"
  echo "private key, and that MACOS_TEAM_ID matches the team ID in brackets in its name."
  exit 1
fi
echo "Signing with $(security find-identity -v -p codesigning "$KC" | grep "$IDENTITY" | cut -d'"' -f2)"

# --- sign (hardened runtime, secure timestamp) -------------------------------------------------
sign() {
  codesign --force --options runtime --timestamp --sign "$IDENTITY" "$@"
}
sign "$STAGE/Saturn 16.vst3"
sign "$STAGE/Saturn 16.component"
sign --entitlements "$HERE/standalone.entitlements" "$STAGE/Saturn 16.app"
for b in "$STAGE/Saturn 16.vst3" "$STAGE/Saturn 16.component" "$STAGE/Saturn 16.app"; do
  codesign --verify --strict --verbose=2 "$b"
done

# --- notarise ----------------------------------------------------------------------------------
printf '%s' "$ASC_KEY_P8" | base64 --decode > "$WORK/AuthKey.p8"
NOTARY=(--key "$WORK/AuthKey.p8" --key-id "$ASC_KEY_ID" --issuer "$ASC_ISSUER_ID")

rm -f "$ZIP"
ditto -c -k --keepParent "$STAGE" "$WORK/submit.zip"
echo "Submitting to the Apple notary service..."
xcrun notarytool submit "$WORK/submit.zip" "${NOTARY[@]}" --wait --timeout 30m \
  --output-format json > "$WORK/notary.json" || true
cat "$WORK/notary.json"; echo
STATUS="$(plutil -extract status raw -o - "$WORK/notary.json" 2>/dev/null || echo unknown)"
ID="$(plutil -extract id raw -o - "$WORK/notary.json" 2>/dev/null || echo)"
if [ "$STATUS" != "Accepted" ]; then
  echo "error: notarisation status: $STATUS"
  [ -n "$ID" ] && xcrun notarytool log "$ID" "${NOTARY[@]}" || true
  exit 1
fi

# --- staple the tickets to each bundle and rebuild the zip -------------------------------------
for b in "$STAGE/Saturn 16.vst3" "$STAGE/Saturn 16.component" "$STAGE/Saturn 16.app"; do
  xcrun stapler staple "$b"
  xcrun stapler validate "$b"
done
spctl --assess --type execute --verbose=2 "$STAGE/Saturn 16.app"
ditto -c -k --keepParent "$STAGE" "$ZIP"
echo "Signed and notarised: $ZIP"
