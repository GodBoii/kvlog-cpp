"""Zero-dependency SVG chart generator + docs/data.js exporter for kvlog-cpp v2.0."""

from __future__ import annotations

import csv
import json
from html import escape
from pathlib import Path
from typing import Dict, List

ROOT = Path(__file__).resolve().parents[1]
RES_DIR = ROOT / "data" / "results"
OUT_CHARTS = ROOT / "docs" / "charts"
OUT_DATA_JS = ROOT / "docs" / "data.js"

ENG_COLORS = {"Bitcask": "#f59e0b", "LSM_NoBloom": "#94a3b8", "LSM_Bloom10": "#22c55e"}
ENG_LABELS = {"Bitcask": "Bitcask", "LSM_NoBloom": "Mini-LSM (No Bloom)", "LSM_Bloom10": "Mini-LSM (Bloom 10bpk)"}


def read_csv(name: str) -> List[Dict[str, str]]:
    with (RES_DIR / name).open(encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f))


def shell(w: int, h: int, title: str, subtitle: str, body: str) -> str:
    return (
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" '
        f'style="background:#0d0b08;font-family:Inter,system-ui,-apple-system,Segoe UI,sans-serif;border-radius:12px">\n'
        f'  <rect x="0.5" y="0.5" width="{w-1}" height="{h-1}" rx="12" fill="#0d0b08" stroke="#2c2418"/>\n'
        f'  <text x="30" y="34" fill="#fef3c7" font-size="16" font-weight="700">{escape(title)}</text>\n'
        f'  <text x="30" y="53" fill="#a8a29e" font-size="11.5">{escape(subtitle)}</text>\n'
        f'{body}\n'
        f'</svg>\n'
    )


def render_throughput(rows: List[Dict[str, str]]) -> str:
    w, h = 840, 390
    panels = [
        (56, 224, "put_ops_s", "PUT (k ops/sec)", lambda v: f"{v/1000.0:.1f}k"),
        (320, 224, "get_hit_ops_s", "GET Hit (k ops/sec)", lambda v: f"{v/1000.0:.1f}k"),
        (584, 224, "get_miss_ops_s", "GET Missing (M ops/sec)", lambda v: f"{v/1e6:.1f}M"),
    ]
    pt, ph = 112, 214
    parts: List[str] = []

    for i, r in enumerate(rows):
        lx = 56 + i * 212
        parts.append(f'  <rect x="{lx}" y="66" width="12" height="12" fill="{ENG_COLORS[r["engine"]]}" rx="2"/>')
        parts.append(f'  <text x="{lx+18}" y="76" fill="#d6d3d1" font-size="11">{escape(ENG_LABELS[r["engine"]])}</text>')

    for px, pw, mkey, mlbl, fmt_fn in panels:
        vals = [float(r[mkey]) for r in rows]
        vmax = max(vals) * 1.24
        parts.append(f'  <text x="{px+pw/2:.1f}" y="{pt-10}" fill="#fde68a" font-size="11.5" font-weight="600" text-anchor="middle">{escape(mlbl)}</text>')
        for i in range(5):
            yv = vmax * (i / 4.0)
            yy = pt + ph - (yv / vmax) * ph
            parts.append(f'  <line x1="{px}" y1="{yy:.1f}" x2="{px+pw}" y2="{yy:.1f}" stroke="#261f14" stroke-dasharray="3,4"/>')
        bw = (pw - 32) / len(rows)
        for ei, r in enumerate(rows):
            v = float(r[mkey])
            bh = max(3.0, (v / vmax) * ph)
            bx = px + 16 + ei * bw
            col = ENG_COLORS.get(r["engine"], "#f59e0b")
            parts.append(f'  <rect x="{bx:.1f}" y="{pt+ph-bh:.1f}" width="{bw-8:.1f}" height="{bh:.1f}" fill="{col}" rx="4"/>')
            parts.append(f'  <text x="{bx+(bw-8)/2:.1f}" y="{pt+ph-bh-6:.1f}" fill="#e7e5e4" font-size="9.5" font-weight="600" text-anchor="middle">{fmt_fn(v)}</text>')
            short = "BC" if r["engine"] == "Bitcask" else ("NoBF" if r["engine"] == "LSM_NoBloom" else "BF10")
            parts.append(f'  <text x="{bx+(bw-8)/2:.1f}" y="{pt+ph+18}" fill="#a8a29e" font-size="10" text-anchor="middle">{short}</text>')

    parts.append(f'  <text x="{w/2:.1f}" y="{h-16}" fill="#a8a29e" font-size="10.5" text-anchor="middle">Independent Y-axis scales per operation · BC = Bitcask · NoBF = LSM (No Bloom) · BF10 = LSM (Bloom 10 bpk)</text>')
    return shell(w, h, "Bitcask vs. Mini-LSM Throughput (Real Disk I/O)", "1,200 unique keys + 2,400 overwrites (120B values), 800 GET hits, 800 GET misses · GCC Release", "\n".join(parts))


