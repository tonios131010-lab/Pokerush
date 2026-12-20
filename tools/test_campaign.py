"""Parcours automatisés du simulateur de développement. Aucune sauvegarde réelle."""
import base64
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SIM = ROOT / "build/sim/pokerush"


def simulate(folder, keys):
    script = "_ " + " ".join(
        key if key.startswith(("shot:", "_")) else key + " _" for key in keys.split()
    )
    env = dict(os.environ, SIM_OUT=str(folder), SIM_SCRIPT=script)
    env.pop("SIM_PC_MENU", None)
    subprocess.run([SIM], cwd=ROOT, env=env, check=True, timeout=30)
    return {f.stem: f.read_bytes() for f in folder.glob("*.ppm")}


def check_campaign(power):
    slot = power % 3
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        shots = simulate(
            folder,
            "right " * slot + "ok ok ok " + "down " * power
            + "shot:power ok ok back down shift ok _*800 shot:action ok shot:moves "
              "back right down ok shot:confirm ok shot:title ok _*800 shot:resume home",
        )
        expected = {"power", "action", "moves", "confirm", "title", "resume"}
        assert set(shots) == expected, (power, set(shots))
        assert len(set(shots.values())) == 5 and shots["action"] == shots["resume"]
        name = ("pokemon.py", "pokemon2.py", "pokemon3.py")[slot]
        assert [f.name for f in folder.glob("pokemon*.py")] == [name]
        encoded = (folder / name).read_bytes().split(b'"')[1]
        blob = base64.b64decode(encoded, validate=True)
        assert blob[:3] == b"PR\x08" and len(blob) == 126
        assert (blob[9] >> 5) & 3 == power
        # Redémarrage complet, même emplacement et même état de combat.
        again = simulate(folder, "right " * slot + "shot:reopen ok _*800 shot:restart home")
        assert again["reopen"] == shots["title"]
        assert again["restart"] == shots["action"]
        return shots["power"]


if __name__ == "__main__":
    assert len({check_campaign(i) for i in range(4)}) == 4
    print("OK · 4 pouvoirs, 3 sauvegardes, Fuite, reprise et redémarrage")
