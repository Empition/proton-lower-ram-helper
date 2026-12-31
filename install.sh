#!/bin/bash
# Installs, updates or removes Proton Lower RAM Helper for your user only. No administrator rights.
#   ./install.sh            install or update
#   ./install.sh --build    build the two small libraries yourself first (needs gcc with 32 bit support)
#   ./install.sh --remove   switch it off everywhere in Lutris, then remove it
set -euo pipefail
FROM="$(cd "$(dirname "$0")" && pwd)"
PLACE="${XDG_DATA_HOME:-${HOME:?}/.local/share}/proton-lower-ram-helper"
COMMAND="${HOME:?}/.local/bin/proton-lower-ram-helper"
if [ "${1:-}" = --remove ]; then
  if [ -x "$PLACE/proton-lower-ram-helper" ]; then
    "$PLACE/proton-lower-ram-helper" off all
    "$PLACE/proton-lower-ram-helper" clean
  fi
  if [ -L "$COMMAND" ]; then rm -f "${COMMAND:?}"; fi
  rm -f "${PLACE:?}/proton-lower-ram-helper" "${PLACE:?}/lib/x86_64-linux-gnu/libwinemem.so" "${PLACE:?}/lib/i386-linux-gnu/libwinemem.so"
  rm -f "${PLACE:?}/lib/libwinemem.so" "${PLACE:?}/lib64" "${PLACE:?}/lib32"
  rmdir "${PLACE:?}/lib/x86_64-linux-gnu" "${PLACE:?}/lib/i386-linux-gnu" "${PLACE:?}/lib" "${PLACE:?}" 2>/dev/null || true
  if [ -d "$PLACE/backups" ]; then echo "Your old Lutris settings are still in $PLACE/backups"; fi
  echo "Removed. In Steam and Heroic, please take it out of the launch options yourself."
  exit 0
fi
[ "$(uname -m)" = x86_64 ] || { echo "Only for PCs with a 64 bit Intel or AMD processor (x86_64)." >&2; exit 1; }
if [ -e "$COMMAND" ] && [ ! -L "$COMMAND" ]; then echo "There is already another file at $COMMAND. Nothing was changed." >&2; exit 1; fi
if [ "${1:-}" = --build ]; then "$FROM/build.sh"; fi
mkdir -p "$PLACE" "$(dirname "$COMMAND")"
for a in x86_64-linux-gnu i386-linux-gnu; do
  mkdir -p "$PLACE/lib/$a"
  # a new file, then a swap: programs that run now keep the old one
  install -m 755 "$FROM/lib/$a/libwinemem.so" "$PLACE/lib/$a/new"
  mv -f "$PLACE/lib/$a/new" "$PLACE/lib/$a/libwinemem.so"
done
# The system fills in $LIB: Debian and Ubuntu lib/x86_64-linux-gnu, Fedora lib64 and lib, Arch lib and lib32
ln -sfn lib/x86_64-linux-gnu "$PLACE/lib64"
ln -sfn lib/i386-linux-gnu "$PLACE/lib32"
plain=i386-linux-gnu
if [ "$(od -An -tu1 -j4 -N1 /usr/lib/libc.so.6 2>/dev/null | tr -d ' ')" = 2 ]; then plain=x86_64-linux-gnu; fi     # Arch: "lib" is 64 bit
ln -sfn "$plain/libwinemem.so" "$PLACE/lib/libwinemem.so"
install -m 755 "$FROM/proton-lower-ram-helper" "$PLACE/new"
mv -f "$PLACE/new" "$PLACE/proton-lower-ram-helper"
ln -sfn "$PLACE/proton-lower-ram-helper" "$COMMAND"
echo "Installed: $("$COMMAND" --version)"
case ":$PATH:" in *":$HOME/.local/bin:"*) ;; *) echo "Sign out and in again, so that the command is found.";; esac
echo 'Next: proton-lower-ram-helper list      then: proton-lower-ram-helper on "Epic Games Store"'
