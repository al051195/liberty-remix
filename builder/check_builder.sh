#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."

checks=$(mktemp -d)
trap 'rm -rf "$checks"' EXIT

compile_check() {
  local name=$1 source
  local output=${2:-$checks/$name}
  local sources=()
  for source in builder/Sources/*.swift; do
    [[ $source == builder/Sources/App.swift ]] || sources+=("$source")
  done
  xcrun swiftc -warnings-as-errors -swift-version 5 -parse-as-library \
    "${sources[@]}" "builder/Checks/$name.swift" -o "$output"
}

case "${1:-}" in
  "")
    compile_check GameInputCheck
    compile_check RadioRestorationCheck
    "$checks/GameInputCheck"
    "$checks/RadioRestorationCheck"
    ;;
  game)
    shift
    if [[ $# == 0 ]]; then
      compile_check GameInputCheck
      "$checks/GameInputCheck"
    else
      app="$checks/GameInputCheck.app"
      mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
      cp builder/Info.plist "$app/Contents/Info.plist"
      builder/bundle_7zz.sh "$app/Contents/Resources"
      compile_check GameInputCheck "$app/Contents/MacOS/Builder"
      "$app/Contents/MacOS/Builder" "$@"
    fi
    ;;
  radio)
    shift
    compile_check RadioRestorationCheck
    "$checks/RadioRestorationCheck" "$@"
    ;;
  *)
    echo "Usage: builder/check_builder.sh [game PATCH_8 [GAME_FOLDER] | radio DATA1_DAT RESTORATION_RPF]" >&2
    exit 2
    ;;
esac