def render_bloom_fpr(rows: List[Dict[str, str]]) -> str:
    w, h = 840, 380
    pad_l, pad_r, pad_t, pad_b = 68, 40, 88, 56
    pw, ph = w - pad_l - pad_r, h - pad_t - pad_b
    bpks = [int(r["bits_per_key"]) for r in rows]
    max_y = max(max(float(r["measured_fpr"]), float(r["theoretical_fpr"])) for r in rows) * 1.15

    def xp(bpk: int) -> float:
        idx = bpks.index(bpk)
        return pad_l + (idx / max(1, len(bpks) - 1)) * pw

    def yp(v: float) -> float:
        return pad_t + ph - (v / max_y) * ph

    parts: List[str] = []
    for i in range(6):
        yv = max_y * (i / 5.0)
        yy = yp(yv)
        parts.append(f'  <line x1="{pad_l}" y1="{yy:.1f}" x2="{pad_l+pw}" y2="{yy:.1f}" stroke="#261f14" stroke-dasharray="3,4"/>')
        parts.append(f'  <text x="{pad_l-10}" y="{yy+4:.1f}" fill="#a8a29e" font-size="10.5" text-anchor="end">{yv*100:.1f}%</text>')
    for bpk in bpks:
        xx = xp(bpk)
        parts.append(f'  <text x="{xx:.1f}" y="{pad_t+ph+20}" fill="#d6d3d1" font-size="11" text-anchor="middle">{bpk} bpk</text>')

    t_pts = " ".join(f"{xp(int(r['bits_per_key'])):.1f},{yp(float(r['theoretical_fpr'])):.1f}" for r in rows)
    m_pts = " ".join(f"{xp(int(r['bits_per_key'])):.1f},{yp(float(r['measured_fpr'])):.1f}" for r in rows)
    parts.append(f'  <polyline fill="none" stroke="#a8a29e" stroke-width="2" stroke-dasharray="5,4" points="{t_pts}"/>')
    parts.append(f'  <polyline fill="none" stroke="#f59e0b" stroke-width="2.8" points="{m_pts}"/>')
    for r in rows:
        xx, yy = xp(int(r["bits_per_key"])), yp(float(r["measured_fpr"]))
        parts.append(f'  <circle cx="{xx:.1f}" cy="{yy:.1f}" r="4.2" fill="#f59e0b"/>')
        parts.append(f'  <text x="{xx:.1f}" y="{yy-9:.1f}" fill="#fde68a" font-size="9.5" text-anchor="middle">{float(r["measured_fpr"])*100:.2f}%</text>')

    parts.append(f'  <line x1="{pad_l}" y1="68" x2="{pad_l+20}" y2="68" stroke="#f59e0b" stroke-width="2.8"/><text x="{pad_l+26}" y="72" fill="#e7e5e4" font-size="11">Measured FPR (10,000 missing probes)</text>')
    parts.append(f'  <line x1="{pad_l+290}" y1="68" x2="{pad_l+310}" y2="68" stroke="#a8a29e" stroke-width="2" stroke-dasharray="5,4"/><text x="{pad_l+316}" y="72" fill="#e7e5e4" font-size="11">Theoretical (1 - e^-k/bpk)^k</text>')
    parts.append(f'  <text x="{pad_l+pw/2:.1f}" y="{h-16}" fill="#a8a29e" font-size="11.5" text-anchor="middle">Bloom Filter Budget (bits per key, 4,000 inserted keys)</text>')
    parts.append(f'  <text x="18" y="{pad_t+ph/2:.1f}" fill="#a8a29e" font-size="11.5" text-anchor="middle" transform="rotate(-90 18 {pad_t+ph/2:.1f})">False Positive Rate (%)</text>')
    return shell(w, h, "Bloom Filter Accuracy: Measured vs. Theoretical FPR", "Kirsch-Mitzenmacher double hashing (FNV-1a 64 + SplitMix64) · 0 false negatives verified", "\n".join(parts))


