# Étape 3 — outils natifs, affichage et curseur Flux Prism

Cette étape ajoute des applications réelles au bureau C. Ce n'est pas une mise à jour de l'aperçu web. Le système reste un prototype live Linux, pas une distribution complète ou sécurisée pour remplacer Mint.

## Mise à jour sur ton PC (dépôt déjà sur main)

Depuis le dossier du projet :

```sh
git status --short
```

Si la sortie est vide, intégrer la branche publiée :

```sh
git pull --no-rebase origin arena/860ec9d4-powscrate-os
make live
```

En cas de modifications locales ou de conflit Git, ne pas utiliser `reset --hard` : conserver le travail et résoudre le conflit avant de construire. `make live` exécute séquentiellement tests natifs, compilation statique du bureau, assemblage/contrôle de l'image et création de l'ISO. Il s'arrête à la première erreur. Il nécessite un noyau `os/bzImage` déjà compilé. Ces nouveautés ne changent pas la configuration noyau : il n'est pas nécessaire de le reconstruire pour elles.

Le résultat est `os/powscrate-os.iso`, avec son empreinte SHA-256 affichée en fin de construction. Aucune donnée du disque persistant n'est supprimée par cette commande.

VM complètement éteinte (pas d'état sauvegardé), recharger cette ISO puis démarrer.

## Voir tout l'écran dans VirtualBox

La **touche Hôte** par défaut est **Ctrl droite**, indiquée en bas à droite de VirtualBox :

- **Ctrl droite + F** : activer/quitter le plein écran.
- **Ctrl droite + C** : activer/quitter le mode mis à l'échelle ; toute l'image tient dans la fenêtre, au prix d'un possible flou. On peut aussi utiliser le menu Écran de VirtualBox.
- **Ctrl droite seule, puis relâcher** : libérer souris et clavier.

Les barres de défilement de VirtualBox signifient que l'image invitée est plus grande que sa zone d'affichage. Le plein écran ne change pas en soi la résolution invitée. Sans Additions invité et protocole de redimensionnement dynamique, agrandir la fenêtre hôte ne reconfigure pas automatiquement Powscrate.

L'ISO propose maintenant trois entrées GRUB :

1. **Compact 800×600**, défaut, pour tenir dans une fenêtre sur un portable 1366×768.
2. **Standard 1024×768**, pour un affichage plus grand.
3. **Large 1280×720**, pour le plein écran si le pilote le prend en charge.

GRUB transmet une demande de mode graphique au noyau. Le mode réellement choisi dépend des modes acceptés par le firmware et le pilote VirtualBox ; aucune résolution dynamique n'est promise. En cas de souci, revenir à Compact. Conserver VBoxVGA, 3D désactivée et souris PS/2 pour le premier essai. Les modes non pris en charge peuvent retomber sur un mode automatique.

## Nouveau curseur : Flux Prism

Le pointeur filaire 16×16 est remplacé par une forme géométrique en prisme, glacier et menthe, avec point satellite. Il est rasterisé avec une couverture 4× et une ombre légère. Son extrémité correspond au point de clic ; le masque est calculé une fois, pas à chaque frame. Il suit la couleur d'accentuation.

Cela ne remplace pas les Additions invité : le message de capture VirtualBox reste normal. La vitesse reste réglable dans Paramètres.

## Notes — éditeur de vrais fichiers

- Lancement depuis le bureau, le menu ou **Ctrl+N** (hors Fichiers).
- Document par défaut : `$HOME/Documents/Notes.txt`, créé par init s'il n'existe pas.
- Navigation : flèches, Début, Fin, Page précédente/suivante, clic pour placer le curseur, molette pour défiler.
- Retour arrière, Suppr, Entrée, Tab (quatre espaces).
- **Ctrl+S** ou bouton Enregistrer : écriture réelle par fichier temporaire, `fsync` puis remplacement atomique. Une erreur est affichée, pas masquée comme un succès.
- **Ctrl+Z** : annuler **une seule action**, pas un historique illimité.
- Les accents UTF-8 restent des unités lors des déplacements et suppressions.
- Une première fermeture d'un document modifié demande de l'enregistrer ; une deuxième fermeture explicite abandonne les changements. Une nouvelle modification désarme la confirmation.
- Arrêt/redémarrage depuis Powscrate bloqué tant qu'un document ouvert est modifié : l'enregistrer ou le fermer explicitement. Cela ne peut pas empêcher un arrêt forcé depuis VirtualBox.
- Refus des fichiers binaires contenant NUL, des fichiers spéciaux et des textes de 64 Kio ou plus. Écriture via un lien symbolique refusée.
- Si le fichier a changé depuis son chargement (taille, date, inode), sauvegarde bloquée pour éviter d'écraser un autre document enregistré par une autre fenêtre. Il faut rouvrir la version sur disque ; pas encore de fusion de versions.

Limites : police latine, pas de sélection/copier-coller, recherche, enrichissement, Enregistrer sous, mise en forme Unicode complète ou gestion des très gros fichiers. Les lignes longues défilent horizontalement avec le curseur, sans retour automatique à la ligne. L'éditeur ne remplace pas un traitement de texte complet.

## Fichiers — création et ouverture

- **+ Note** / **Ctrl+N** : créer un fichier `Note-1.txt`, puis `Note-2.txt`, etc., sans écraser de fichier existant ; ouverture dans Notes.
- **+ Dossier** / **Ctrl+Maj+N** : créer un dossier avec un nom numéroté disponible.
- Double-clic (400 ms) ou Entrée : entrer dans un dossier ou tenter d'ouvrir le fichier dans Notes.
- **F5** : actualiser. Haut / Retour arrière : dossier parent.
- Barre de chemin et messages d'erreur réels.
- Pas de suppression de fichiers dans l'interface pour cette étape ; pas encore de corbeille ou de renommage graphique.

## Système — mesures de l'invité

Lancement depuis le menu, le bureau ou **F3**. Le panneau lit réellement `/proc` :

- CPU calculé sur deux échantillons espacés, pas une animation aléatoire.
- RAM totale/disponible, uptime du noyau.
- Processus, PID, nom et RSS, triés par RSS ; au maximum 256 entrées, molette pour défiler.
- Échantillonnage au plus une fois par seconde pendant l'affichage.

Le panneau est en lecture seule : pas de bouton de terminaison fictif. Le RSS n'est pas une mesure de mémoire exclusive, car des pages peuvent être partagées. Dans la VM, ces valeurs concernent l'invité ; en capture de test sur l'hôte, elles concernent l'environnement de test.

## Clavier et fenêtres

- Paramètres : QWERTY US ou **AZERTY FR de base**, enregistré avec les autres réglages.
- **F6** : basculer rapidement la disposition. Lettres et principaux caractères accentués/français pris en charge ; pas encore d'AltGr ou de composition par touches mortes.
- **Alt+Tab** : parcourir les fenêtres.
- **Ctrl+W / Alt+F4** : fermer la fenêtre active, avec protection du document modifié.
- **Ctrl+T** : terminal ; **Ctrl+virgule** : réglages ; **F1** : informations/aide ; **F2** : widgets.
- Icônes du bureau disposées en plusieurs colonnes lorsque la hauteur ne suffit pas.
- Correction des zones cliquables de couleur/fond/vitesse qui n'étaient pas alignées avec leur rendu.

## Conserver les documents après arrêt

Sans disque de données, toute écriture reste réelle mais **volatile**, dans l'initramfs. Pour conserver les fichiers et les réglages, suivre la section persistance de [l'étape 2](MILESTONE-2.md). Elle demande un noyau avec SATA et un VDI de données distinct de l'ISO.

