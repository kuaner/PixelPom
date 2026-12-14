#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
if [ -x /opt/homebrew/opt/llvm/bin/clang ]; then PATH="/opt/homebrew/opt/llvm/bin:$PATH"; fi
clang --target=wasm32 -Oz -nostdlib -ffreestanding -fno-builtin -Wall -Werror -Itools/wasm -Isrc \
  tools/wasm/preview.c src/clock_engine.c src/desk.c \
  -Wl,--no-entry,--export-memory,--strip-all,--export=start,--export=timers,--export=alarm,--export=tap,--export=show,--export=status,--export=draw \
  -o web/public/clock.wasm
