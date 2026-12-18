#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
cd build

check() {
    if command -v sha256sum >/dev/null 2>&1; then
        printf '%s  %s\n' "$2" "$1" | sha256sum -c -
    else
        # Some Windows Git distributions omit sha256sum.
        certutil.exe -hashfile "$1" SHA256 | grep -iq "^$2[[:space:]]*$" || {
            echo "SHA-256 mismatch: $1" >&2
            exit 1
        }
        echo "$1: OK"
    fi
}

# Fetch the exact upstream files only when missing. Never execute them here.
if [ ! -f ViGEmClient.dll ]; then
    curl -fsSL --retry 3 -o vgamepad.tar.gz \
        https://files.pythonhosted.org/packages/06/a5/990701a89ea8d7528a269c2be1ba71d888de38a762a1b0f8d8eae4c2be62/vgamepad-0.2.0.tar.gz
    check vgamepad.tar.gz 6ac247e6441e194a0277b46f6f9abc02d7995de5ed8dc495b67eddd214364a88
    tar -xOzf vgamepad.tar.gz vgamepad-0.2.0/vgamepad/win/vigem/client/x64/ViGEmClient.dll > ViGEmClient.dll.part
    mv ViGEmClient.dll.part ViGEmClient.dll
fi
check ViGEmClient.dll 2bf0cb1d809039573c922737d298a1653d4dbc61408060ff45a9bcfde82e97d2

if [ ! -f PresentMon-2.6.1-x64.exe ]; then
    curl -fsSL --retry 3 -o PresentMon.part \
        https://github.com/GameTechDev/PresentMon/releases/download/v2.6.1/PresentMon-2.6.1-x64.exe
    mv PresentMon.part PresentMon-2.6.1-x64.exe
fi
check PresentMon-2.6.1-x64.exe 809c339627136cb618b1c702a330045614d90bed42a9a4c74f0d817d8142845a
