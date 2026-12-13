"""Self-contained HTML report of a comparison (plots inlined as PNG)."""
from __future__ import annotations

import base64
import html
import io
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402


def _png(fig) -> str:
    buf = io.BytesIO()
    fig.savefig(buf, format="png", dpi=120, bbox_inches="tight")
    plt.close(fig)
    return "data:image/png;base64," + base64.b64encode(buf.getvalue()).decode("ascii")


def write_report(path: str | Path, *, title: str, curve, model_db: np.ndarray, rms_error: float,
                 source_summary: dict, reference_summary: dict, warnings: list[str], profile: dict) -> None:
    fig, ax = plt.subplots(figsize=(9, 4))
    ax.semilogx(curve.freqs, curve.db, "o-", color="#ff7943", label="gemessen (Referenz − Quelle)")
    ax.semilogx(curve.freqs, model_db - np.mean(model_db - curve.db), "-", color="#333", label="Strata-Profil")
    ax.set_xlabel("Hz"); ax.set_ylabel("dB"); ax.grid(True, which="both", alpha=0.3); ax.legend()
    ax.set_xlim(70, 18000)
    curve_png = _png(fig)

    fig, ax = plt.subplots(figsize=(9, 2.2))
    ax.semilogx(curve.freqs, curve.weight, "s-", color="#888")
    ax.set_ylabel("Messpunkte"); ax.set_xlim(70, 18000); ax.grid(True, which="both", alpha=0.3)
    weight_png = _png(fig)

    def table(d: dict) -> str:
        return "".join(f"<tr><th>{html.escape(str(k))}</th><td>{html.escape(str(v))}</td></tr>" for k, v in d.items())

    warn = "".join(f"<li>{html.escape(w)}</li>" for w in warnings) or "<li>keine</li>"
    page = f"""<!doctype html><html lang="de"><meta charset="utf-8"><title>{html.escape(title)}</title>
<style>body{{font-family:Segoe UI,sans-serif;font-size:15px;line-height:1.5;max-width:960px;margin:2em auto;color:#222}}
h1{{font-size:2.1rem;line-height:1.2;margin:0 0 .4em}}h2{{font-size:1.35rem;margin:1.8em 0 .5em}}
th{{text-align:left;padding-right:1em;font-weight:600}}img{{max-width:100%}}code{{background:#f4f4f4;padding:0 .3em}}</style>
<h1>{html.escape(title)}</h1>
<p>Restfehler des Profils gegenüber der Messung: <b>{rms_error:.2f} dB</b> (Effektivwert über die Terzbänder).</p>
<h2>Kurve</h2><img src="{curve_png}" alt="Vergleichskurve">
<p>Die Kurve ist nur bis auf einen gemeinsamen Pegel bestimmt; ihr Mittel zwischen 200 Hz und 2 kHz ist 0 dB.
Wenige Messpunkte in einem Band bedeuten eine unsichere Stelle.</p>
<img src="{weight_png}" alt="Messpunkte je Band">
<h2>Material</h2><table><tr><td><b>Quelle</b></td><td><b>Referenz</b></td></tr>
<tr><td><table>{table(source_summary)}</table></td><td><table>{table(reference_summary)}</table></td></tr></table>
<h2>Hinweise</h2><ul>{warn}</ul>
<h2>Profil</h2><pre>{html.escape(__import__("json").dumps(profile, indent=2, ensure_ascii=False))}</pre>
</html>"""
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    Path(path).write_text(page, encoding="utf8")
