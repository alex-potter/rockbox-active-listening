#!/bin/sh
# Add the Active Listening plugin to a Rockbox source tree (safe to re-run).
#   scripts/add-to-tree.sh /path/to/rockbox
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
tree=${1:?usage: add-to-tree.sh ROCKBOX_SOURCE_DIR}
plugins=$tree/apps/plugins
test -f "$plugins/SOURCES" || { echo "$tree is not a Rockbox source tree" >&2; exit 1; }
cmp -s "$here/plugin/active_listening.c" "$plugins/active_listening.c" ||
    cp "$here/plugin/active_listening.c" "$plugins/active_listening.c"
grep -q '^active_listening,' "$plugins/CATEGORIES" ||
    echo 'active_listening,apps' >> "$plugins/CATEGORIES"
grep -q 'active_listening\.c' "$plugins/SOURCES" ||
    printf '\n#if CONFIG_KEYPAD == EROSQ_PAD\nactive_listening.c\n#endif\n' >> "$plugins/SOURCES"
