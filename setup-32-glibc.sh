#!/bin/sh
# Set up a local 32-bit x86 glibc sysroot and sanitizer runtime under .toolchains/.
# Downloads i686 RPMs with dnf and extracts them without root. No host files change.
set -eu

ROOT=$(CDPATH= cd "$(dirname "$0")" && pwd)
TCROOT="$ROOT/.toolchains"
SYS="$TCROOT/i686-glibc-sysroot"
RPMS="$TCROOT/rpms32"
WRAPPER="$TCROOT/i686-glibc-gcc"
PKGS="glibc glibc-devel libgcc libstdc++ libasan libubsan libatomic"

if [ ! -f "$SYS/usr/include/gnu/stubs-32.h" ] || \
   [ ! -f "$SYS/usr/include/linux/errno.h" ] || \
   [ ! -e "$SYS/usr/lib/libasan.so.8" ]; then
    for tool in dnf rpm2cpio cpio; do
        command -v "$tool" >/dev/null 2>&1 || {
            echo "setup-32-glibc: need $tool to download and extract i686 RPMs" >&2
            exit 1
        }
    done
    mkdir -p "$RPMS" "$SYS"
    dnf download --destdir "$RPMS" --arch i686 $PKGS
    # glibc headers include <linux/...> and <asm/...>; kernel-headers is x86_64.
    dnf download --destdir "$RPMS" --arch x86_64 kernel-headers
    for r in "$RPMS"/*.rpm; do
        rpm2cpio "$r" | (cd "$SYS" && cpio -idmu --quiet)
    done
fi

# Fedora uses merged /usr: /lib points to usr/lib. Match that layout so
# glibc linker scripts resolve /lib/... inside the sysroot.
if [ -d "$SYS/lib" ] && [ ! -L "$SYS/lib" ]; then
    for f in "$SYS"/lib/* "$SYS"/lib/.[!.]*; do
        if [ -e "$f" ] || [ -L "$f" ]; then
            mv -f "$f" "$SYS/usr/lib/"
        fi
    done
    rmdir "$SYS/lib"
    ln -s usr/lib "$SYS/lib"
fi

# Unversioned linker names for libraries that GCC links with -l<name>.
for pair in \
    libasan.so:libasan.so.8 \
    libubsan.so:libubsan.so.1 \
    libatomic.so:libatomic.so.1 \
    libgcc_s.so:libgcc_s.so.1 \
    libstdc++.so:libstdc++.so.6; do
    name=${pair%%:*}
    target=${pair#*:}
    [ -e "$SYS/usr/lib/$target" ] || {
        echo "setup-32-glibc: missing $SYS/usr/lib/$target" >&2
        exit 1
    }
    ln -sf "$target" "$SYS/usr/lib/$name"
done

cat > "$WRAPPER" <<'EOF'
#!/bin/sh
ROOT=$(CDPATH= cd "$(dirname "$0")" && pwd)
SYS="$ROOT/i686-glibc-sysroot"
CC=${CU_HOST_CC:-gcc}
COMMON="-m32 --sysroot=$SYS -B$SYS/usr/lib -L$SYS/usr/lib"
for arg in "$@"; do
    case "$arg" in
        -c|-S|-E|-M|-MM|-fsyntax-only)
            exec "$CC" $COMMON "$@" ;;
    esac
done
case " $* " in
    *" -shared "*|*" -r "*)
        exec "$CC" $COMMON -Wl,--sysroot="$SYS" "$@" ;;
    *)
        exec "$CC" $COMMON -Wl,--sysroot="$SYS" -Wl,--disable-new-dtags \
            -Wl,--dynamic-linker="$SYS/lib/ld-linux.so.2" \
            -Wl,-rpath="$SYS/lib" "$@" ;;
esac
EOF
chmod +x "$WRAPPER"

TMP=${TMPDIR:-/tmp}/ufo-cu-tc32glibc.$$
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
    echo "setup-32-glibc: failed to compile probe" >&2
    exit 1
fi
if ! "$TMP/probe" >"$TMP/probe.out" 2>&1; then
    echo "setup-32-glibc: this host cannot run 32-bit glibc binaries" >&2
    exit 1
fi
if ! grep -q 'ptr=4' "$TMP/probe.out"; then
    cat "$TMP/probe.out" >&2
    echo "setup-32-glibc: compiler did not produce a 32-bit binary" >&2
    exit 1
fi

cat > "$TMP/asan.c" <<'EOF'
#include <stdlib.h>
int main(void) { char * volatile p = malloc(4); p[4] = 1; free(p); return 0; }
EOF
if ! "$WRAPPER" -std=c17 -O1 -g -fsanitize=address \
        "$TMP/asan.c" -o "$TMP/asan" >"$TMP/asan.log" 2>&1; then
    cat "$TMP/asan.log" >&2
    echo "setup-32-glibc: failed to link 32-bit sanitizer probe" >&2
    exit 1
fi
out=$("$TMP/asan" 2>&1 || true)
case "$out" in
    *AddressSanitizer*) ;;
    *)
        printf '%s\n' "$out" >&2
        echo "setup-32-glibc: 32-bit AddressSanitizer did not report the probe" >&2
        exit 1
        ;;
esac

cat > "$TMP/ubsan.c" <<'EOF'
#include <stdio.h>
int main(void) { volatile int x = 2147483647; x += 1; printf("%d\n", x); return 0; }
EOF
if ! "$WRAPPER" -std=c17 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined \
        "$TMP/ubsan.c" -o "$TMP/ubsan" >"$TMP/ubsan.log" 2>&1; then
    cat "$TMP/ubsan.log" >&2
    echo "setup-32-glibc: failed to link 32-bit UBSan probe" >&2
    exit 1
fi
out=$("$TMP/ubsan" 2>&1 || true)
case "$out" in
    *"runtime error"*) ;;
    *)
        printf '%s\n' "$out" >&2
        echo "setup-32-glibc: 32-bit UndefinedBehaviorSanitizer did not report the probe" >&2
        exit 1
        ;;
esac

echo "setup-32-glibc: ready: $WRAPPER"
cat "$TMP/probe.out"
echo "setup-32-glibc: 32-bit ASan and UBSan probes passed"
