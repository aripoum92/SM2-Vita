# HISTOIRE : notes pour écrire l'histoire dans le moteur (25 décembre 2026)

Statuts : **lu** = vu dans le script ou la table du disque ; *hyp.* = déduit de l'emploi, à vérifier en marche. GV[x] = variable commune (`partage(0)`), SV[x] = variable de la partie (`partage(1)`), x = place en octets, hexadécimal.
Les textes du jeu ne sont pas recopiés ici. Rien de ce qui suit n'a encore été essayé dans le moteur.

## 1. Table des missions (ressource 0x15 de CITY) — lu, 13 056 octets, lecture juste jusqu'à la fin
En-tête 201 positions, **58 plans de caméra**, 65 repères, **1 ancrage**, 0 nombre, 0 texte, 0, 49 missions (32 d'histoire, 5 + 4 + 8 arènes).
- Liste 1, 24 octets : `cible` puis `oeil`. Native 0.127(i) rend la fiche, 13.0 la cible, 13.1 l'œil. Emploi lu : 6.137 (placer) avec 13.1, 6.39 (viser) avec 13.0. Missions : tutorial_00 5, tutorial_01 4, story_04 26, story_09 9, story_22 5, story_27 9.
- Liste 3, 48 octets : quatre V3. 0.128(i) rend la fiche, 14.0 le premier point (lu : story_14 y pose le héros, dans le Bugle). Les trois autres ne sont lus par aucun script ; second point, avant (unitaire), haut (0, 1, 0) : *hyp.*
- Les « paquets » de 12 octets sont des **conditions** : variable, valeur, genre. Genre : 0x40 variable SV sinon GV ; 0x200 comparée à un nombre, 0x80 à une SV, 0x100 à une GV (lu dans la fonction qui remplace les places par des adresses). Bits bas 1 = égal (sûr par le sens) ; 4 (vm_fracas : SV[D6C] et 17) et 0x10 : non établis.
- Histoire : GV[2C] = 8 **et** SV[D6C] = numéro (11 au lieu de 8 pour les didacticiels). Arènes : GV[2C] = 0, GV[3F4] = 1, GV[3F8 | 3FC | 400] = 1 (chrono | endurance | chef), GV[404] = rang.
- Fiche +0 et +4 : distances mini et maxi du joueur (30 à 150 pour les délits, 5 pour une course, 0 ou 10 050 pour l'histoire) — *hyp.*, cohérent avec les 24 autres sortes.
- En C++ : `CasMission::plans`, `ancrages`, `conditions`, et `numero_histoire(cas)`.

## 2. Enchaînement par CITY — lu
`laundry_list_manager` lance `snoopy_loop` : `story_state_engine_check()` à chaque image. SV[D88] = liste de tâches (0 à 16, chapitre affiché = +1), SV[D6C] = prochaine mission.
1. Liste et numéro concordent, condition vraie, `is_it_ok_to_start_story_now()` (GV[2C] = 0 et pas de titre en cours, s8c = 0) : GV[18] = 0, GV[2C] = 8 (ou 11). Le moteur lance alors `story_NN`, paquet `PK_STORY_NN`, fonction `_story_nn(0)`.
2. La mission met SV[24] = 1, SV[28] = numéro, tourne tant que GV[2C] = 8, puis au succès : SV[D6C] suivant, GV[2C] = 2, position gardée en SV[64], 0.213 (sauver), 0.287 (fin) ; son destructeur remet GV[2C] = 0 et lève SIGNAL_18.
3. Liste finie : SV[D88] + 1, compteurs 10BC à 10EC remis à 0, liste affichée, magasins ouverts, signal 2 sur MARKY_CAM → titre du chapitre (GV[2C] = 12, textes 451 + liste).
Échec : 0.35. GV[18] = point de reprise dans la mission (0, 1, 2), GV[428] sa position ; le script sait repartir de chacun. Que le moteur relance avec GV[18] gardé : *hyp.*

Autres variables : SV[10EC] points de la liste, SV[1DDC] points depuis le début, SV[C] heure en secondes et SV[8] temps de jeu (jamais écrits par les scripts, donc par le moteur : *hyp.*), SV[1C]/SV[20] heure à ne pas dépasser, SV[1DE4]/[1DE8] chrono de mission, SV[20CC] niveau de vitesse acheté, GV[408] délits permis, GV[3EC] missions des passants permises, GV[474] = 1 dans les bureaux du Bugle (mis par `step_into_bugle`) : une liste ne se termine pas tant qu'on y est, GV[30] arrêt général, GV[1C] démarrage en cours, GV[740], [744], [748] déclencheur, icône et repère du « va à ».

**Tâches par liste** (place = départ + 4 × liste) : E58 délits, F24 jetons photo, FAC points, FF0 « va à », 1078 achat, E14 missions, F68 bases. Compteurs : 10D4, 10D8, 10EC, 10DC, 10E4.

| Ch. (liste) | Titre | Points | Va à | Achat | Autre | Missions, et ce qui les déclenche |
|---|---|---|---|---|---|---|
| 1 (0) | Les choses changent | | | | bases | 00 d'emblée ; tutorial_00 aussitôt |
| 2 (1) | Un jour comme un autre | | | 2 vitesse | 1 délit | tutorial_01 ; 01 quand délit et achat sont faits (tutorial_01 les compte lui-même) |
| 3 (2) | La ponctualité est une vertu | 2000 | 1 pizzeria | | | 02 après 14 h 12 ; 03 à plus de 1000 points ; 04 liste finie |
| 4 (3) | Une journée de travail bien remplie | 3000 | 0 Bugle | 3 | | 05 en entrant au Bugle ; 05b aussitôt |
| 5 (4) | Les grands esprits | 2000 | 6 Octavius | 10 grappin | | 06 en arrivant |
| 6 (5) | Le chat et la souris | 2000 | 4 MJ | 4 | 5 photos | 09 dès les 5 photos |
| 7 (6) | Orgueil et préjugés | 3000 | 0 Bugle | | | 10 en arrivant |
| 8 (7) | Sucre et épices | 3000 | 6 Octavius | 5 | | 11 en arrivant ; 12, 13 à la suite |
| 9 (8) | Les extraterrestres attaquent | | 0 Bugle | | | 14 en arrivant ; 15, 16 à la suite |
| 10 (9) | Quand les bons deviennent mauvais | 3000 | | 6 | | 17 à plus de 600 points ; 19 liste finie |
| 11 (10) | Les dessous du crime | 4000 | 8 May, banque | | | 22 en arrivant |
| 12 (11) | Des événements de choc | 4000 | 3 chez Peter | | | 27 en arrivant ; 28 à la suite |
| 13 (12) | Table rase | 4000 | 0 Bugle | | | 29 en arrivant ; 30 à la suite |
| 14 (13) | Des ponts en feu | 3000 | | | | 32, 33, 34 à la suite |
| 15 (14) | Sauver la ville | | 3 chez Peter | | | 35 en arrivant ; 36, 37, 38 à la suite |
| 16 (15), 17 (16) | Premier, deuxième jour du reste de ta vie | 50 000, puis | | | 1 mission | plus d'histoire (SV[D6C] = 42), arènes |

« Va à » : 0 (771, 87, 39) r 2, lance la mission ; 1 (-256, 1, -757) r 5 ; 2 égouts (-660, 1, 157) r 15 ; 3 (1321, 13, -25) r 10 ; 4 (1566, 2, 361) r 2 ; 5 magasin (-222, 1, -473) r 3 ; 6 (-805, 33, -323) r 60 ; 8 (-715, 1, 439) r 60 ; 9 stade (-664, 1, -227) r 10. Arrivée = 10DC + 1 ; `goto_here` : natives 31.7 (rayon), 31.4, 31.0.
Rideau de zone (0.195) : 0 pour la liste 0, 1 pour la liste 1, 12 ensuite (lu) ; les limites exactes sont à trouver.

## 3. Les 32 missions, dans l'ordre
M = natives manquantes nécessaires / manquantes en tout (comptées le 25/12 avec le moteur principal, 168 natives). Toutes : paquet `PK_<SCRIPT>`. Actions : lu pour 00 à 04 et 06 ; au-delà, déduites des noms de fonctions, scènes et personnages (*hyp.*).

| N° | Script | Lieu | Points | À faire | M |
|---|---|---|---|---|---|
| 0 | story_00 | F49 toit (-165, 35, -427) | | deux scènes : survol, puis affiche de MJ | 10/41 |
| 1 | tutorial_00 | F49 (-180, 130, -416) | | grimper en haut de la tour ; icône ACTIVER : passer le didacticiel (→ n° 3, liste 1 validée) | 11/65 |
| 2 | tutorial_01 | F49 (-158, 1, -462) | 50 | gestes, voiture en fuite, 4 voyous, sac d'argent, **acheter la vitesse au magasin** | 36/72 |
| 3 | story_01 | F54 (-512, 82, -468) | | film `openingmovie`, il est 14 h | 6/11 |
| 4 | story_02 | H76, H71 | 700 | près de l'agent (-1507, 1, -426) : 3 voleurs, 4 autres, puis le porteur ; rendre la mallette, se changer (-1534, 29, -528), Connors. Échec : 200 m | 25/105 |
| 5 | story_03 | E39 (410, 51, -22) | 200 | rejoindre l'anniversaire, se changer, scène ; chrono affiché, aucun échec dans le script | 7/41 |
| 6 | story_04 | D27 → E41, E42, E39 | 900 | se changer près de MJ (1070, 1, -315), scène ; galerie : 8 voleurs ; poursuite de Black Cat (échec à 200 m) | 24/122 |
| 7 | story_05 | D34, bureaux du Bugle | | parler à Jameson, photos | 15/66 |
| 8 | story_05b | D27 (1056, 1, -60) | 1500 | Rhino, voleurs, camion | 24/102 |
| 9 | story_06 | G60 (-811, 34, -328) | | se changer, scène chez Octavius | 9/42 |
| 12 | story_09 | C22 (1315, 65, 229) → E39 | 1000 | poursuite de Black Cat | 17/67 |
| 13 | story_10 | D34, XB | 1500 | triathlon de Quentin Beck | 29/148 |
| 14 | story_11 | G60 | | se changer, scène | 8/35 |
| 15 | story_12 | D35 (780, 4, 231) | 1000 | théâtre de MJ, bijouterie, combat sur voiture | 19/117 |
| 16 | story_13 | C20 → D35 (611, 25, 201) | 1000 | Black Cat, bagarre de ruelle | 15/106 |
| 17 | story_14 | D34, B11, XC | 1200 | théâtre : reporters à sauver, robots de Mysterio | 20/97 |
| 18 | story_15 | K109 (statue) depuis B11 | 2000 | soucoupes et vaisseau | 13/72 |
| 19 | story_16 | C24, XA | 2000 | palais du rire | 20/101 |
| 20 | story_17 | G60, XE | 1500 | réacteur d'Octavius | 12/65 |
| 22 | story_19 | H71, H76, D34 | 500 | robots chez Connors, naissance d'Octopus | 16/80 |
| 25 | story_22 | G63, XF, H73, H79 | 1800 | banque : Octopus, poursuite de l'hélicoptère, tante May | 15/102 |
| 30 | story_27 | C21 → C18, D36, G68 | 800 | répondeur chez Peter, suivre Black Cat | 21/75 |
| 31 | story_28 | B14, XD | 1500 | Shocker | 14/94 |
| 32 | story_29 | D34, D36, Z36 | 800 | Mysterio au magasin | 21/84 |
| 33 | story_30 | D34, G92, XG | 2000 | Shocker avec Black Cat, plates-formes | 18/127 |
| 35 | story_32 | E37, E38, E41, D35 | | vente aux enchères, MJ au théâtre | 24/113 |
| 36 | story_33 | F49, C17 (1575, 50, 346) | 500 | parler à Black Cat, puis MJ | 8/40 |
| 37 | story_34 | A04 (2507, 173, 319) | | scène Harry et Octopus | 9/36 |
| 38 | story_35 | C21, E39I02, H74 | | restaurant, Octopus au métro | 14/66 |
| 39 | story_36 | A04 | | scènes | 9/46 |
| 40 | story_37 | C15, XH | 4000 | combat final, quai | 15/97 |
| 41 | story_38 | F49 | | fin | 4/9 |

Numéros sautés par les missions elles-mêmes : 06 → 12, 09 → 13, 17 → 22, 19 → 25, 22 → 30, 27 → 31, 30 → 35 (lu).

## 4. Natives manquantes des chapitres 1 à 3 (7 missions)
208 manquent (344 pour les 32), dont 52 nécessaires ; les autres peuvent d'abord rendre 0 sans bloquer (*hyp.* : jugé sur leur emploi, pas essayé). « 7/32 » = missions touchées parmi les 7 / parmi les 32.

| Natives | Missions | Sens | Statut |
|---|---|---|---|
| 21.0 (objet, n) | 7/32 | lève SIGNAL_n (n < 32) sur @MFG : 5/6 portes fermées/ouvertes, 9/10 sas, 11/12 début/fin de scène, 14 « s'est changé », 15 aide magasin, 18 fin de mission, 29 scène passée | lu |
| 9.1 (icône, b) | 7/32 | icône allumée ; pendant de 9.3, déjà faite | *hyp.* |
| 0.106 (p) → p | 7/31 | lieu sûr le plus proche, pour la reprise | *hyp.* |
| 0.166 (p, b) | 6/31 | pose le héros en p et recentre le chargement ; suivie de 0.147 ou 0.293 ; b non établi | lu |
| 6.39 (objet, p), 6.38 → p | 6/30, 3/12 | viser un point ; point visé | lu |
| 0.293* | 4/27 | attend que les quartiers soient chargés, 4 images de suite | lu |
| 0.294* (scène) | 4/26 | joue la scène et attend sa fin ; provisoirement : rien, ou un fondu | lu |
| 6.162*, 6.161* (objet, dx, dy, dz, t) | 4/17, 3/9 | glisse en t secondes, repère du monde ; repère de l'objet | lu ; *hyp.* pour les repères |
| 0.140 → s | 3/22 | durée de l'image (chronos) | lu |
| 6.114 (objet, p) | 3/19 | tourner vers p | *hyp.* |
| 0.136 (perso) → IA | 3/15 | sa fiche d'IA, pour les natives 3.x | *hyp.* |
| 6.127 (perso, b), 6.5 (perso, 0) | 3/11, 3/7 | corps ou IA en marche ; non établi | *hyp.* |
| 0.290, 0.164 (quartier) | 2/20, 1/12 | permet, interdit le chargement d'un quartier | *hyp.* fort |
| 0.35* | 2/16 | mission ratée (menu recommencer) | lu pour l'appel |
| 0.54, 12.0* à 12.7, 0.74 | 2/5 | rayon : créer, lancer (masque 1, 2, 4, 16384), point touché 12.4, normale 12.3, bouts 12.6 et 12.7, détruire | *hyp.* fort |
| 32.0, 32.1 | 2/5, 1/9 | longueur, longueur au carré | lu |
| 0.127, 13.0, 13.1, 0.128, 14.0 | 2/4 | plans et ancrages de la table | lu |
| 0.113 (h, mn) | 2/2 | mettre l'heure | lu |
| 0.238, 0.239, 0.240, 0.122 | 2/3, 1/1 | héros sur un mur, ?, saut en cours, option du joueur | *hyp.* |
| 6.44 | 2/3 | objet lâché à la physique | *hyp.* |
| 0.90 (p, b) | 1/6 | ferme (1) ou ouvre (0) le passage d'intérieur en p | *hyp.* |
| 6.132, 6.55 | 1/8, 1/6 | trajet nommé pour une IA ; valeur d'un service d'IA | *hyp.* |
| 6.65*, 6.25, 6.26, 6.3, 6.46, 6.70 | 1/12 au plus | tutorial_01 : monter en voiture, rouler vers p, arrêt, service, cacher, descendre | *hyp.* |
| 6.117, 0.97, 6.156*, 6.160*, 0.168*, 0.114, 31.4, 31.7 | 1 | attache de l'IA, icône d'un perso, teinte en t, taille en t, film, combien de fils portent ce nom, déclencheur actif, son rayon | *hyp.* sauf 31.x (lu) |

Sans effet au début : fondus 0.25, 0.26 (lu), « fondu en cours » 0.146 = 0 (lu) ; caméra des scripts 0.87, 0.78, 0.43 (rendre un objet : la caméra de poursuite) ; bandes noires 0.161 ; pause 0.91 (lu), 0.85, 0.92, 0.79 ; ralenti 6.75 (6.145 existe) ; réflexes 0.248, 0.264 ; préparation des scènes 0.173, 0.174, 6.7, 6.42 ; vitesse de l'heure 0.204 (48 fois le vrai temps d'ordinaire) ; passants 0.82, 0.83, 0.84, 0.44, 0.2, 0.177, voitures 0.94, 0.86, 0.46 (*hyp.*) ; voix 6.15, 6.27 ; musique 0.59, 23.1 ; prime 0.3, 0.34 ; répliques de combat 0.60, 0.61, 7.x, 16.x, 27.x à 29.x ; corde 18.x.
Les natives globales semblent rangées par ordre alphabétique de leur nom d'origine : bon indice pour les sens encore inconnus (*hyp.*).

## 5. Par où commencer
1. **Socle** : évaluer les conditions, lancer `story_NN`, tenir GV[2C], SV[D6C], SV[D88] ; les objets nommés @MFG et @MARKY_CAM avec leurs signaux ; 21.0, 0.106, 0.166, 0.293, 0.113, 0.140, 6.39, 9.1, 0.35 ; 0.294 sans image. Refaire en C++ `story_state_engine_check` et les listes (§ 2) évite d'emblée le reste de CITY (123 natives manquantes).
2. **story_01, story_03** : film, puis trajet + « se changer ». Un même objet (`add_change_clothes_marker`) sert à 02, 03, 04, 06, 11, 17, 22, 33, 35 : déclencheur r 2, texte 781, appui (~attack), signal 14.
3. **story_00, tutorial_00** : scènes vides, texte, repère à atteindre. Passer le didacticiel saute tutorial_01, la plus coûteuse (voiture, sac, magasin).
4. **06, 11, 33, 34, 36, 38** : presque rien d'autre que des scènes et le même marqueur (9, 8, 8, 9, 9, 4 natives utiles). Elles donnent la trame avant les combats.
5. **story_02** : nos voyous suffisent (3, puis 4, puis un porteur qui fuit), plus la mallette. **story_04** ensuite : intérieur et poursuite.
Blocage à prévoir : les listes 1, 3, 4, 5, 7 et 9 exigent un achat, donc le magasin (F49, (-222, 1, -473)) : menu du moteur, qui appelle `_city::upgrade_purchased(numéro)`. Sans magasin, compter la tâche 1078 comme faite.
Chercher les paquets de scènes : `cutscenes\...`, format non étudié ici.

## 6. Intérieurs et portes
- Même lieu que la rue : paquets `X99I0k`, quartier 10000 + 100 × numéro + k (lu : 12701 = D27I01). Tôt : **D27I01 à I04** (galerie, story_04, porte `DOOR` de `D27_ARTGALLERY`, points `SPAWNPOINT_1270k_01`), **D34I01 à I03** (Bugle, 05, 10, 14, 29 ; vers (765, 66, 17)). Plus tard C21I01 (Peter), E39I02 (restaurant), C24I01/I02, A04I01, B14I01, H76I01.
- Sous la ville, y de -440 à -560 : XA (5101…) palais du rire, XB arène, XC théâtre, XD Shocker, XE laboratoire d'Octavius (dès story_06, scène seulement), XF banque, XG sous-sol de G92 (Shocker), XH quai. Les scripts y posent le héros par 0.166 ; pas d'entrée à pied repérée (*hyp.*).
- Portes : script `DOOR_MEGA` du paquet CITY (glisse ou pivote, se ferme si GV[76C] = 1, sas GV[770] = 1) ; 119 emplacements dans les quartiers, 3 dans des intérieurs.
- Aucun intérieur ni porte avant le chapitre 3 : 00 à 03 se jouent dehors.
