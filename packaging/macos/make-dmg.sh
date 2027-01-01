#!/bin/bash
# Turns a built RB-Term.app into a disk image with Qt inside.   packaging/macos/make-dmg.sh BUILD_FOLDER OUTPUT.dmg
# Needs Qt's macdeployqt on the PATH.
set -euo pipefail
top=$(cd "$(dirname "$0")/../.." && pwd); build=$1; out=$2
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
mkdir "$work/disk"
ditto "$build/RB-Term.app" "$work/disk/RB-Term.app"
app="$work/disk/RB-Term.app"
macdeployqt "$app" -always-overwrite
cp "$top/LICENSE" "$app/Contents/Resources/LICENSE.txt"
cp "$top/third_party/libvterm/LICENSE" "$app/Contents/Resources/libvterm-LICENSE.txt"
codesign --force --deep --sign - "$app"   # signed for this Mac only: there's no paid Apple certificate
codesign --verify --deep --strict "$app"
ln -s /Applications "$work/disk/Applications"
mkdir -p "$(dirname "$out")"
for try in 1 2 3; do
  hdiutil create -volname RB-Term -srcfolder "$work/disk" -ov -format UDZO "$out" && exit 0
  sleep 5
done
exit 1
