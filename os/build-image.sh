#!/bin/sh
# ============================================================
# Powscrate OS — assemblage de l'image système (initramfs)
# Produit : os/initramfs.cpio.gz (bootable via QEMU -kernel/-initrd)
# Prérequis : gcc make busybox-static cpio gzip
# ============================================================
set -eu
cd "$(dirname "$0")"

echo ">> Compilation du bureau graphique..."
make -B -C ../desktop CFLAGS="-O2 -Wall -static"

echo ">> Assemblage du rootfs..."
rm -rf rootfs-build
mkdir -p rootfs-build/usr/bin rootfs-build/bin rootfs-build/etc \
         rootfs-build/proc rootfs-build/sys rootfs-build/dev \
         rootfs-build/root rootfs-build/tmp

cp ../desktop/powscrate-desktop rootfs-build/usr/bin/
cp -r rootfs/etc/* rootfs-build/etc/
cp rootfs/init rootfs-build/init
chmod +x rootfs-build/init

BB="$(command -v busybox || true)"
if [ -z "$BB" ]; then
    echo "ERREUR : busybox introuvable. Installez busybox-static." >&2
    exit 1
fi
# Une BusyBox dynamique ne peut pas fonctionner sans son chargeur/libc.
if readelf -l "$BB" | grep -q INTERP; then
    echo "ERREUR : BusyBox doit être statique (busybox-static)." >&2
    exit 1
fi
cp "$BB" rootfs-build/bin/busybox
chmod +x rootfs-build/bin/busybox

# Applets BusyBox nécessaires
(cd rootfs-build/bin && for a in sh ls cat echo mount umount mkdir mknod ln cp \
    chmod ps dmesg reboot poweroff uname free df setsid sleep touch rm mv \
    grep head tail wc clear hostname blkid sync du tee stat; do ln -sf busybox "$a"; done)

echo ">> Création de l'initramfs..."
if command -v cpio >/dev/null 2>&1; then
    (cd rootfs-build && find . | cpio -o -H newc 2>/dev/null | gzip -9 > ../initramfs.cpio.gz)
else
    (cd rootfs-build && find . | ./bin/busybox cpio -o -H newc 2>/dev/null | gzip -9 > ../initramfs.cpio.gz)
fi

echo ""
echo ">> Image prête : os/initramfs.cpio.gz ($(du -h initramfs.cpio.gz | cut -f1))"
echo ">> Boot : ./run-qemu.sh"
