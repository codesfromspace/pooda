#!/bin/sh
# web/puda.js: the core as WebAssembly, in base64, with what runs it (web/box.js).  sh web/build.sh
set -e
cd "$(dirname "$0")/.."
clang --target=wasm32 -O3 -ffreestanding -fno-builtin -nostdinc -isystem "$(clang -print-resource-dir)/include" -nostdlib -std=gnu99 -Wno-everything \
  -DPLAT_HOST -Ibase/include -Wl,--no-entry -Wl,-z,stack-size=65536 -o build/puda.wasm web/wasm.c
{ printf '// built by web/build.sh from app/core: do not edit\nconst PUDA_WASM = "'; base64 -w0 build/puda.wasm; printf '";\n'; cat web/box.js; } > web/puda.js
python3 web/onefile.py
ls -l build/puda.wasm web/puda.js web/puda.html
