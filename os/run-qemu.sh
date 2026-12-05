#!/bin/sh
# ============================================================
# Powscrate OS — lancement sous QEMU
# Prérequis : qemu-system-x86_64, os/bzImage, os/initramfs.cpio.gz
# ============================================================
set -eu
cd "$(dirname "$0")"
command -v qemu-system-x86_64 >/dev/null || { echo "QEMU manquant : installez qemu-system-x86." >&2; exit 1; }

if [ ! -f bzImage ]; then
    echo "ERREUR : bzImage introuvable. Lancez d'abord ./build-kernel.sh" >&2
    exit 1
fi
if [ ! -f initramfs.cpio.gz ]; then
    echo "ERREUR : initramfs introuvable. Lancez d'abord ./build-image.sh" >&2
    exit 1
fi

exec qemu-system-x86_64 \
    -kernel bzImage \
    -initrd initramfs.cpio.gz \
    -append "console=tty0 console=ttyS0,115200" \
    -serial mon:stdio \
    -m 256M \
    -smp 1 \
    -vga std \
    -nic none \
    "$@"
