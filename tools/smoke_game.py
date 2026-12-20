"""Joue les mêmes scénarios sur l'exécutable Windows et le binaire ARM lié par nwlink."""
import os
import subprocess
import tempfile
from pathlib import Path
from PIL import Image
from smoke_arm import run as arm_run

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build" / "smoke"
PC = ROOT / "build" / "pc" / "PokeRush.exe"


def windows(script, out, saved=None, pc_menu=False):
    out.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        if saved is not None:
            (folder / "storage.bin").write_bytes(saved)
        env = dict(os.environ, SIM_OUT=tmp, SIM_SCRIPT=script, APPDATA=tmp)
        if pc_menu:
            env["SIM_PC_MENU"] = "1"
        else:
            env.pop("SIM_PC_MENU", None)
        subprocess.run([PC], cwd=tmp, check=True, timeout=30, env=env, creationflags=0x08000000)
        shots = {}
        for file in folder.glob("*.ppm"):
            with Image.open(file) as im:
                im.save(out / (file.stem + ".png"))
                shots[file.stem] = im.tobytes()
        assert len(shots) == script.count("shot:"), ("Clichés manquants", list(shots))
        f = folder / "storage.bin"
        return shots, f.read_bytes() if f.exists() else None


def press(keys):
    return "_ " + " ".join(k if k.startswith("shot:") or k.startswith("_") else k+" _" for k in keys.split())


def local(duo=False):
    mode = "down " if duo else ""
    draft = "ok " * 6
    squad = "ok ok right ok down ok left ok ok " if duo else "ok ok "
    turn = "ok " * (6 if duo else 2)
    first = turn if duo else "ok right shot:move ok "
    recall = "" if duo else "ok shot:last back "
    return press("down down ok " + mode + "ok ok shot:pass1 ok shot:draft " + draft + "shot:prepare ok shot:pass2 ok shot:draft2 down " +
                 draft + "ok " + squad * 2 + "_*1400 shot:choix1 ok shot:terrain " + first + "shot:choix2 ok shot:j2 " +
                 turn + "_*1500 shot:tour2 ok shot:degats " + recall + "right down ok shot:forfait ok shot:score ok ok shot:retour home")


def compare(script, path, storage=None):
    print(path, flush=True)
    pc, disk = windows(script, OUT / path / "pc", storage)
    arm, simulated = arm_run(script, OUT / path / "arm", storage)
    diff = [k for k in pc if arm[k] != pc[k]]
    assert not diff, ("Écrans divergents", diff)
    if disk is not None and storage is not None:
        assert disk == simulated, "Sauvegardes divergentes"
    print(len(pc), "captures Windows et ARM identiques")
    return pc, disk, simulated


def main():
    empty = bytes(32768)
    options, settings, _ = compare(press("up ok shot:defaults down down down shot:before ok shot:off back home"),"options",empty)
    assert options["off"] != options["before"]
    restored, _, _ = compare(press("up ok down down down shot:off back home"), "options-retour", settings)
    assert restored["off"] == options["off"]
    script = press("shot:titre ok shot:difficulte ok ok shot:pouvoir ok ok back down shot:starter shift shot:capacites ok _*800 shot:action ok shot:attaques home")
    pics, disk, _ = compare(script, "aventure", empty)
    assert b"pokemon.py" in disk and b"carnet.py" in disk and disk != empty
    reload, _, _ = compare(press("shot:continuer ok _*800 shot:reprise home"), "reprise", disk)
    assert reload["reprise"] == pics["action"]
    desktop, saved = windows(press("shot:menu up shot:fin home"), OUT / "bureau", disk, pc_menu=True)
    assert saved == disk and desktop["menu"] != reload["continuer"] and desktop["fin"] != desktop["menu"]
    edit = press("down " + "ok " * 10 + "down ok down shot:equipe ok shot:editer down down ok shot:talent "
                 "down ok shot:nature down ok down ok shot:nature2 back ok shot:oublier ok shot:apprendre shift shot:types shift "
                 "ok ok shot:nouveau back back down ok down shot:apres home")
    pics2, blank, _ = compare(edit, "modifications", empty)
    assert blank == empty
    for a, b in (("editer", "talent"), ("nature", "nature2"), ("oublier", "nouveau"), ("equipe", "apres")):
        assert pics2[a] != pics2[b]
    assert pics2["apprendre"] != pics2["types"]
    intro = script.split("home")[0]
    stage = intro + press("ok _*1500 ok shot:recompense right ok shot:equipe ").lstrip("_ ")
    game, _, _ = compare(stage+" "+press("back left down ok shot:game back home"),"jeu",empty)
    assert game["game"] != game["equipe"]
    buy = stage + " " + press("down ok shot:items down ok shot:shop ok shot:achat ok shot:paye back ok shot:bag ok ok shot:sac ok ok back back back shot:solde home")
    items, _, _ = compare(buy, "boutique", empty)
    assert items["shop"] != items["paye"] and items["recompense"] != items["solde"]
    train = stage + " " + press("down down ok ok shot:train ok right right shot:points ok shot:achat ok shot:paye back back back shot:solde home")
    training, _, _ = compare(train,"entrainement",empty)
    assert training["train"] != training["paye"] and training["recompense"] != training["solde"]
    for duo in (False, True):
        shots, data, _ = compare(local(duo), "duo" if duo else "simple", disk)
        assert shots["draft"][320*25*3:] != shots["draft2"][320*25*3:]
        assert data == disk
        assert shots["choix2"] == shots["pass2"] and shots["tour2"] == shots["pass1"]
        assert shots["terrain"] != shots["degats"] and shots["terrain"] != shots["j2"]
        if not duo:
            # La flèche de la 2e capacité et son fond restent au même endroit malgré les PP dépensés.
            arrow = (161,201,173,220)
            def marker(k):
                return Image.frombytes("RGB",(320,240),shots[k]).crop(arrow).tobytes()
            assert marker("move") == marker("last")
        assert shots["retour"] == reload["continuer"]
        assert shots["pass1"] == shots["choix1"] and shots["pass1"] != shots["pass2"]
    print("Sauvegarde, reprise, duels et isolation du stockage validés.")


if __name__ == "__main__":
    main()
