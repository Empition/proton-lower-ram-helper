#!/bin/bash
# wine.sh /path/to/wine64 : the library with a real Wine. A Windows program compares every byte it sees in memory with the file.
# shellcheck disable=SC2034,SC2016
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
W=$1
T=$(mktemp -d /tmp/plr-test.XXXXXX)
bad=0
finish() {     # Wine's server ends a few seconds after the last program and still writes its registry then
  for _ in 1 2 3 4 5 6; do sleep 1; rm -rf "${T:?}/" 2>/dev/null && return; done
  echo "Left behind: $T"
}
trap finish EXIT
C=$T/pfx/.winemem
P=LD_PRELOAD=$here/lib/x86_64-linux-gnu/libwinemem.so
L=WINEMEM_LOG=1
x86_64-w64-mingw32-gcc -shared -O1 -Wl,--dynamicbase -o "$T/big64.dll" "$here/tests/big.c" 2>/dev/null
x86_64-w64-mingw32-gcc -O1 -o "$T/c64.exe" "$here/tests/compare.c" 2>/dev/null
x86_64-w64-mingw32-gcc -O1 -o "$T/t64.exe" "$here/tests/t.c" 2>/dev/null
cd "$T"
w() { env -i HOME="$T" PATH=/usr/bin:/bin WINEPREFIX="$T/pfx" WINEDEBUG=-all WINEDLLOVERRIDES=mscoree,mshtml= "$@" 2>&1 || true; }
t() { if eval "$2"; then echo "  ok    $1"; else echo "  WRONG $1"; echo "        $o"; bad=1; fi; }
empty() { rm -rf "${T:?}/pfx/.winemem"; }
w "$W" wineboot -i >/dev/null
empty
o=$(w "$P" $L "$W" c64.exe big64.dll);  t "first start: a shared copy is made, every byte is right" '[[ $o == *"shared copy, 60"* && $o == *"WRONG 0 wrong tail 0"* ]]'
o=$(w "$P" $L "$W" c64.exe big64.dll);  t "second start: the copy is used" '[[ $o != *"made a"* && $o == *"winemem:"* && $o == *"WRONG 0 wrong tail 0"* ]]'
o=$(w "$P" $L WINEMEM=0 "$W" c64.exe big64.dll);  t "switched off with WINEMEM=0" '[[ $o != *winemem* && $o == *"WRONG 0 "* ]]'
F=$(find "$C" -type f -size +1M | head -1); chmod 600 "$F"; truncate -s 99 "$F"
o=$(w "$P" $L "$W" c64.exe big64.dll);  t "a damaged copy is made again" '[[ $o == *"made a"* && $o == *"WRONG 0 "* ]]'
empty; mkdir "$C"; chmod 500 "$C"
o=$(w "$P" $L "$W" c64.exe big64.dll); chmod 700 "$C";  t "no write access: works without it" '[[ $o == *"WRONG 0 "* ]]'
empty
for i in 1 2 3 4; do w "$P" $L "$W" c64.exe big64.dll > "m$i" & done; wait
o=$(cat m1 m2 m3 m4);  t "four at once: all right" '[ "$(grep -c "WRONG 0 wrong tail 0" <<<"$o")" = 4 ]'
mkdir -p ac/Game/bin ac/Game/EasyAntiCheat; cp big64.dll c64.exe ac/Game/bin/; empty
o=$(cd ac/Game/bin; w "$P" $L "$W" c64.exe big64.dll);  t "game with anti-cheat: stays out" '[[ $o == *"doing nothing"* && $o == *"WRONG 0 "* && $o != *"made a"* ]]'
cp c64.exe RDR2.exe; empty
o=$(w "$P" $L "$W" RDR2.exe big64.dll);  t "RDR2.exe: stays out" '[[ $o != *"winemem:"* && $o == *"WRONG 0 "* ]]'
o=$(w "$P" $L "WINEMEM_SKIP=x.exe;C64.exe" "$W" c64.exe big64.dll);  t "own list of programs to leave alone" '[[ $o != *"winemem:"* && $o == *"WRONG 0 "* ]]'
o=$(w "$P" $L "$W" c64.exe big64.dll); touch -d "40 days ago" "$C/1-2-3-old"; cp big64.dll big2.dll
o=$(w "$P" $L "$W" c64.exe big2.dll);  t "copies that nobody used for 30 days are deleted" '[ ! -e "$C/1-2-3-old" ]'
printf x | dd of=big2.dll bs=1 seek=9000000 conv=notrunc status=none
o=$(w "$P" $L "$W" c64.exe big2.dll);  t "changed program file: new copy" '[[ $o == *"made a"* && $o == *"WRONG 0 "* ]]'
o=$(w "$P" $L "$W" t64.exe big64.dll 0);  t "1 TB reservation, and a changed page stays private" '[[ $o == *"reserve=1TB ok=1 own copy on write=1"* ]]'
private() {     # largest private memory of three processes, MB
  for i in 1 2 3; do w "$1" "$W" t64.exe big64.dll 12 >/dev/null & done; sleep 8
  for p in $(pgrep -f 't64\.exe big64'); do awk '/^Private_Dirty/{d=$2}END{print int(d/1024)}' "/proc/$p/smaps_rollup" 2>/dev/null || true; done | sort -n | tail -1; wait
}
a=$(private A=1); b=$(private "$P")
o="private memory of one process: without $a MB, with $b MB";  t "$o" '[ "${a:-0}" -gt 60 ] && [ "${b:-999}" -lt $((a / 3)) ]'
exit $bad
