#!/bin/sh
# Установка MONOSCRIPT на Linux.
#
#   curl -fsSL https://raw.githubusercontent.com/MONOPTICAL/MONOSCRIPT/main/scripts/install.sh | sh
#
# Настройки через переменные окружения (с curl | sh аргументы передаются так: | sh -s -- --uninstall):
#   MONOSCRIPT_VERSION=0.3.0           версия, по умолчанию последний релиз
#   MONOSCRIPT_INSTALL=/usr/local      префикс, по умолчанию ~/.local (для /usr/local нужен sudo)
#   MONOSCRIPT_BASE_URL=...            зеркало релизов, по умолчанию GitHub
#
# Ставит ровно то же, что cmake --install: $PREFIX/bin/ms и $PREFIX/lib/monoscript.
# Ничего другого в префиксе не трогает, поэтому ~/.local и /usr/local безопасны.
# Релиз: monoscript-linux-x86_64.tar.gz (внутри bin/ и lib/) и рядом .sha256

set -eu

PREFIX="${MONOSCRIPT_INSTALL:-$HOME/.local}"
BASE_URL="${MONOSCRIPT_BASE_URL:-https://github.com/MONOPTICAL/MONOSCRIPT/releases}"
VERSION="${MONOSCRIPT_VERSION:-}"
ASSET="monoscript-linux-x86_64.tar.gz"

say() { printf '%s\n' "$*"; }
fail() { printf 'error: %s\n' "$*" >&2; exit 1; }

uninstall() {
    rm -f "$PREFIX/bin/ms"
    rm -rf "$PREFIX/lib/monoscript"
    say "MONOSCRIPT removed from $PREFIX"
}

case "${1:-}" in
    --uninstall) uninstall; exit 0 ;;
    "") ;;
    *) fail "unknown option $1 (the only option is --uninstall)" ;;
esac

[ "$(uname -s)" = "Linux" ] || fail "this script is for Linux, on Windows use install.ps1"
case "$(uname -m)" in
    x86_64|amd64) ;;
    *) fail "unsupported architecture $(uname -m), only x86_64 is supported for now" ;;
esac

if command -v curl >/dev/null 2>&1; then
    download() { curl -fsSL -o "$2" "$1"; }
elif command -v wget >/dev/null 2>&1; then
    download() { wget -q -O "$2" "$1"; }
else
    fail "curl or wget is required"
fi

if command -v sha256sum >/dev/null 2>&1; then
    hash_of() { sha256sum "$1" | cut -d' ' -f1; }
elif command -v shasum >/dev/null 2>&1; then
    hash_of() { shasum -a 256 "$1" | cut -d' ' -f1; }
else
    fail "sha256sum is required to verify the download"
fi

if [ -n "$VERSION" ]; then
    tag="v${VERSION#v}"
    url="$BASE_URL/download/$tag/$ASSET"
else
    tag="latest"
    url="$BASE_URL/latest/download/$ASSET"
fi

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT INT TERM

say "Downloading MONOSCRIPT ($tag)..."
download "$url" "$tmp/$ASSET" || fail "could not download $url"
download "$url.sha256" "$tmp/$ASSET.sha256" || fail "could not download $url.sha256"

expected="$(cut -d' ' -f1 < "$tmp/$ASSET.sha256" | tr 'A-F' 'a-f')"
actual="$(hash_of "$tmp/$ASSET")"
[ "$expected" = "$actual" ] || fail "checksum mismatch for $ASSET (expected $expected, got $actual)"

mkdir "$tmp/unpacked"
tar --no-same-owner -xzf "$tmp/$ASSET" -C "$tmp/unpacked"
[ -x "$tmp/unpacked/bin/ms" ] || fail "$ASSET has no bin/ms"
[ -d "$tmp/unpacked/lib/monoscript" ] || fail "$ASSET has no lib/monoscript"

# Проверяем новый комплект до замены старого. В ранних релизах MONOSAFE ещё не было.
candidate="$tmp/unpacked/bin/ms"
if ! "$candidate" --version >/dev/null 2>"$tmp/start.log"; then
    cat "$tmp/start.log" >&2
    if grep -q "GLIBC_" "$tmp/start.log"; then
        fail "cannot start ms: it needs glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36). On an older system build it from source"
    elif grep -q "libgc" "$tmp/start.log"; then
        fail "cannot start ms: install the Boehm GC library and run this script again (Debian/Ubuntu: sudo apt install libgc1, Fedora: sudo dnf install gc, Arch: sudo pacman -S gc)"
    fi
    fail "cannot start ms, the message above tells why"
