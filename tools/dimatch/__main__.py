"""Command line: python -I -m tools.dimatch <measure|match> ..."""
from __future__ import annotations

import argparse
import sys

import numpy as np

from .fit import fit, model_db
from .match import NotEnoughOverlap, compare, refresh_from
from .measure import Measurement, measure_folder
from .profile import ProfileError, from_fit, load_profile, save_profile, to_fit_source, validate


def summary(m: Measurement) -> dict:
    pitches = sorted(m.by_pitch())
    names = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
    note = lambda p: f"{names[p % 12]}{p // 12 - 1}"  # noqa: E731
    return {
        "Noten": len(m.notes),
        "Tonhöhen": len(pitches),
        "Bereich": f"{note(pitches[0])} – {note(pitches[-1])}" if pitches else "–",
        "Analyse bis": f"{m.fmax / 1000:.0f} kHz",
        "Rauschboden (Median)": f"{np.median(m.noise.levels_db):.0f} dBFS / Terz" if m.noise is not None else "–",
    }


def warnings_for(name: str, m: Measurement) -> list[str]:
    out = []
    if m.lossy_low_bitrate:
        out.append(f"{name}: MP3 unter 192 kbit/s – Höhen und Anschläge sind unzuverlässig.")
    if m.fmax < 20000:
        out.append(f"{name}: verlustbehaftetes Format – Analyse nur bis {m.fmax / 1000:.0f} kHz.")
    if len(m.notes) < 40:
        out.append(f"{name}: nur {len(m.notes)} Noten – mehr Material macht die Kurve genauer.")
    return out


def cmd_measure(args) -> int:
    m = measure_folder(args.folder)
    for k, v in summary(m).items():
        print(f"{k}: {v}")
    for w in warnings_for("Aufnahme", m):
        print("Hinweis:", w)
    return 0


def cmd_match(args) -> int:
    try:
        source_profile = validate(load_profile(args.source_profile))
    except (OSError, ProfileError, ValueError) as e:
        print(f"dimatch: source profile unusable: {e}", file=sys.stderr)
        return 2
    src = measure_folder(args.source)
    ref = measure_folder(args.reference)
    try:
        curve = compare(src, ref)
    except NotEnoughOverlap as e:
        print(f"dimatch: {e}", file=sys.stderr)
        return 2
    source_model = to_fit_source(source_profile)
    fitted = fit(curve, source_model)
    profile = from_fit(fitted, id=args.id, name=args.name, reference=args.reference_text,
                       active=args.active, refresh=refresh_from(src, ref))
    save_profile(profile, args.out)
    print(f"Profil geschrieben: {args.out} (Restfehler {fitted.rms_error_db:.2f} dB, {curve.shared_pitches} gemeinsame Töne)")
    if args.report:
        from .report import write_report
        write_report(args.report, title=args.name, curve=curve, model_db=model_db(fitted, source_model, curve.freqs),
                     rms_error=fitted.rms_error_db, source_summary=summary(src), reference_summary=summary(ref),
                     warnings=warnings_for("Quelle", src) + warnings_for("Referenz", ref), profile=profile)
        print(f"Bericht: {args.report}")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="dimatch", description="Measures guitar DIs and fits Strata pickup profiles.")
    sub = parser.add_subparsers(dest="command", required=True)
    m = sub.add_parser("measure", help="summarise the notes found in a folder of recordings")
    m.add_argument("folder")
    m.set_defaults(func=cmd_measure)
    t = sub.add_parser("match", help="fit a target profile: your DI folder against a reference DI folder")
    t.add_argument("source")
    t.add_argument("reference")
    t.add_argument("--source-profile", required=True, help="profile of the pickup in the source recordings")
    t.add_argument("--id", required=True)
    t.add_argument("--name", required=True)
    t.add_argument("--reference", dest="reference_text", required=True, help="what the reference is (pickup, source)")
    t.add_argument("--active", action="store_true", help="the reference pickup is active")
    t.add_argument("--out", required=True)
    t.add_argument("--report")
    t.set_defaults(func=cmd_match)
    args = parser.parse_args(argv)
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