Cette fonction de persistance reste à valider dans VirtualBox. Ne pas effacer ou régénérer un VDI existant qui contient des données. Ne jamais connecter de disque physique à cette VM de test.

## Validation de cette étape

Exécuté localement :

- `make test` avec AddressSanitizer et UndefinedBehaviorSanitizer.
- Création d'un dossier et d'une note dans un répertoire temporaire, ouverture dans Notes, saisie puis sauvegarde par le raccourci de l'application, contrôle du vrai fichier.
- UTF-8, annulation, sauvegarde/relecture jusqu'à la capacité maximale, refus du binaire et des liens, détection de modification externe, garde de fermeture et d'arrêt.
- Masque du curseur anticrénelé, disposition AZERTY, métriques réelles `/proc` et tri des processus.
- Rendu natif de Notes et Système en 800×600, plus les tests existants de clipping, PTY et présentation.
- Compilation statique et contrôle de l'initramfs.

Non exécuté ici : nouvelle ISO, menu GRUB et test interactif VirtualBox, outils manquants. Le workflow CI et ses résultats doivent être vérifiés séparément. Un aperçu capturé ne vaut pas validation de démarrage.

Toujours manquants pour une distribution utilisable au quotidien : réseau, audio, navigateur, mises à jour, installation, permissions/comptes utilisateurs adaptés, couverture matérielle et tests de sécurité. Ces ajouts sont des outils natifs réels, pas une promesse d'OS presque terminé.
