#!/bin/sh
# Bygger motorn (wasm) och webbsidan: ./build.sh  ->  ../index.html
# Kräver clang med wasm32-wasi (apt: clang lld wasi-libc libclang-rt-dev-wasm32) och python3.
set -e
cd "$(dirname "$0")"
python3 gen_data.py >/dev/null
clang++ --target=wasm32-wasi --sysroot=/usr -O2 -std=c++17 -fno-exceptions -fno-rtti -nostdlib++ -mexec-model=reactor \
  -Wl,--no-entry -Wl,--strip-all -o chipstation.wasm voice.cpp station.cpp wasm.cpp
python3 - <<'P'
import base64
t = open('template.html').read()
w = base64.b64encode(open('chipstation.wasm', 'rb').read()).decode()
open('../index.html', 'w').write(t.replace('%%WASM%%', w))
P
rm -f data.h chipstation.wasm
echo klart
