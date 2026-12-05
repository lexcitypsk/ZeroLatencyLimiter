#!/bin/bash
# ZeroLatencyLimiter - remove Gatekeeper quarantine (xattr) and open the installer.
set -u

echo "=================================================="
echo " ZeroLatencyLimiter — Gatekeeper fix (xattr)"
echo "=================================================="
echo

FIXED=0
for p in \
    "/Library/Audio/Plug-Ins/VST3/ZeroLatencyLimiter.vst3" \
    "/Library/Audio/Plug-Ins/Components/ZeroLatencyLimiter.component" \
    "$HOME/Library/Audio/Plug-Ins/VST3/ZeroLatencyLimiter.vst3" \
    "$HOME/Library/Audio/Plug-Ins/Components/ZeroLatencyLimiter.component"
do
    if [ -e "$p" ]; then
        if ! xattr -dr com.apple.quarantine "$p" 2>/dev/null; then
            sudo xattr -dr com.apple.quarantine "$p" 2>/dev/null || true
        fi
        echo "OK  $p"
        FIXED=1
    fi
done

if [ "$FIXED" -eq 0 ]; then
    echo "Плагин ещё не установлен — сейчас открою установщик."
fi

# The DMG is read-only: copy the package out, strip quarantine, then open it.
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SRC_PKG="$SCRIPT_DIR/1. Install ZeroLatencyLimiter.pkg"

if [ -f "$SRC_PKG" ]; then
    DEST_PKG="$HOME/Downloads/ZeroLatencyLimiter-1.0.0.pkg"
    echo
    echo "Копирую установщик в ~/Downloads и снимаю quarantine..."
    cp -f "$SRC_PKG" "$DEST_PKG"
    xattr -cr "$DEST_PKG" 2>/dev/null || true
    echo "Открываю установщик..."
    open "$DEST_PKG"
fi

echo
echo "Готово."
echo "Если macOS заблокирует этот .command — правый клик по нему → Open."
echo
echo "Нажмите любую клавишу, чтобы закрыть окно."
read -n 1 -s -r
echo
