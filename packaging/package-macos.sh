#!/usr/bin/env bash
# Signed and notarised installer. Needs an Apple Developer account and these variables:
#   APP_ID  "Developer ID Application: ..."    INSTALLER_ID "Developer ID Installer: ..."    NOTARY_PROFILE (xcrun notarytool store-credentials)
set -euo pipefail
: "${APP_ID:?}" "${INSTALLER_ID:?}" "${NOTARY_PROFILE:?}"
cd "$(dirname "$0")/.."
A="build/macos-release/ResonanceHunter_artefacts/Release"; R="build/pkgroot"; V="${VERSION:-1.0.0}"
rm -rf "$R"; mkdir -p "$R/Library/Audio/Plug-Ins/Components" "$R/Library/Audio/Plug-Ins/VST3" "$R/Applications"
ditto "$A/AU/Resonance Hunter.component" "$R/Library/Audio/Plug-Ins/Components/Resonance Hunter.component"
ditto "$A/VST3/Resonance Hunter.vst3" "$R/Library/Audio/Plug-Ins/VST3/Resonance Hunter.vst3"
ditto "$A/Standalone/Resonance Hunter.app" "$R/Applications/Resonance Hunter.app"
ENT="$(mktemp)"; cat > "$ENT" <<'P'
<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict><key>com.apple.security.device.audio-input</key><true/></dict></plist>
P
codesign --force --timestamp --options runtime --sign "$APP_ID" "$R/Library/Audio/Plug-Ins/Components/Resonance Hunter.component" "$R/Library/Audio/Plug-Ins/VST3/Resonance Hunter.vst3"
codesign --force --timestamp --options runtime --entitlements "$ENT" --sign "$APP_ID" "$R/Applications/Resonance Hunter.app"
pkgbuild --root "$R" --identifier com.resonancehunter.plugin.pkg --version "$V" --install-location / --sign "$INSTALLER_ID" "build/ResonanceHunter-$V.pkg"
xcrun notarytool submit "build/ResonanceHunter-$V.pkg" --keychain-profile "$NOTARY_PROFILE" --wait
xcrun stapler staple "build/ResonanceHunter-$V.pkg"
