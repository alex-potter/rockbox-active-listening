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
# the colour players with a scroll wheel
guard='#if LCD_DEPTH >= 16 && LCD_WIDTH >= 176 && (CONFIG_KEYPAD == EROSQ_PAD || CONFIG_KEYPAD == IPOD_4G_PAD || CONFIG_KEYPAD == SANSA_FUZE_PAD || CONFIG_KEYPAD == SANSA_E200_PAD || CONFIG_KEYPAD == FIIO_M3K_PAD)'
if ! grep -qF "$guard" "$plugins/SOURCES"; then
    # replaces the entry of an earlier version of this script
    sed -i '/^#if.*CONFIG_KEYPAD == EROSQ_PAD/{N;N;/\nactive_listening\.c\n#endif$/d}' "$plugins/SOURCES"
    printf '\n%s\nactive_listening.c\n#endif\n' "$guard" >> "$plugins/SOURCES"
fi
