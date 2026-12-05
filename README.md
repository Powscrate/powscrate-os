# Powscrate OS

**Statut : prototype live, pas une distribution complète.**

➡️ [Étape 3 : Notes, Système, nouveau curseur, plein écran et reconstruction](docs/MILESTONE-3.md)

➡️ [Étape 2 : fenêtres, souris, terminal et disque de données](docs/MILESTONE-2.md)

➡️ [Guide Linux Mint et VirtualBox](docs/VIRTUALBOX.md) — dépendances, compilation de l’ISO et réglages de la VM.

Prototype de système Linux minimal avec un bureau graphique en C, inspiré de l’ergonomie de Windows 11 : barre des tâches centrée, menu Démarrer, fenêtres arrondies et personnalisation.

## État réel

- Bureau natif compilé et testé en capture mémoire : terminal via PTY, fichiers, paramètres, fenêtres.
- Initramfs assemblé avec BusyBox et bureau compilé statiquement.
- Scripts de compilation du noyau et de lancement QEMU présents, mais démarrage complet **non testé** ici.
- Aucun benchmark de RAM, de vitesse de démarrage ou de comparaison avec Windows/Linux Mint disponible.
- Fabrication d’ISO live ajoutée, non exécutée ici ; pas d’installateur, de navigateur natif ni de gestionnaire de paquets.

## Aperçu dans le navigateur

```sh
make web
```

Ouvrir le port 8000. Cet aperçu indépendant simule le terminal et les fichiers ; il ne démarre pas un OS. La météo est fictive, les métriques système ne sont pas mesurées.

## Bureau natif en mode capture

Prérequis : GCC, make, Python 3.

```sh
make desktop
make demo
```

Les captures sont produites dans `/tmp/shot1.png` à `/tmp/shot3.png`. Sur Linux avec framebuffer et permissions adaptées, lancer `desktop/powscrate-desktop` utilise `/dev/fb0` et les périphériques d’entrée.

## Assemblage système expérimental

Sur un hôte Linux x86-64 disposant de GCC avec bibliothèques statiques, make, git, flex, bison, bc, libssl-dev, libelf-dev, BusyBox statique, cpio, gzip et QEMU :

```sh
make kernel
make image
make run
```

`make image` produit `os/initramfs.cpio.gz`, pas une ISO autonome. Le noyau `os/bzImage` est également nécessaire. L’image reste volatile par défaut. Un disque de données facultatif est décrit dans le guide de l’étape 2 ; ce chemin reste à valider en VM. Il n’y a pas d’installation sur disque. Ne pas utiliser sur une machine de production.

Le Dockerfile fournit un environnement de compilation ; l’affichage QEMU nécessite une configuration graphique adaptée à l’hôte.

## Organisation

- `desktop/` : rendu framebuffer et applications natives.
- `os/` : init, configuration noyau, assemblage et lancement.
- `web/` : aperçu interactif sans dépendance JavaScript.
- `tools/` : conversion PPM vers PNG.

