#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."
app="native/build/tests/ActivationTest.app"
mkdir -p "$app/Contents/MacOS"
plutil -convert xml1 -o "$app/Contents/Info.plist" - <<'JSON'
{
  "CFBundleExecutable": "ActivationTest",
  "CFBundleIdentifier": "io.github.xsharov.bb-pets.activation-test",
  "CFBundlePackageType": "APPL",
  "CFBundleURLTypes": [{ "CFBundleURLSchemes": ["bb-pets-test"], "CFBundleTypeRole": "Viewer" }]
}
JSON

exe="$app/Contents/MacOS/ActivationTest"
xcrun clang++ -std=c++20 -fobjc-arc -framework AppKit -I native/src tests/mac-activation.mm -o "$exe"
"$exe"
"$exe" --link
