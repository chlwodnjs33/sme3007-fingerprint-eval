"""Paired finger-level bootstrap comparison of two fpbench score dumps.

Usage:
    fpbench.exe --tag base --no-round --dump-scores experiments/cmp/base
    fpbench.exe --tag var  --no-round --dump-scores experiments/cmp/var --set name=value
    python tools/compare.py experiments/cmp/base experiments/cmp/var [--iters 1000]

For each DB, fingers are resampled with replacement (genuine pairs weighted by the finger's count,
impostor pairs by the product of both fingers' counts) and the EER of both configurations is computed
on the same resample. Reports the mean EER change and P(variant better), per DB and averaged over DBs.
"""
import argparse
import csv
import os

import numpy as np


def load(d, db):
    rows = list(csv.DictReader(open(os.path.join(d, f"{db}_scores.csv"))))
    key = [(r["enroll"], r["probe"]) for r in rows]
    s = np.array([float(r["score"]) for r in rows])
    g = np.array([r["kind"] == "G" for r in rows])
    return key, s, g


def weighted_eer(score, genuine, w):
    """EER with per-comparison weights (failure scores are negative and simply rank lowest)."""
    order = np.argsort(score, kind="mergesort")
    s, g, w = score[order], genuine[order], w[order]
    wg, wi = np.where(g, w, 0.0), np.where(~g, w, 0.0)
    tg, ti = wg.sum(), wi.sum()
    if tg <= 0 or ti <= 0:
        return np.nan
    # thresholds between distinct scores: reject if score < t
    last = np.r_[s[1:] != s[:-1], True]
    fnmr = np.cumsum(wg)[last] / tg            # genuine with score <= s_k are rejected at t just above s_k
    fmr = 1 - np.cumsum(wi)[last] / ti         # impostor with score > s_k accepted
    fnmr = np.r_[0.0, fnmr]
    fmr = np.r_[1.0, fmr]
    k = np.argmin(np.abs(fnmr - fmr))
    return 100 * (fnmr[k] + fmr[k]) / 2


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("base")
    ap.add_argument("var")
    ap.add_argument("--iters", type=int, default=1000)
    ap.add_argument("--seed", type=int, default=1)
    a = ap.parse_args()
    dbs = sorted(f[:-len("_scores.csv")] for f in os.listdir(a.base) if f.endswith("_scores.csv"))
    rng = np.random.default_rng(a.seed)
    diffs_all = []
    print(f"{'DB':<16}{'base EER':>9}{'var EER':>9}{'mean d':>9}{'95% CI':>18}{'P(better)':>11}")
    for db in dbs:
        kb, sb, gb = load(a.base, db)
        kv, sv, gv = load(a.var, db)
        idx = {k: i for i, k in enumerate(kv)}
        perm = np.array([idx[k] for k in kb])
        sv, gv = sv[perm], gv[perm]
        assert (gb == gv).all()
        fe = np.array([k[0].split("_")[0] for k in kb])
        fp = np.array([k[1].split("_")[0] for k in kb])
        fingers = np.unique(fe)
        fi = {f: i for i, f in enumerate(fingers)}
        ie, ip = np.array([fi[f] for f in fe]), np.array([fi[f] for f in fp])
        ones = np.ones(len(sb))
        e0, e1 = weighted_eer(sb, gb, ones), weighted_eer(sv, gv, ones)
        d = []
        for _ in range(a.iters):
            cnt = np.bincount(rng.integers(0, len(fingers), len(fingers)), minlength=len(fingers)).astype(float)
            w = np.where(gb, cnt[ie], cnt[ie] * cnt[ip])
            d.append(weighted_eer(sv, gv, w) - weighted_eer(sb, gb, w))
        d = np.array(d)
        diffs_all.append(d)
        lo, hi = np.nanpercentile(d, [2.5, 97.5])
        print(f"{db:<16}{e0:9.2f}{e1:9.2f}{np.nanmean(d):9.2f}   [{lo:6.2f},{hi:6.2f}]{np.mean(d < 0) * 100:10.0f}%")
    m = np.nanmean(np.vstack(diffs_all), axis=0)
    lo, hi = np.nanpercentile(m, [2.5, 97.5])
    print(f"{'MEAN':<16}{'':9}{'':9}{np.nanmean(m):9.2f}   [{lo:6.2f},{hi:6.2f}]{np.mean(m < 0) * 100:10.0f}%")


if __name__ == "__main__":
    main()
