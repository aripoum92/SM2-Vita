# Registre

Statuts : `hypothèse` (non testé), `lu` (lu dans un code ou un document, source notée), `mesuré`, `confirmé`.
Une correction remplace la ligne, elle ne s'ajoute pas à côté.

## Disque

| Élément | Valeur | Statut |
|---|---|---|
| Notre version | SLES-52372, Europe, cinq langues, image de 4 134 Mo complète | confirmé |
| Exécutable | `SLES_523.72`, 6 041 288 octets, SHA-1 `4869bc93b5eaed7b46e13b9beb0dd8b24dde140e`, sans symboles, gp 0x00688970 | confirmé |
| Fichiers | `SOUNDS.PAK` 2 281 Mo, `DUMMY.DAT` 1 338 Mo (remplissage), `MOVIESP.PAK` 273 Mo, `AMALGA.PAK` 236 Mo | mesuré |
| Autres versions connues | SLUS-20776 (États-Unis), SLES-52493 (Europe), SLPM-66121 (Japon) | lu (psxdatacenter) |

## Correspondance avec la version américaine

`tools/correspondance.py` : 13 845 fonctions associées sur 14 092. Contrôle par les appels : 7 307 appelants justes sur 7 537,
9 436 fonctions confirmées. Résultat dans `extract/us_eu.tsv`.

## Formats

