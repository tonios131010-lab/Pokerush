"""Fichier de modifs locales des stats, commun au générateur et à l'éditeur."""
import json

STATS_FILE = "stats_overrides.json"
FIELDS = ("PV", "Attaque", "Défense", "Attaque Spé.", "Défense Spé.", "Vitesse")


def load_overrides(folder, species):
    path = folder / STATS_FILE
    if not path.exists():
        return {}
    raw = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(raw, dict):
        raise ValueError(f"{STATS_FILE} : un objet JSON est attendu.")
    for key, stats in raw.items():
        if key not in species:
            raise ValueError(f"{STATS_FILE} : espèce inconnue {key!r}.")
        if not isinstance(stats, list) or len(stats) != len(FIELDS) or any(
            type(n) is not int or not 1 <= n <= 255 for n in stats
        ):
            raise ValueError(f"{key} : six entiers de 1 à 255 sont attendus.")
    return raw


def save_overrides(folder, data, filename=STATS_FILE):
    path = folder / filename
    tmp = path.with_suffix(".tmp")
    with tmp.open("x", encoding="utf-8", newline="\n") as f:
        json.dump(data, f, ensure_ascii=False, indent=2, sort_keys=True)
        f.write("\n")
    try:
        tmp.replace(path)
    finally:
        if tmp.exists():
            tmp.unlink()
