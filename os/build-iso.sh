#!/bin/sh
# ISO BIOS/UEFI expérimentale, GRUB Multiboot Linux.
set -eu
cd "$(dirname "$0")"
for tool in grub-mkrescue xorriso; do
    command -v "$tool" >/dev/null || { echo "Outil manquant : $tool" >&2; exit 1; }
done
[ -s bzImage ] && [ -s initramfs.cpio.gz ] || {
    echo "Exécutez make kernel image avant make iso." >&2; exit 1;
}
mkdir -p iso-root/boot/grub
cp bzImage iso-root/boot/bzImage
cp initramfs.cpio.gz iso-root/boot/initramfs.cpio.gz
cat > iso-root/boot/grub/grub.cfg <<'GRUB'
set timeout=2
set default=0
insmod all_video
set gfxmode=1024x768x32,1024x768,auto
set gfxpayload=keep
terminal_output gfxterm
menuentry 'Powscrate OS — Flux (prototype live)' {
    linux /boot/bzImage console=tty0 console=ttyS0,115200
    initrd /boot/initramfs.cpio.gz
}
GRUB
grub-mkrescue -o powscrate-os.iso iso-root
echo 'ISO live expérimentale : os/powscrate-os.iso (sans installation ni persistance)'
