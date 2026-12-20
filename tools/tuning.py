"""Modèle commun du Studio et du générateur. Aucune dépendance à Tk."""
from typing import Optional

import json
import os
import tempfile
from dataclasses import dataclass
from pathlib import Path

PROFILE = "balance_overrides.json"
STATS = ("hp", "atk", "def", "spa", "spd", "spe")
STAT_LABELS = ("PV", "Attaque", "Défense", "Attaque Spé.", "Défense Spé.", "Vitesse")
STYLE_NAMES = dict(zip(
    "BALANCED RAIN SUN SAND SNOW BATON STALL PHYSICAL SPECIAL CHOICE MONOTYPE TRICK_ROOM HAZARDS TAILWIND".split(),
    ("Équilibré", "Pluie", "Soleil", "Sable", "Neige", "Relais", "Défensif", "Physique", "Spécial",
     "Objets Choix", "Monotype", "Distorsion", "Pièges", "Vent Arrière"),
))
YES_NO = {0: "Non", 1: "Oui"}
GROUPS = {"species": "Pokémon", "moves": "Attaques", "items": "Objets", "bosses": "Boss",
          "types": "Affinités", "rules": "Règles"}


@dataclass(frozen=True)
class Field:
    label: str
    minimum: int = 0
    maximum: int = 255
    choices: Optional[dict] = None
    multiple: bool = False
    hint: str = ""

    def check(self, value):
        if self.choices is None:
            if type(value) is not int or not self.minimum <= value <= self.maximum:
                raise ValueError(f"{self.label} doit être un entier de {self.minimum} à {self.maximum}.")
            return
        values = value if self.multiple else [value]
        if not isinstance(values, list) or not values:
            raise ValueError(f"{self.label} doit contenir au moins une valeur.")
        for v in values:
            if type(v) not in (str, int) or v not in self.choices:
                raise ValueError(f"{self.label} · valeur inconnue {v!r}.")
        if self.multiple and (len(values) > 127 or len(set(values)) < len(values)):
            raise ValueError(f"{self.label} · maximum 127 attaques, sans doublons.")


def choice(label, entries, hint=""):
    return Field(label, choices=entries, hint=hint)


def flag(label):
    return choice(label, YES_NO)


@dataclass
class Entry:
    name: str
    base: dict
    fields: dict
    subtitle: str = ""
    alias: str = ""

    def validate(self, patch):
        if type(patch) is not dict:
            raise ValueError("Un ensemble de champs est attendu.")
        for key, value in patch.items():
            if key not in self.fields:
                raise ValueError(f"Champ inconnu ou verrouillé · {key}.")
            self.fields[key].check(value)
        values = {**self.base, **patch}
        if "ability1" in values and values["ability1"] and values["ability1"] == values["ability0"]:
            raise ValueError("Le second talent doit être différent du premier.")
        if "slot1" in values and len({values[f"slot{i}"] for i in range(1, 7)}) < 6:
            raise ValueError("Le boss doit avoir six espèces distinctes.")
        if "drop_min" in values and values["drop_min"] > values["drop_max"]:
            raise ValueError("Le taux de butin initial dépasse le plafond.")
        if "learn" in values and len(values["learn"]) < 4:
            raise ValueError("Il faut au moins quatre attaques offensives.")
        return values


def _unique_pairs(pairs):
    out = {}
    for key, val in pairs:
        if key in out:
            raise ValueError(f"Clé en double · {key}.")
        out[key] = val
    return out


def read_profile(path):
    value = json.loads(Path(path).read_text(encoding="utf-8-sig"), object_pairs_hook=_unique_pairs)
    if type(value) is not dict or set(value) - set(GROUPS):
        raise ValueError(f"Profil invalide. Sections possibles · {', '.join(GROUPS)}.")
    for group, rows in value.items():
        if type(rows) is not dict or any(type(v) is not dict for v in rows.values()):
            raise ValueError(f"Section {group} mal formée.")
    return value


def atomic_write(path, data):
    path = Path(path)
    tmp = None
    try:
        with tempfile.NamedTemporaryFile(dir=path.parent, delete=False, suffix=".tmp") as f:
            tmp = Path(f.name)
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        tmp.replace(path)
    finally:
        if tmp is not None:
            tmp.unlink(missing_ok=True)


def save_profile(path, profile):
    atomic_write(path, (json.dumps(profile, indent=2, ensure_ascii=False, sort_keys=True) + "\n").encode("utf-8"))


