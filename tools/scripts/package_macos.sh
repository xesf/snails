#!/bin/sh
# Wraps the macOS binary and the content packs into Snails.app and zips it.
#   tools/scripts/package_macos.sh BINARY CONTENT_DIR VERSION OUT_ZIP
# The app is ad-hoc signed (no developer identity): on first launch, macOS asks the user to allow it.
set -e
BIN=$1; CONTENT=$2; VERSION=$3; OUT=$4
[ -f "$BIN" ] && [ -d "$CONTENT" ] && [ -n "$VERSION" ] && [ -n "$OUT" ] || { sed -n 2,4p "$0"; exit 1; }
APP=$(mktemp -d)/Snails.app
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources/content"
cp "$BIN" "$APP/Contents/MacOS/snails"
cp "$CONTENT"/*.spk "$APP/Contents/Resources/content/"
cat > "$APP/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleExecutable</key><string>snails</string>
  <key>CFBundleIdentifier</key><string>com.snails.game</string>
  <key>CFBundleName</key><string>Snails</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleShortVersionString</key><string>$VERSION</string>
  <key>CFBundleVersion</key><string>$VERSION</string>
  <key>LSApplicationCategoryType</key><string>public.app-category.puzzle-games</string>
  <key>LSMinimumSystemVersion</key><string>11.0</string>
  <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST
codesign --force --deep --sign - "$APP"
mkdir -p "$(dirname "$OUT")"
rm -f "$OUT"
ditto -c -k --keepParent "$APP" "$OUT"
echo "wrote $OUT"