| Format | Lecture | Statut |
|---|---|---|
| `AMALGA.PAK` | 584 paquets, chacun avec sa table de ressources typées (0x01 animation, 0x02 squelette, 0x04 texture, 0x05 palettes multiples, 0x06 liste d'images, 0x08 placement, 0x11 modèle, 0x12 collision) | confirmé |
| Textures | 10 128 lues sur 10 189, 91 textures multiples (302 variantes). Types 6 et 7 : dictionnaire de 256 x 4 octets puis codes d'un octet, 2 Ko pour 64 x 64 points et 3 Ko pour 128 x 64 | confirmé |
| Textures de types 8 et 9 | 61 non lues (8 points par code, disposition inconnue) | à faire |
| Modèles PS2M | 3 933 lus sur 3 933. 22 programmes d'affichage gérés sur 28 ; 83 maillages de programme inconnu (circulation lointaine, océan, étoiles, ciel...) | confirmé |
| Échelle des positions | unités par mètre : smsimple, smstreet, smfxenv 50 ; sm_grunge, smtranslucent, smglass, smroof 100 ; smlego et smlegosimple 10, 20, 50 ou 1000 selon le maillage (1000 : statue de la Liberté, horloge Shearson) ; personnages 1000 | mesuré (sphère englobante du fichier) |
| Échelle des textures | 20 unités par tour pour les programmes lego et les toits, 100 pour les autres | mesuré à l'image |
| Pièces de la ville | 23 179 pièces de 0x34 octets : +2 angle en degrés, +4 position, +0x12 sorte, +0x1C largeur, profondeur, hauteur, +0x24 étage de la corniche intermédiaire, +0x2C façade, retour, corniche, rez-de-chaussée, premier étage, +0x32 options (0x40 plinthe, 0x80 corniche haute) | confirmé |
| Hauteur des immeubles | la position donne le début des étages courants ; rez-de-chaussée et premier étage de 5 m et plinthe de 2 m en dessous : 4 072 immeubles sur 4 117 retombent exactement au niveau 0 | confirmé |
| Orientation des pièces | vitrines collées à une façade : 2 526 sur 2 549 | confirmé |
| Objets de la ville | étiquette 0x7ACE5BAD, genre à +8, nom à +0x10, matrice entre +0xD0 et +0x120, puis bloc « SIMPLE » suivi du nom du sous-modèle. Une copie n'a pas ce bloc et reprend le modèle vu sous le même nom sans numéro. 7 480 objets placés (589 dans la version 00.01) : lampadaires, feux, réservoirs d'eau, pont de Queensboro, statue de la Liberté | confirmé à l'image |
| Objets composés | étiquette, matrice, puis leurs parties (bit 0x40000000 du genre) avec leur propre modèle ; une copie reprend les modèles de l'original ; drapeau 0x200 : visible. Devantures I0xFRONT, accès aux toits et grands bâtiments placés | mesuré à l'image |
| Bas d'immeubles ouverts | fermés case par case par un mur invisible, là où ni devanture, ni voisin, ni terrain ne les ferme | choix du portage |
| Noms de secours | RF_TANK = RFWTANK, QBSUPPORTTOP = QBBRIDGESUPPORTTOP, S_TRFFLITE sans lettre = S_TRFFLITEA | hypothèse |
| Repères de jeu présents dans les mêmes fichiers | SWING_*, SPAWNPOINT_*, TRIG_*, MARK_FACING : non utilisés | lu |
| Corniches des appartements | identifiants 0x15 et 0x2C ramenés à la première corniche | hypothèse |
| Luminosité | couleur 128 = texture inchangée, 255 = doublée | connu (PS2) |
| Lumière du jour | direction et couleurs choisies à l'œil | hypothèse |

## Squelettes et animations

Tout est refait en C++ d'après le code machine de notre version ; adresses européennes. Contrôle sur le disque entier
(`engine/app/mesures.cpp`) : 96 squelettes, 7 397 animations sur 7 473, 249 058 images, **312 423 groupes compressés sur
312 423 consommés au bit près**. Les 76 autres emploient trois codecs rares (Jonah, le mannequin, un jouet).

| Élément | Lecture | Statut |
|---|---|---|
| Squelette `.t02` | mise en place 0x004F9B74 : os de 0x30 octets, canaux de 0x28, groupes de 0x30, trame par défaut, translations, échelles par canal | confirmé |
| Animation `.t01` | masque des canaux présents, échelles par groupe (alignées), table des blocs, blocs de 50 images au plus ; décodeur de bloc 0x004FED08 | confirmé |
| Suites de réels | 0x004F7590 : première valeur, écart, puis écarts d'écarts ; 46 codes de longueur variable | confirmé |
| Rotations | 0x004E8970 : trois composantes, vitesse puis variations, produit de quaternions | confirmé |
| Bassin et trajectoire | 0x004E630C, 0x004E3758 : x, y, z, puis rotation | confirmé |
| Bras et jambes | 0x004E1764, 0x004D69A4 : soit rotations directes et pli, soit cible du bout et pivot | confirmé pour la lecture |
| Pose des membres pilotés | coude et genou déduits de la longueur des os et de l'axe du bout ; notation de Spider2Decomp, formules refaites | mesuré à l'image |
| Sens des rotations | vecteurs lignes, rotation inverse de l'usage courant | confirmé (genoux et coudes) |
| Os du modèle | rangés en profondeur : centre, gauche, droite, pivots ; longueurs égales à celles du squelette à 2 cm près | confirmé |
| Attaches des sommets | quatre adresses de matrices (la palette finit à 919) et quatre poids, 248 = 1 | confirmé à l'image |
| Vitesses | marche SMWALK 1,91 m/s, course SMRUN18 6,1, sprint SM2SPRINT 10,7, escalade SMCRLLHNF1 3,2, escalade rapide TESTSMCRAWLSPRINTL 6,0 | mesuré dans les animations |
| Poses de balancement SMSWGVERT000 à 315 | choisies selon la direction du mouvement, 0 = vers l'avant | hypothèse |

## Joueur

Nos règles, pas celles du jeu : pesanteur, saut, toile, caméra et enchaînement des animations sont réglés à l'œil.
Seules les vitesses ci-dessus viennent du disque. La vraie logique viendra de la recompilation de notre exécutable.

| Élément | Valeur | Statut |
|---|---|---|
| Collisions | triangles affichés, grille de 6 m par quartier, au plus 1,5 Mo par quartier détaillé et 14 Mo chargés à la fois | mesuré sur PC |
| Collisions d'origine | ressources de type 0x12 (« COLL »), 958 seulement, pour les objets spéciaux | lu, non utilisé |
| Endurance | quatre heures de commandes au hasard dans toute la ville : aucune valeur folle ; une surface est traversée 13 et 21 fois sur deux heures distinctes, et le joueur est alors ressorti de l'immeuble en moins d'une seconde | mesuré sur PC |
| Eau | fleuves et étangs de Central Park n'ont pas de sol : retour au dernier endroit sûr | choix du portage |
| Sol de secours | le plan lointain de la ville (CITY_GROUND, 0,6 à 0,9 m sous les rues) sert de sol avant le chargement des rues et là où un grand bâtiment manque (Madison Square Garden) | choix du portage |

## Sons

| Élément | Valeur | Statut |
|---|---|---|
| `SOUNDS.PAK` | répertoire à 0x258, 0x28 octets par banque (nom, drapeaux, position, taille) ; banques à partir de 0x2800 dans la version PAL | confirmé : 197 banques, 25 656 sons lus |
| Banque « WAVEBK11 » | +0x10 taille d'entête, +0x40 nombre, +0x44 table (0x28 octets par son), +0x64 noms | confirmé |
| Son | +0 nom, +4 codec (4 = ADPCM), +5 drapeaux (0x02 lu à la demande, 0x08 en boucle), +6 canaux (3 = stéréo), +8 octets, +0xC échantillons, +0x1C position (depuis la banque si à la demande, sinon depuis la fin de l'entête), +0x20 taux | confirmé |
| ADPCM | 16 octets pour 28 échantillons, cinq filtres habituels de la PS2 ; stéréo alternée par 0x800 octets | confirmé : moteur et outil Python identiques à l'échantillon près, ffmpeg à 50/32 768 près (arrondi) |
| Paquet réduit | `tools/sons.py preparer` : 1 126 sons utiles à la ville, 196 Mo au lieu de 2,2 Go, même format, voix de la langue choisie | confirmé |
| Moteur | `son.cpp` : 24 bruitages, 4 pistes longues, 48 kHz stéréo ; lecture et mélange dans deux fils séparés | essayé sur PC (ThreadSanitizer : rien à signaler) |
| Pas | joués quand le pied touche le sol dans l'animation (l'orteil passe sous 3 cm) | mesuré dans les animations |
| Quel son, quand, à quel volume | choisi d'après le nom des sons ; la musique de balancement part après 3 s dans les airs | hypothèse |
| Ambiances | rue, mi-hauteur et toits pour le centre et le sud ; Central Park ; eau. Limites de hauteur : 22 et 95 m | hypothèse |

## Ciel, océan et lumière

| Élément | Lecture | Statut |
|---|---|---|
| Programmes smcloud, smsky, smstar, smocean, smlowlodtraffic | maillages lus, place des attributs et échelle dans `modele.cpp` | mesuré à l'image |
| Dôme du ciel | entité S_SKYDOMEA : couleur de chaque point pour chaque demi-heure | mesuré à l'image |
| Lumières | 48 demi-heures ; deux axes qui éclairent de face et de dos ; lueur des rues par hauteur | mesuré à l'image |
| Heures | réglage dans le menu ; les quartiers sont refaits un à un | essayé sur PC |
| Fenêtres éclairées la nuit | mosaïque fabriquée, vue à travers l'alpha des murs ; reflet bleu des vitres le jour | choix du portage |
| Nuit en pleine rue | lampadaires, halos au sol et fenêtres éclairées regardés avenue (80, -144) | mesuré à l'image |

## Passants et circulation

| Élément | Valeur | Statut |
|---|---|---|
| Trajets | réseau de voies du jeu, lu par `voies.cpp` | mesuré à l'image |
| Nombre | 14 passants et 10 voitures autour du joueur, apparition entre 60 et 110 m | choix du portage |
| Conduite et marche | règles à nous ; on peut se poser sur les voitures | choix du portage |
| Contrôles | relu en entier par un second agent : débordement et boucles sans fin sur données abîmées corrigés ; 14 vérifications. Pas de test avec modèles chargés | fait |

## Combat de rue

| Élément | Valeur | Statut |
|---|---|---|
| Repères de temps des animations | canaux « signal », partie fixe : nombre, puis instants en secondes. 1 204 animations lues sur 1 230 noms distincts, 375 avec au moins un repère ; 26 refusées, cause non cherchée | mesuré |
| Sens des canaux | noms écrits dans le squelette. Héros : 0 attack, 1 anim_action, 2 attack_begin, 3 attack_end, 4 et 5 pas. thug_1 à thug_3 : 0 attack, 1 attack_begin, 2 attack_end, 3 anim_action, 4 et 5 pas | lu |
| Instant du coup | canal 0, près de l'extension maximale du membre | mesuré |
| Règles de combat | portées, dégâts, esquive, toile, deux frappeurs au plus, rencontres | choix du portage |
| Coût | 5 577 triangles et 14 lots au plus pour cinq adversaires, 0,14 ms de processeur par image sur PC | mesuré sur PC |
| Rendu | combat regardé avec les vrais modèles (coups, projection, esquive, toile) | mesuré à l'image |
| Défauts | pieds qui glissent un peu pendant les élans ; chute du joueur 22 cm sous le sol en fin d'animation | mesuré |

## Scripts du jeu (missions, défis, objets)

La logique des missions n'est pas dans l'exécutable : elle est dans 601 scripts compilés d'`AMALGA.PAK`, avec les vrais noms des fonctions.
`tools/scripts.py` les lit tous.

| Élément | Lecture | Statut |
|---|---|---|
| Ressource 0x0C | +0x10 nom, +0x34 octets de code, +0x40 nombre d'objets, +0x4C nombre de textes, +0x54 nombre de variables ; code à 0x68, puis objets, fonctions, textes, variables, instances | confirmé : 601 scripts, 23 574 fonctions, 23 165 textes, 4,6 Mo de code découpés entièrement |
| Fonction | 0x20 octets (+8 paramètres, +0xC début, +0x10 mots, +0x1C drapeaux) puis sa signature, par exemple `goto_here(vector3d,num)` | confirmé |
| Instruction | mot de 16 bits : 7 bits d'opération, 5 de genre d'argument, 4 de taille ; argument de 0, 2 ou 4 octets | confirmé : 979 009 instructions, aucune inconnue |
| Machine à pile | 0x00422764 : pile à +0x104 du fil, adresse de base à +0x108, code à +0x11C ; nombres en flottants, un fil par tâche | lu |
| Numéro d'un objet | table de N mots après la dernière fonction : place, dans le fichier, de l'objet numéro i ; le global est celui qui vaut 0 | confirmé : 0 appel non résolu sur tout le disque |
| Fonctions natives | 673 en 35 classes, créées par 0x004676C8 dans l'ordre de leur numéro ; les comptes par classe sont ceux de `ALL_SLC_FUNCTIONS_MAC` | confirmé (35 comptes sur 35) |
| Jetons | `bonus_icon_manager(genre, numéro, position)` : 75 secrets, 150 gratte-ciel, 130 bouées, 5 photos posés par nos scripts en marche ; 37 cachettes à l'intérieur des repaires, pas encore accessibles | confirmé : comptes identiques aux totaux annoncés par le jeu ; aucun jeton sous un toit |
| Attente | une native qui rend 0 est rappelée à l'image suivante ; `dors_fin` (63) attend l'image suivante | lu |
| Variables d'un script | 0x1C octets après les textes : place, genre (-3 nombre, -2 objet, -1 objet avec fonction de départ), valeur, objet ; puis les noms des objets | lu |
| Lecture dans le moteur | `script.cpp` : mêmes comptes que l'outil Python (23 574 fonctions, 23 165 textes, 979 009 instructions), 601 scripts complets sur 601 | confirmé |
| Natives employées | 657 numéros différents dans les scripts | mesuré |
| Effet des natives sur la pile | `pile_natives.inc` : cases prises et laissées par chacune des 673 ; 0.30, 0.32, 0.61 et 0.199 prennent un nombre variable d'arguments, donné par le dernier | confirmé : 23 335 fonctions sur 23 345 gardent une pile cohérente |
| Machine dans le moteur | `machine.cpp` : fils, instances, signaux ; une native absente prend et laisse ce qu'il faut et rend zéro | 449 scripts tournent 120 images sans erreur de mémoire |
| Abonnements | opérations 42 et 43 : permanents ; 44 et 45 : une seule fois | hypothèse solide : les marqueurs se réabonnent eux-mêmes après 44, jamais après 42 |
| Script d'une entité | un modèle qui a son script (jeton, marqueur) reçoit une instance de `ENX_MASTER_OBJECT(entity)` à la création | lu, et l'image le confirme |
| Repère d'entité | 6.110 (entité, k) envoie `entity::GENERIC_SIGNAL_k` : 1 allumer, 2 éteindre, 3 déjà utilisé, 4 interdit, 5 rétablir | lu |
| Parties d'un modèle | nommées dans la ressource 0x03 (`BASE`, `ICON_SECRET`, `PS_MAIN`...) ; 6.154 montre ou cache, 6.153 colore, 6.163 colore en un temps donné et attend ; -1 garde la valeur | lu, confirmé à l'image |
| Déclencheurs | 0.63 (entité, rayon), 0.64 (nom, position, rayon), 0.65 (position, rayon) : signaux `trigger::ENTER` et `LEAVE` | lu |
| Messages | 0.27 (style, texte, n, total), 0.28 (bouton, texte), 0.30 (texte, style, nombre) qui attend la fermeture, 0.153, 0.154 et 0.274 effacent | lu |
| Points | 0.215 donne, 0.235 rend le total, 0.213 sauve | lu |
| Textes | paquet `GLOBALTEXT_<langue>`, ressource 0x27 : début des adresses, nombre (1 211), début des caractères, nombre de ceux de l'histoire (997). Le numéro d'un script s'ajoute à 214 | confirmé : « SECRET », « GRATTE-CIEL », « CACHETTE », « BALISE », « PHOTO » aux cinq bons numéros |
| Marqueurs d'astuce | `hint_marker(position, numéro, voix)` : apparaît à 80 m, invite à 2 m, texte 2 + numéro, 10 points la première fois | lu, essayé |
| Table des missions | ressource 0x15 de chaque quartier et de CITY : 8 nombres d'éléments à 0x14, puis à 0x58 positions, plans de caméra (cible, œil), repères, ancrages, nombres, textes, fiches de 0x28 octets, cas de 0x30 octets, conditions (variable, valeur, genre), noms (détail en tête de `missions.cpp`) | confirmé : 117 tables sur 117 lues ; l'histoire est décrite dans `histoire.md` |
| Rencontres | les groupes d'adversaires apparaissent aux emplacements du jeu (guerres des gangs, bagarres, vols) entre 60 et 170 m du joueur ; 100 points par victoire, valeur de `points_shen_success()` ; combat et adversaires restent les nôtres | essayé : 280 emplacements sur 284 utilisables dans six quartiers |
| Missions des rues | 926 vols à l'arraché, 926 vols dans les commerces, 926 guerres des gangs, 926 bagarres, 922 ballons, 824 blessés, 476 suspendus, 380 cambriolages, 333 braquages, 300 vols de voiture, 300 chauffards, 90 embuscades, 56 bateaux, 35 repaires : emplacements | confirmé (lus) ; déroulement à faire |
| Courses | `city_trick_race` : 150, numérotées 0 à 149. Nombres : 0 étapes, 1 numéro, 3 difficulté, 4 type (texte), 5 consigne (texte), 6 temps à battre, 7 record, puis pour chaque étape son geste et son rayon ; repères : les étapes | confirmé : les 150 vont au bout avec le script du jeu |
| Gestes d'une étape | 0 au choix, 1 ramper sur un mur, 2 toucher le sol, 3 se balancer, 4 sauter d'un mur, 5 sprinter sur un mur, 6 cercle, 7 boucle, 8 tournoiement, 9 plate-forme, 10 cerceau | confirmé par les textes 280 à 290 |
| État du héros | 0.241 au sol, 0.242 sur un mur, 0.246 au bout d'un fil, 0.247 sprint sur un mur ; signaux `ai_signaller::TD_*` pour les autres gestes | lu |
| Contexte d'une mission | 0.131 la mission, 16.3 (mission, i) un nombre, 16.7 combien, 0.133 (i) un repère, 15.0 à 15.2 position, avant, haut ; 0.287 fin ; 0.266 (texte, entité) : la détruire abandonne | lu |
| Chronomètre | 30.9 remet à zéro, 30.1 lance, 30.2 arrête, 30.3 lit, 30.4 cache, 30.5 montre | lu |
| Meilleurs temps | variables de la partie : 0x10F0 + 4 n (0, 1 réussi, 2 record), 0x15A0 + 4 n (secondes) | lu |
| Gestionnaire général | script `CITY` : 136 Ko, liste de tâches, histoire, musique, magasins ; 291 natives, 236 à écrire. Le lancement des courses est refait par nous | lu |
| Nos choix pour les courses | cercle, boucle et tournoiement remplacés par un balancement à moins de 14 m ; scène d'ouverture sans sa caméra ; colonne lumineuse et distance sur la prochaine étape ; pas de bagarre pendant une course | choix du portage |
| Zones de mer | 28 paquets Z sans décor : bouées et voiliers ; leurs scripts restent toujours en route | mesuré |
| Natives des quartiers | 37 suffisent aux 126 scripts de quartier ; `monde.cpp` en fournit 60. Sans effet pour l'instant : portes et intérieurs | mesuré |
| Nos choix | lueurs à la place des particules, éclat des jetons, balancement des bouées, mise en page, texte fermé par Carré ou au bout de quelques secondes | choix du portage |
| Coût | 38 scripts actifs, 233 entités : 80 instructions et 0,015 ms par image | mesuré sur PC |

## Projets existants (vus le 24 décembre 2026)

| Projet | Apport | Limite |
|---|---|---|
| `ScoobyDouche/Spider2Decomp` | décompilation de la version américaine, objectif Vita ; formats de modèles, textures, squelettes, animations, sons et cinématiques lus | aucune licence dans le dépôt : ne pas reprendre ni republier son code sans l'accord de l'auteur |
| `saltyboosack-blip/Spider-Man-2-PS2-Recomp` | recompilation PC de la version américaine, licence GPL-3.0 | s'arrête à l'écran légal |

État de Spider2Decomp au commit du 21 décembre 2026 :

| Mesure | Valeur | Statut |
|---|---|---|
| Fonctions du jeu (hors bibliothèques Sony) | 13 409 | lu |
| En C++ | 12 147 (90,59 %) | lu |
| Encore en assembleur | 1 262, réparties dans tout l'exécutable | mesuré |
| Fichiers qui compilent en ARMv7 + NEON (type Vita) | 1 221 sur 1 221 | mesuré (g++ 13, -O1, syntaxe et génération seulement) |
| Fichiers qui compilent en ARMv6K + VFP (type New 2DS) | 1 221 sur 1 221 | mesuré (idem) |
| Fonctions du jeu présentes dans ces objets | 12 143 pour chaque processeur, 2,3 Mo de code | mesuré |
| Fonctions appelées mais absentes | 597 du jeu, 141 des bibliothèques Sony | mesuré |

Compiler ne prouve pas que le code tourne : rien n'a été lié ni exécuté.

## Histoire (00.16)

| Élément | Constat | Statut |
|---|---|---|
| Enchaînement | `core/histoire.cpp` refait ce que CITY vérifie : liste de tâches du chapitre, lieu où se rendre, heure, points, puis lancement de `PK_STORY_nn` | essayé sur PC, de la mission 0 à la 41 |
| Missions menées à bien par un héros imaginaire | 0 à 9, 12, 14, 16, 18, 22, 30 à 33, 35 à 39, 41 | mesuré (25 sur 32) ; les autres sont passées avec un message |
| Noms des variables | paquet CITY, ressources MASTER 0x23 (partie, 541 noms) et 0x24 (communes, 453) : en-tête 44 octets, +0x10 taille, +0x20 nombre, valeurs de départ, paires (genre, place), noms ; `tools/variables.py` les liste | confirmé : places connues retrouvées |
| Magasin | articles, prix, chapitres, déblocages : fonctions `init_stores`, `set_store_availability`, `upgrade_purchased` du script CITY, déroulées telles quelles (`core/magasin`) ; état 0 bloqué, 1 en vente, 2 acheté, 3 caché | confirmé en marche, 55 articles, 9 magasins |
| Vitrine | paquets `X99I05` : 45 images `I_US_*` et le panneau `US_ALL` | lu, images vues |
| Frein de l'air | 0x2FE784 : coefficient x échelle x (vitesse - seuil)² ; réglé par le niveau de vitesse acheté | lu ; pesanteur du héros : hypothèse |
| Variable 0.204 | vitesse de l'heure du jeu (48 fois le vrai temps d'ordinaire), non une durée | déduit de l'emploi |
| Scènes | jouées avec la caméra et les acteurs du disque ; leurs voix viennent des banques `STREAMS_SCENE`, à refaire avec `sons.py preparer` | essayé sur PC (introduction regardée en entier), son pas encore entendu |
| Intérieurs | un script nomme un quartier par un numéro : 34, 13401 pour D34I01, 5101 pour XA01 ; 0.290 demande, 0.164 et 0.171 libèrent, 0.147 dit s'il est là | confirmé : Bugle et magasins chargés par les vrais scripts |
| Adieux | à l'arrêt d'un script, les fonctions `~objet()` s'exécutent : c'est l'une d'elles qui annonce la sortie du Bugle | confirmé par la mission 7 |
| Peter Parker | 0.269 change la tenue ; `DISABLE_JUMP`, `DISABLE_CRAWL`, `DISABLE_SWING`, `PUNY_HUMAN`, `LOCK_CONTROLS` sont posés sur le héros par 6.118 ; gestes `SM2PPIDL`, `SM2PPWALK` | lu, essayé |
| Boutons | `CONTROLLER_1` reçoit `script_controller::SQUARE_PRESSED`, `X_PRESSED`, `TRIANGLE_PRESSED`, `CIRCLE_PRESSED` | confirmé (conversations du Bugle) |
| Répliques | 6.16 lance, 6.28 lance et attend (*hyp.*), 6.10 « parle encore ? », 6.23 fait taire | déduit de l'emploi |

