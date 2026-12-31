#!/bin/sh
# Build the plugin for a real player and zip it for the card.
#   scripts/package.sh ROCKBOX_SOURCE_DIR VERSION PLAYER...
#       -> dist/active-listening-PLAYER-VERSION.zip
# PLAYER is a name from Rockbox's tools/configure: erosqnative, ipod6g, ipodvideo...
# The plugin only loads in the Rockbox version it was built from, so use the
# source of the version on the player. Needs Rockbox's compiler on the PATH:
# tools/rockboxdev.sh --target=a (iPod, Sansa) or --target=i (Eros Q, FiiO M3K).
set -eu
usage="usage: package.sh ROCKBOX_SOURCE_DIR VERSION PLAYER..."
here=$(cd "$(dirname "$0")/.." && pwd)
tree=$(cd "${1:?$usage}" && pwd)
version=${2:?$usage}
: "${3:?$usage}"
shift 2
"$here/scripts/add-to-tree.sh" "$tree"
for player; do
    build=$here/.build/device-$player-$version
    stage=$build/stage
    zip=$here/dist/active-listening-$player-$version.zip
    mkdir -p "$build"
    cd "$build"
    test -f Makefile || "$tree/tools/configure" --target="$player" --type=n
    make -j"${JOBS:-4}" "$build/apps/plugins/active_listening.rock"
    rm -rf "$stage"
    mkdir -p "$stage/.rockbox/rocks/apps" "$stage/.rockbox/fonts" "$here/dist"
    cp apps/plugins/active_listening.rock "$stage/.rockbox/rocks/apps/"
    cp "$here"/fonts/*.fnt "$here"/fonts/ActiveListening-LICENSE.txt "$stage/.rockbox/fonts/"
    rm -f "$zip"
    cd "$stage"
    zip -qr "$zip" .
    echo "dist/${zip##*/}"
done
