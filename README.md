# PokéRush 1.0 · NumWorks & Windows

## Téléchargements / Downloads

| Plateforme / Platform | Télécharger / Download | Installation |
| --- | --- | --- |
| NumWorks N0120 | [PokéRush 1.0 (.nwa)](https://github.com/tonios131010-lab/Pokerush/raw/refs/heads/main/release/1.0/PokeRush-1.0.nwa) | [Guide NumWorks](release/1.0/Jouer.txt) |
| Windows 64 bits | [PokéRush 1.0 Windows x64 (.zip, 16 Mo)](https://github.com/tonios131010-lab/Pokerush/raw/refs/heads/main/release/1.0/Windows/PokeRush-1.0-Windows-x64.zip) | [Guide Windows et commandes](release/1.0/Windows/LISEZ-MOI.txt) |

**Windows** — Extrais tout le ZIP, puis lance `PokeRush.exe`. Garde le dossier `data` à côté de l’exécutable pour le son. F11 active le plein écran. Les sauvegardes se trouvent dans `%APPDATA%\PokeRush`.

**Windows** — Extract the entire ZIP and run `PokeRush.exe`. Keep the `data` folder next to the executable for audio. Press F11 for fullscreen. Saves are stored in `%APPDATA%\PokeRush`.

**NumWorks** — [Transférer le .nwa / Install the .nwa](https://my.numworks.com/apps). Back up your Python scripts and extra apps first.

[Notes de version](release/1.0/Notes.md) · [Sources NumWorks](release/1.0/PokeRush-1.0-sources.zip) · [SHA-256 NumWorks](release/1.0/SHA256SUMS) · [SHA-256 Windows](release/1.0/Windows/SHA256SUMS)

## Le jeu / About

PokéRush is a battle and recruitment roguelike for NumWorks and Windows. Choose Mega Evolution, Terastallization, Dynamax or Z-Moves. Draft your team, play singles or doubles, challenge a boss every ten battles and keep playing beyond battle 100. French and English are available in Settings.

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

With the [build dependencies](docs/Compilation-1.0.md) installed, run `python3 tools/build.py` and then `bash tests/run.sh`. The output is `build/pokerush.nwa`. For Windows, use the PC sources in this repository. The standalone NumWorks source ZIP omits PC audio assets. To rebuild with the packaged audio, install Zig 0.15.2 and Pillow, then run the following from the repository root after extracting the vendor files above.

```sh
unzip -n release/1.0/Windows/PokeRush-1.0-Windows-x64.zip "PokeRush/data/*" -d build
python3 -c "import sys, shutil; sys.path.insert(0, 'tools'); import build_pc as pc; pc.compile_exe(); shutil.copytree('build/PokeRush/data', pc.OUT / 'data', dirs_exist_ok=True); pc.package()"
```

## Credits

[Authors](AUTHORS) · [pokeemerald-expansion](https://github.com/rh-hideout/pokeemerald-expansion). Both upstream credit files are included in the source ZIP. Unofficial fan project, unaffiliated with Nintendo, Game Freak, Creatures or The Pokémon Company. Pokémon belongs to its respective owners.