def render_compaction(rows: List[Dict[str, str]]) -> str:
    w, h = 840, 360
    pad_l, pad_r, pad_t, pad_b = 74, 34, 88, 56
    pw, ph = w - pad_l - pad_r, h - pad_t - pad_b
    max_kb = max(float(r["bytes_before_compact"]) / 1024.0 for r in rows) * 1.18

    parts: List[str] = []
    for i in range(6):
        yv = max_kb * (i / 5.0)
        yy = pad_t + ph - (yv / max_kb) * ph
        parts.append(f'  <line x1="{pad_l}" y1="{yy:.1f}" x2="{pad_l+pw}" y2="{yy:.1f}" stroke="#261f14" stroke-dasharray="3,4"/>')
        parts.append(f'  <text x="{pad_l-10}" y="{yy+4:.1f}" fill="#a8a29e" font-size="10.5" text-anchor="end">{yv:.0f} KB</text>')

    gw = pw / len(rows)
    bw = (gw - 48) / 2.0
    for i, r in enumerate(rows):
        b_before = float(r["bytes_before_compact"]) / 1024.0
        b_after = float(r["bytes_after_compact"]) / 1024.0
        gx = pad_l + i * gw + 24
        hb, ha = (b_before / max_kb) * ph, (b_after / max_kb) * ph
        parts.append(f'  <rect x="{gx:.1f}" y="{pad_t+ph-hb:.1f}" width="{bw-4:.1f}" height="{hb:.1f}" fill="#fb7185" rx="4"/>')
        parts.append(f'  <text x="{gx+(bw-4)/2:.1f}" y="{pad_t+ph-hb-5:.1f}" fill="#fda4af" font-size="10" text-anchor="middle">{b_before:.0f} KB</text>')
        parts.append(f'  <rect x="{gx+bw:.1f}" y="{pad_t+ph-ha:.1f}" width="{bw-4:.1f}" height="{ha:.1f}" fill="#22c55e" rx="4"/>')
        parts.append(f'  <text x="{gx+bw+(bw-4)/2:.1f}" y="{pad_t+ph-ha-5:.1f}" fill="#86efac" font-size="10" text-anchor="middle">{b_after:.0f} KB</text>')
        parts.append(f'  <text x="{pad_l+i*gw+gw/2:.1f}" y="{pad_t+ph+20}" fill="#e7e5e4" font-size="11.5" font-weight="600" text-anchor="middle">{escape(ENG_LABELS[r["engine"]])}</text>')
        parts.append(f'  <text x="{pad_l+i*gw+gw/2:.1f}" y="{pad_t+ph+36}" fill="#f59e0b" font-size="9.5" text-anchor="middle">Write Amp: {float(r["write_amp"]):.2f}×</text>')

    parts.append(f'  <rect x="{pad_l}" y="64" width="12" height="12" fill="#fb7185" rx="2"/><text x="{pad_l+18}" y="74" fill="#d6d3d1" font-size="11">Before Compaction</text>')
    parts.append(f'  <rect x="{pad_l+165}" y="64" width="12" height="12" fill="#22c55e" rx="2"/><text x="{pad_l+183}" y="74" fill="#d6d3d1" font-size="11">After Compaction</text>')
    return shell(w, h, "On-Disk Space Reclamation & Write Amplification", "After 1,200 inserts + 2,400 overwrites (3× logical overwrite storm)", "\n".join(parts))


def main() -> None:
    OUT_CHARTS.mkdir(parents=True, exist_ok=True)
    engines = read_csv("engine_bench.csv")
    bloom = read_csv("bloom_fpr.csv")

    (OUT_CHARTS / "engine_throughput.svg").write_text(render_throughput(engines), encoding="utf-8")
    (OUT_CHARTS / "bloom_fpr_curve.svg").write_text(render_bloom_fpr(bloom), encoding="utf-8")
    (OUT_CHARTS / "compaction_reclaim.svg").write_text(render_compaction(engines), encoding="utf-8")

    payload = {"engines": engines, "bloom": bloom}
    OUT_DATA_JS.write_text("window.KVLOG_DATA = " + json.dumps(payload, indent=2) + ";\n", encoding="utf-8")
    print("Generated 3 SVG charts + docs/data.js successfully.")


if __name__ == "__main__":
    main()
