#!/bin/bash
# All tests of the project. Ends with an error if one fails. The Wine part needs wine64 and mingw-w64; without them it is left out.
set -euo pipefail
cd "$(dirname "$0")/.."
if grep -rnE '@(NAME|NAMEBIG|SLUG|LINE)@' --exclude-dir=.git --exclude=run.sh .; then echo "Fill these in first."; exit 1; fi
python3 tests/command.py
# Install it once like a stranger, then remove it
old=$HOME; HOME=$(mktemp -d); export HOME; unset XDG_DATA_HOME
./install.sh && ./install.sh && "$HOME/.local/bin/proton-lower-ram-helper" list && ./install.sh --remove
[ -z "$(find "$HOME" ! -type d)" ] || { echo "Something was left behind:"; find "$HOME" ! -type d; exit 1; }
export HOME=$old
W=$(command -v wine64 || ls /usr/lib/wine/wine64 2>/dev/null || true)
if [ -n "$W" ] && command -v x86_64-w64-mingw32-gcc >/dev/null; then tests/wine.sh "$W"; else echo "NOT TESTED HERE: the part with Wine"; [ -z "${CI:-}" ]; fi
echo "all tests passed"
