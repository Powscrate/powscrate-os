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

# Splash de démarrage (généré, pas de dépendance externe).
python3 ../tools/make-boot-splash.py iso-root/boot/grub/splash.png

cat > iso-root/boot/grub/grub.cfg <<'GRUB'
set timeout=5
set default=0

insmod all_video
insmod gfxterm
insmod png
insmod jpeg

if loadfont /boot/grub/fonts/unicode.pf2; then
  true
elif loadfont unicode; then
  true
fi

set gfxmode=1024x768,800x600,auto
set gfxpayload=keep
terminal_output gfxterm

background_image /boot/grub/splash.png
set color_normal=light-gray/black
set color_highlight=white/dark-gray
set menu_color_normal=light-gray/black
set menu_color_highlight=white/dark-gray
set menu_color_border=black/black

menuentry 'Powscrate OS - Demarrer (recommande)' {
    set gfxpayload=keep
    linux /boot/bzImage quiet loglevel=3 splash console=tty0 video=1024x768
    initrd /boot/initramfs.cpio.gz
}

menuentry 'Powscrate OS - Mode compact (800x600)' {
    set gfxpayload=keep
    linux /boot/bzImage quiet loglevel=3 splash console=tty0 video=800x600
    initrd /boot/initramfs.cpio.gz
}

menuentry 'Powscrate OS - Mode large (1280x720)' {
    set gfxpayload=keep
    linux /boot/bzImage quiet loglevel=3 splash console=tty0 video=1280x720
    initrd /boot/initramfs.cpio.gz
}

menuentry 'Powscrate OS - Mode sans echec (debug)' {
    set gfxpayload=keep
    linux /boot/bzImage loglevel=7 console=tty0 console=ttyS0,115200 video=800x600
    initrd /boot/initramfs.cpio.gz
}
GRUB

grub-mkrescue -o powscrate-os.iso iso-root
echo 'ISO live expérimentale : os/powscrate-os.iso (sans installation ; disque de données facultatif)'