## Objets animés du décor (`core/decor`)

| Élément | Constat | Statut |
|---|---|---|
| Réglages | après la pose d'un objet composé, la marque `01 CD CD CD` puis huit réels : `SD_NUM_1` à `SD_NUM_8` (porte : durée d'ouverture, ?, ?, ?, quartier, ?, sorte 1 ou 2 battants) | confirmé par `DOOR_MEGA` |
| Classe | le nom du script de l'objet suit les blocs de ses parties (`DOOR_MEGA`, `XA01_BARREL`, `XE_REACTOR`...) | confirmé |
| Déclencheur attaché | partie de sorte 0 : six plans, puis les deux coins de la boîte ; 0.107 en fait un déclencheur | confirmé (portes, conduit du Bugle) |
| Repère simple | `SPAWNPOINT_*` : pose à +0x90 de l'étiquette ; 0.104 retrouve un objet par son nom | confirmé |
| Mouvements | 6.158 tourne autour d'un axe de l'objet, 6.161 glisse dans son repère, 6.162 dans celui du monde ; sens de rotation fixé par l'aiguille d'une horloge du jeu (`B10_SHRSCLOCK_MIN`) | confirmé pour la rotation |
| Axes | 6.76, 6.77, 6.78 : x (droite), y (haut), z (devant) | déduit de l'ordre des fonctions |
| Passage | 0.90 ouvre ou ferme le bas d'un immeuble quand son intérieur se charge | confirmé (on entre dans la banque de D34) |
| Caméra | 0.226 : distance, 4 dehors, 2 dedans | lu |
| Textures non lues | 61 textures compressées (formats 8 et 9), dont les sols du Bugle : remplacées par des matières dessinées par nous selon leur nom (`core/refaites`), avec l'accord de l'utilisateur ; format non étudié | choix du portage |

## Affichage pendant le jeu (`core/jauges`)

| Élément | Constat | Statut |
|---|---|---|
| Panneaux | `IGO_GAUGE` (GAME), `IGO_GAUGE_BOSS` (PK_STORY_05B, 15, 22, 28, 30, 35, 37), `IGO_CAR_HEALTH_METER` (PK_VM_*, STORY_12) : type 0x0E, lus en entier (99, 10 et 4 éléments) | confirmé |
| Jauge ronde | après les morceaux, un mot à 1 puis 13 mots : centre à l'écran, centre dans l'image, angles de début et de fin, rayons à l'écran, rayons dans l'image | confirmé (images regardées) |
| Vie | arc du haut, de pi à 2 pi ; boss et voitures : tour complet depuis 2 pi | angles du fichier ; sens de vidage : hypothèse |
| Couleurs | vie perdue 164 154 205 (0x375B2C) ; jauge de héros 130 45 25, 138 82 60, 162 139 69, reflet 200 180 136 (0x374D00) | lu |
| Paliers de la jauge de héros | `HERO_METER_LEVEL_1` à `_3` = 2000, 6000, 14000, posés par CITY `numbers_init()` | lu |
| Réflexes d'araignée | ce que rapporte un coup, ce qu'ils coûtent, le ralenti (0,35) | choix du portage |
| Arc de gauche (`gauge_charge`) | montre l'élan du saut ; étendue et sens | hypothèse |
| Mini-carte | en bas à droite : repères du panneau centrés sur (510, 400) | lu |

## Déclencheurs nommés et parties portées

| Élément | Constat | Statut |
|---|---|---|
| Déclencheur nommé | ressource 0x08 du quartier : nom sur 32 octets, six plans, deux coins, place (164 octets) ; 0.109(quartier, nom) le rend | confirmé (`D34_BUGLETRIGGER00` à `02`, mission 33) |
| Partie portée | drapeau 0x4000 : elle suit la dernière partie sans ce drapeau (boucliers de `ENT_XG05_RING`) | hypothèse, la mission 33 en dépend |
| 6.158, 6.159, 6.161, 6.162 | tourner sur soi, tourner autour d'un point, glisser (repère de l'objet, du monde) ; le script attend la fin du mouvement ; sans durée, il relit la place dans la même image | confirmé (STORY_15, XA04, STORY_30) |
| 0.108(nom) | déclencheur nommé du lieu où tourne le script | confirmé (sas) |
| Sas | `upper_airlock_mgr` : on entre dans la salle du haut, il charge celles du dessous puis transporte le héros 500 m plus bas | confirmé (missions 13 et 31) |
| `LL_GOTO_NULLO` | repère créé par CITY `initialize_entities()` : par lui, D34 prévient une mission qu'on entre au Bugle | confirmé (13, 17, 32) |
| Script d'un quartier | ne démarre qu'avec les objets du quartier (`Quartier::sommaire`), sinon il ne trouve ni conduit ni portes | confirmé (22) |
| 0.275, 0.276 | montre la vie d'un boss (genre, objet, ?), la cache ; genres 0 Octopus, 5 Shocker, 6 Mysterio | lu |
| 0.280, 0.99 | barre démesurée de Mysterio : montrée, puis secondes par couche ; couleurs des couches à nous | lu |
| `BRK_*` | objets à casser d'un coup : `entity::DAMAGED` puis `DESTROYED` ; 6.128 les rend intouchables | confirmé (18) ; portée 2,6 m : à nous |
| 6.61 `AI_REACHED_DEST` | vrai quand le déplacement ordonné est fini | confirmé (32) |
| 6.114 puis 6.109 | le héros marche droit au point visé et s'y arrête : les scripts demandent 25 cm | confirmé (13, 32) |
| 0.70 | rend toujours la main une image, même pour un centième de seconde | confirmé (C24I01 `noisy()`) |
| 0.71 | supprimer un objet ne signale pas sa mort | déduit (17) |

