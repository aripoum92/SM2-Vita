# Mentions légales

Ce projet est un travail d'amateurs, gratuit, sans lien avec les ayants droit du jeu et sans leur accord.

- *Spider-Man* et ses personnages appartiennent à Marvel. Le jeu *Spider-Man 2* (2004) a été développé par Treyarch et édité par Activision ;
  le film dont il est tiré appartient à Sony Pictures. *PlayStation*, *PS2* et *PS Vita* sont des marques de Sony Interactive Entertainment,
  *Nintendo 3DS* une marque de Nintendo. Ces noms ne servent ici qu'à dire de quoi l'on parle.
- La licence MIT du fichier `LICENSE` couvre le code et les textes écrits pour ce projet. Elle ne donne aucun droit sur le jeu.

## Ce que le dépôt contient, et ce qu'il ne contient pas

| Contient | Ne contient pas |
|---|---|
| un moteur écrit pour ce projet, en C++ | le programme du jeu, ni son code décompilé ou désassemblé |
| des outils qui lisent les fichiers de TON disque | images, sons, voix, films, modèles, textes ou scripts du jeu |
| des notes : formats de fichiers, places, règles observées | clés, contournement d'une protection, ou lien vers une copie du jeu |
| trois images d'accueil neutres, dessinées pour ce projet | images de Spider-Man ou d'un autre personnage |

Il faut donc posséder le jeu, et lire son propre disque. N'utilise pas de copie téléchargée, et ne demande pas de fichiers du jeu dans les
discussions du projet : ces demandes seront effacées.

`python3 tools/verifier_depot.py` contrôle tout cela, historique compris.

## Ce qu'il ne faut pas publier

- `AMALGA.PAK`, `SONS.PAK`, le dossier `films`, l'image du disque : ce sont des fichiers du jeu, même transformés.
- Aucun `vpk`. Celui que fabrique `construire.py` porte des images de ton disque, et le projet n'en distribue pas : chacun fabrique le sien.
- Un vidage de mémoire (`*.psp2dmp`) : il contient des morceaux du jeu chargés en mémoire.
- Les sauvegardes et le journal n'ont rien du jeu, mais n'intéressent que toi.

## Les tenues

Deux tenues sont des coloris inventés pour ce projet, trois autres de simples filtres de couleur. Toutes s'appliquent au moment de jouer à
l'image lue sur ton disque. Le dessin de base reste celui de Marvel : ces tenues sont pour ton usage, pas pour en faire des images à diffuser.

## Bibliothèques employées

| Bibliothèque | Licence | Rôle |
|---|---|---|
| [vitaGL](https://github.com/Rinnegatamante/vitaGL) | LGPL 3 | affichage |
| [vitaShaRK](https://github.com/Rinnegatamante/vitaShaRK) | LGPL 3 | compilation des ombrages |
| [SceShaccCgExt](https://github.com/bythos14/SceShaccCgExt) | LGPL 2.1 | compilation des ombrages |
| [math-neon](https://github.com/Rinnegatamante/math-neon) | MIT | calcul |
| [taiHEN](https://github.com/yifanlu/taiHEN) | MIT | liaison avec le système |
| [VitaSDK](https://vitasdk.org) et ses bibliothèques | diverses, libres | compilation |

Aucune n'est recopiée ici : `construire.py` les prend chez leurs auteurs, à une version précise, et les compile sur l'ordinateur de chacun. Comme
le projet ne distribue pas de programme compilé, les obligations liées à cette distribution ne se posent pas pour lui ; elles se poseraient à qui
donnerait le sien.

Aucun code du projet Spider2Decomp n'est repris : il n'a pas de licence. Il a servi de documentation, pour comprendre le rôle de certaines
fonctions.

## Un ayant droit nous lit

Ouvre un ticket ou écris au propriétaire du dépôt : ce qui pose problème sera retiré sans discuter.
