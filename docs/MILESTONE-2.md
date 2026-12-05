# Étape 2 — bureau utilisable et données de session

## Retour réel

Le premier essai utilisateur dans VirtualBox a démarré jusqu'au bureau. Le correctif de présentation hors écran a ensuite supprimé les flashs selon le retour utilisateur. La version de cette étape reste à retester dans VirtualBox.

## Changements natifs

- Zones de dessin imbriquées : le contenu client ne peut plus dessiner dans la barre de titre, sur le bureau ni dans une autre fenêtre.
- Titres limités avant les boutons. Paramètres et informations système défilent avec la molette ou Page précédente / Page suivante ; indicateur de défilement.
- Taille minimale des paramètres : 400 px de largeur. Les contenus trop longs sont découpés, pas automatiquement réorganisés comme dans un navigateur.
- Fenêtres triées selon leur ordre réel, même après plus de 64 changements de focus.
- Le terminal transmet colonnes/lignes au PTY lors d'un redimensionnement, reformate l'historique texte, corrige le défilement et comprend le retour chariot et quelques séquences CSI. **Ce n'est pas encore un émulateur VT complet pour vim/top.**
- Lecture de la souris via evdev en priorité, incluant la molette ; repli PS/2 conservé. Vitesse réglable 50/100/150 %, résidus fractionnaires conservés.
- Raccourcis : Ctrl+T (terminal), Ctrl+virgule (paramètres), F1 (informations/aide), F2 (widgets), touche Super (lanceur).
- Réglages chargés et écrits atomiquement dans `$HOME/.config/powscrate.conf`. Message explicite en cas d'échec d'écriture. Cela ne rend pas la session live persistante sans disque de données.
- Fichiers ouverts dans HOME, navigation vers la racine corrigée, refus des chemins trop longs au lieu d'une troncature silencieuse.
- Suppression des icônes réseau/batterie qui ne correspondaient à aucun état matériel mesuré.
- Le bureau inactif ne fait plus une composition complète à chaque passage de boucle : entrées et sortie terminal invalident l'image, avec un rafraîchissement périodique d'une seconde pour l'horloge. Aucun benchmark CPU chiffré n'est annoncé.

## Construire l'ISO mise à jour

Après intégration des changements dans votre dépôt :

```sh
make test
make image
make check
make iso
```

Cela suffit pour les corrections graphiques, souris et terminal, en réutilisant le noyau existant. Éteindre la VM, recharger l'ISO et démarrer sans restaurer un état sauvegardé.

## Persistance facultative (expérimentale)

La persistance nécessite aussi de **recompiler le noyau** : ajout du disque SATA AHCI pour VirtualBox. L'image ne contient aucun installateur et ne formate rien au démarrage.

1. Installer `e2fsprogs` sur l'hôte Mint si nécessaire :

```sh
sudo apt install e2fsprogs
```

2. Depuis le dépôt, sans sudo :

```sh
JOBS=2 make kernel
make image
make check
make iso
make data-disk
```

`make data-disk` crée uniquement `os/powscrate-data.raw`, un fichier de 256 Mio contenant un système de fichiers ext2 portant le label `POWSCRATE_DATA`. Il refuse d'écraser un fichier existant. **Ne pas remplacer ce chemin par un disque physique.** Le fichier est ignoré par Git et n'est pas supprimé par `make clean`.

3. Avec VirtualBox installé sur Mint :

```sh
VBoxManage convertfromraw os/powscrate-data.raw os/powscrate-data.vdi --format VDI
```

Si le VDI existe déjà, ne le recréez pas : il peut contenir vos données. Après conversion, c'est le VDI que VirtualBox utilise ; le RAW n'est pas synchronisé avec lui.

4. VM complètement arrêtée, ajouter le VDI dans **Configuration → Stockage**, sur un contrôleur **SATA / AHCI**. Garder l'ISO dans le lecteur optique et placer le lecteur optique avant le disque dans l'ordre de démarrage. Ne jamais ajouter un disque physique.

5. Au démarrage, init ne tente de monter que les disques `/dev/sd?` ou `/dev/vd?` dont le label est exactement `POWSCRATE_DATA`. Le volume est monté sous `/data` et HOME devient `/data/home`. Sans volume reconnu, le système reste live et utilise `/root`.

6. Vérifier dans les paramètres le message « Disque de données persistant monté », ou dans le terminal :

```sh
echo "$HOME"
mount
echo Bonjour > "$HOME/Documents/test.txt"
```

Changer aussi le thème, puis arrêter normalement Powscrate et redémarrer. Vérifier que le thème et le fichier sont conservés :

```sh
cat "$HOME/Documents/test.txt"
```

Le bouton d'arrêt lance une synchronisation avant la demande d'extinction. Éviter l'arrêt forcé : ext2 ne possède pas de journal. Une sauvegarde du VDI doit se faire VM éteinte. Cette fonction reste expérimentale, sans garantie de récupération après une coupure.

## Souris et VirtualBox

Le message de capture affiché par VirtualBox est normal avec une souris PS/2 sans intégration invité. **Appuyer puis relâcher Ctrl droite** libère le clavier et la souris ; cela n'arrête pas Powscrate. La touche Hôte actuelle est affichée en bas à droite de VirtualBox. Si vous l'avez changée, utiliser cette touche à la place.

La vitesse se règle dans Paramètres (faire défiler la page). Cette version ne prétend pas fournir une intégration transparente VirtualBox : pas d'Additions invité, de tablette USB absolue, de presse-papiers partagé ni de résolution dynamique. Conserver PS/2 pour ce test.

## Tests exécutés et limites

- Compilation bureau `-O2 -Wall`, assemblage initramfs, contrôle structurel : réussis localement.
- Tests AddressSanitizer / UndefinedBehaviorSanitizer : clipping imbriqué, petite fenêtre, ordre de fenêtres supérieur à 64, police vectorielle, présentation 16/24/32 bits, événements souris synthétiques, lecture/écriture des réglages et rejet de configuration invalide : réussis.
- Test d'un vrai shell via PTY, avec résultat produit par `printf` : réussi localement.
- Création de disque ext2, nouveau noyau SATA et montage persistant en VM : **non exécutés localement**, outils absents. Un test de création et de refus d'écrasement du disque est ajouté au workflow CI ; son exécution doit être vérifiée, pas supposée.
- Pas encore de réseau, audio, éditeur graphique de documents, installateur, comptes non privilégiés ni système de mises à jour sécurisé. Ce jalon améliore la base réelle ; ce n'est pas encore une distribution complète.