## Scènes jouées par le moteur du jeu

Ressources **0x14**, une par plan : 366 dans 38 paquets, 2 547 s. Lecture : `core/scenes`, essai : `app/sm2_scene.cpp`. Mesures sur
tout le disque : 366 plans lus sur 366, 690 morceaux, 2 907 animations sur 2 907 consommées au bit près, 1 280 rôles hors caméra.

| Élément | Lecture | Statut |
|---|---|---|
| Plan `.t14` | +0xC nombre de squelettes, +0x14 nom, +0x30 nombre de morceaux, +0x34 place du premier, +0x38 taille du plus gros, +0x3C durée ; à +0x50 les squelettes (0x20 octets : empreinte, nom) | lu |
| Morceaux | 5 s chacun (151 images), le dernier plus court ; en-tête : taille (0 pour le dernier), nombre d'animations, 0x10 ; la dernière image d'un morceau est la première du suivant. Durée du plan = somme + une image : 366 sur 366 | mesuré |
| Animation d'un rôle | comme un `.t01` à partir de 0x70 : +4 taille (0 pour la dernière), +0xC nom du rôle, +0x30 empreinte de la structure du squelette (pas son nom). Squelette retenu : celui de la liste qui se lit au bit près ; 36 rôles en admettent plusieurs, de même structure | lu, choix mesuré |
| Un seul plan ancien | SA22_BCBREAKUPB_02, signature 0x00A9B728 au lieu de 0x00B5B728 : même disposition | mesuré |
| Place des acteurs | la trajectoire de chaque animation est dans le repère de la ville (les intérieurs sous la ville, y de -440 à -560) | confirmé à l'image |
| Caméra | rôle et squelette « camera » (paquet GAME) : trajectoire, champ, puis cinq signaux ; regard vers +z, haut vers +y, roulis fréquent, jusqu'à 180° | confirmé à l'image |
| Champ | en radians, **horizontal** : le haut des têtes s'arrête à 0,47 fois la tangente du demi-champ, ce qui remplit une image 16/9 et laisserait la moitié vide si le champ était vertical ; les 45° de beaucoup de plans sont le réglage de départ de 3ds Max, horizontal | mesuré ; code non lu |
| Coupes dans un plan | signal `camera_cut`, deux instants : l'image d'avant et celle d'après ; 131 instants. Quelques coupes manquent ou sont notées à deux images près : le moteur détecte aussi les sauts | lu ; détection : choix du portage |
| Vibrations | signaux `rumble_low`, `medium`, `high`, `stop` du squelette caméra : 156 | lu (noms), emploi *hyp.* |
| Enchaînement | 0.174 (fichier) ajoute un plan à la liste, 0.294 (nom) joue la liste dans cet ordre, sans trou, puis la vide ; 0.173 (entité, fichier) inscrit un parleur pour les lèvres. Les 366 plans sont tous demandés par un script, aucun ne manque ; 55 appels à 0.294 dans 26 scripts | lu (0x483DEC, 0x483EE0, 0x483F64) |
| Acteurs | le rôle est le nom donné à l'entité par le script (0.51 : modèle, nom) ; `hero` est le héros. 1 035 rôles sur 1 280 nommés ainsi, les autres existent déjà ou sont créés autrement | lu, compté |
| Fondu de fin | si `g_movie_fade` est positif, fondu au noir quand il reste moins de 1 s ; `g_movie_skip_disabled` et `g_movie_skipping` règlent le passage | lu |
| Voix | le nom donné à 0.294 est celui de la piste (« sa01_peterbday »), lancée avant le premier plan ; banques `STREAMS_SCENE...` de SOUNDS.PAK, absentes de notre SONS.PAK réduit | nom : *hyp.* fort ; non écouté |
| Lèvres | ressources 0x29, 85 pistes en 5 langues : nombre d'images, images par seconde, puis données non lues ; longueur égale à la somme des plans à 1 s près pour 34 scènes sur 37 | en-tête mesuré |
| Sous-titres | aucune trace dans 0x14 ni 0x29 | non trouvés |

