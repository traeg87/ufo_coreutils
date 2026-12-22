#!/bin/sh
# Install a local 32-bit x86 musl cross toolchain under .toolchains/.
# The toolchain is self-contained in this project; no system files change.
set -eu

ROOT=$(CDPATH= cd "$(dirname "$0")" && pwd)
TCROOT="$ROOT/.toolchains"
TC="$TCROOT/i686-linux-musl-cross"
ARCHIVE="$TCROOT/i686-linux-musl-cross.tgz"
URL=${I686_MUSL_URL:-https://musl.cc/i686-linux-musl-cross.tgz}
SHA256=93bd5504d5d0349258c43d7a668b506acbd627d31c0843a96e4b4c47b27a0180
WRAPPER="$TCROOT/i686-musl-gcc"

if [ ! -x "$TC/bin/i686-linux-musl-gcc" ]; then
    mkdir -p "$TCROOT"
    if [ ! -f "$ARCHIVE" ]; then
        if command -v curl >/dev/null 2>&1; then
            curl -fL --retry 3 -o "$ARCHIVE" "$URL"
        elif command -v wget >/dev/null 2>&1; then
            wget -O "$ARCHIVE" "$URL"
        else
            echo "setup-32-toolchain: need curl or wget to download the toolchain" >&2
            exit 1
        fi
    fi
    if command -v sha256sum >/dev/null 2>&1; then
        printf '%s  %s\n' "$SHA256" "$ARCHIVE" | sha256sum -c - >/dev/null || {
            echo "setup-32-toolchain: archive checksum does not match" >&2
            exit 1
        }
    fi
    tar -xzf "$ARCHIVE" -C "$TCROOT"
fi

cat > "$WRAPPER" <<'EOF'
#!/bin/sh
ROOT=$(CDPATH= cd "$(dirname "$0")" && pwd)
TC="$ROOT/i686-linux-musl-cross"
case " $* " in
  *" -shared "*|*" -r "*) exec "$TC/bin/i686-linux-musl-gcc" "$@" ;;
  *) exec "$TC/bin/i686-linux-musl-gcc" -Wl,--dynamic-linker="$TC/i686-linux-musl/lib/libc.so" "$@" ;;
esac
EOF
chmod +x "$WRAPPER"

TMP=${TMPDIR:-/tmp}/ufo-cu-tc32.$$
trap 'rm -rf "$TMP"' EXIT HUP INT TERM
mkdir -p "$TMP"
cat > "$TMP/probe.c" <<'EOF'
#include <stdio.h>
#include <sys/types.h>
#include <time.h>
int main(void)
{
    if (sizeof(void *) != 4) return 1;
    printf("ptr=%zu long=%zu off_t=%zu time_t=%zu\n",
           sizeof(void *), sizeof(long), sizeof(off_t), sizeof(time_t));
    return 0;
}
EOF
if ! "$WRAPPER" -std=c17 "$TMP/probe.c" -o "$TMP/probe" >"$TMP/probe.log" 2>&1; then
    cat "$TMP/probe.log" >&2
    echo "setup-32-toolchain: failed to compile probe" >&2
    exit 1
fi
if ! "$TMP/probe" >"$TMP/probe.out" 2>&1; then
    echo "setup-32-toolchain: this host cannot run 32-bit binaries" >&2
    exit 1
fi
if ! grep -q 'ptr=4' "$TMP/probe.out"; then
    cat "$TMP/probe.out" >&2
    echo "setup-32-toolchain: compiler did not produce a 32-bit binary" >&2
    exit 1
fi
echo "setup-32-toolchain: ready: $WRAPPER"
cat "$TMP/probe.out"
