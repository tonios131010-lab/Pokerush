"""Valeurs numériques éditables des attaques, communes au jeu et à l'éditeur."""
import json

MOVE_FILE = "move_overrides.json"
MOVE_FIELDS = ("Puissance", "Précision (0 = toujours)", "PP")


def defaults(row, move):
    status = str(move["category"]).endswith("STATUS")
    power = 0 if status else int(row["puissance"]) if row.get("puissance") else max(1, int(move["power"]))
    accuracy = int(move["accuracy"])
    return [power, accuracy if accuracy <= 100 else 0, min(63, int(move["pp"]))]


def validate(key, values, base):
    if not isinstance(values, list) or len(values) != 3 or any(type(n) is not int for n in values):
        raise ValueError(f"{key} : trois entiers sont attendus (puissance, précision, PP).")
    power, accuracy, pp = values
    if base[0] <= 1:
        if power != base[0]:
            raise ValueError(f"{key} : la puissance de statut, fixe ou variable reste verrouillée.")
    elif not 2 <= power <= 255:
        raise ValueError(f"{key} : la puissance doit être comprise entre 2 et 255.")
    if not 0 <= accuracy <= 100 or not 1 <= pp <= 63:
        raise ValueError(f"{key} : la précision doit être comprise entre 0 et 100, les PP entre 1 et 63.")


def load_moves(folder, bases):
    path = folder / MOVE_FILE
    if not path.exists():
        return {}
    raw = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(raw, dict):
        raise ValueError(f"{MOVE_FILE} : un objet JSON est attendu.")
    for key, values in raw.items():
        if key not in bases:
            raise ValueError(f"{MOVE_FILE} : attaque inconnue {key!r}.")
        validate(key, values, bases[key])
    return raw
