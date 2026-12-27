# SM2 Vita

Jouer à **ton propre disque PS2** de *Spider-Man 2* (Treyarch, 2004) sur **PS Vita**. — [English](README.en.md)

SM2 Vita est un moteur écrit pour ce projet, en C++17. Il lit les fichiers de ton disque : la ville, les personnages, les missions, les sons et
les films en viennent, au moment de jouer.

**Ici, il n'y a ni le jeu, ni programme prêt à installer.** Ce dépôt contient le code et un programme de fabrication. Tu apportes ton disque, tu
lances une commande sur ton ordinateur (Mac, Windows ou Linux), et elle fabrique chez toi les fichiers à copier sur ta console.

Projet d'amateurs, gratuit, sans lien avec Marvel, Activision, Treyarch ou Sony. Lis [MENTIONS.md](MENTIONS.md) avant de partager quoi que ce soit.

## En bref

```
ton disque PS2  ──▶  Jeu/disque.iso  ──▶  construire  ──▶  pour_la_vita/  ──▶  ta PS Vita
```

1. [Prépare la console et l'ordinateur](#1-ce-quil-faut)
2. [Copie ton disque dans `Jeu/`](#2-copier-ton-disque)
3. [Lance la fabrication](#3-lancer-la-fabrication)
4. [Copie deux éléments sur la Vita](#4-copier-sur-la-vita)

## 1. Ce qu'il faut

| | |
|---|---|
| **Le jeu** | ton disque PS2 de Spider-Man 2. Seule la version **SLES-52372** (Europe, PAL) a été essayée ; le numéro est sur la tranche du boîtier |
| **La console** | une PS Vita avec HENkaku ou h-encore, [VitaShell](https://github.com/TheOfficialFloW/VitaShell), et `libshacccg.suprx`, que [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D) installe. 1,5 Go libres |
| **L'ordinateur** | un lecteur de DVD, une connexion à Internet pour la première fois, 4 Go libres en plus de l'image du disque |
| **Python 3.8 ou plus** | Mac : `xcode-select --install` · Windows : `winget install Python.Python.3.12` · Linux : déjà là le plus souvent |
| **ffmpeg** (pour les films) | Mac : `brew install ffmpeg` · Windows : `winget install Gyan.FFmpeg` · Linux : `sudo apt install ffmpeg` |

Sans ffmpeg, tout le reste se fait et le jeu se joue sans ses films. Le compilateur et les bibliothèques n'ont pas à être installés : la
fabrication les télécharge, les contrôle et les garde dans le dossier `build/`, sans toucher au reste de l'ordinateur.

Prends ensuite ce dépôt : bouton vert « Code », « Download ZIP », puis décompresse ; ou `git clone`.
Sous Windows, mets-le dans un dossier au nom court, sans accent ni espace, comme `C:\sm2vita`.

## 2. Copier ton disque

Il faut une image complète du DVD (3 à 4 Go), rangée dans le dossier `Jeu/` du projet. Le nom du fichier n'a pas d'importance.

**Mac.** Mets le disque, ouvre *Utilitaire de disque*, choisis le disque dans la colonne de gauche, puis Fichier → Nouvelle image → Image de
« … ». Format : **Master CD/DVD**. Range le fichier `.cdr` obtenu dans `Jeu/`.

**Windows.** Avec [ImgBurn](https://www.imgburn.com) : *Create image file from disc*, destination `Jeu\disque.iso`.

**Linux.** Disque inséré :

```sh
mkdir -p Jeu && dd if=/dev/sr0 of=Jeu/disque.iso bs=2M status=progress
```

## 3. Lancer la fabrication

| Système | Le plus simple | Ou dans un terminal, depuis le dossier du projet |
|---|---|---|
| **Mac** | double-clic sur `construire.command` ; s'il est refusé : clic droit, Ouvrir | `python3 construire.py` |
| **Windows** | double-clic sur `construire.bat` | `py construire.py` |
| **Linux** | | `python3 construire.py` |

Ce qui se passe, sans rien d'autre à faire :

| Étape | Résultat | La première fois |
|---|---|---|
| Ton disque | version contrôlée, `AMALGA.PAK` (236 Mo) | moins d'une minute |
| Sons, voix, musiques | `SONS.PAK` (930 Mo) | quelques minutes |
| Films | huit films convertis pour la Vita (160 Mo) | cinq à vingt minutes |
| Compilateur | VitaSDK, version précise, 100 Mo téléchargés | selon la connexion |
| Bibliothèques | cinq, prises à leurs auteurs et compilées sur place | deux à cinq minutes |
| Programme | `sm2vita.vpk`, avec les images de ton disque pour l'écran d'accueil | deux à cinq minutes |

Tu peux arrêter et relancer : ce qui est fini n'est pas refait. S'il manque quelque chose, le message dit quoi et comment l'obtenir.

<details><summary>Options</summary>

| Option | Effet |
|---|---|
| `construire.py CHEMIN/disque.iso` | prendre une image rangée ailleurs que dans `Jeu/` |
| `--verifier` | dire ce qui est prêt et ce qui manque, sans rien faire |
| `--langue EN` | textes du jeu en FR, EN, DE, ES ou IT ; sinon, la langue de l'ordinateur |
| `--voix DE` | voix, parmi celles du disque ; sinon, celles de la langue des textes |
| `--sans-films`, `--sans-sons` | laisser de côté les films, ou tous les sons |
| `--accueil-neutre` | garder l'écran d'accueil neutre |
| `--programme` | seulement le programme, sans disque |
| `--donnees` | seulement les fichiers du disque, sans compiler |
| `--refaire` | recommencer les fichiers du disque |

Les textes que nous avons ajoutés (menus du portage, aide des touches) sont en français, quelle que soit la langue choisie.

</details>

## 4. Copier sur la Vita

Tout est dans `pour_la_vita/` :

1. Relie la Vita : dans VitaShell, **Select** ouvre une connexion USB ou FTP.
2. Copie le **dossier `sm2vita`** dans `ux0:data/`. Le fichier doit se trouver exactement ici : `ux0:data/sm2vita/AMALGA.PAK`.
3. Copie **`sm2vita.vpk`** où tu veux sur la console, puis ouvre-le avec VitaShell pour l'installer.
4. Lance « SM2 Vita ». Le premier démarrage repère les quartiers : il est plus long que les suivants.

**Ces fichiers viennent de ton disque. Ils sont pour toi : ne les publie pas, ne les envoie à personne.** Le `vpk` porte lui aussi des images du
disque. Quelqu'un d'autre veut y jouer ? Donne-lui l'adresse de ce dépôt.

### Mettre à jour

Reprends le dépôt (ou `git pull`), relance la fabrication, installe le nouveau `vpk` par-dessus. Les parties enregistrées restent. Les fichiers du
disque ne sont à recopier que si la fabrication les a refaits.

## Où en est le portage

| Partie | État |
|---|---|
| Ville, balancement, murs, combat, armes, missions d'histoire, volontariat, pizzas, courses, arènes, arcade, magasins, repaires, costumes, sauvegardes, films, voix, musique | faits |
| Les missions de l'histoire, de la première à la fin | jouées jusqu'au bout par un héros automatique sur PC ; pas encore toutes finies à la main sur la console |
| Fluidité | autour de 50 images par seconde mesurées sur Vita à la version 00.26, allégé depuis |
| Combats | points de vie, dégâts de chaque coup, armes et consignes des groupes d'adversaires sont lus sur ton disque. Les chances de toucher, les salves et les décisions des grands adversaires restent les nôtres |
| Effets | brume, flammes, fumée, éclairs, éclats des coups, sorts et gerbes d'eau : les 145 systèmes de particules du disque, avec moins de grains que sur PS2 quand ils couvriraient trop l'écran |
| Fabrication (`construire.py`) | faite de bout en bout sous Linux (x86-64 et ARM) et sous Wine ; pas encore sur un vrai Mac ni un vrai Windows |
| New Nintendo 2DS XL | pas commencé |

## Commandes

| Commande | Effet |
|---|---|
| Manche gauche, manche droit | bouger, regarder |
| Croix | sauter ; garder appuyé pour charger le saut |
| R | toile. Balancement facile : tenir, puis lâcher ou sauter. Normal : une pression lance le fil, Croix le lâche |
| L | sprint, et plus d'élan au bout de la toile |
| Rond maintenu en allant vers un mur | s'y coller ; Rond de nouveau, manche au repos, pour lâcher ; Croix pour en sauter |
| Carré, Rond, Triangle | frapper, esquiver, tirer la toile sur un adversaire |
| Triangle maintenu sur un adversaire englué, puis manche gauche | le lancer dans cette direction |
| Carré près de quelqu'un, d'un marqueur, d'un comptoir | parler, lire l'astuce, commencer la course, acheter |
| Flèche haut | réflexes d'araignée, tant que la jauge bleue n'est pas vide |
| Flèche bas | liste des tâches du chapitre |
| Select | zoom de la mini-carte |
| Start | pause : carte, objectifs, options, costumes, sauvegarde, réessayer ; passe aussi une scène ou un film |
| Pavé arrière, double appui à gauche | cacher ou montrer l'aide des touches |
| Pavé arrière, double appui à droite | cacher ou montrer les images par seconde |

Six parties au plus, chacune dans son emplacement, enregistrées toutes seules.

### À faire dans la ville

| Lieu ou icône | Ce qui s'y passe |
|---|---|
| Passant sous une icône verte | il demande de l'aide : blessé à porter à l'hôpital, ouvrier suspendu, voiture volée, embuscade, bateau qui coule… |
| Icône rouge au bord de l'écran | un délit de rue tout proche |
| Pizzeria (chapitre 2) | livraisons contre la montre, en Peter Parker |
| Marqueur bleu | une course ; le symbole bleu montre l'étape suivante |
| Portes des magasins, conduit du Bugle | elles s'ouvrent à l'approche ; au Bugle, on devient Peter Parker |
| Salle d'arcade, arène, repaires | jeux d'adresse, combats contre la montre et contre des chefs, bandes à déloger |

## Pour qui veut modifier le code

`python3 construire.py --programme` ne demande pas de disque et ne recompile que ce qui a changé. Avec un [VitaSDK](https://vitasdk.org) déjà
installé (`vitaGL`, `vitaShaRK`, `SceShaccCgExt`, `mathneon`, `taihen`) et CMake, ceci fait la même chose :

```sh
cmake -S engine/plateformes/vita -B build/vita && cmake --build build/vita
```

Les réglages du programme sont à un seul endroit, `engine/plateformes/vita/CMakeLists.txt` : `construire.py` les y lit. Si `vita-elf-create` dit
« segment 1 overlaps », la fin du code tombe juste avant une limite de 64 Ko : changer un peu la taille du programme suffit.

### Vérifier

Aucun de ces contrôles ne demande un fichier du jeu.

```sh
python3 tests/test_outils.py                                                         # attendu : 57 vérifications, 0 erreur
g++ -std=c++17 -O1 engine/core/*.cpp engine/tests/tests.cpp -o tests_sm2 -lpthread
./tests_sm2                                                                          # attendu : 357 vérifications, 0 erreur
python3 tools/verifier_depot.py                                                      # attendu : rien du jeu, publiable
```

Avec ton disque et OSMesa, sous Linux, `engine/tests/essai_vita.sh AMALGA.PAK DOSSIER` compile le programme de la console contre une fausse Vita
et le joue sans console ; `engine/app/` contient de petits programmes de mesure.

### Le dépôt

| Dossier | Contenu |
|---|---|
| `engine/core/` | le moteur : archive, textures, modèles, ville, animations, collisions, joueur, combat, machine à scripts, sons |
| `engine/plateformes/` | affichage OpenGL commun, programme de la Vita |
| `engine/tests/`, `tests/` | tests sur des données fabriquées, fausse Vita |
| `construire.py`, `.bat`, `.command` | la fabrication, de ton disque aux fichiers de la console |
| `tools/` | lecture du disque, conversion des sons et des films, contrôle avant publication ; chaque outil s'emploie aussi seul |
| `notes/registre.md` | ce qui est établi sur le jeu, avec sa provenance et son degré de certitude |
| `notes/publier.md` | mettre ce dépôt en ligne, pas à pas |
| `Jeu/`, `extract/`, `build/`, `pour_la_vita/` | ton disque et ce qui en vient : ignorés par git, à ne jamais ajouter |

Les missions ne sont pas réécrites : le moteur exécute les scripts du disque, dans une machine refaite pour ce projet. C'est ce qui garde leur
ordre et leur déroulement.

## Un souci ?

- **Le jeu ne démarre pas, ou s'arrête** : regarde la fin de `ux0:data/sm2vita/journal.txt`. Il est effacé à chaque lancement ; copie-le d'abord.
- **Écran noir ou fermeture dès le début** : `ux0:data/sm2vita/AMALGA.PAK` n'est pas à sa place, ou `libshacccg.suprx` manque.
- **Ni voix ni musique** : `SONS.PAK` manque dans `ux0:data/sm2vita/`.
- **La fabrication s'arrête** : relance-la, elle reprend où elle en était ; `--verifier` dit ce qui manque.
- **Écran noir au premier film** : les films sont facultatifs ; sans eux, le jeu passe à la suite.
- **Un ticket utile** contient ton système, la version, le lieu, la mission, les dernières lignes du journal. Jamais de fichier du jeu, de `vpk` ni de vidage de mémoire.

## Contribuer

Les propositions sont bienvenues, à trois conditions : aucun fichier ni extrait du jeu et aucun programme tout fait, aucun code décompilé ou venu d'un projet sans licence, et
les contrôles ci-dessus qui passent. Une valeur ou une règle du jeu se note dans `notes/registre.md` avec sa provenance.

## Contributeurs

- [aripoum92](https://github.com/aripoum92) : le projet, la direction, les essais sur la console
- [Claude Code](https://claude.com/claude-code) (Anthropic) : une grande partie du code, des outils et de la documentation

## Licence et remerciements

Code et textes du projet : [MIT](LICENSE). Bibliothèques, marques et limites : [MENTIONS.md](MENTIONS.md).
Merci à Rinnegatamante (vitaGL, vitaShaRK, math-neon), bythos14, yifanlu et à l'équipe de VitaSDK, sans qui rien de tout cela ne tournerait.
