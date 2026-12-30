#!/usr/bin/env bash
# Download a release of the PCC cross-compiler for Panos, check it, and unpack it into tools/pcc, where
# tools/pcc-cc looks for it.
#
#     tools/fetch-pcc.sh [VERSION [PLATFORM]]      (default 0.12.1, for this machine)
#
# PLATFORM is one of the release's cross compilers: macos-universal, linux-x86_64 or linux-aarch64. The archive
# is checked against the release's SHA256SUMS.
set -euo pipefail

version=${1:-0.12.1}
if [ $# -ge 2 ]; then
    platform=$2
else
    case "$(uname -s)-$(uname -m)" in
        Darwin-*) platform=macos-universal ;;
        Linux-x86_64) platform=linux-x86_64 ;;
        Linux-aarch64 | Linux-arm64) platform=linux-aarch64 ;;
        *) echo "fetch-pcc: no PCC release for $(uname -s) $(uname -m)" >&2; exit 2 ;;
    esac
fi
project_dirpath=$(cd "$(dirname "$0")/.." && pwd)
downloads_dirpath=$project_dirpath/build/downloads
archive_filename=panos-pcc-$version-cross-$platform.tar.gz
url=https://github.com/rob-smallshire/panos-pcc-ns32k/releases/download/v$version

mkdir -p "$downloads_dirpath" "$project_dirpath/tools/pcc"
cd "$downloads_dirpath"
curl -fsSL -o "$archive_filename" "$url/$archive_filename"
curl -fsSL -o SHA256SUMS "$url/SHA256SUMS"
if command -v sha256sum > /dev/null; then
    grep " $archive_filename\$" SHA256SUMS | sha256sum -c -
else
    grep " $archive_filename\$" SHA256SUMS | shasum -a 256 -c -
fi
tar -xzf "$archive_filename" -C "$project_dirpath/tools/pcc"
"$project_dirpath/tools/pcc/panos-pcc-$version-cross-$platform/bin/panos-pcc" --version
