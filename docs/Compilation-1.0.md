# PokéRush 1.0 · Sources NumWorks

Cette édition se compile sur Linux. Le dossier contient les sources, les données modifiables, les images utilisées, les outils de conversion et les tests. Les compilateurs et les paquets Python et Node sont à installer séparément. Aucune ROM ni copie complète d’Emerald Expansion n’est nécessaire.

## Construire le jeu

Décompresser l’archive, ouvrir un terminal dans le dossier contenant ce fichier. Prévoir Python 3.11 ou plus récent avec venv, GCC pour les tests, GCC ARM embarqué avec newlib et binutils, Node.js avec npm et libdeflate. Exemple sous Debian ou Ubuntu, selon la version des paquets disponibles.

```sh
sudo apt install python3-venv gcc gcc-arm-none-eabi binutils-arm-none-eabi libnewlib-arm-none-eabi libdeflate0 nodejs npm
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements.txt
npm install --prefix build/toolchain --no-save nwlink@1.0.0
python tools/build.py
```

La première installation télécharge les dépendances. Versions utilisées pour cette édition : GCC ARM 14.2.1, Node 24.24.0, nwlink 1.0.0 et Pillow 12.1.1. Si le compilateur produit un binaire trop gros, vérifier la version de GCC et la présence de libdeflate. Contrôler les lignes FLASH et RAM. Le fichier à transférer est `build/pokerush.nwa`. Le fichier `.bin` sert au calcul de la place et au simulateur.

## Où intervenir

| Modification | Fichiers |
|---|---|
| Adversaires, composition en duo, choix du cristal | src/game/trainer.c et progression.inc |
| Starters et récompenses | src/game/starters.inc et rewards.inc |
| Difficulté, prix et boss | tools/tuning.py, data/balance_overrides.json et data/bosses.csv |
| Espèces, objets et attaques | data/roster.csv, items.csv, moves.csv et les fichiers *_overrides.json |
| Règles des tours et IA | src/game/battle.c et ai.c |
| Enchaînement des écrans | src/game/play.c, fight.c, screens.c et guide.inc |
| Images et icônes | assets/, vendor/, tools/convert_assets.py et menu_icons.py |
| Sauvegardes et commandes | src/core/save.c, dex.c et src/platform/input.c |

Pour passer le coût d’un point de statistique de 45 à 40, remplacer le contenu initial vide de `data/balance_overrides.json` par `{"rules":{"shop":{"stat_cost":40}}}`. Après compilation, vérifier que `build/gen/data.h` contient `#define PR_STAT_COST 40`. Remettre `{}` pour rétablir les valeurs par défaut. Vérifier si une surcharge JSON remplace la valeur du CSV. Conserver les identifiants et l’ordre des entrées pour préserver les références des sauvegardes. Une espèce ajoutée peut nécessiter des ressources supplémentaires. Les extraits de vendor couvrent le catalogue 1.0.

Les fichiers de build/gen sont régénérés. Après un changement dans vendor, les scripts de conversion ou les données, forcer une reconstruction complète en mettant de côté build/gen et build/obj avant de relancer le script. Conserver build/toolchain.

## Tester

```sh
bash tests/run.sh
POKERUSH_POWER=3 build/tests/lab campaign 421 3 240 8 1 -1 > build/campagne-z.csv
python -m pip install unicorn==2.1.4
python tools/smoke_arm.py shot:accueil _ home _
```

La première commande lance les tests C et compile le banc de campagne. La deuxième teste la voie Z, avec 0 pour Méga, 1 pour Téra, 2 pour Dynamax et 3 pour Z. Le banc avance après une défaite. Ses résultats servent à comparer des versions. La dernière commande exécute le binaire ARM avec un écran et un stockage simulés. Les captures arrivent dans build/arm-lcd. Utiliser un dossier de travail distinct de ses sauvegardes.

## Origine des ressources

Projet amateur indépendant. Les extraits de [pokeemerald-expansion](https://github.com/rh-hideout/pokeemerald-expansion) sont fournis avec les crédits dans les deux fichiers CREDITS.md sous vendor. Les noms et les ressources Pokémon appartiennent à leurs titulaires respectifs. Cette archive ne confère aucune autorisation de redistribution de ressources tierces.
