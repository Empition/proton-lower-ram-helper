#!/bin/sh
# builds the 64 and 32 bit library
set -e
cd "$(dirname "$0")"
# shellcheck disable=SC2086
F="-std=gnu11 -O2 -Wall -Wextra -U_FORTIFY_SOURCE -fPIC -shared -fvisibility=hidden -Wl,-z,relro,-z,now"
mkdir -p lib/x86_64-linux-gnu lib/i386-linux-gnu
gcc -m64 $F -o lib/x86_64-linux-gnu/libwinemem.so src/winemem.c
gcc -m32 $F -o lib/i386-linux-gnu/libwinemem.so src/winemem.c
