#!/usr/bin/env python3
"""Tabele i wykresy przyspieszenia z plików results/*.csv.

Czyta wszystkie pliki CSV z katalogu wyników (domyślnie results/), dla każdej
kombinacji (wersja, n, p) liczy medianę czasu z powtórzeń, a potem
przyspieszenie S(p) = T_seq / T_p i efektywność E(p) = S(p) / p,
gdzie T_seq to mediana wersji seq dla tego samego n.

Zapisuje:
  results/summary.csv                tabela (mediana, min, max, S, E)
  results/plots/<wersja>_speedup.png wykresy S(p) i E(p), osobna krzywa dla każdego n
Na standardowe wyjście wypisuje tabelę w Markdown (do wklejenia do raportu).

Użycie: python3 scripts/plot.py [katalog_wynikow]
Wykresy wymagają matplotlib (sudo apt install python3-matplotlib); bez niego powstaje tylko tabela.
"""

import csv
import glob
import os
import statistics
import sys

SUMMARY_NAME = "summary.csv"


def load(results_dir):
    """Zwraca {(wersja, n, p): [czasy]} tylko z poprawnych przebiegów (ok == 1)."""
    times = {}
    failed = 0
    for path in sorted(glob.glob(os.path.join(results_dir, "*.csv"))):
        if os.path.basename(path) == SUMMARY_NAME:
            continue
        with open(path, newline="") as f:
            reader = csv.DictReader(f)
            if reader.fieldnames is None or "time_s" not in reader.fieldnames:
                continue
            for row in reader:
                if row["ok"].strip() != "1":
                    failed += 1
                    continue
                key = (row["version"], int(row["n"]), int(row["p"]))
                times.setdefault(key, []).append(float(row["time_s"]))
    return times, failed


def summarize(times):
    """Lista słowników z medianą, rozrzutem, S i E dla każdej kombinacji."""
    t_seq = {n: statistics.median(t) for (v, n, p), t in times.items() if v == "seq"}
    rows = []
    for (v, n, p), t in sorted(times.items(), key=lambda kv: (kv[0][1], kv[0][0] != "seq", kv[0][0], kv[0][2])):
        med = statistics.median(t)
        s = t_seq[n] / med if n in t_seq else float("nan")
        rows.append({
            "version": v, "n": n, "p": p, "runs": len(t),
            "median_s": med, "min_s": min(t), "max_s": max(t),
            "speedup": s, "efficiency": s / p,
        })
    return rows


def write_summary(rows, path):
    cols = ["version", "n", "p", "runs", "median_s", "min_s", "max_s", "speedup", "efficiency"]
    with open(path, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(cols)
        for r in rows:
            w.writerow([r["version"], r["n"], r["p"], r["runs"],
                        f"{r['median_s']:.6f}", f"{r['min_s']:.6f}", f"{r['max_s']:.6f}",
                        f"{r['speedup']:.3f}", f"{r['efficiency']:.3f}"])


def log2(n):
    return n.bit_length() - 1


def print_markdown(rows):
    print("| wersja | n | p | powt. | mediana [s] | min-max [s] | S(p) | E(p) |")
    print("|---|---|---|---|---|---|---|---|")
    for r in rows:
        print(f"| {r['version']} | 2^{log2(r['n'])} | {r['p']} | {r['runs']} | "
              f"{r['median_s']:.3f} | {r['min_s']:.3f}-{r['max_s']:.3f} | "
              f"{r['speedup']:.2f} | {r['efficiency']:.2f} |")


def plot(rows, out_dir):
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        print("brak matplotlib - pomijam wykresy (sudo apt install python3-matplotlib)", file=sys.stderr)
        return
    os.makedirs(out_dir, exist_ok=True)
    for v in sorted({r["version"] for r in rows if r["version"] != "seq"}):
        vr = [r for r in rows if r["version"] == v and r["speedup"] == r["speedup"]]
        if not vr:
            continue
        ps = sorted({r["p"] for r in vr})
        fig, (ax_s, ax_e) = plt.subplots(1, 2, figsize=(11, 4.2))
        for n in sorted({r["n"] for r in vr}):
            pts = sorted((r["p"], r["speedup"], r["efficiency"]) for r in vr if r["n"] == n)
            label = f"n = 2^{log2(n)}"
            ax_s.plot([x[0] for x in pts], [x[1] for x in pts], "o-", label=label)
            ax_e.plot([x[0] for x in pts], [x[2] for x in pts], "o-", label=label)
        ax_s.plot(ps, ps, "--", color="gray", label="idealne S = p")
        ax_e.axhline(1.0, ls="--", color="gray")
        for ax, title, ylab in ((ax_s, "Przyspieszenie S(p) = T_seq / T_p", "S(p)"),
                                (ax_e, "Efektywność E(p) = S(p) / p", "E(p)")):
            ax.set_xscale("log", base=2)
            ax.set_xticks(ps)
            ax.set_xticklabels([str(p) for p in ps])
            ax.set_xlabel("p")
            ax.set_ylabel(ylab)
            ax.set_title(title)
            ax.grid(alpha=0.3)
        ax_s.legend(fontsize=8)
        fig.suptitle(f"Sortowanie bitoniczne: wersja {v}", fontsize=10)
        fig.tight_layout()
        out = os.path.join(out_dir, f"{v}_speedup.png")
        fig.savefig(out, dpi=140)
        plt.close(fig)
        print(f"zapisano {out}", file=sys.stderr)


def main():
    results_dir = sys.argv[1] if len(sys.argv) > 1 else "results"
    times, failed = load(results_dir)
    if not times:
        print(f"brak wyników w {results_dir}/*.csv", file=sys.stderr)
        return 1
    if failed:
        print(f"uwaga: pominięto {failed} niepoprawnych przebiegów (ok != 1)", file=sys.stderr)
    rows = summarize(times)
    write_summary(rows, os.path.join(results_dir, SUMMARY_NAME))
    print_markdown(rows)
    plot(rows, os.path.join(results_dir, "plots"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
