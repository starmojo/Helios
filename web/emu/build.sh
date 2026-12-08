#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Chronos in the browser: firmware/src/chronos.c against a fake FM-1 (web/emu/fm1_web.c), compiled to WebAssembly.
#   web/emu/build.sh            ->  build/emu/{index.html, worklet.js, chronos.wasm}
#   python3 -m http.server -d build/emu 8790     (then http://localhost:8790/)
# The compiler is Zig's clang: python3 -m venv .venv-zig && .venv-zig/bin/pip install ziglang (Windows:
# .venv-zig/Scripts); ZIG names another command. (After Meldream's web/emu/build.sh.)
set -e
cd "$(dirname "$0")/../.."
if [ -z "$ZIG" ]; then
    if [ -x .venv-zig/bin/python ]; then ZIG=".venv-zig/bin/python -m ziglang"
    elif [ -x .venv-zig/Scripts/python.exe ]; then ZIG=".venv-zig/Scripts/python.exe -m ziglang"
    else ZIG=zig; fi
fi
mkdir -p build/emu
# (DINGHY_HOST: platform.c takes tests/host.c, which takes web/emu/fm1_web.c with DINGHY_WEB; platform.c stays Dinghy's)
# shellcheck disable=SC2086
$ZIG cc -target wasm32-freestanding -O2 -nostdlib -fno-builtin -Wall -Wno-unused-function \
    -DDINGHY_HOST -DDINGHY_WEB "-DAPP_VER=\"${APP_VER:-web}\"" -Ifirmware/hal -Ifirmware/src -Ifirmware/gen \
    -Wl,--no-entry -Wl,--export-dynamic -Wl,-z,stack-size=1048576 -Wl,--initial-memory=33554432 \
    -o build/emu/chronos.wasm firmware/src/chronos.c
cp web/emu/index.html web/emu/worklet.js build/emu/
echo "emu: build/emu ($(wc -c < build/emu/chronos.wasm | tr -d ' ') B wasm)"
