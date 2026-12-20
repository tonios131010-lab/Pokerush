"""Laboratoire de PokéRush. Cache de compilation indépendant du jeu, aucune sauvegarde réelle."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from build_pc import ROOT, zig
from gen_data import Gen, font_chars
from tuning import PROFILE, read_profile

WINDOWS = os.name == "nt"
BUILD = ROOT / "build" / "lab"
DATA = ROOT / "data"
GAME = ["src/game/battle.c", "src/game/trainer.c", "src/game/ai.c"]
HIDDEN = {"creationflags": subprocess.CREATE_NO_WINDOW} if WINDOWS else {}


def run(args, **kw):
    # Avec CREATE_NO_WINDOW, un sous-processus imbriqué n'hérite pas toujours de stdout.
    if WINDOWS:
        kw.setdefault("stdout", sys.stdout)
        kw.setdefault("stderr", sys.stderr)
    return subprocess.run([str(x) for x in args], check=True, **HIDDEN, **kw)


def fingerprint(files):
    h = hashlib.sha256()
    for path in sorted(files):
        h.update(str(path).encode())
        h.update(path.read_bytes())
    return h.hexdigest()


def generate(stock=False, assets=True):
    """Le Studio ne remplace jamais les tables du jeu en cours de compilation."""
    BUILD.mkdir(parents=True, exist_ok=True)
    gen = BUILD / ("stock" if stock else "gen")
    gen.mkdir(exist_ok=True)
    deps = [ROOT / "tools" / f for f in ("tuning.py", "gen_data.py", "move_overrides.py", "stat_overrides.py", "expansion.py")]
    deps.extend(DATA.glob("*.csv"))
    deps.append(DATA / "abilities_v5.txt")
    if not stock:
        deps.extend(DATA.glob("*_overrides.json"))
    digest = fingerprint(deps)
    stamp = gen / ".catalog"
    if not stamp.exists() or stamp.read_text() != digest or not all((gen / f).exists() for f in ("data.c", "data.h", "bosses.inc")):
        if stock:
            with tempfile.TemporaryDirectory() as tmp:
                folder = Path(tmp)
                for csv in [*DATA.glob("*.csv"), DATA / "abilities_v5.txt"]:
                    shutil.copyfile(csv, folder / csv.name)
                Gen(folder, font_chars(folder), {}).run(gen)
        else:
            Gen(DATA, font_chars(DATA)).run(gen)
        stamp.write_text(digest)
    if assets:
        # Les images sont indépendantes du profil numérique.
        art = ROOT / "build" / "gen"
        deps = [ROOT / "tools" / "menu_icons.py", ROOT / "tools" / "convert_assets.py", DATA / "items.csv", ROOT / "tools" / "gen_data.py", ROOT / "tools" / "expansion.py", DATA / "roster.csv", DATA / "duel.csv"]
        deps.extend(p for p in (ROOT / "assets").rglob("*") if p.is_file())
        if not (art / "assets.h").exists() or not (art / "assets.c").exists() or any(
                p.stat().st_mtime_ns > (art / "assets.c").stat().st_mtime_ns for p in deps):
            run([sys.executable, ROOT / "tools" / "convert_assets.py", ROOT / "assets", art], cwd=ROOT)
    return gen


def compile_host(entry, sources, gen, *, assets=True, defines=(), name=None, force=False):
    """Cache par objet et par contenu (y compris les en-têtes) pour modifier et retester rapidement."""
    art = ROOT / "build" / "gen"
    folder = gen / "obj"
    folder.mkdir(exist_ok=True)
    cc = zig() + ["cc", "-target", "x86_64-windows-gnu", "-mno-ms-bitfields"] if WINDOWS else [os.getenv("CC", "cc")]
    flags = ["-std=c11", "-O2", "-Wall", "-Wextra", "-Wno-unused-parameter",
             "-Isim", "-Isrc", f"-I{gen}", f"-I{art}", *defines]
    src = [ROOT / entry, *(ROOT / f for f in sources), gen / "data.c"]
    headers = [gen / "data.h", gen / "bosses.inc", *list((ROOT / "src").rglob("*.h")), *list((ROOT / "sim").glob("*.h"))]
    if assets:
        src.append(art / "assets.c")
        headers.append(art / "assets.h")
    signature = fingerprint(headers) + repr(cc + flags)
    objects = []
    changed = False
    for path in src:
        obj = folder / (path.stem + ".o")
        stamp = obj.with_suffix(".sha")
        base = repr(cc + flags) + fingerprint([art / "assets.h", ROOT / "src/gfx/image.h"]) if path == art / "assets.c" else signature
        digest = hashlib.sha256(base.encode() + path.read_bytes()).hexdigest()
        if force or not obj.exists() or not stamp.exists() or stamp.read_text() != digest:
            run([*cc, *flags, "-c", path, "-o", obj], cwd=ROOT)
            stamp.write_text(digest)
            changed = True
        objects.append(obj)
    exe = gen / ((name or Path(entry).stem) + (".exe" if WINDOWS else ""))
    libs = ["-luser32", "-lgdi32"] if WINDOWS else []
    if changed or not exe.exists() or any(p.stat().st_mtime_ns >= exe.stat().st_mtime_ns for p in objects):
        run([*cc, *objects, *libs, "-o", exe], cwd=ROOT)
    return exe


def demo_exe(entry, gen):
    files = sorted(p for p in (ROOT / "src").rglob("*.c") if p.name != "main.c")
    return compile_host(entry, [*files, "sim/eadk_host.c"], gen)


def simulate(exe, script, out, **env):
    out.mkdir(exist_ok=True, parents=True)
    run([exe], cwd=out, env={**os.environ, "SIM_SCRIPT": script, "SIM_OUT": str(out), **env}, timeout=30)


def catalog():
    return Gen(DATA, font_chars(DATA), {}).run(None)


def encode_teams(doc, model):
    """Noms symboliques dans le scénario. L'interface C ne reçoit que des entiers validés."""
    if not isinstance(doc, dict) or set(doc) - {"a", "b", "duo"} or type(doc.get("duo", False)) is not bool:
        raise ValueError("Le scénario doit contenir deux équipes a et b et éventuellement un booléen duo.")
    species = list(model.entries["species"])
    attacks = [""] + list(model.entries["moves"])
    lines = []
    for side in ("a", "b"):
        team = doc.get(side, [])
        if not isinstance(team, list) or not 1 <= len(team) <= 6:
            raise ValueError(f"Équipe {side.upper()} · de 1 à 6 membres.")
        if doc.get("duo") and not 2 <= len(team) <= 4:
            raise ValueError("En duo, choisir de 2 à 4 membres par équipe.")
        lines.append(str(len(team)))
        for p in team:
            if isinstance(p, str):
                p = {"species": p}
            if not isinstance(p, dict) or set(p) - {"species", "nature", "ability", "item", "moves", "training"}:
                raise ValueError("Fiche de combat invalide.")
            name = p.get("species")
            if not isinstance(name, str) or name not in species or (name not in model.bases and "learn" not in model.entries["species"][name].base):
                raise ValueError(f"Espèce inconnue {name!r}. Choisir la forme de base et son objet.")
            nature, ability = p.get("nature", -1), p.get("ability", -1)
            if type(nature) is not int or type(ability) is not int or not (-1 <= nature < 25 and -1 <= ability <= 1):
                raise ValueError("Nature ou talent invalide.")
            item = p.get("item")
            if item is not None and item not in model.item_ids:
                raise ValueError(f"Objet inconnu {item}.")
            ids = p.get("moves", [])
            if not isinstance(ids, list) or len(ids) > 4 or any(m not in attacks[1:] for m in ids) or len(set(ids)) != len(ids):
                raise ValueError(f"{name} · choisir jusqu’à 4 attaques distinctes.")
            move_ids = [attacks.index(m) for m in ids] + [0 if ids else -1] * (4 - len(ids))
            line = [species.index(name), nature, ability, -1 if item is None else model.item_ids.index(item), *move_ids]
            training = p.get("training", {})
            stats = ("hp", "atk", "def", "spe", "spa", "spd")
            if not isinstance(training, dict) or set(training) - set(stats):
                raise ValueError(f"{name} · training attend hp, atk, def, spe, spa ou spd.")
            points = [training.get(k, 0) for k in stats]
            if any(type(n) is not int or not 0 <= n <= 32 for n in points) or sum(points) > 66:
                raise ValueError(f"{name} · 32 points par statistique et 66 au total au maximum.")
            if name == "SHEDINJA" and points[0]:
                raise ValueError("Munja garde toujours 1 PV.")
            lines.append(" ".join(map(str, line + points)))
    return "\n".join(lines) + "\n"


