#!/bin/sh
# Crée uniquement un NOUVEAU fichier dans os/ ; ne formate aucun périphérique.
set -eu
cd "$(dirname "$0")/.."
command -v mkfs.ext2 >/dev/null || { echo 'Installez e2fsprogs.' >&2; exit 1; }
path=os/powscrate-data.raw
if [ -e "$path" ] || [ -L "$path" ]; then
    echo "Refus : $path existe déjà. Aucun fichier modifié." >&2
    exit 1
fi
# noclobber évite aussi un écrasement en cas d'exécution concurrente.
(set -C; : > "$path")
truncate -s 256M "$path"
mkfs.ext2 -q -F -L POWSCRATE_DATA "$path"
echo "Disque de données créé : $path (256 Mio)."
echo 'Pour VirtualBox : VBoxManage convertfromraw os/powscrate-data.raw os/powscrate-data.vdi --format VDI'
