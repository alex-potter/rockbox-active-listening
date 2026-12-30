#!/bin/sh
# Build the plugin for a real Eros Q / K (native port) and zip it for the card.
#   scripts/package.sh ROCKBOX_SOURCE_DIR NAME      -> dist/active-listening-NAME.zip
# The plugin only loads in the Rockbox version it was built from, so use the
# source of the version on the player. Needs mipsel-elf-gcc on the PATH
# (Rockbox's tools/rockboxdev.sh --target=i builds it).
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
tree=$(cd "${1:?usage: package.sh ROCKBOX_SOURCE_DIR NAME}" && pwd)
name=${2:?usage: package.sh ROCKBOX_SOURCE_DIR NAME}
build=$here/.build/device-$name
stage=$build/stage
"$here/scripts/add-to-tree.sh" "$tree"
mkdir -p "$build"
cd "$build"
test -f Makefile || "$tree/tools/configure" --target=erosqnative --type=n
make -j"${JOBS:-4}" "$build/apps/plugins/active_listening.rock"
rm -rf "$stage"
mkdir -p "$stage/.rockbox/rocks/apps" "$stage/.rockbox/fonts" "$here/dist"
cp apps/plugins/active_listening.rock "$stage/.rockbox/rocks/apps/"
cp "$here"/fonts/*.fnt "$here"/fonts/ActiveListening-LICENSE.txt "$stage/.rockbox/fonts/"
rm -f "$here/dist/active-listening-$name.zip"
cd "$stage"
zip -qr "$here/dist/active-listening-$name.zip" .
echo "dist/active-listening-$name.zip"
