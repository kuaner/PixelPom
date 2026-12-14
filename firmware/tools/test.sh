#!/bin/sh
# Host tests only. The PP1 adapter replaces the clock and board peripherals.
set -eu

usage() {
    cat <<'EOF'
Usage: tools/test.sh [--web]

Run the C11 and Node tests with a local ESP-IDF checkout, nm, a host C
compiler supporting ASan/UBSan, Node >=20.19, and Chrome for image tests.
Install the web dependencies once with (cd web && npm ci).
Override CC, IDF_PATH or CHROME_PATH to select local tools.

--web  Also test the built website and portable HTML. Prepare both first
       with (cd web && npm run portable).
EOF
}

if [ "$#" -gt 1 ]; then usage >&2; exit 2; fi
case "${1:-}" in
    '') web=false ;;
    --web) web=true ;;
    -h|--help) usage; exit 0 ;;
    *) usage >&2; exit 2 ;;
esac

cd "$(dirname "$0")/.."
CC=${CC:-cc}
for tool in "$CC" nm node; do
    command -v "$tool" >/dev/null || { echo "Missing host tool: $tool" >&2; exit 1; }
done

# PlatformIO may store 5.2.1 under either name when multiple IDFs coexist.
if [ -z "${IDF_PATH:-}" ]; then
    packages=${PLATFORMIO_PACKAGES_DIR:-${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/packages}
    IDF_PATH=$packages/framework-espidf@3.50201.240515
    if [ ! -d "$IDF_PATH" ]; then IDF_PATH=$packages/framework-espidf; fi
fi
export CC IDF_PATH
if [ ! -f "$IDF_PATH/components/json/cJSON/cJSON.c" ] ||
   [ ! -f "$IDF_PATH/components/mbedtls/mbedtls/library/base64.c" ]; then
    echo 'Set IDF_PATH to an ESP-IDF checkout including the cJSON and Mbed TLS sources.' >&2
    exit 1
fi
if [ ! -f web/node_modules/playwright-core/index.mjs ]; then
    echo 'Install the browser test dependencies with (cd web && npm ci).' >&2
    exit 1
fi

build=$(mktemp -d "${TMPDIR:-/tmp}/pixelpom-test.XXXXXXXX")
trap 'rm -r "$build"' 0
trap 'exit 1' HUP INT TERM

run_native_test() {
    name=$1
    shift
    "$CC" -std=c11 -O1 -Wall -Wextra -Werror -Isrc \
        -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer \
        "tests/test_$name.c" src/clock_engine.c "$@" -lm -o "$build/$name"
    "$build/$name"
}

run_native_test clock_engine src/chime.c
run_native_test desk src/desk.c
node --test tests/test_*.mjs

if [ "$web" = true ]; then
    (cd web && npm test)
    node tests/portable.mjs
fi
