#!/bin/sh
# The instrument's own tests, on this computer: no hardware, no simulator.
set -e
cd "$(dirname "$0")/.."
mkdir -p build
CC="${CC:-cc}"
F="-Ibase/include -std=gnu99 -Wall -Wextra -ffp-contract=off"
$CC -O2 $F -o build/snd tests/sound_test.c app/core/sound.c -lm
node tests/compare.js build/snd
$CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift -fno-sanitize-recover=undefined $F -o build/snda tests/sound_test.c app/core/sound.c -lm
build/snda 0 120 build/x.f32 100 100 0
build/snda 3 30 build/x.f32 100 100
$CC -O1 -g -Wno-misleading-indentation -fsanitize=address,undefined -fno-sanitize=shift -fno-sanitize-recover=undefined $F -o build/hand tests/hand_test.c app/core/sound.c -lm
build/hand quick
$CC -O2 $F -Wno-misleading-indentation -o build/hand tests/hand_test.c app/core/sound.c -lm
build/hand
$CC -O1 -g -fsanitize=address,undefined -fno-sanitize=shift -fno-sanitize-recover=undefined $F -o build/hold tests/hold_test.c app/core/sound.c -lm
build/hold
$CC -O1 $F -o build/words tests/words_test.c -lm
build/words
rm -f build/x.f32
