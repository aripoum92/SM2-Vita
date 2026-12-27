# Mettre le dépôt en ligne

Ce guide n'est pas un avis juridique. Il réduit les risques, il ne les supprime pas : l'ayant droit d'un jeu peut demander le retrait d'un projet
même quand celui-ci ne contient aucun de ses fichiers.

## Avant la première mise en ligne

1. **Contrôle.** Dans le dossier du projet :

   ```sh
   git status                              # rien à enregistrer
   python3 tools/verifier_depot.py         # attendu : rien du jeu, publiable
   ```

   S'il signale un fichier de l'historique, ne publie pas : un fichier effacé reste lisible dans les anciens enregistrements. Le plus sûr est de
   repartir d'un historique neuf (étape 2, seconde variante).

2. **Ton adresse.** Chaque enregistrement porte un nom et une adresse électronique, visibles de tous. Regarde-les :

   ```sh
   git log --format='%an <%ae>' | sort | uniq -c
   ```

   Si ton adresse personnelle s'y trouve et que tu ne veux pas la montrer, prends l'adresse « noreply » de ton compte (GitHub la donne dans ses
   réglages, à la page des adresses) et repars d'un historique neuf :

   ```sh
   git config user.name  "TonPseudo"
   git config user.email "TON_ADRESSE_NOREPLY"
   git checkout --orphan publication
   git add -A
   python3 tools/verifier_depot.py
   git commit -m "SM2 Vita, première version publique"
   git branch -M publication main          # l'ancienne branche reste dans ton dossier, sous son nom
   ```

3. **Le nom.** Préfère `sm2vita` à un nom qui contient « Spider-Man » : le nom du dépôt ne doit pas laisser croire à un produit officiel.
   Pas d'image du personnage dans le README ni comme vignette du dépôt.

4. **La licence.** `LICENSE` est au nom des « auteurs du projet SM2 Vita ». Tu peux y mettre ton pseudonyme.

## Mettre en ligne

1. Sur GitHub, crée un dépôt **vide** nommé `sm2vita` : sans README, sans licence, sans `.gitignore`, puisqu'ils existent déjà.
   Commence en **privé** : relis la page comme un visiteur, puis rends-le public dans ses réglages.
2. Dans le dossier du projet :

   ```sh
   git remote add origin https://github.com/TON_COMPTE/sm2vita.git
   git push -u origin main                 # ta branche principale peut s'appeler autrement : git branch
   ```

   N'emploie ni `--all` ni `--mirror` : seule la branche contrôlée doit partir.
3. Description proposée : « Moteur libre, non officiel, pour jouer à son propre disque PS2 de Spider-Man 2 sur PS Vita. Ni fichier du jeu, ni programme tout fait. »

## Pas de programme à télécharger

Le dépôt ne donne ni `vpk`, ni fichier préparé : chacun lance `construire.py` avec son disque. C'est le choix du projet, et il protège tout le monde.

- N'ajoute aucun fichier dans « Releases ». Pour marquer une version, une étiquette suffit : `git tag v01.01 && git push origin v01.01`.
- `verifier_depot.py` refuse tout `vpk`, dans les fichiers comme dans l'historique.
- Les contrôles automatiques de GitHub compilent le programme sur Mac, Windows et Linux pour vérifier que la fabrication marche. Ils ne gardent pas le
  résultat : n'y ajoute pas d'étape qui le mettrait à disposition.

## Ensuite

- Efface tout message où quelqu'un poste ou demande un fichier du jeu, ou un `vpk` tout fait.
- Pas de don ni de vente autour du projet : le rester gratuit est la meilleure des protections.
- Si un ayant droit écrit, ou si GitHub transmet une demande de retrait, ne réponds pas par une contestation sans avoir vu un juriste : c'est une
  déclaration qui engage. Retirer le dépôt est toujours possible.
