#!/bin/bash
# Bundle the official 7-Zip executable and license for the macOS Builder.
set -euo pipefail

if [[ $# != 1 ]]; then
  echo "Usage: builder/bundle_7zz.sh RESOURCES_DIRECTORY" >&2
  exit 2
fi
resources=$1
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT

version=26.06
archive="7z${version//./}-mac.tar.xz"
digest=b6f17920b4240940461dac8ef4009891881ac44d2a5ead625ede2ec8472185dd
if [[ -n "${BUILDER_7ZZ_ARCHIVE:-}" ]]; then
  cp "$BUILDER_7ZZ_ARCHIVE" "$scratch/$archive"
elif [[ "${BUILDER_OFFLINE:-0}" == 1 ]]; then
  echo "Set BUILDER_7ZZ_ARCHIVE to the local $archive for offline packaging." >&2
  exit 2
else
  /usr/bin/curl -fsSL --retry 2 -o "$scratch/$archive" \
    "https://github.com/ip7z/7zip/releases/download/$version/$archive"
fi
(
  cd "$scratch"
  printf '%s  %s\n' "$digest" "$archive" | /usr/bin/shasum -a 256 -c -
  /usr/bin/tar -xJf "$archive" 7zz License.txt
)
/usr/bin/install -m 0755 "$scratch/7zz" "$resources/7zz"
/usr/bin/install -m 0644 "$scratch/License.txt" "$resources/7zz-License.txt"
