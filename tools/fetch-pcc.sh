#!/bin/sh
# Download a release of the PCC cross-compiler for Panos, check it, and unpack it into tools/pcc.
#
#     tools/fetch-pcc.sh [VERSION]      (default 0.5.0; macOS only for now)
set -eu
version=${1:-0.5.0}
project_dirpath=$(cd "$(dirname "$0")/.." && pwd)
downloads_dirpath=$project_dirpath/build/downloads
archive_filename=panos-pcc-$version-cross-macos-universal.tar.gz
mkdir -p "$downloads_dirpath" "$project_dirpath/tools/pcc"
cd "$downloads_dirpath"
rm -f SHA256SUMS
gh release download "v$version" -R rob-smallshire/panos-pcc-ns32k -p "$archive_filename" -p SHA256SUMS --clobber
shasum -a 256 -c SHA256SUMS --ignore-missing
tar -xzf "$archive_filename" -C "$project_dirpath/tools/pcc"
"$project_dirpath/tools/pcc/panos-pcc-$version-cross-macos-universal/bin/panos-pcc" --version
