#!/bin/sh
# Compilation x86-64 du noyau Linux v6.12 pour Powscrate.
set -eu
cd "$(dirname "$0")"
for tool in gcc make flex bison bc git; do
    command -v "$tool" >/dev/null || { echo "Outil manquant : $tool" >&2; exit 1; }
done
if [ ! -d linux ]; then
    git clone --depth 1 --branch v6.12 https://github.com/torvalds/linux.git linux
fi
cd linux
# Ne pas compiler silencieusement une autre version avec une ancienne copie.
[ "$(git describe --tags --exact-match HEAD)" = v6.12 ] || {
    echo "os/linux doit être sur le tag v6.12." >&2; exit 1;
}
make ARCH=x86_64 tinyconfig
./scripts/kconfig/merge_config.sh -m .config ../kernel.config
make ARCH=x86_64 olddefconfig
# Les dépendances Kconfig peuvent sinon supprimer une option sans erreur.
for option in 64BIT BINFMT_ELF BINFMT_SCRIPT BLK_DEV_INITRD RD_GZIP DEVTMPFS \
    TTY UNIX98_PTYS INPUT_EVDEV KEYBOARD_ATKBD MOUSE_PS2 DRM_BOCHS DRM_FBDEV_EMULATION EXT2_FS SCSI BLK_DEV_SD SATA_AHCI; do
    grep -qx "CONFIG_${option}=y" .config || {
        echo "Configuration requise absente : CONFIG_$option" >&2; exit 1;
    }
done
make ARCH=x86_64 -j"${JOBS:-$(nproc)}" bzImage
cp arch/x86/boot/bzImage ../bzImage
echo ">> Noyau : os/bzImage ($(du -h ../bzImage | cut -f1))"