Modèles : `Squelette::relier` accepte maintenant aussi l'ordre simple du squelette (Octopus, Connors, Rhino, tante May, reporters,
hommes d'Octopus, gardes) : les 37 personnages déformables des scènes se chargent, contre 29. Objets rigides : l'étiquette de
chaque partie visible (0x03) a le nom de son os, les sous-modèles suivent dans le même ordre (bras d'Octopus 29 sur 29, voiture,
hélicoptère, journal, robots) — mesuré, vu à l'image pour les trois premiers. En tout 1 204 rôles sur 1 280 ont un modèle affichable ;
manquent les objets du restaurant E39I02 (à prendre dans l'intérieur), les fils de toile `web`, quelques passants et voyous.
Les pinces d'Octopus sont là, pas les segments souples de ses bras.

## Fluidité (00.11)

| Élément | Constat | Statut |
|---|---|---|
| Lots de 300 m | un lot par texture et par quartier : 17 000 triangles de lampadaires dessinés dès qu'un seul se voit | mesuré |
| Part cachée | dans la rue, 80 à 99 % des lots dessinés étaient derrière un immeuble | mesuré (requêtes d'occultation sur PC) |
| Cases | les indices de chaque lot sont rangés par cases de 50 à 150 m ; un seul jeu de sommets, un appel par suite de cases visibles | fait |
| Masque | 512 directions autour de l'œil, 14 paliers de distance, les 200 immeubles les plus proches (leurs boîtes viennent du disque) ; au plus 9 points d'écran perdus sur 715 images de contrôle, 0 point sur 72 images comparées | mesuré sur PC |
| Effet | avenue : 708 à 218 appels, 374 000 à 78 000 triangles ; rue : 698 à 187 appels, 233 000 à 38 000 triangles | mesuré sur PC |
| Chargement | un quartier s'envoie par morceaux de 400 Ko par image au lieu d'un bloc | fait, à voir sur la console |
| Cadence | une image tous les deux balayages (30 par seconde) ; « jusqu'à 60 » dans le menu | fait, à voir sur la console |
| Processeur | habillage des personnages deux fois plus rapide (mesuré sur PC), rien d'habillé derrière un immeuble, foule sur un autre cœur, plan de la mini-carte gardé par la puce | fait ; aucun conflit entre fils (ThreadSanitizer) |
| Statue de la Liberté | le point d'arrivée était au-dessus de l'eau : chargement sans fin. Déplacé, et recherche du sol le plus proche partout | corrigé, essayé sur PC |

## Délits, figurants et affichage (00.10)

| Élément | Lecture | Statut |
|---|---|---|
| Emplacements | dans la table de chaque quartier : ballon 922, guerre des gangs, arraché, commerce et bagarre 926 chacun, cambriolage 380 dont 112 de plain-pied (premier nombre 0 ; 1 par un toit, 2 une voiture) | confirmé : comptés |
| Script d'un délit | paquet `PK_<NOM>`, instance `_nom(0)` ; 0.287 annonce la fin, souvent très tard (tout le monde hors de vue) : nous fermons 40 s après la réussite, ou à 60 m | lu ; la fermeture est un choix du portage |
| Intelligences écrites en script | 6.4 attache un objet du script à un personnage ; `critical_processing` puis `frame_advance` à chaque image ; 6.115 `PRIORITY_MOD` le met en service | lu, essayé |
| `COMMANDO_MELEE` à 0 | le voyou ne se bat pas, il suit son script ; `REPEL` à 1 : il fuit le point donné | lu ; la fuite elle-même est la nôtre |
| 6.149 (a, b) | met a dans le repère de b : les animations à deux (se disputer un sac, bousculer) sont dessinées dans un même repère | mesuré : bassin du voleur à +1,8 m devant la victime, les poses se répondent à l'image |
| 3.42 | l'adversaire a remarqué le joueur ; chez nous à 14 m, sans obstacle | sens déduit, distance choisie |
| 3.31, 3.29, 3.1 | jouer, arrêter un geste, geste fini ; les noms généraux (« THUG_TUG ») sont reliés aux animations par notre table | lu ; table à nous |
| 3.0 et 3.32, 3.4, 3.24, 6.8, 6.51 | arrivé, s'arrêter, aller vers un point | déduit de l'emploi |
| 6.76, 6.77, 6.78 | axes avant, haut et droite d'un personnage | déduit de l'emploi |
| 0.43, 0.130 (i) | la caméra ; i-ième position du cas en cours | lu |
| Mini-carte | modèles `MINIMAP_<quartier>` en mètres, y donne l'ordre des couches ; la ville entière tient en 553 Ko | confirmé : dessinée |
| Polices | type 0x0D : texte, un rectangle par caractère dans l'image de même nom (`I_NEUE`) | confirmé : affichée |

## Choix d'architecture

| Voie | Constat | Décision |
|---|---|---|
| Recompiler le jeu et émuler les puces graphiques de la PS2 (VU1, GS) | l'auteur de Spider2Decomp mesure 0,4 à 0,9 image/s dans la ville sur Vita, dont environ 80 % dans l'émulation du VU1 (24 octobre 2026) | écartée |
| Affichage natif : nos propres lecteurs, triangles regroupés par texture | 28 programmes d'affichage seulement ; au plus 940 appels et 310 000 triangles par image, 52 Mo de textures, 33 Mo de géométrie (mesurés sur PC avec le programme Vita) | retenue ; vitesse sur la console à mesurer |
| Logique du jeu à partir du C++ de Spider2Decomp | version américaine, aucune licence, 1 262 fonctions manquantes | documentation seulement |
| Logique des missions : notre propre machine à scripts, qui lit les scripts du disque | 601 scripts lisibles, 64 opérations, 673 fonctions natives à refaire peu à peu | retenue |
| Recompilation automatique de notre propre exécutable | toutes les fonctions, mais lourde sur Vita | en réserve, pour ce que les scripts ne couvrent pas |

## Retour de la console sur la 00.16, corrigé en 00.17

| Constat | Cause | Correction | Statut |
|---|---|---|---|
| Deux arrêts brutaux | réserve de 128 Mo pleine (`std::bad_alloc`, lu dans les deux `psp2dmp`) ; `CITY` (5,7 Mo) relu trois ou quatre fois par personnage | réserve de 192 Mo, `Archive::partage` (un exemplaire pour tous), garde-fou à 85 % qui rapproche l'horizon | mesuré sur PC : moteur à 106 Mo au plus haut ; à confirmer sur la console |
| Quartiers relus sans fin, coupures de lumière | chaque changement d'heure rechargeait toute la ville | `Lumiere::peindre` : couleurs du fichier gardées, tampon de couleurs à part, 6 000 sommets par image | confirmé : repeindre à 21 h 30 donne les mêmes octets que recharger |
| Décor pauvre près du héros | détails à 90 m | 200 m ; un quartier coûte quatre fois moins de calcul (décodage, collisions), les textures déjà affichées ne sont plus décodées | mesuré sur PC |
| Carte abîmée à droite | vitaGL s'arrête à 49 152 points par appel | `tracer_triangles` | confirmé par la limite ajoutée à la fausse Vita |
| Films muets et noirs | vitaGL prenait toute la mémoire d'un seul tenant | 32 Mo laissés au lecteur | à voir sur la console ; le journal détaille |
| Deux panneaux de Mary Jane | 6.136 (se tourner vers une direction, appelée une fois sur tout le disque) manquait ; le panneau de la ville restait | fonction écrite, panneau de `F49` devenu un objet que le script cache | vu sur PC |
| Première mission introuvable | guidée par la voix seule ; délit lancé avant elle ; repère sourd si l'on y était déjà | consignes écrites (`Monde::conseiller`), but et distance, aucun délit avant la mission 4, paquet de mission lu en premier | essayé sur PC : missions 0 à 3 menées à leur fin une par une, pas encore d’affilée |

`TUTORIAL_00` : mur, saut, puis repère `GO_TO_HERE` à (-180, 130, -416). `TUTORIAL_01` : descendre sous 120 m, se balancer, 45 s de liberté, voiture à suivre 60 s, quatre voleurs, SELECT, achat au magasin.

## Retour de la console sur la 00.17, corrigé en 00.18

Sur la console : aucun arrêt en dix minutes, tas à 136 Mo au plus sur 192, 30 images/s en jeu, les deux films du lancement joués en entier.

| Constat | Cause | Correction | Statut |
|---|---|---|---|
| Un accroc de 130 à 200 ms toutes les cinq secondes | notre propre journal : ouvrir, écrire et fermer un fichier sur la carte mémoire | un fil à part l'écrit | mesuré sur la console (colonne « pire ») ; correction à y confirmer |
| Survol de la ville à 26 images/s, écrans noirs au milieu | l'heure y file 1 800 fois plus vite (0.204), donc la ville se repeignait sans cesse ; le script déplace le héros, ce qui fermait l'écran | façons d'être éclairé par lot (`Teinte`), calculées une fois ; déplacement sans attente pendant une scène | calcul vérifié à l'octet près ; allure à voir sur la console |
| Ville trouée pendant le survol | chargée au fil de l'eau | `Visite::suivre` : trajet de la caméra lu d'avance, 14 s de ville prêtes avant de commencer | simulé : aucun trou jusqu'à 0,5 s par quartier |
| Voiture du deuxième apprentissage immobile ou enfoncée | 6.51 et RUN_SPEED ignorés pour une voiture ; posée sur le sol de secours, 90 cm trop bas | elle suit les points de la mission à 8 m/s, sol contrôlé sans cesse | essayé sur PC : parcours de 60 s, la durée que le script lui laisse |
| Boutons | le disque appelle `~counter` Rond (« ~circle COUNTER » dans l'exécutable) et `~web` Triangle ; nous avions l'inverse | échangés ; se coller au mur demande `~counter` tenu, comme le dit le texte 702 | lu |
| Repères à l'écran | manquaient | `poi_icon_*` d'IGO_GAUGE, ordre des icônes lu en 0x372000 : parler, aider, bandit, objectif, histoire, volontaire, défi, urgence, caméra, rond | bleu et rouge relevés sur une capture ; autres teintes à nous |
| Ouverture de chapitre | manquait | CHAPTER_TITLES, titres = textes 451 à 467 ; caméra de face réglée d'après une capture | déduit |
| Menu | manquait | I_LOADING_SCREEN_BKG et I_LOA_BKG_BLU (paquet SPIDERMANLOGO), I_SO_ICON_EASY et NORMAL ; disposition du clavier à nous | textes du disque |

## Retour de la console sur la 00.18, corrigé en 00.19

Sur la console : aucun arrêt, 30 images/s, tas à 153 Mo au plus sur 192 ; jeu 8,6 ms et dessin 6,6 ms par image en moyenne.

| Constat | Cause | Correction | Statut |
|---|---|---|---|
| Figé devant le comptoir du magasin | `hey_look_a_store::sing_sing` bloque les commandes jusqu'à ce que la salle des articles (0.290, puis 0.147) soit là ; la version Vita ne donnait pas `salles_voulues` au chargeur | branché ; et `Monde::la` répond oui après douze secondes, pour qu'un chargement raté ne bloque jamais | essayé sur la fausse console |
| L'accroc de 150 ms toutes les cinq secondes restait | « fil journal refuse 0x80028023 » : priorité 0x10000100 + 40, au-delà de la limite (+ 31) | 31 | à confirmer sur la console |
| Lumières qui sautent pendant le survol | 6 000 sommets repeints par image : chaque pâté de maisons était à une autre heure | `Rendu::repeindre` : ce qui se voit est repeint à part, puis montré d'un coup ; le reste en entrant dans le champ | vérifié en images sur PC |
| Lever du soleil en avance | l'heure filait pendant le chargement ; l'horloge du disque part de minuit (0x440390) | histoire arrêtée tant que la scène n'est pas prête ; départ à 5 h 12 | heure de départ : hypothèse, d'après l'enchaînement des plans |
| Titres du début invisibles | accrochés à la caméra (« MARKY_CAM ») sans sa rotation ; 6.156 (teinte et opacité en t secondes, attend la fin) absente | les deux ; code lu en 0x47D15C | lu, vu sur PC |
| Voix et ambiance sur l'écran de chargement | le son ne s'arrêtait pas | `Melangeur::gel`, `Bruiteur::sourdine` | testé |
| Voleurs debout d'un coup | 6.70 les posait près de la portière | gestes `TG2GETOUTCARDS` et `PS` (2,17 s, ils portent le déplacement depuis le siège), portière qui s'ouvre ; `CIVSGETOUTCAR..` et `COPGETOUTCAR..` pour les autres | vu sur PC |
| Héros bras en croix dans des scènes de Peter Parker | rôle HERO montré alors que le script l'a caché (6.147) | `Monde::heros_montre` | vu sur PC |

Les natives se retrouvent dans l'exécutable par leur numéro : `outils/nat.py`, d'après l'ordre de création en 0x4676C8 (globales par 0x41C19C, classes par 0x41C160 ; le code est la sixième place de la table).

## Retour de la console sur la 00.19, corrigé en 00.20

| Constat | Cause | Correction | Statut |
|---|---|---|---|
| L'accroc de 100 ms toutes les cinq secondes restait | `mallinfo` parcourt tout le tas à chaque relevé | tas compté au passage dans `operator new` | à confirmer sur la console |
| 17 à 27 ms de calcul pendant les scènes | habillage : matrices mélangées à chaque sommet | `Morceau::facons` : une matrice par façon d'être tiré, lumière dans le repère de l'os, boucle NEON | identique à l'octet près entre ARM (qemu) et PC ; 2,3 fois plus vite sur PC |
| Dame à la mallette invisible, plans vides | 82 rôles sans corps dans les scènes : squelette du figurant rangé ailleurs que son modèle, Chatte noire dans `BLACK_CAT_PACK`, objets dans leur salle | `Projection` prête le squelette et cherche plus loin ; il en reste 12 (fils de toile, chaises du train) : `outils/roles.py` | compté sur toutes les scènes |
| Personnages mal placés après une scène | dans le jeu, la scène déplace l'entité elle-même | `Monde::ranger_roles` ; gestes propres à la mission (`COPDEATHHURT`, `CIVS_KOLOOP_AC63`), habits de l'entité (6.82) | vu sur PC. Le policier reste blessé au sol : c'est le script du disque |
| Nouvelle partie qui reprend l'ancienne | seules les variables étaient remises à zéro : la mission en cours continuait | `tout_neuf` : le monde renaît, à la même adresse, fil de chargement arrêté | essayé sur la fausse console |
| Une seule sauvegarde | l'automatique servait à toutes les parties | six emplacements, un par partie, qui se garde elle-même dans le sien | essayé |
| Jauge du bas rouge | couleurs de 0x374D00 rangées bleu, vert, rouge | bleue ; c'est la jauge des réflexes d'araignée | relevé sur une capture |

Comparé en ligne : les listes de tâches des 16 chapitres (guide GameSpot) sont celles que nous lisons sur le disque ; les boutons (psxdatacenter) aussi : Haut ou L1 réflexes, Select carte, R1 recentre la caméra, L2 + R2 lancer de toile.
Les missions 13, 15, 17, 19, 20, 25 et 40, jusqu'ici passées, se lancent « à l'essai » : le menu pause permet de les reprendre ou de les passer.

## Version Vita 00.18

| Élément | Valeur | Statut |
|---|---|---|
| Contenu | Spider-Man jouable dans les 116 quartiers ; visite libre dans le menu | essayé sur PC avec le vrai `main.cpp` (`engine/tests/essai_vita.sh`) |
| Charge | au plus 385 000 triangles et 750 appels par image, 54 Mo de textures, 33 Mo de géométrie, 14 Mo de collisions | mesuré sur PC |
| Allègement | sous 24 images/s, l'horizon et les détails se rapprochent d'eux-mêmes | écrit, à voir sur la console |
| Fonctionnement sur la console | la 00.09 tourne « plutôt bien » sur PS Vita OLED ; images par seconde à stabiliser | essayé par l'utilisateur le 25 décembre 2026, journal pas encore lu |
| Délits | ballon, guerre des gangs, vol à l'arraché, vol d'un commerce, cambriolage de plain-pied, menés par les scripts du disque | essayé sur PC avec un héros imaginaire, un lieu par quartier : 87/87, 87/87, 87/87, 80/87 (lieu encombré : le script renonce de lui-même), 62/62 |
| Démarrage | avertissement, titre, menu principal, pause, carte, options, 3 parties et une automatique (détail dans `ecrans.md`) | essayé sur PC |
| Manque | sous-titres, 60 images par seconde | à faire |

## Missions de l'histoire

Les 32 étapes de l'histoire vont jusqu'au bout avec le héros d'essai du banc (`outils/hi.cpp`), sur PC. Aucune n'a été finie à la main sur la console depuis la 13.

| Mission | Ce qui manquait | Statut |
|---|---|---|
| 13 Mysterio | voyous qui courent dans un enclos, fosses qui s'ouvrent, interrupteurs du décor | mesuré (banc) |
| 15 casse | sauter sur la voiture et la frapper | mesuré (banc) |
| 17 journalistes | deux journalistes ont 60 s chacun ; ils sont sauvés passé z > 344, posés avec Triangle | mesuré (banc) |
| 19 maison piégée | objets simples maniés par les scripts, zones tournées, miroirs | mesuré (banc) |
| 20 réacteur | quatre panneaux `XE0x_XE_PANEL01` de 25 points de vie à casser | mesuré (banc) |
| 25 tante May | hélicoptère sur `STORY22_HELI_01`, puis arriver avant le métro | mesuré (banc) |
| 40 finale | 55 s pour entrer, neuf terminaux à éteindre, puis Octopus dans le hangar | mesuré (banc) |

## Retour de la console sur la 00.20, corrigé en 00.21

| Sujet | Ce qu'on a trouvé | Statut |
|---|---|---|
| Jour et nuit brusques | la ville était repeinte toutes les 0,08 h ; elle l'est par pas égaux de lumière (`Ciel::ecart`, 0,025), les lampes et fenêtres montent de 18 h à 19 h | confirmé (images PC) |
| À-coup toutes les 5 s | `vglMemFree` parcourt toute la mémoire (environ 100 ms) ; compté seulement derrière un menu ou un écran noir | mesuré (journal 00.20), à confirmer |
| Select | texte du disque : « appuie sur Select pour afficher le zoom de la carte » | lu |
| Pavé arrière | double appui bref, doigts posés ignorés (`pave.hpp`) | essayé sur console simulée |
| 6.95 | veut dire « différent » (0x4786C0), lu « égal » jusqu'ici, 543 usages | lu |
| 0.111 | (quartier, 'mission', cas, ?) lance une mission : pizzas, Mary Jane, photos du Bugle | lu, mesuré (banc) |
| 26.0, 26.1 | état d'un interrupteur, lu et imposé ; SWITCH_ON seulement quand il s'allume | lu (scripts) |
| 0.190, 0.191 | compteur « fait / total » et son affichage ; 0.200, 0.279 : ce qu'il reste | lu |
| 30.4 | cache le chrono, qui ne court plus tant qu'il est caché (mission 25 impossible sinon) | hypothèse vérifiée au banc |
| 6.132 sur une machine | elle suit le trajet nommé ; WALK_SPEED pour l'hélicoptère, RUN_SPEED pour le métro (24 m/s, 18 pendant la mission) | lu |
| Métro aérien | `LOOPING_TRAIN`, 122 points, trois voitures à 19 m, de 8,2 x 18,7 x 6,2 m | mesuré ; solide depuis la 00.23, il emporte le héros à 24 m/s |

## Retour de la console sur la 00.21, corrigé en 00.22

| Sujet | Ce qu'on a trouvé | Statut |
|---|---|---|
| Peter Parker en pleine mission | depuis la 00.13, la tenue de départ était prise pour une tenue refusée : après une scène en Peter, on ne revenait jamais à Spider-Man (`costume.hpp`) | confirmé (console simulée, journal « tenue ») |
| Pizzeria qui finit aussitôt | l'arrivée validait la tâche du chapitre 3 et lançait la mission du musée ; elle compte maintenant après une livraison. Un délit en cours bloquait aussi l'acceptation | confirmé (livraison entière, puis musée) |
| Courses | le symbole de l'étape était rouge et l'on pouvait en lancer une pendant une mission ; symbole bleu, message quand le temps est passé, fin si l'on s'éloigne de plus de 260 m | mesuré (course 122 finie) |
| Bâtiment ouvert | H76_CONNERBUILDING : cadre décalé de (-6,1 ; 13,5 ; 11,6), sa porte était enterrée ; le fichier n'a que quatre piliers au rez-de-chaussée, les murs sont à nous | confirmé (images) |
| Bas d'immeubles invisibles | 50 immeubles fermés par un mur sans image : ils portent maintenant leur façade | mesuré |
| Surfaces qui clignotent | toitures ROFMID1 et ROFMID2 au même niveau, façades dans le même plan, murs de ruelle posés sur la façade | mesuré (65 puis 0 cas sur les toits) ; à confirmer sur console |
| Plantage au musée | non reproduit : ni avec les contrôles de mémoire, ni avec ceux des fils, ni au hasard des touches. Le fichier reçu était celui de la 00.16 | ouvert |

Le héros automatique joue aussi dans le vrai programme : `SM2_PILOTE`, `PILOTE=1`, `LANCE`, `SAUTE`, `FOU`, `SUITE` (console simulée).

## Arènes, repaires, costumes (00.23)

| Sujet | Ce qu'on a trouvé | Statut |
|---|---|---|
| Entrées sous la ville | cinq salles B11I01, B14I01 (arène), D33I01, G63I01, G92I01 : `upper_airlock_mgr` descend le héros de 500 m, `lower_airlock_mgr` le remonte | lu, B14 essayé |
| Vente de l'arène | article 724, 5 000 points, mis en vente par `set_store_availability` au chapitre 16 ; l'achat met SV[198] à 1 | confirmé (guides en ligne et essai) |
| Choix d'une épreuve | XD01 : SV[198] au temps, SV[1B0] endurance, SV[1A4] chefs (1 : ouverte ; 19C, 1B4, 1A8 : finies) ; rangs SV[194], SV[1AC], SV[1A0] | lu |
| Lancement | l'interrupteur `items\\entities\\switch` met GV[3F4] = 1, GV[3F8], [3FC] ou [400] selon le genre, GV[404] = rang ; numéros 100 à 127 dans `conte_` | confirmé : 17 épreuves finies au banc |
| 0.271 sur un objet | l'interrupteur peut être l'objet lui-même, plus seulement une partie du décor | confirmé |
| 6.59 | numéro du quartier où se trouve un objet : 14, 11401, 5401 ; les renforts de l'endurance en dépendent | confirmé |
| `SW_ENDURANCE_ROUND_THREE_PACK` | absent du disque ; remplacé par `SW_ROUND_THREE_PACK`, qui a les mêmes personnages | hypothèse |
| Calypso, hommes-lézards | animations CA* et LZMN* du disque ; vie, distances et cadence sont les nôtres | hypothèse |
| Repaires | 36 numéros dans GV[358] ; le gestionnaire de porte met GV[574] = numéro et GV[578] = 1 ; le script finit quand on sort | lu, essayé |
| Repaire H80I03 | se lance comme les 35 autres en entrant par sa vraie porte (-1515, 1,5, 610) ; l'échec venait du banc, posé trop loin | essayé |
| Jeux d'arcade | bornes dans F49I01, salle F49I03 ; 0.111 lance le jeu, SV[1DC0] compte les jeux finis et ouvre le suivant ; 0.13 à 0.18 : tableau de score ; 6.115 et 6.55 parlent à une intelligence écrite en script | esquive et toile jouées en entier au banc (00.24) |
| Jeux d'arcade, suite | les quatre se jouent : drapeaux d'attaque GV[98C] dos, [990] droite, [994] gauche, [998] à [9A0] poings, [9C8] uppercut en courant, [9D8] coup en l'air ; adversaire visé en GV[988] | lu, joué jusqu'au bout |
| Histoire dans le vrai programme | le héros automatique finit 3, 4, 5, 6, 8, 9, 14, 18, 20 ; il se perd dans le Bugle (7, 17) et rate 12, 13, 15, qui passent au banc | à confirmer à la main |
| Costumes | peints par calcul sur le corps du héros (`garde_robe.cpp`), dessins, noms et couleurs du projet | essayé sur PC |

## Version 00.25

| Élément | Valeur | Statut |
|---|---|---|
| Matériau `smtranslucent` | +0x28 : 2 posé par-dessus, 3 lumière ajoutée, 4 assombrit ; +0x38 : 1 de jour seulement, 2 de nuit seulement | lu, confirmé à l'image |
| `S_NAT_TREESHADOW`, `S_DCL_CRACKS_S` | l'alpha dit ce qui reste du sol : inversé au chargement | confirmé à l'image |
| Point de passage | GV 0x18, écrit par le script ; après un échec la mission repart de là (3 s) | essayé (mission 6) |
| 0.33, 0.203, 0.155 | jauge de poursuite : montrer, part de l'avance (distance / 200), cacher | lu, essayé |
| `ITM_CHASECOMPASS` | flèche blanche au héros ; 6.86 sur une de ses parties l'oriente, en hauteur aussi | essayé |
| 9.1, 9.2, 9.3, 9.5, 9.6, 9.7 | repère : sur la boussole, avec sa distance, à l'écran, décalage, clignote, tenu au bord | lu (9.2, 9.6, 9.7 : hypothèse) |
| Événement `START_PRESSED` | le tuto de la liste des tâches l'attend ; envoyé par Start et par la flèche du bas | essayé (mission 4) |
| Boussole | centre (502, 370) sur 640 x 480, rayon 66, hauteur = 0,75 largeur ; agrandie, au milieu de l'écran ; unie dans une pièce | mesuré sur vidéo |
| Points | sous la jauge, alignés à droite sur x = 160 : total puis dernier gain | mesuré sur vidéo |
| Toile en combat | appui : aveugle ; maintenu : ficelle, fil tendu ; manche : tire (aux pieds, en l'air, de côté) ; L et Triangle : boule | textes 27, 198, 329, 337, 352 du jeu |
| Tenues 3 à 5 | teinture de l'image du disque, faite sur la console ; rien dans le dépôt | à nous |

## Version 00.26

| Élément | Valeur | Statut |
|---|---|---|
| Chute dans l'eau | script CITY, `spidey_sinks()` : gerbe, noir, sortie au plus proche des 64 points de `set_up_water_spawns()` (+0x354 places, +0x654 numéro de face, +0x228 25 faces tournées vers l'eau), réplique `smaiv040` à `043` ; compteur SV 0x2364 | lu, essayé |
| Niveau de la mer | -5 m | mesuré |
| Invites courtes | cartouche vert en haut au centre, un bouton et un mot | mesuré sur vidéo |
| Mission 7 | bureau, couloir, changement de tenue aux toilettes, 5 photos (repères jaunes avec distance), retour au journal | essayé jusqu'à la 9, conforme à la vidéo |

## Version 00.27

| Élément | Valeur | Statut |
|---|---|---|
| Verrous sur la console | `pthread` n'était pas lié en entier : `std::mutex`, compteurs de `shared_ptr`, objets statiques et exceptions restaient sans protection entre les fils | confirmé par deux images d'arrêt (musée 25/12, chapitre 3 26/12) |
| Mémoire | tas de 128 Mo et réserve de 88 Mo pour les blocs d'au moins 32 Ko ; lots de 16 384 sommets au plus | arrêt de la 00.26 : 134 Mo pris sur 192, plus de trou de 1,5 Mo |
| Repères | vert « ? » quelqu'un appelle ; rouge « ! » bandit, à moins de 40 m ; jaune but, délit, volontaire et personne à secourir ; bleu histoire ; blanc lieu de la tâche, sans distance, éteint pendant une mission | mesuré sur vidéo |
| Cercle d'un repère | plein quand rien ne le masque, en pointillés sinon ; celui d'un bandit jaunit depuis le haut à mesure qu'il perd sa vie | mesuré sur vidéo |
| Chronomètre | police `I_ZEROES`, places `counter_text_*` d'IGO_GAUGE (pied de ligne à 102), teinte 0 vert, 1 jaune, 2 rouge | lu, conforme à la vidéo |
| Pizzas | `IGO_PIZZA_COUNTER` : 0.201 combien, 0.202 leur état de 0 à 4, 0.156 éteint le cadre ; retour montré par le repère de CITY (GV 0x144) | lu, essayé de bout en bout |
| Jeton ramassé | `IGO_3D_BONUS_ICON_GAUGE` ; 0.27(dessin, texte, nombre, total), dessins par ordre alphabétique : 0 chatte noire, 1 bouée, 2 photo, 3 hélicoptère, 4 cachette, 5 long saut, 6 secret, 7 gratte-ciel | lu |
| Districts | 29 noms en 0x5E24A8, choisis par la place du héros (0x37FEC8) : grille de 150 m, quelques bords en biais | lu, conforme à la vidéo |
| Mission 5 | attend le passage à la pizzeria ; un délit en cours éteint le marqueur, il revient ensuite | mesuré sur vidéo |
| Fin d'un délit | n'efface plus que les repères et les listes créés depuis son début | essayé |

## Version 00.28

| Élément | Valeur | Statut |
|---|---|---|
| Couleurs de la ville | recalculées sur l'autre cœur pendant le dessin (12 000 sommets par image, 24 000 quand l'heure glisse) ; auparavant 3 à 12 ms sur le fil du jeu | essayé, sans conflit entre fils ; gain à mesurer sur la console |
| Journal | ligne « detail » : héros, caméra, gestes, combat, ville, monde, attente de la peinture | pour la prochaine mesure |
| Cadres verts | image `I_GREEN_BOX_TRIM` : « … sauvés 0/6 » (0.190 nombres, 0.191 libellé, 0 par défaut « JOURNALISTES SAUVES », 0.276 visible), marques de Quentin Beck (0.281, 0.206, 0.207), coups (0.278, statique 0x306E4 de STORY_10) ; cartouche des invites `btn_hlp_txt_box` avec `I_PIZZA_COUNTER` | lu, conforme à la vidéo |
| Croix de vie | ITM_MARKHEALTH, tombe sur le héros après un délit réussi, +200 points de vie | lu, essayé |
| Panneau de fin | aussi pour les missions de volontaire (`VM_*`) ; titre sans cadre d'onglet | mesuré sur vidéo |
| Mission 17 | porte du théâtre : on entre depuis la rue (z > 412), hall XC01 (quartier 5301) à y -463 | essayé jusqu'au sauvetage |

## Version 00.29

| Élément | Valeur | Statut |
|---|---|---|
| Caméra des scènes jouées en ville | « MARKY_CAM » : 0.87 l'allume, 0.78 rend celle du joueur, 6.137 la place, 6.39 et 6.38 le point visé, 6.72 sa place, 6.162 la déplace en t secondes ; coupes, travellings et panoramiques du Bugle, du Rhino, de la statue, de la Chatte noire | lu, conforme à la vidéo |
| Valeurs communes de la ville | CITY `numbers_init` : repères en GV[0], [4], [758] ; axes X, Y, Z en GV[90C], [918], [924] (portes qui glissent ou tournent, bateaux qui penchent) ; gris en [96C] | lu |
| Ralenti d'un script | 0.196 ralentit tout le monde : arme du Rhino, adversaires, passants, voitures | lu, conforme à la vidéo |
| Heure pressée | `hurry_up_to(h)` : 960 fois le temps réel, 0,27 h par seconde ; le ciel glisse à cette allure | lu |
| Teintes des décors | 6.139 en 0 à 1 ou en 0 à 255, 6.156 avec opacité : fosses vertes et rouges de Quentin Beck | lu, conforme à la vidéo |
| Textures empruntées à CITY | 18 textures d'objets de mission absentes de leur paquet (`communes.cpp`) : cerceaux, bouclier de la statue, voitures accidentées | mesuré |
| Images à trous des personnages | matières « character » : alpha nul = trou (verres de lunettes de Peter, fourrure) ; « smcharenv » : alpha = force du reflet | lu, conforme à la vidéo |
| Feuilles à deux faces | deux faces dos à dos au même endroit : écartées de 3 mm chacune ; une face se voit du côté opposé à son produit vectoriel | mesuré |
| Bras souples d'Octopus | entité OCRIG : os de départ, os d'arrivée, image DOC_OCK_TENTACLE, rayon 0,085 ou 0,07, répétitions 7 ou 10 ; tube tendu le long des os | lu ; la courbe est à nous |
| Jauge d'adversaire | seulement après 0.275 (sept combats) ; genres 0 Octopus, 5 Shocker, 6 Mysterio, 7 Rhino ; éteinte quand il pend à sa toile | lu, conforme à la vidéo |
| Panneaux | 0.30 et 0.32 : OUI et NON, ou OK ; « POUR PASSER » pendant les scènes (0.277) ; 0.85 cache l'affichage | lu, conforme à la vidéo |
| Colonne du but (ITM_MARKDEST) | corrigé en 00.30 : visible dans la vidéo (424-428 s), voir plus bas | — |
| Marche commandée | deux secondes sans approcher du but : la porte refermée s'efface et le héros passe | choix du portage |

## Version 00.30

| Sujet | Ce qu'on sait | Statut |
|---|---|---|
| Objet lié à un os (6.130) | sa place est donnée dans le repère complet de l'os : sac à pizzas (dos), boîte (avant-bras du client) | lu, conforme à la vidéo (595, 629, 646 s) |
| Objet tenu à la main (6.105) | pend au bout du bras, tourné comme son porteur ; GRAVITY_VECTOR vers le haut : un ballon | conforme à la vidéo (394 s) |
| Mallette | modèle ITM_BRIEFCASEA de CITY ; malfrat 7, puis main gauche du héros, puis la dame | lu, conforme à la vidéo |
| Gestes de mission des passants | table de l'entité du passant, pour les états que nomme le script (PIZZA_GRAB, PIZZA_HOLD…) ; un passant chargé avant la mission est relu | lu |
| Fiche d'arme d'un personnage | entité, 0xD0 octets par arme : os de la main +0, étui +20, objet +40, place +60, portée +84, degrés et mètres en main +90 et +9C, à l'étui +A8 et +B4 | lu |
| Sens des angles d'une arme | tours X, Y puis Z, négatifs en vecteurs lignes : seule convention qui met les quatre canons droit devant (écart < 0,1) avec la pose de combat | mesuré |
| 6.6 (entité, place, nombre) | garnit ou vide une place : « r_pistol », « l_mp5 », « r_pipe » ; 3.6 (ia, place) fait dégainer | lu |
| TGxGUNAIM, COPAIM… | gestes partiels : seuls quelques os sont animés (masque des canaux), à poser sur la garde de combat (JCKYF, STRAFEF) | mesuré |
| Tir des malfrats | cadence, dégâts (7, 5, 16), chances de toucher selon la vitesse du héros : à nous ; sons WEAPO001 et WEAPO003, ricochets 004 à 008 | hypothèse, sons lus |
| Désarmer | le premier fil de Triangle arrache l'arme (geste DISARM) et compte dans gv_enemies_disarmed ; à terre, il la lâche | gestes et compteur lus, règle à nous |
| Colonne du but (ITM_MARKDEST) | son propre script la teinte (0,5 1 0,6), la fait tourner, l'allume (6.110 = 1) et l'éteint (6.110 = 2) | lu, conforme à la vidéo |
| Pièce rappelée d'un objet caché | seule cette pièce revient ; les autres reviennent quand l'objet entier est remontré | déduit de deux scripts |
| Entité posée à l'origine | pas encore placée par son script : ni montrée ni solide | choix du portage |

## Suite

1. Journal de la vraie Vita : vitesse, mémoire, défauts, missions finies à la main.
2. `construire.py` sur un vrai macOS et un vrai Windows (essayé sous Linux, x86-64 et ARM, et sous Wine).
3. New 2DS XL : même cœur, quand la Vita tourne bien.

## Environnement

| Élément | Valeur | Statut |
|---|---|---|
| VitaSDK | archive GitHub `vitasdk/autobuilds` du 20 décembre 2026 ; vitaGL a226645, vitaShaRK, SceShaccCgExt, math-neon et taiHEN 0.11 compilés depuis leurs sources | confirmé : produit un `.vpk` |
| Espace libre sur le Mac | 16 Go le 24 décembre 2026 | mesuré |

## Version 01.00

| Élément | Ce qu'on a trouvé | Statut |
|---|---|---|
| Voix des passants et des malfrats | fiche d'entité : groupes de répliques (0x38 octets, nombre à +2C), puis leurs tables ; huit nombres après le repère 0xCDCDCD01 : le 2 est ce que l'adversaire rapporte, le 5 le numéro de sa voix | confirmé : 9 personnages lus, voix trouvées dans la banque |
| Fiches des passants | dans CITY sous un autre nom (`PED_FEM_SIMPLE` pour `PED_FEM_NORM`…) : la voix ne dépend plus du chargement du modèle | confirmé |
| 6.15 | dit une réplique ou joue un bruit ; un nom de réplique finit par trois chiffres | confirmé sur les 245 noms employés |
| Passants qui appellent | l'icône n'est montrée que si l'on peut accepter ; un délit de rue à plus de 45 m cède la place ; le paquet de la mission se lit à 40 m du passant | choix du portage |
| Témoin du bateau, de l'embuscade | aucun trottoir assez près ou hors de vue : cherché à 170 m et 130 m | choix du portage |
| Caméras de script | 90° de champ en largeur (image 4:3) : 58,7° en hauteur sur notre écran ; on avait 45°, les personnages sortaient de l'image | mesuré sur la vidéo (655 s) |
| Clients assis | objets `*_CHAIR`, `*_SOFA`, `*_BENCH` : point à 0,6 ou 0,7 m devant le siège, une chance sur deux (scripts `GI_DINER_CHAIR`…) ; gestes CIVSSIT | lu ; huit personnes au plus, choix du portage |
| Musique | `music_manager` de CITY : signal 1 musique de mission, 2 l'arrête, 4 arrête celle de la ville ; en ville, deux minutes de musique toutes les trois à quatre minutes ; les scripts d'histoire lancent les leurs | lu, entendu par les noms demandés au banc |
| Classe 23 | 0 monte en t secondes, 1 s'éteint, 2 va à un volume, 3 et 14 lit et règle la hauteur (l'air de la pizzeria accélère), 4 état (3 : joue), 5 et 17 volume, 7 et 8 joue, 9 prépare, 16 groupe de répliques ; 12 et 13 ne font rien | lu |
| Bruitages de mission | seules les banques de la ville étaient en mémoire : les autres étaient muettes. Lus à la demande, 3 Mo gardés | corrigé |
| Classe 18 | tubes : 0 ajoute un point, 7 déplace un point, 10 image, 14 épaisseur, 24 bout ; arcs du réacteur, bouclier d'Octopus, faisceaux des anneaux, traînée de la Chatte noire | lu ; le tracé de l'arc est à nous |
| 31.7 | rayon d'un déclencheur | lu |
| Déclencheur reposé sur le héros | s'il y était déjà, l'arrivée n'était pas signalée : la mission 32 pouvait attendre pour toujours | corrigé |
| À-coups en avançant | vitaGL agrandit chaque image pour ses réductions en relisant la mémoire vidéo : 57 ms pour 512 points de côté. Le bloc a maintenant sa taille finale d'emblée | lu dans vitaGL ; à mesurer sur la console |
| Tri de ce qui se voit | sur l'autre cœur, pendant l'habillage des personnages ; trois tampons d'affichage | aucun conflit entre fils (ThreadSanitizer) ; à mesurer sur la console |

Campagne au banc : les 32 étapes de l'histoire aboutissent (`outils/camp.sh`, avec les aides de quatre missions).

## Versions 01.01 et 01.02

### Combat (`engine/core/fiche.*`)

| Élément | Ce qu'on a trouvé | Statut |
|---|---|---|
| Fiche d'un geste (entité, type 3) | nom à +0, 0x01000000 à +1C (octet +1F seul quand le nom a trente lettres), poids +20, **dégâts +24** (entier), drapeaux +28 (0x10 : renverse), direction du lancer +8C, vitesse +C8 | confirmé : toutes les fiches relues |
| Points de vie | mot à +68 après le nom `SHOOT_THRU` | lu ; héros 200, Rhinocéros 450, Shocker 1000 (700 par son script), Calypso 1313, Octopus 400, malfrats 28 à 140 selon la difficulté de leur script |
| Coups du héros | 5, 10, 20 ; montant 15 ; ripostes 35 ; suite sous réflexes 20, 20, 25 ; en l'air 10, 10, 15, 25 | lu |
| Coups des malfrats | 10 à 20, lourds 15 à 25, objets 15 à 30 ; un même geste change de dégâts selon l'action qui l'emploie | lu |
| Fiche d'une arme | dégâts +13C, chargeur +140, secondes entre deux coups +154, écart +164 ; pistolet 15, mitraillette 10, fusil de précision 67 | lu |
| Consignes d'un groupe | natives 0.49, 0.180, 0.181, 0.182, 6.21 : combien attaquent ensemble, délai et chance de chaque sorte de coup | lu |
| Vie du héros | ne remonte pas seule | mesuré sur la vidéo : 155 s sans bouger (2160 – 2315 s) |
| Rhinocéros | jauge vidée en 18 s de coups portés sur la vidéo (2149 – 2196 s) : cohérent avec 450 points | mesuré |

### Effets (`engine/core/particules.*`)

| Élément | Ce qu'on a trouvé | Statut |
|---|---|---|
| Système (type 0x1B, `PS_*`, `PFPL`) | nombre d'émetteurs +24, leurs places +28 ; un émetteur commence par `PEDY`, un émetteur vide par `PEDI` | confirmé : 145 systèmes |
| Émetteur | nombres en 128es ; seize couleurs au choix +0C, couleur au fil de la vie +4C (128 : pleine), tailles au fil de la vie +CC ; taille +14C, largeur +150, hauteur +154 ; va-et-vient +160, +164, rythme +16C ; mélange +171 (0 ajoute, 1 recouvre) ; angle +178, rotation +17C ; force +190, attente +194, nombre +198, seizièmes de grain par seconde +19C, vitesse +1A4, durée +1D0 (0 : sans fin), ancre +1E4, drapeaux +1E8 (0x20000 à plat, 0x10000000 dans le plan de l'objet), avance vers la caméra +1EE ; image +158, trajectoires +1D8 | lu ; comparé à la brume de la fête foraine (7030 et 7050 s) |
| Trajectoires (type 0x1C, `PT_*`, `PFTR`) | coins +14 et +18 sur 11, 10 et 11 bits en huitièmes de mètre ; nombre +1C, table +20 : naissance, mort, nombre de clés, place ; une clé toutes les trois images, 11:10:11 entre les coins | confirmé |
| Où ils sont posés | pièce d'un objet composé dont l'étiquette a `PS_` à +90, ou étiquette seule d'un quartier ; sinon créés par un script (`fx\entities\ps_…`) | lu |
| Coups, balles, sorts, chute dans l'eau | l'exécutable les lance ; nous les lançons aux mêmes moments, reconnus à leurs noms (`PS_SMHITREACTA`, `PS_BULLETHITA`, `PS_CLPFIREBALL`…) | choix du portage |
| Script d'un chef (`SHOCKER`, objet `ENX_MASTER_OBJECT`) | il crée et montre lui-même ses effets ; le programme ne fait que l'appeler : `shocker_lighthouse_…`, `shocker_cone_…`, `shocker_groundzero_…` (`going_into_service`, `frame_advance`, `going_out_of_service`) et `shocker_invincible_block` | lu ; joué par notre machine depuis la 01.02 |
| `lighthouse_frame_advance(origine, direction × longueur, rayon, touché)` | faisceau violet qui suit le joueur ; 6.97 l'arrête au mur | lu ; vidéo 9935 – 9941, 11189 – 11192 s |
| `groundzero_frame_advance_prep(place, durée)` puis `_blast(place, rayon, durée)` | l'écran s'assombrit, l'éclair part deux secondes avant la fin, deux sphères grandissent, écran blanc qui s'efface en 2,5 s | lu ; charge de quatre secondes mesurée (9944 – 9948, 9989 – 9992, 9997 – 10001 s) |
| Dégâts, portées et fréquence de ces attaques | 8 par demi-seconde de faisceau, 10 pour le souffle, 40 pour l'explosion à moins de 15 m sans mur entre deux ; coups renvoyés pendant la charge | les nôtres |
| 6.97, 6.140 | où un effet s'efface le long de son axe ; taille par axe d'un objet `FX_*` | lu |
| `FX_WHITESCREEN`, `FX_BLACKSCREEN` | collés à la caméra : un voile blanc ou noir sous l'affichage | lu |
| Tirs de ses malfrats | `PS_SHCKER_MULTIBLAST_MFTG`, `PS_SHCKER_WPN_SNGBLSTH`, `PS_SHCKRWPN_01EXPTG` : les seuls de leur paquet ; éclat jaune pâle puis nuage violet | comparé à la vidéo (9963 s) ; le vert du fichier est ramené au jaune |
| Sorts de Calypso | feu et glace, un sur deux ; cercle de runes au départ | lu dans CALYPSO |
| Troisième rampe (+8C) | seize couleurs, blanches dans presque tous les émetteurs | non employée, rôle inconnu |
| Surface couverte | au-delà de cinq écrans, un grain sur deux, puis sur trois… plus denses | choix du portage ; la foire en couvre 1,4 à 2,4 |
| Voiture posée par un script | la voiture de la circulation qui se trouvait là s'en va | choix du portage |
