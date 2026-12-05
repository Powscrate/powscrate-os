# Construire Powscrate et l'essayer sur Linux Mint / VirtualBox

**Mise à jour :** voir [Étape 2](MILESTONE-2.md) pour le clipping des fenêtres, les réglages souris et la persistance facultative. Le guide ci-dessous décrit le démarrage live sans disque.

## Portée de la version

Powscrate est actuellement un **prototype de système live Linux x86-64** : noyau Linux, initramfs BusyBox, init, bureau framebuffer C avec fenêtres, terminal PTY, fichiers et réglages. L'aperçu web n'est pas le système invité.

Ce n'est pas une distribution complète pour remplacer Mint : pas d'installateur, de stockage persistant, de réseau, d'audio, de gestionnaire de paquets ou de mises à jour de sécurité intégrés. Le bureau tourne en root pour ce prototype. Ne pas y stocker de secrets, ne pas l'exposer à un réseau ni le déployer sur une machine réelle.

Les sources propres au projet sont dans ce dépôt. Les sources Linux sont téléchargées depuis leur dépôt officiel par `make kernel` ; GCC, GRUB, BusyBox et les autres composants proviennent des paquets de Mint. Le dépôt n'est donc pas un kit de compilation hors ligne.

## 1. Dépendances (Mint 22.x)

```sh
sudo apt update
sudo apt install build-essential git flex bison bc libssl-dev libelf-dev \
  busybox-static cpio gzip binutils python3 grub-pc-bin grub-efi-amd64-bin \
  grub-common xorriso mtools qemu-system-x86 qemu-system-gui
```

VirtualBox doit également être installé sur l'hôte pour effectuer le test VirtualBox. QEMU sert aux tests automatisés indépendants.

## 2. Récupérer cette version

```sh
git clone --branch arena/860ec9d4-powscrate-os --single-branch \
  https://github.com/Powscrate/powscrate-os.git powscrate-test
cd powscrate-test
```

Si le dépôt est privé, utiliser l'authentification GitHub habituelle sur le PC ; ne jamais partager de mot de passe ou de jeton en conversation.

## 3. Construire (sans sudo)

Lancer chaque commande séparément et arrêter à la première erreur :

```sh
JOBS=2 make kernel
make image
make check
make iso
```

Résultat attendu après succès : `os/powscrate-os.iso`. La construction du noyau peut prendre longtemps sur un portable. Ne pas lancer `sudo make`.

## 4. Première VM VirtualBox

- Nouvelle machine nommée **Powscrate Test**.
- Type Linux, version Other Linux (64-bit), installation automatique désactivée.
- 1 processeur, 512 Mio de RAM pour commencer.
- **Aucun disque dur virtuel** nécessaire pour le système live.
- Système : **EFI désactivé** pour le premier test BIOS.
- Affichage : contrôleur **VBoxVGA** (mode ancien, volontairement pour ce premier essai), 32 Mio vidéo, accélération 3D désactivée. Si VirtualBox affiche un avertissement pour ce contrôleur, il s'agit d'un choix de compatibilité framebuffer pour le prototype, pas d'une configuration générale recommandée.
- Périphérique de pointage **souris PS/2** ; USB désactivé pour ce premier essai.
- Réseau désactivé, dossiers partagés et presse-papiers partagé désactivés.
- Stockage : monter `os/powscrate-os.iso` dans le lecteur optique virtuel.
- Démarrer et sélectionner Powscrate dans GRUB.

Le pilote VESA/simple framebuffer est configuré comme solution de repli pour l'affichage transmis par GRUB. **La compatibilité VirtualBox reste à valider par un démarrage réel.** Il n'y a pas d'Additions invité : ni redimensionnement dynamique ni intégration de la souris garantis. La touche Hôte de VirtualBox (souvent Ctrl droit) libère souris/clavier.

Le clavier du bureau est actuellement **QWERTY US**, même si le clavier de l'hôte est AZERTY. La prise en charge d'autres dispositions reste à ajouter.

## 5. Vérifications manuelles

- GRUB apparaît et démarre Linux sans kernel panic.
- Le bureau apparaît et le pointeur se déplace.
- Le menu s'ouvre ; une fenêtre peut être déplacée puis fermée.
- Le terminal permet `uname -a`, `ls /` et `free`.
- Le navigateur de fichiers ouvre les dossiers de l'image.
- Les réglages changent l'apparence.
- Les commandes d'arrêt/redémarrage fonctionnent.

Aucune donnée n'est conservée après arrêt. Fermer la VM et choisir de l'éteindre si elle se bloque. Ne jamais lui attacher un disque physique de l'hôte.

## 6. Tests QEMU automatisés

```sh
make boot-test
python3 tools/boot-test.py --iso
```

Journaux, capture PPM et résultat JSON : `os/test-results/`. Le test attend un premier rendu natif, pas seulement un message d'init. Il ne remplace pas les vérifications interactives ci-dessus, ni un vrai test VirtualBox.

Si l'écran reste noir, partager la version de VirtualBox, les réglages vidéo et une capture de l'écran ou du message d'erreur. Une absence de framebuffer doit mener au shell de secours, pas être présentée comme un démarrage graphique réussi.

## Correction du clignotement (rendu hors écran)

Le premier retour VirtualBox a confirmé le démarrage mais signalé des flashs et un bureau peu utilisable. L'ancienne boucle dessinait directement le fond puis chaque fenêtre dans le framebuffer visible, rendant les étapes intermédiaires potentiellement visibles. Le rendu utilise maintenant un tampon RAM 32 bits, puis ne copie vers l'écran que les lignes terminées et modifiées. Le chemin de présentation convertit aussi les sorties 16 et 24 bits. La météo fictive a été retirée du bureau natif.

`make test` vérifie ce chemin de présentation avec AddressSanitizer et UndefinedBehaviorSanitizer. Ce test ne prouve pas la disparition des flashs dans VirtualBox : il faut reconstruire l'image et refaire un essai. Ce n'est pas du page flipping synchronisé au rafraîchissement ; du tearing reste possible.

Pour récupérer le correctif dans un dépôt déjà configuré, vérifier d'abord `git status` et la branche courante. Sur la branche de travail publiée, sans modifications locales, utiliser `git pull --ff-only`, puis :

```sh
make image
make check
make iso
```

Il n'est pas nécessaire de recompiler le noyau pour ce correctif. Éteindre complètement la VM (ne pas restaurer un état sauvegardé), recharger l'ISO reconstruite dans le lecteur optique, puis redémarrer.
