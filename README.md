# PokéRush 1.0 · NumWorks N0120

[Download the game / Télécharger le jeu](https://github.com/tonios131010-lab/Pokerush/raw/refs/heads/main/release/1.0/PokeRush-1.0.nwa) · [Installation](release/1.0/Jouer.txt) · [Changements](release/1.0/Notes.md) · [Sources](release/1.0/PokeRush-1.0-sources.zip)

PokéRush is a battle and recruitment roguelike for NumWorks. Choose Mega Evolution, Terastallization, Dynamax or Z-Moves. Draft your team, play singles or doubles, challenge a boss every ten battles and keep playing beyond battle 100. French and English are available in Settings.

Choisis ta mécanique et ton starter, recrute ton équipe et affronte un boss tous les dix combats. La campagne continue après le combat 100. Avant le transfert sur [NumWorks](https://my.numworks.com/apps), sauvegarde tes scripts et applications additionnelles.

## Build from a clone / Compiler depuis un clone

The release ZIP contains the exact graphics and data needed for this version. Extract only its vendor directory into the repository before building. For a standalone source tree, extract the entire ZIP in a separate folder.

Depuis la racine du dépôt, extrais les ressources fournies dans l’archive avant de suivre le [guide de compilation et de modification](docs/Compilation-1.0.md).

```sh
cd release/1.0
sha256sum -c SHA256SUMS
cd ../..
unzip -n release/1.0/PokeRush-1.0-sources.zip 'PokeRush-1.0/vendor/*'
mv PokeRush-1.0/vendor .
rmdir PokeRush-1.0
```

With the [build dependencies](docs/Compilation-1.0.md) installed, run `python3 tools/build.py` and then `bash tests/run.sh`. The output is `build/pokerush.nwa`. Version 1.0 targets NumWorks. See the [archived documentation](docs/README-pre-1.0.md) for earlier PC builds.

## Credits

[Authors](AUTHORS) · [pokeemerald-expansion](https://github.com/rh-hideout/pokeemerald-expansion). Both upstream credit files are included in the source ZIP. Unofficial fan project, unaffiliated with Nintendo, Game Freak, Creatures or The Pokémon Company. Pokémon belongs to its respective owners.