class Catalog:
    """Le générateur décrit chaque fiche et reçoit ses valeurs validées, dans l'ordre des tables C."""

    def __init__(self, changes=None):
        self.changes = {} if changes is None else changes
        self.entries = {key: {} for key in GROUPS}
        self.offensive = set()
        self.item_ids = []
        self.bases = {}

    def add(self, group, key, name, defaults, fields, subtitle="", alias=""):
        if key in self.entries[group]:
            raise ValueError(f"{group} · identifiant en double {key}.")
        row = self.entries[group][key] = Entry(name, defaults, fields, subtitle, alias)
        try:
            return row.validate(self.changes.get(group, {}).get(key, {}))
        except ValueError as exc:
            raise ValueError(f"{key} · {exc}") from exc

    def validate(self, changes):
        if type(changes) is not dict:
            raise ValueError("Un profil JSON est attendu.")
        clean = {}
        for group, patch in changes.items():
            if group not in self.entries or type(patch) is not dict:
                raise ValueError(f"Section invalide · {group}.")
            for key, fields in patch.items():
                entry = self.entries[group].get(key)
                if entry is None:
                    raise ValueError(f"{group} · identifiant inconnu {key}.")
                try:
                    row = entry.validate(fields)
                    if "learn" in row and len(set(row["learn"]) & self.offensive) < 4:
                        raise ValueError("Conserver au moins quatre attaques offensives.")
                except ValueError as exc:
                    raise ValueError(f"{entry.name} ({key}) · {exc}") from exc
                diff = {k: v for k, v in fields.items() if v != entry.base[k]}
                if diff:
                    clean.setdefault(group, {})[key] = diff
        ordinary = legends = 0
        for key in self.bases:
            if key == "CLAUDE_CODE":
                continue
            row = {**self.entries["species"][key].base, **clean.get("species", {}).get(key, {})}
            if row["legendary"]:
                legends += 1
            else:
                ordinary += 1
        if self.bases and min(ordinary, legends) < 12:
            raise ValueError("Garder au moins 12 légendaires et 12 espèces ordinaires pour les tirages.")
        return clean

    def rules(self):
        # nom du groupe, identifiant C, libellé, valeur par défaut, min, max
        parts = {
            "difficulty": ("Difficulté", [
                ("full_easy", "Équipe complète · facile", 30, 2, 100),
                ("full_normal", "Équipe complète · normal", 20, 2, 100),
                ("full_hard", "Équipe complète · difficile", 10, 2, 100),
                ("skill_step", "Combats par niveau d’IA", 9, 1, 100),
                ("tier_step", "Combats par rang adverse", 12, 1, 100),
                ("enemy_mega", "Méga des dresseurs dès", 41, 2, 101),
                ("mega_pct", "Méga facile / normal (%)", 30, 0, 100),
                ("mega_hard_pct", "Méga difficile (%)", 50, 0, 100),
                ("rival_skill", "IA du premier combat", 3, 0, 10),
                ("boss_easy", "IA boss · réduction facile", 3, 0, 10),
                ("boss_hard", "IA boss · bonus difficile", 2, 0, 10),
                ("items_easy", "Objets en moins · facile", 2, 0, 6),
            ]),
            "draft": ("Recrutement", [
                ("draft_tier", "Rang maximum initial", 3, 0, 7),
                ("draft_step", "Combats par rang", 10, 1, 100),
                ("draft_skill", "Qualité des recrues", 7, 0, 10),
                ("starter_skill", "Qualité du starter", 8, 0, 10),
                ("legend_at", "Légendaire garanti après", 20, 1, 100),
                ("secret_rate", "Secret · 1 sur", 500, 1, 65535),
                ("shiny_start", "Starter chromatique · 1 sur", 256, 1, 65535),
                ("shiny_draft", "Recrue chromatique · 1 sur", 512, 1, 65535),
                ("shiny_rare", "Raid / secret · 1 sur", 64, 1, 65535),
                ("shiny_foe", "Dresseur chromatique · 1 sur", 2048, 1, 65535),
            ]),
            "loot": ("Butin", [
                ("drop_min", "Chance initiale (%)", 20, 0, 100),
                ("drop_max", "Plafond (%)", 60, 0, 100),
                ("cash_base", "Gain de base", 160, 10, 5000),
                ("cash_step", "Gain par combat", 18, 1, 200),
                ("boss_bonus", "Multiplicateur boss", 4, 2, 10),
            ]),
            "shop": ("Boutique et entraînement", [
                ("berry_cost", "Baie basique", 200, 1, 9999),
                ("item_cost", "Objet hors baie · base", 300, 1, 9999),
                ("item_step", "Surcoût par palier", 190, 1, 999),
                ("stone_cost", "Gemme · prix de base", 8000, 1000, 99999),
                ("stone_step", "Gemme · hausse par combat", 100, 0, 1000),
                ("stat_cost", "Point de statistique", 45, 1, 999),
                ("move_cost", "Apprendre une attaque", 225, 1, 9999),
                ("nature_cost", "Changer de nature", 450, 1, 9999),
                ("ability_cost", "Changer de talent", 600, 1, 9999),
            ]),
            "battle": ("Combats et raids", [
                ("raid_start", "Premier raid possible", 25, 2, 1023),
                ("raid_pct", "Chance de raid (%)", 7, 0, 100),
                ("raid_hp", "Multiplicateur des PV", 4, 1, 8),
                ("raid_stats", "Autres stats (%)", 125, 50, 200),
                ("spread_pct", "Dégâts de zone en duo (%)", 75, 25, 100),
            ]),
        }
        macros = []
        for key, (title, items) in parts.items():
            defaults = {k: d for k, _, d, *_ in items}
            fields = {k: Field(label, low, high) for k, label, _, low, high in items}
            row = self.add("rules", key, title, defaults, fields)
            macros += [f"#define PR_{k.upper()} {v}\n" for k, v in row.items()]
            if key == "battle":
                macros.append(f'#define PR_RAID_HP_LABEL "×{row["raid_hp"]}"\n')
        return "".join(macros)