fi
help_text="$("$candidate" --help)" || fail "cannot read ms --help"
case "$help_text" in
    *--verify-strict*)
        printf '[i32]main()\n|   ensures result == 0\n|   return 0\n' > "$tmp/check.ms"
        if ! "$candidate" --verify-strict "$tmp/check.ms" >"$tmp/check.log" 2>&1; then
            cat "$tmp/check.log" >&2
            fail "MONOSAFE self-test failed, keeping the current installation"
        fi
        say "MONOSAFE self-test passed"
        ;;
esac

# Плагины .wasm: библиотека MonoVM есть не в каждом архиве. Подсовываем ей заведомо кривой модуль:
# если она дошла до его разбора и отказалась, значит, загрузилась вместе с Wasmtime.
# Без плагинов язык работает, поэтому тут не ошибка, а предупреждение.
plugins=no
if [ -f "$tmp/unpacked/lib/monoscript/libmonovm.so" ]; then
    printf 'mvm2:ping()->result<i32>' > "$tmp/check.wasm"
    printf '[extern]p("check.wasm")\n|   [result<i32>]ping()\n\n[i32]main()\n|   echo(p.ping().error)\n|   return 0\n' > "$tmp/plugin.ms"
    "$candidate" run "$tmp/plugin.ms" >"$tmp/plugin.log" 2>&1 || true
    if grep -q "plugin was not loaded" "$tmp/plugin.log"; then
        plugins=yes
        say "Plugin self-test passed"
    else
        cat "$tmp/plugin.log" >&2
        say "Warning: .wasm plugins will not work on this system, everything else will."
    fi
fi

mkdir -p "$PREFIX/bin" "$PREFIX/lib" 2>/dev/null || fail "cannot write to $PREFIX, run with sudo or pick another MONOSCRIPT_INSTALL"
[ -w "$PREFIX/bin" ] && [ -w "$PREFIX/lib" ] || fail "cannot write to $PREFIX, run with sudo or pick another MONOSCRIPT_INSTALL"

# Сначала копируем всё под временными именами: если кончится место, старая установка останется целой.
# И перезапись работающего бинарника на месте дала бы "Text file busy"
rm -rf "$PREFIX/lib/.monoscript.new"
if ! cp -R "$tmp/unpacked/lib/monoscript" "$PREFIX/lib/.monoscript.new" || ! cp "$tmp/unpacked/bin/ms" "$PREFIX/bin/.ms.new"; then
    rm -rf "$PREFIX/lib/.monoscript.new" "$PREFIX/bin/.ms.new"
    fail "could not copy the files to $PREFIX, keeping the current installation"
fi
# Старую std убираем целиком: иначе останутся модули, которых в новой версии уже нет
rm -rf "$PREFIX/lib/monoscript"
mv "$PREFIX/lib/.monoscript.new" "$PREFIX/lib/monoscript"
mv -f "$PREFIX/bin/.ms.new" "$PREFIX/bin/ms"

say "Installed $("$PREFIX/bin/ms" --version) to $PREFIX"

say "Note: programs that use mono.net.http need libcurl and CA certificates (Debian/Ubuntu: libcurl4 ca-certificates, Fedora: libcurl ca-certificates, Arch: curl ca-certificates)."
command -v gcc >/dev/null 2>&1 || say "Note: 'ms --compile' needs gcc to link executables, 'ms run' works without it."
if [ "$plugins" = yes ] && ! command -v "${ZIG:-zig}" >/dev/null 2>&1; then
    say "Note: 'ms plugin build' needs Zig to compile C plugins: https://ziglang.org/download/"
fi

case ":$PATH:" in
    *":$PREFIX/bin:"*) ;;
    *) say "Add $PREFIX/bin to your PATH, for example:"
       say "  echo 'export PATH=\"$PREFIX/bin:\$PATH\"' >> ~/.profile" ;;
esac
# Другой ms раньше в PATH: без этого кажется, что обновление не сработало
found="$(command -v ms 2>/dev/null || true)"
if [ -n "$found" ] && [ "$found" != "$PREFIX/bin/ms" ]; then
    say "Note: 'ms' runs $found, not the version just installed. Put $PREFIX/bin first in PATH or remove the other one."
fi
say "Try it: ms new hello && cd hello && ms run"
