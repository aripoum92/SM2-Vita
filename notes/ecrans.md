# Films, écrans et parties

## MOVIESP.PAK (confirmé : 8 films lus et convertis)
Répertoire à 0x258, une entrée de 0x28 octets : nom (0x1C), genre 0x1A000000, position, taille ; données à partir du mot 0x18 (0x800).
Un film = « ipum », taille, largeur et hauteur (16 bits), nombre d'images, puis les images de la puce IPU de la PS2. 512 x 512, montrées en 4:3
(déduit : l'image utile d'openingmovie, 512 x 308, donne alors 2,22:1). 25 images par seconde : hypothèse (disque européen), à vérifier avec la durée des sons.

| Film | Durée à 25/s | Appelé par |
|---|---|---|
| ACTIVISION, TREYARCH | 10,4 et 10,5 s | lancement, dans cet ordre (exécutable, 0x003561F0) |
| ATTRACT_1, ATTRACT_2 | 61 et 73 s | attente au titre, l'un ou l'autre, passables (0x003562FC) |
| OPENINGMOVIE | 74 s | STORY_01, `play_movie` |
| MNC | 57 s | STORY_14, `tell_story_go_to_theater` |
| REACTOREXPLOSION | 111 s | STORY_17 |
| FINALE | 179 s | STORY_37 |

- La native 0.168(nom) joue un film : lu dans l'exécutable (0x004702C0 appelle 0x0038D7E0). Elle rend 1 après le film ; si la variable
  0x006094E0 n'est pas nulle, elle rend 0 sans rien jouer (sens de la variable : inconnu).
- Le son est à part : 0x0038D7E0 reçoit (film, son, passable) et la native donne deux fois le même nom. Le son porte donc le nom du film ; sa banque dans
  SOUNDS.PAK n'est pas vérifiée (fichier absent ici). `tools/films.py` cherche dans toutes.

## Panneaux d'interface, type 0x0E (confirmé : 4 des 7 fichiers relus en entier, PM_ALL, MC_ALL, MAIN_MAP, CHAPTER_TITLES ; PM_SPIDER sans texte)
En-tête : 0x14 et 0x1C et 0x24 = 0x01000000 + nombre (…, éléments, textes). Pointeurs de l'outil d'origine à 0x28 (4 octets par élément), éléments à 16 octets près.
- Élément : matrice 4x4 ; 0x44 visible ; 0x54 centre ; 0x60 nombre de morceaux ; morceaux à 0x80 ; un mot ; longueur du nom ; nom.
- Morceau, 0xA8 octets : 4 points relatifs (x, y, z) ; 4 opacités ; à 0x40, 4 sommets d'écran (x, y, u, v, RVBA) ; à 0x90 profondeur (grande = derrière) ;
  à 0x94 drapeaux (0xC0 aplat, 0xC2 image).
- Texte : 0x70 place, 0x78 échelle, 0x88 couleur (ARVB : hypothèse, le jaune des titres), 0x94 profondeur, 0xB8 longueur du nom puis nom ; un texte sur
  plusieurs lignes (0xB0 = -1) a 0x40 octets de plus avant le nom. Écran de 640 x 480 ; y = milieu de la ligne (hypothèse : les cases à cocher sont alors en face).
- L'image d'un élément n'est pas nommée : c'est l'exécutable qui la donne. IGO_GAUGE (jauge du héros) n'est lu qu'au début : éléments d'un autre genre à comprendre.
- PM_ALL : top/bottom/frame/line/reticle/arrow = cadre ; mi_ missions ; sl_ sauvegardes et clavier ; opt_ options ; con_ manettes ; st_ statut.
  PM_SPIDER : l'araignée du fond, centrée sur (0, 0). MC_ALL : fin de mission.

## Textes des menus
GLOBALTEXT_* : les 214 premiers (1 211 - 997) sont ceux des menus : 12 APPUYER SUR START, 45 CHAPITRE, 163 à 167 onglets, 171 à 173 sauvegarder, charger, nouvelle partie,
19 à 27 résultats, 46 à 48 confirmations. `Monde::texte(n - 214)` les rend.

## Parties
`partie_auto.sav`, `partie_1.sav` à `partie_3.sav` : « SM2V », version, 0x60 octets de présentation, CRC-32, puis le contenu de l'ancien partie.bin (« SMP1 »).
Chapitre = variable de la partie 0xD88 + 1. `reglages.txt` : une ligne « nom=valeur » par réglage. `plan.bin` : la carte entière, faite à la première ouverture.