La police `desktop/font8x8_basic.h` provient du projet public-domain [font8x8](https://github.com/dhepper/font8x8).

## Identité Flux

Powscrate conserve les conventions utiles (fenêtres, fichiers, clavier), sans chercher à copier Windows. Première direction visuelle : monogramme P ouvert avec point satellite, accents glacier/menthe et paysages organiques. L’aperçu web propose un lanceur d’applications et d’actions nommé **Flux** (`Ctrl + Espace`). Le monogramme et l’accent glacier sont également intégrés au bureau C ; le nouveau lanceur reste pour l’instant propre à l’aperçu web.

L’originalité est une direction de conception, pas une affirmation que chaque idée est inédite. Les effets web ne constituent pas une preuve de performance du bureau natif.

Après `make image`, lancer `python3 tools/check-image.py` contrôle la structure de l’archive, les permissions d’init, les liens BusyBox et l’absence de chargeur dynamique requis par les deux exécutables. Ce test ne valide ni le noyau ni le démarrage matériel.


## Produire et tester la version live

Dépendances supplémentaires pour l’ISO : `grub-pc-bin grub-efi-amd64-bin grub-common xorriso mtools` (Debian/Ubuntu).

```sh
make kernel image check iso
make boot-test
python3 tools/boot-test.py --iso
```

Le noyau est fixé au tag Linux **v6.12** plutôt qu’à la branche de développement. Le script vérifie que les principales options nécessaires restent actives après résolution des dépendances Kconfig.

L’ISO `os/powscrate-os.iso` est un système live expérimental et volatil, pas un installateur. Pour l’ouvrir sur un hôte équipé :

```sh
qemu-system-x86_64 -m 256M -vga std -cdrom os/powscrate-os.iso -boot d -nic none
```

Les tests sans écran hôte utilisent l’émulation logicielle QEMU, attendent le marqueur émis **après le premier rendu natif**, puis enregistrent une capture PPM via QMP. Les résultats et journaux vont dans `os/test-results/`. Ils ne valident pas encore le clavier, la souris, le terminal ni la consommation mémoire réelle. Les 256 Mio sont la RAM attribuée à la VM, pas la RAM consommée par le bureau.

Le workflow `.github/workflows/build-os.yml` installe les outils, construit noyau/image/ISO, teste les démarrages direct et GRUB, puis conserve les journaux et les fichiers live. Les fichiers live ne sont publiés par le workflow que si les tests réussissent. **Ce workflow est préparé mais n’a pas été exécuté depuis cette session.**

### Validation locale de cette étape

- `make image check` : réussi, 46 entrées dans l’initramfs ; bureau et BusyBox sans chargeur dynamique.
- Vérification de syntaxe shell, JavaScript et Python : réussie.
- `make kernel` : bloqué dès la vérification des outils (`flex` absent).
- Démarrage QEMU et construction ISO : non exécutés, dépendances absentes.

Les fonds d’écran artistiques viendront après la validation de cette base.

## Typographie native

Le bureau C utilise désormais une police TrueType embarquée (Atkinson Hyperlegible, licence OFL) avec anticrénelage via stb_truetype, et non des glyphes bitmap 8×8 agrandis. Les libellés utilisent des métriques proportionnelles ; le terminal conserve des cellules fixes. Les cercles et coins arrondis sont également anticrénelés. Les composants et leurs licences sont décrits dans `desktop/THIRD_PARTY.md`.

`make test` vérifie la couverture alpha du texte, les accents, les métriques et l'absence de double mélange des panneaux translucides, en plus de la présentation hors écran. Ces contrôles ne garantissent pas les performances dans VirtualBox, le rendu HiDPI ou la qualité d'un bureau final. La bibliothèque de composants et les icônes restent à améliorer.


## État après retours VirtualBox

L'utilisateur a confirmé le démarrage de l'ISO et la disparition des flashs après le correctif hors écran. Cela ne valide pas automatiquement les changements ultérieurs. Le [guide étape 2](docs/MILESTONE-2.md) distingue les améliorations testées localement (clipping, PTY, réglages, entrée souris) du chemin expérimental de persistance SATA, non encore testé dans une VM. `make test` exécute ces tests natifs avec sanitizers.


## Outils natifs (étape 3)

Le bureau inclut Notes (édition et sauvegarde de vrais fichiers, avec protection contre les pertes), un panneau Système fondé sur `/proc`, la création de dossiers/documents dans Fichiers, AZERTY/QWERTY et le curseur vectoriel Flux Prism. `make live` reconstruit et contrôle l'image puis fabrique l'ISO avec le noyau existant. Le menu GRUB demande par défaut un mode compact 800×600 ; les choix 1024×768 et 1280×720 restent disponibles. Voir [le guide complet](docs/MILESTONE-3.md) pour les raccourcis VirtualBox, les tests exécutés et les limites connues. Pas de redimensionnement automatique invité promis.
