#!/bin/bash
# Opens RB-Term from its disk image as a person would, and looks at the real window.   tests/mac_app.sh FILE.dmg
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); at=$(mktemp -d)
hdiutil attach "$1" -nobrowse -readonly -mountpoint "$at" >/dev/null
trap 'pkill -x RB-Term 2>/dev/null || true; hdiutil detach "$at" -force >/dev/null 2>&1 || true' EXIT
app="$at/RB-Term.app"
codesign --verify --deep --strict "$app"
lipo -info "$app/Contents/MacOS/RB-Term" | grep -q 'x86_64 arm64'
if otool -L "$app/Contents/MacOS/RB-Term" | grep -E '^\s+/(Users|opt|usr/local)'; then echo "FAIL it needs something from the computer it was built on"; exit 1; fi
"$app/Contents/MacOS/RB-Term" --version
"$app/Contents/MacOS/RB-Term" --list-profiles

cat > /tmp/find-window.swift <<'SWIFT'
import AppKit
for w in CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID) as! [[String: Any]]
where w[kCGWindowOwnerName as String] as? String == "RB-Term" {
    let b = w[kCGWindowBounds as String] as! [String: Any]
    if (b["Width"] as! Double) > 300 && (b["Height"] as! Double) > 150 { print(w[kCGWindowNumber as String]!); exit(0) }
}
exit(1)
SWIFT
swiftc -o /tmp/find-window /tmp/find-window.swift
look() { # file, then what to open it with
  local file=$1 id=; shift
  open -n "$app" --args "$@"
  for _ in $(seq 1 30); do id=$(/tmp/find-window) && break; sleep 1; done
  [ -n "$id" ] || { echo "FAIL no window"; screencapture -x no-window.png; return 1; }
  sleep 3; screencapture -x -o -l "$id" "$file"; pkill -x RB-Term; sleep 1
}
look rb-term-mac-rose.png --theme rose --size 900x520 -- bash "$here/demo.sh"
look rb-term-mac-dawn.png --theme dawn --size 900x520 -- bash "$here/demo.sh"
look rb-term-mac-dropdown.png --theme rose --dropdown -- bash "$here/demo.sh"
echo "ok   three real windows"
