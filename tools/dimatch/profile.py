"""Strata pickup profiles (JSON). The plugin reads the same format (Source/fx1/Profile.cpp)."""
from __future__ import annotations

import json
from pathlib import Path

FORMAT = 1
MAX_BANDS = 6


class ProfileError(ValueError):
    pass


def _number(obj, key, lo, hi, where):
    if key not in obj or not isinstance(obj[key], (int, float)) or isinstance(obj[key], bool):
        raise ProfileError(f"{where}.{key} missing or not a number")
    v = float(obj[key])
    if not lo <= v <= hi:
        raise ProfileError(f"{where}.{key} = {v} outside {lo} ... {hi}")
    return v


def validate(p: dict) -> dict:
    if not isinstance(p, dict):
        raise ProfileError("profile must be an object")
    if p.get("format") != FORMAT:
        raise ProfileError(f"format must be {FORMAT}")
    if p.get("kind") not in ("target", "source"):
        raise ProfileError("kind must be 'target' or 'source'")
    for key in ("id", "name", "reference"):
        if not isinstance(p.get(key), str) or not p[key].strip():
            raise ProfileError(f"{key} missing")
    if len(p["name"]) > 26:  # characters (code points), as the plugin counts them; ~26 fit its selector
        raise ProfileError("name longer than 26 characters")
    if p.get("status") not in ("draft", "matched", "calibrated"):
        raise ProfileError("status must be draft, matched or calibrated")
    pickup = p.get("pickup")
    if not isinstance(pickup, dict) or pickup.get("type") not in ("passive", "active"):
        raise ProfileError("pickup.type must be passive or active")
    _number(pickup, "resonanceHz", 1000, 20000, "pickup")
    _number(pickup, "q", 0.3, 6, "pickup")
    _number(pickup, "levelDb", -24, 24, "pickup")
    eq = p.get("eq")
    if not isinstance(eq, list) or len(eq) > MAX_BANDS:
        raise ProfileError(f"eq must be a list of at most {MAX_BANDS} bands")
    for i, band in enumerate(eq):
        if not isinstance(band, dict) or band.get("type") not in ("peak", "lowshelf", "highshelf"):
            raise ProfileError(f"eq[{i}].type must be peak, lowshelf or highshelf")
        _number(band, "hz", 20, 20000, f"eq[{i}]")
        _number(band, "q", 0.2, 8, f"eq[{i}]")
        _number(band, "db", -12, 12, f"eq[{i}]")
    dyn = p.get("dynamics")
    if not isinstance(dyn, dict):
        raise ProfileError("dynamics missing")
    _number(dyn, "comp", 0, 1, "dynamics")
    _number(dyn, "pick", 0, 1, "dynamics")
    _number(p, "refresh", 0, 1, "profile")
    return p


def load_profile(path: str | Path) -> dict:
    with open(path, encoding="utf8") as f:
        return json.load(f)


def save_profile(p: dict, path: str | Path) -> None:
    validate(p)
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w", encoding="utf8", newline="\n") as f:
        json.dump(p, f, indent=2, ensure_ascii=False)
        f.write("\n")


def to_fit_source(p: dict):
    from .fit import PickupModel
    pk = p["pickup"]
    return PickupModel(float(pk["resonanceHz"]), float(pk["q"]), float(pk["levelDb"]), pk["type"] == "active")


def from_fit(fitted, *, id: str, name: str, reference: str, active: bool, refresh: float,
             comp: float = 0.3, pick: float = 0.3, status: str = "matched") -> dict:
    p = {
        "format": FORMAT, "kind": "target", "id": id, "name": name, "reference": reference, "status": status,
        "pickup": {"type": "active" if active else "passive",
                   "resonanceHz": round(float(min(max(fitted.pickup.resonance_hz, 1000), 20000)), 1),
                   "q": round(float(min(max(fitted.pickup.q, 0.3), 6)), 3),
                   "levelDb": round(float(min(max(fitted.pickup.level_db, -24), 24)), 2)},
        "eq": [{"type": b.type, "hz": round(b.hz, 1), "q": round(b.q, 3), "db": round(b.db, 2)} for b in fitted.eq],
        "dynamics": {"comp": comp, "pick": pick},
        "refresh": round(float(refresh), 3),
    }
    return validate(p)
