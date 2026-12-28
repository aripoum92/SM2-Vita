<div align="center">
  <img src="docs/logo.svg" alt="Logo de SM2 Vita" width="260">

  # SM2 Vita

  **Joue à Spider-Man 2 (PS2, 2004) sur ta PS Vita, avec ta propre copie du jeu.**

  [English](README.md) · Français
</div>

Salut ! Le but de ce projet est simple : jouer à Spider-Man 2, la version PS2, sur la PS Vita, avec un jeu le plus identique possible à l'original
et fluide au maximum. J'ai le DVD et je voulais y jouer sur ma Vita OLED, c'est parti de là.

Ce n'est pas un émulateur. C'est un nouveau moteur, fait pour ce projet, qui lit la ville, les personnages, les missions, les sons et les films
directement dans les fichiers de ton disque.

> **Pour que ce soit bien clair : le jeu n'est pas ici, et il n'y a pas de vpk non plus.**
> Tu viens avec ta propre copie du jeu, tu lances le programme, et il fait tout le reste sur ton ordinateur (Mac, Windows ou Linux).

## Comment ça marche

1. [Prépare ta Vita et ton ordinateur](#1-ce-quil-te-faut)
2. [Copie ton disque sur ton ordinateur](#2-copie-ton-disque)
3. [Lance le programme](#3-lance-le-programme)
4. [Copie le résultat sur ta Vita](#4-copie-le-tout-sur-ta-vita)

La première fois, ça prend entre 15 et 40 minutes, et c'est surtout de l'attente.

## 1. Ce qu'il te faut

**Le jeu**
- Ton disque PS2 de Spider-Man 2. J'ai testé seulement la version européenne, **SLES-52372** (le numéro est sur la tranche du boîtier). Avec une
  autre, je ne peux rien promettre.

**Sur la Vita**
- HENkaku ou h-encore
- [VitaShell](https://github.com/TheOfficialFloW/VitaShell)
- `libshacccg.suprx`, que [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D) installe pour toi
- 1,5 Go de libre

**Sur l'ordinateur**
- Un lecteur de DVD
- Une connexion Internet (seulement la première fois)
- 4 Go de libre, en plus de la copie de ton disque
- Python et ffmpeg :

| | Python 3.8 ou plus | ffmpeg (seulement pour les films) |
|---|---|---|
| **Mac** | `xcode-select --install` | `brew install ffmpeg` |
| **Windows** | `winget install Python.Python.3.12` | `winget install Gyan.FFmpeg` |
| **Linux** | déjà là en général | `sudo apt install ffmpeg` |

Sans ffmpeg tu peux quand même jouer, tu n'auras juste pas les films.

**Et bien sûr, ce projet :** bouton vert **Code** en haut de la page, puis **Download ZIP**, et tu le décompresses. Sous Windows, mets-le dans un
dossier avec un nom court et sans espace, comme `C:\sm2vita`.

## 2. Copie ton disque

Il faut une copie complète du DVD dans un seul fichier (3 à 4 Go). Dans le dossier du projet, crée un dossier `Jeu` et mets le fichier dedans. Le
nom du fichier n'a pas d'importance.

**Mac :** ouvre Utilitaire de disque, clique sur le disque à gauche, puis Fichier → Nouvelle image. Choisis le format **Master CD/DVD**. Tu obtiens
un fichier `.cdr`.

**Windows :** avec [ImgBurn](https://www.imgburn.com), choisis *Create image file from disc*. Tu obtiens un fichier `.iso`.

**Linux :** depuis le dossier du projet :

```sh
mkdir -p Jeu && dd if=/dev/sr0 of=Jeu/disque.iso bs=2M status=progress
```

## 3. Lance le programme

| | Le plus simple | Dans un terminal, depuis le dossier du projet |
|---|---|---|
| **Mac** | double-clic sur `construire.command` | `python3 construire.py` |
| **Windows** | double-clic sur `construire.bat` | `py construire.py` |
| **Linux** | | `python3 construire.py` |

Si ton Mac refuse le double-clic, prends la commande du terminal, elle fait exactement la même chose.

Ensuite tu le laisses faire. Il vérifie ton disque, prépare les sons et les films, télécharge ce qu'il lui faut et fabrique le jeu pour la Vita.
S'il manque quelque chose, il te dit quoi et comment l'avoir. Tu peux l'arrêter et le relancer quand tu veux, il ne refait pas ce qui est déjà fait.

<details>
<summary><b>Options</b> (choisir la langue, enlever les films...)</summary>

Tu les ajoutes à la fin de la commande du terminal, par exemple `python3 construire.py --langue EN`.

| Option | Ce que ça fait |
|---|---|
| `--langue EN` | langue des textes du jeu : FR, EN, DE, ES ou IT. Sinon, celle de ton ordinateur |
| `--voix DE` | langue des voix, si elle est sur ton disque |
| `--verifier` | te dit seulement ce qui est prêt et ce qui manque |
| `--sans-films` | pas de films |
| `--sans-sons` | aucun son |
| `--refaire` | refait les fichiers du disque depuis le début |
| `--francais` | messages du programme en français |
| `CHEMIN/disque.iso` | prend une copie du disque qui n'est pas dans `Jeu` |

Les menus que j'ai ajoutés sont seulement en français pour l'instant, peu importe la langue choisie.

</details>

## 4. Copie le tout sur ta Vita

Quand c'est fini, tout est dans le dossier `pour_la_vita` :

1. Connecte ta Vita : dans VitaShell, appuie sur **Select** pour ouvrir la connexion USB ou FTP.
2. Copie le **dossier `sm2vita`** dans `ux0:data/`. Vérifie que tu as bien `ux0:data/sm2vita/AMALGA.PAK`, exactement à cet endroit.
3. Copie **`sm2vita.vpk`** où tu veux sur la Vita, puis ouvre-le avec VitaShell pour l'installer.
4. Lance **SM2 Vita**. Le premier démarrage est plus long que les suivants, c'est normal.

**Ces fichiers viennent de ton disque, donc garde-les pour toi**, le vpk aussi. Si un ami veut jouer, envoie-lui le lien de cette page et il fera
la même chose avec son propre disque.

**Pour mettre à jour :** retélécharge le projet, copie dedans tes dossiers `Jeu`, `build` et `pour_la_vita`, relance le programme et installe le
nouveau vpk par-dessus l'ancien. Tes sauvegardes restent sur la Vita.

## Commandes

| Touche | Ce que ça fait |
|---|---|
| Stick gauche / stick droit | bouger / regarder autour |
| Croix | sauter (reste appuyé pour sauter plus haut) |
| R | se balancer avec la toile |
| L | sprinter, et plus de vitesse à la fin du balancement |
| Rond maintenu en allant vers un mur | se coller au mur. Lâche le stick et appuie sur Rond pour tomber, Croix pour sauter |
| Carré | frapper. Et aussi parler, lancer une course ou acheter quand tu es à côté |
| Rond | esquiver |
| Triangle | tirer la toile sur un ennemi. Reste appuyé, puis pousse le stick gauche pour le lancer |
| Flèche haut | réflexes d'araignée, tant que la jauge bleue n'est pas vide |
| Flèche bas | liste de ce qu'il faut faire dans le chapitre |
| Select | zoom sur la mini-carte |
| Start | pause : carte, options, costumes, sauvegardes... Ça passe aussi une scène ou un film |
| Pavé tactile arrière, double appui à gauche | afficher ou cacher l'aide des touches |
| Pavé tactile arrière, double appui à droite | afficher ou cacher les images par seconde |

Il y a deux façons de se balancer, et tu choisis dans les options. **Facile :** tu maintiens R, puis tu lâches ou tu sautes. **Normal :** tu appuies
sur R pour lancer la toile, et sur Croix pour lâcher.

## Où en est le projet

**Ce qui est là :** toute la ville, le balancement, l'escalade, les combats, les missions de l'histoire, l'aide aux passants, les pizzas, les
courses, les arènes, l'arcade, les magasins, les repaires, les costumes, les sauvegardes, les films, les voix et la musique.

**Ce qui n'est pas fini ou pas complètement testé :**
- L'histoire va de la première à la dernière mission avec un joueur automatique sur ordinateur, mais toutes les missions n'ont pas encore été finies
  à la main sur la Vita. Si tu es bloqué quelque part, dis-le-moi.
- Dans les combats, la vie et les dégâts viennent de ton disque, mais une partie du comportement des ennemis est de nous.
- La dernière fois que j'ai mesuré, ma Vita était autour de 50 images par seconde. Ça a été allégé depuis, mais ça peut encore baisser à certains
  endroits.
- Le processus complet avec un vrai disque a été fait seulement sous Linux. La fabrication du programme marche aussi sous Windows. Si tu essaies sur
  Mac ou Windows, dis-moi comment ça s'est passé.

## Un problème ?

| Ce qui se passe | Quoi faire |
|---|---|
| Le jeu se ferme ou reste noir au démarrage | vérifie que `ux0:data/sm2vita/AMALGA.PAK` est au bon endroit et que `libshacccg.suprx` est installé |
| Pas de voix ni de musique | il manque `SONS.PAK` dans `ux0:data/sm2vita/` |
| Pas de films | il manque le dossier `films` dans `ux0:data/sm2vita/`, ou ffmpeg n'était pas installé |
| Le programme s'arrête sur l'ordinateur | relance-le, il reprend où il en était. `--verifier` te dit ce qui manque |
| Le jeu plante | copie `ux0:data/sm2vita/journal.txt` avant de relancer, parce qu'il est effacé à chaque démarrage |

Si ça ne marche toujours pas, ouvre une **issue** avec ton système, la version, où tu étais dans le jeu et les dernières lignes de `journal.txt`.
Mais ne poste jamais un fichier du jeu, un vpk ou un fichier de crash (`.psp2dmp`), parce qu'ils contiennent des morceaux du jeu.

## Pour les développeurs

<details>
<summary><b>Fabrication, tests et dossiers</b></summary>

Pour fabriquer seulement le programme, sans disque :

```sh
python3 construire.py --programme
```

Les tests n'ont besoin d'aucun fichier du jeu :

```sh
python3 tests/test_outils.py                    # attendu : 57 vérifications, 0 erreur
g++ -std=c++17 -O1 engine/core/*.cpp engine/tests/tests.cpp -o tests_sm2 -lpthread
./tests_sm2                                     # attendu : 357 vérifications, 0 erreur
python3 tools/verifier_depot.py                 # vérifie que rien du jeu n'est dans le dépôt
```

| Dossier | Ce qu'il y a dedans |
|---|---|
| `engine/core/` | le moteur : ville, personnages, collisions, combats, machine à scripts, sons |
| `engine/plateformes/` | l'affichage et le programme de la Vita |
| `tools/` | lecture du disque, conversion des sons et des films |
| `tests/`, `engine/tests/` | les tests, avec des données fabriquées pour eux |
| `notes/registre.md` | tout ce qu'on a trouvé sur le jeu, et à quel point on en est sûr |
| `Jeu/`, `extract/`, `build/`, `pour_la_vita/` | ton disque et ce qui en vient : ignorés par git, à ne jamais ajouter |

Les missions ne sont pas réécrites : le moteur exécute les scripts de ton disque, et c'est ça qui garde l'ordre d'origine.

Les contributions sont les bienvenues. Je demande juste trois choses : rien du jeu et aucun vpk, pas de code décompilé ou venu d'un projet sans
licence, et des tests qui passent.

</details>

## Qui a fait ça

- [aripoum92](https://github.com/aripoum92) : l'idée, la direction et les tests sur la console
- [Claude Code](https://claude.com/claude-code) (Anthropic) : une grande partie du code, des outils et de la documentation

Un grand merci à Rinnegatamante (vitaGL, vitaShaRK, math-neon), bythos14, yifanlu et à l'équipe de VitaSDK. Sans eux, rien de tout ça ne tournerait.

C'est un projet de fan, gratuit, sans lien avec Marvel, Sony, Activision ou Treyarch. Le code est sous [licence MIT](LICENSE), et les détails légaux
sont dans [MENTIONS.md](MENTIONS.md).