def parser():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("task", choices=["campaign", "match", "validate", "screens", "test", "balance"])
    p.add_argument("--stock", action="store_true", help="Ignorer les profils locaux")
    p.add_argument("--force", action="store_true", help="Recompiler les objets")
    p.add_argument("--seed", type=int, default=58744)
    p.add_argument("--count", type=int, default=270)
    p.add_argument("--last", type=int, default=100)
    p.add_argument("--skill", type=int, default=8)
    p.add_argument("--opponent", type=int, default=8)
    p.add_argument("--difficulty", type=int, choices=range(3), default=1)
    p.add_argument("--starter", type=int, default=-1)
    p.add_argument("--final-only", action="store_true", help="Exclure les sous-évolutions de la campagne")
    p.add_argument("--scenario", type=Path, help="Fichier JSON d’un match, sinon entrée standard")
    p.add_argument("--log", action="store_true", help="Journal du premier combat")
    p.add_argument("--out", type=Path)
    return p


def main():
    args = parser().parse_args()
    if not (1 <= args.seed <= 4294967295 and 1 <= args.count <= 10000 and 1 <= args.last <= 1023
            and 0 <= args.skill <= 10 and 0 <= args.opponent <= 10 and -1 <= args.starter < (27 if args.final_only else 81)):
        raise ValueError("Vérifiez la graine (1–4294967295), les essais (1–10000), le dernier combat (1–1023), l’IA (0–10) et le starter (-1 à 80, ou 26 maximum hors sous-évolutions).")
    if args.task == "validate":
        model = catalog()
        path = DATA / PROFILE
        diff = model.validate({} if args.stock or not path.exists() else read_profile(path))
        generate(stock=args.stock, assets=False)
        print(f"Profil valide · {sum(len(v) for v in diff.values())} fiches modifiées.")
        return
    gen = generate(args.stock)
    if args.task == "screens":
        from screenshots import capture
        capture(gen, args.out or BUILD / "screens")
        return
    if args.task in ("test", "balance"):
        from test_pc import SUITES
        for suite, sources in SUITES.items():
            if args.task == "balance" and suite != "trainer":
                continue
            exe = compile_host(f"tests/test_{suite}.c", sources, gen, assets=suite in ("trainer", "local"), force=args.force)
            with tempfile.TemporaryDirectory() as tmp:
                print(f"\n=== {suite} ===", flush=True)
                run([exe] + (["--balance"] if args.task == "balance" else []), cwd=tmp,
                    env={**os.environ, "SIM_OUT": tmp, "SIM_SCRIPT": "x"}, timeout=120)
        return
    exe = compile_host("tests/lab.c", GAME, gen, force=args.force)
    command = [exe, args.task, args.seed, args.count]
    stdin = None
    if args.task == "campaign":
        command += [args.last, args.skill, args.difficulty, args.starter]
    else:
        doc = json.loads(args.scenario.read_text(encoding="utf-8-sig")) if args.scenario else json.load(sys.stdin)
        stdin = encode_teams(doc, catalog()).encode()
        command += [int(bool(doc.get("duo"))), args.skill, args.opponent, int(args.log)]
    command.extend([int(not args.final_only)])
    output = run(command, input=stdin, stdout=subprocess.PIPE, cwd=gen).stdout.decode("utf-8").replace("\r\n", "\n")
    if args.out:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(output, encoding="utf-8")
        print(args.out.resolve())
    print(output, end="")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as e:
        sys.exit(f"Erreur · {e}")
