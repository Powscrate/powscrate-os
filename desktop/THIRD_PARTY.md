# Composants graphiques tiers

## Atkinson Hyperlegible Regular

Police de Braille Institute, distribuée sous SIL Open Font License 1.1.
Licence complète : `fonts/OFL.txt`.
Source : https://github.com/google/fonts/tree/main/ofl/atkinsonhyperlegible
Blob Git du TTF importé : `b3cc4200fcf09d600eac74002ab4ea65b404a536`.

Le TTF est embarqué sans modification dans l'exécutable par `tools/embed-font.py`. Le fichier intermédiaire `font-data.h` est généré, pas versionné. La compilation ne télécharge aucune police.

## stb_truetype

Rastériseur TrueType de Sean Barrett et contributeurs, inclus dans `vendor/stb_truetype.h`. Double licence MIT / domaine public reproduite en fin du fichier.
Source : https://github.com/nothings/stb/blob/master/stb_truetype.h
Blob Git importé : `ff5d70ce57a504ee62184b5f13d9f3472561b564`.

Le programme l'utilise uniquement pour la police embarquée de confiance, pas pour des polices fournies par l'utilisateur. Glyphes rasterisés à la demande puis conservés en cache ; couverture alpha 8 bits. Aucun service de polices ni accélérateur GPU requis. Le répertoire de caractères pris en charge par ce prototype couvre principalement le latin ; ce n'est pas un moteur complet de mise en forme Unicode.

## Ancienne police bitmap

`font8x8_basic.h` est conservé comme ressource historique public-domain de https://github.com/dhepper/font8x8, mais n'est plus utilisé par le rendu du bureau.
