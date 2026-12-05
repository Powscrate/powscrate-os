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
set timeout=5
set default=0
insmod all_video
set gfxmode=800x600x32,800x600,auto
set gfxpayload=keep
terminal_output gfxterm

function powscrate_boot {
    terminal_output console
    set gfxmode=$1
    set gfxpayload=keep
    terminal_output gfxterm
    linux /boot/bzImage console=tty0 console=ttyS0,115200 video=$2
    initrd /boot/initramfs.cpio.gz
}
menuentry 'Powscrate — Compact 800x600 (portable / fenetre)' {
    powscrate_boot 800x600x32,800x600,auto 800x600
}
menuentry 'Powscrate — Standard 1024x768' {
    powscrate_boot 1024x768x32,1024x768,auto 1024x768
}
menuentry 'Powscrate — Large 1280x720 (plein ecran)' {
    powscrate_boot 1280x720x32,1280x720,auto 1280x720
}

GRUB
grub-mkrescue -o powscrate-os.iso iso-root
echo 'ISO live expérimentale : os/powscrate-os.iso (sans installation ; disque de données facultatif)'
