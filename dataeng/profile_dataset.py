#!/usr/bin/env python3
"""
profile_dataset.py

Diagnostic profiler for the Time Series (Zeek/Bro conn.log style) and
Flow Specific (CICFlowMeter style) network traffic datasets.

WHY THIS EXISTS
----------------
Writing a statistically valid class-balancing script (Gaussian Copula,
CTGAN, SMOTE-NC, etc.) requires knowing, per column:
  - actual dtype (int/float/categorical/string/bool-like)
  - value ranges and distribution shape (skew, zero-inflation, etc.)
  - categorical cardinality and frequency table
  - which columns are constant/near-constant (must be excluded from
    generative modeling and handled deterministically instead)
  - correlation / functional relationships between columns
    (e.g. orig_pkts vs orig_ip_bytes, Flow Duration vs Fwd Packets/s)
  - how these relationships differ between Benign and Attack rows

This script does NOT modify or balance your data. It only reads the
CSV and produces a report (text + JSON) that you can share back so the
balancing scripts can be tailored precisely to your data's real
statistical structure instead of generic assumptions.

USAGE
-----
    python profile_dataset.py --input conn_log.csv --dataset-type timeseries
    python profile_dataset.py --input cic_flows.csv --dataset-type flowspecific

Outputs (in --outdir, default "./profile_report"):
    <name>_report.txt   -> human-readable summary (share this back)
    <name>_report.json  -> machine-readable version (also fine to share)
    <name>_corr.csv      -> full numeric correlation matrix

If your file is large, use --sample-rows to profile a random sample
instead of the full file (profiling itself never mutates the source
file).
"""

from __future__ import annotations

import argparse
import json
import logging
import sys
from pathlib import Path
from typing import Any

import numpy as np
import pandas as pd
from scipy import stats as sstats

logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s | %(levelname)-7s | %(message)s",
    datefmt="%H:%M:%S",
)
logger = logging.getLogger("profiler")

# --------------------------------------------------------------------------- #
# Config
# --------------------------------------------------------------------------- #

LABEL_CANDIDATES_TIMESERIES = ["label", "Label", "detailed-label"]
LABEL_CANDIDATES_FLOWSPEC = ["Label", "label", " Label"]  # CICFlowMeter sometimes has a leading space

# Columns that carry known structural relationships worth checking explicitly
TIMESERIES_RELATIONSHIP_GROUPS = [
    ("orig_pkts", "orig_ip_bytes"),
    ("resp_pkts", "resp_ip_bytes"),
    ("orig_bytes", "orig_ip_bytes"),
    ("resp_bytes", "resp_ip_bytes"),
    ("duration", "orig_pkts"),
    ("duration", "resp_pkts"),
]

FLOWSPEC_RELATIONSHIP_GROUPS = [
    ("Flow Duration", "Total Fwd Packets"),
    ("Flow Duration", "Total Backward Packets"),
    ("Total Length of Fwd Packets", "Total Fwd Packets"),
    ("Flow Bytes/s", "Flow Duration"),
    ("Flow Packets/s", "Flow Duration"),
]


# --------------------------------------------------------------------------- #
# Helpers
# --------------------------------------------------------------------------- #

def find_label_column(df: pd.DataFrame, candidates: list[str]) -> str | None:
    """Find the first matching label column, tolerant of whitespace/case."""
    normalized = {c.strip().lower(): c for c in df.columns}
    for cand in candidates:
        key = cand.strip().lower()
        if key in normalized:
            return normalized[key]
    return None


def safe_describe(series: pd.Series) -> dict[str, Any]:
    """Numeric describe() plus skew/kurtosis/zero-fraction, all JSON-safe."""
    s = pd.to_numeric(series, errors="coerce").dropna()
    if s.empty:
        return {"count": 0}
    desc = {
        "count": int(s.count()),
        "mean": float(s.mean()),
        "std": float(s.std()) if s.count() > 1 else 0.0,
        "min": float(s.min()),
        "p25": float(s.quantile(0.25)),
        "median": float(s.median()),
        "p75": float(s.quantile(0.75)),
        "p99": float(s.quantile(0.99)),
        "max": float(s.max()),
        "skew": float(sstats.skew(s)) if s.count() > 2 else None,
        "kurtosis": float(sstats.kurtosis(s)) if s.count() > 2 else None,
        "zero_fraction": float((s == 0).mean()),
        "negative_fraction": float((s < 0).mean()),
        "n_unique": int(s.nunique()),
        "is_integer_like": bool(np.all(np.mod(s.dropna(), 1) == 0)) if not s.empty else False,
    }
    return desc


def categorical_summary(series: pd.Series, top_n: int = 25) -> dict[str, Any]:
    vc = series.astype("string").fillna("<NA>").value_counts(dropna=False)
    total = int(vc.sum())
    return {
        "n_unique": int(series.nunique(dropna=False)),
        "top_values": {str(k): {"count": int(v), "pct": round(100 * v / total, 3)}
                        for k, v in vc.head(top_n).items()},
        "truncated": bool(series.nunique(dropna=False) > top_n),
    }


def classify_columns(df: pd.DataFrame, label_col: str | None) -> dict[str, list[str]]:
    """Rough split into numeric vs categorical, excluding the label column."""
    numeric_cols, categorical_cols, constant_cols, id_like_cols = [], [], [], []
    for col in df.columns:
        if col == label_col:
            continue
        nunique = df[col].nunique(dropna=False)
        if nunique <= 1:
            constant_cols.append(col)
            continue
        # id-like: very high cardinality strings (uid, flow id, IPs)
        if df[col].dtype == object and nunique > 0.9 * len(df):
            id_like_cols.append(col)
            continue
        coerced = pd.to_numeric(df[col], errors="coerce")
        frac_numeric = coerced.notna().mean()
        if frac_numeric > 0.98:
            numeric_cols.append(col)
        else:
            categorical_cols.append(col)
    return {
        "numeric": numeric_cols,
        "categorical": categorical_cols,
        "constant": constant_cols,
        "id_like": id_like_cols,
    }


def per_class_numeric_report(df: pd.DataFrame, label_col: str, numeric_cols: list[str]) -> dict[str, Any]:
    report: dict[str, Any] = {}
    for cls, sub in df.groupby(label_col, dropna=False):
        report[str(cls)] = {col: safe_describe(sub[col]) for col in numeric_cols}
    return report


def per_class_categorical_report(df: pd.DataFrame, label_col: str, categorical_cols: list[str]) -> dict[str, Any]:
    report: dict[str, Any] = {}
    for cls, sub in df.groupby(label_col, dropna=False):
        report[str(cls)] = {col: categorical_summary(sub[col]) for col in categorical_cols}
    return report


def relationship_checks(df: pd.DataFrame, groups: list[tuple[str, str]], label_col: str | None) -> dict[str, Any]:
    out: dict[str, Any] = {}
    for a, b in groups:
        if a not in df.columns or b not in df.columns:
            continue
        xa = pd.to_numeric(df[a], errors="coerce")
        xb = pd.to_numeric(df[b], errors="coerce")
        mask = xa.notna() & xb.notna()
        if mask.sum() < 5:
            continue
        pearson = float(xa[mask].corr(xb[mask], method="pearson"))
        spearman = float(xa[mask].corr(xb[mask], method="spearman"))
        entry = {"pearson": pearson, "spearman": spearman, "n": int(mask.sum())}
        if label_col and label_col in df.columns:
            by_class = {}
            for cls, sub in df[mask].groupby(df.loc[mask, label_col], dropna=False):
                sa = pd.to_numeric(sub[a], errors="coerce")
                sb = pd.to_numeric(sub[b], errors="coerce")
                m2 = sa.notna() & sb.notna()
                if m2.sum() >= 5:
                    by_class[str(cls)] = {
                        "pearson": float(sa[m2].corr(sb[m2])),
                        "n": int(m2.sum()),
                    }
            entry["by_class"] = by_class
        out[f"{a} vs {b}"] = entry
    return out


def top_correlations(corr: pd.DataFrame, n: int = 20) -> list[dict[str, Any]]:
    pairs = []
    cols = corr.columns
    for i, c1 in enumerate(cols):
        for c2 in cols[i + 1:]:
            val = corr.loc[c1, c2]
            if pd.notna(val):
                pairs.append({"col_a": c1, "col_b": c2, "corr": float(val)})
    pairs.sort(key=lambda x: abs(x["corr"]), reverse=True)
    return pairs[:n]


# --------------------------------------------------------------------------- #
# Main profiling routine
# --------------------------------------------------------------------------- #

def profile(
    input_path: Path,
    dataset_type: str,
    outdir: Path,
    sample_rows: int | None,
    seed: int,
) -> None:
    logger.info("Loading %s", input_path)
    df = pd.read_csv(input_path, low_memory=False)
    logger.info("Loaded shape=%s", df.shape)

    if sample_rows and len(df) > sample_rows:
        logger.info("Sampling %d rows (seed=%d) for profiling speed", sample_rows, seed)
        df = df.sample(n=sample_rows, random_state=seed)

    label_candidates = (
        LABEL_CANDIDATES_TIMESERIES if dataset_type == "timeseries" else LABEL_CANDIDATES_FLOWSPEC
    )
    label_col = find_label_column(df, label_candidates)
    if label_col is None:
        logger.warning("Could not auto-detect label column among %s -- "
                        "class-conditional stats will be skipped", label_candidates)

    col_groups = classify_columns(df, label_col)
    logger.info("Numeric cols: %d | Categorical cols: %d | Constant: %d | ID-like: %d",
                len(col_groups["numeric"]), len(col_groups["categorical"]),
                len(col_groups["constant"]), len(col_groups["id_like"]))

    missing = df.isna().sum()
    missing = missing[missing > 0]
    dup_count = int(df.duplicated().sum())

    report: dict[str, Any] = {
        "input_file": str(input_path),
        "dataset_type": dataset_type,
        "shape": {"rows": df.shape[0], "cols": df.shape[1]},
        "columns": list(df.columns),
        "dtypes": {c: str(df[c].dtype) for c in df.columns},
        "label_column_detected": label_col,
        "column_classification": col_groups,
        "missing_values": {k: int(v) for k, v in missing.items()},
        "duplicate_rows": dup_count,
    }

    if label_col:
        dist = df[label_col].astype("string").fillna("<NA>").value_counts()
        report["class_distribution"] = {
            "counts": {str(k): int(v) for k, v in dist.items()},
            "pct": {str(k): round(100 * v / len(df), 3) for k, v in dist.items()},
        }
        report["numeric_by_class"] = per_class_numeric_report(df, label_col, col_groups["numeric"])
        report["categorical_by_class"] = per_class_categorical_report(df, label_col, col_groups["categorical"])
    else:
        report["numeric_overall"] = {col: safe_describe(df[col]) for col in col_groups["numeric"]}
        report["categorical_overall"] = {col: categorical_summary(df[col]) for col in col_groups["categorical"]}

    # Correlation matrix (numeric only)
    numeric_df = df[col_groups["numeric"]].apply(pd.to_numeric, errors="coerce")
    corr = numeric_df.corr(method="pearson")
    report["top_correlations"] = top_correlations(corr)

    # Known structural relationships
    groups = TIMESERIES_RELATIONSHIP_GROUPS if dataset_type == "timeseries" else FLOWSPEC_RELATIONSHIP_GROUPS
    report["relationship_checks"] = relationship_checks(df, groups, label_col)

    # Dataset-specific extras
    if dataset_type == "timeseries":
        extras = {}
        for col in ["proto", "service", "conn_state", "history"]:
            if col in df.columns:
                extras[col] = categorical_summary(df[col], top_n=30)
        if {"proto", "conn_state"}.issubset(df.columns):
            combo = df.groupby(["proto", "conn_state"]).size().sort_values(ascending=False).head(30)
            extras["proto_x_conn_state_top30"] = {f"{a}|{b}": int(v) for (a, b), v in combo.items()}
        if label_col and {"proto", "service"}.issubset(df.columns):
            combo2 = df.groupby(["proto", "service", label_col]).size().sort_values(ascending=False).head(30)
            extras["proto_x_service_x_label_top30"] = {f"{a}|{b}|{c}": int(v) for (a, b, c), v in combo2.items()}
        report["timeseries_specific"] = extras
    else:
        extras = {}
        if "Destination Port" in df.columns:
            extras["destination_port_top30"] = categorical_summary(df["Destination Port"], top_n=30)
        if label_col:
            neg_cols = [c for c in col_groups["numeric"] if (pd.to_numeric(df[c], errors="coerce") < 0).any()]
            extras["columns_with_negative_values"] = neg_cols
        report["flowspecific_specific"] = extras

    # --------------------------------------------------------------------- #
    # Write outputs
    # --------------------------------------------------------------------- #
    outdir.mkdir(parents=True, exist_ok=True)
    stem = input_path.stem
    json_path = outdir / f"{stem}_report.json"
    txt_path = outdir / f"{stem}_report.txt"
    corr_path = outdir / f"{stem}_corr.csv"

    with open(json_path, "w") as f:
        json.dump(report, f, indent=2, default=str)
    corr.to_csv(corr_path)

    with open(txt_path, "w") as f:
        f.write(f"DATASET PROFILE REPORT\n{'=' * 60}\n")
        f.write(f"File: {input_path}\nType: {dataset_type}\n")
        f.write(f"Shape: {df.shape[0]} rows x {df.shape[1]} cols\n")
        f.write(f"Duplicate rows: {dup_count}\n")
        f.write(f"Columns with missing values: {len(missing)}\n")
        if len(missing):
            for k, v in missing.items():
                f.write(f"  - {k}: {v} ({100*v/len(df):.2f}%)\n")
        f.write(f"\nLabel column detected: {label_col}\n")
        if label_col:
            f.write("Class distribution:\n")
            for k, v in report["class_distribution"]["counts"].items():
                pct = report["class_distribution"]["pct"][k]
                f.write(f"  - {k}: {v} ({pct}%)\n")
        f.write(f"\nNumeric columns ({len(col_groups['numeric'])}): {col_groups['numeric']}\n")
        f.write(f"\nCategorical columns ({len(col_groups['categorical'])}): {col_groups['categorical']}\n")
        f.write(f"\nConstant columns (exclude from modeling): {col_groups['constant']}\n")
        f.write(f"\nID-like high-cardinality columns: {col_groups['id_like']}\n")
        f.write(f"\nTop 20 |correlation| pairs:\n")
        for p in report["top_correlations"]:
            f.write(f"  - {p['col_a']} vs {p['col_b']}: {p['corr']:.3f}\n")
        f.write(f"\nStructural relationship checks:\n")
        for k, v in report["relationship_checks"].items():
            f.write(f"  - {k}: pearson={v['pearson']:.3f} spearman={v['spearman']:.3f} (n={v['n']})\n")
            if "by_class" in v:
                for cls, stats_ in v["by_class"].items():
                    f.write(f"      class={cls}: pearson={stats_['pearson']:.3f} (n={stats_['n']})\n")
        f.write(f"\n(Full detail, including per-class numeric stats and categorical\n"
                f"frequency tables, is in {json_path.name} -- share that file back.)\n")

    logger.info("Wrote: %s", txt_path)
    logger.info("Wrote: %s", json_path)
    logger.info("Wrote: %s", corr_path)
    print(f"\nDone. Share these files back:\n  - {txt_path}\n  - {json_path}\n")


# --------------------------------------------------------------------------- #
# CLI
# --------------------------------------------------------------------------- #

def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description="Profile a network traffic dataset before balancing it.")
    p.add_argument("--input", type=Path, required=True, help="Path to the input CSV file.")
    p.add_argument("--dataset-type", choices=["timeseries", "flowspecific"], required=True,
                    help="Which of the two datasets this file is.")
    p.add_argument("--outdir", type=Path, default=Path("./profile_report"),
                    help="Directory to write the report files into.")
    p.add_argument("--sample-rows", type=int, default=None,
                    help="If set, randomly sample this many rows for profiling (speeds up huge files).")
    p.add_argument("--seed", type=int, default=42, help="Random seed for sampling.")
    return p.parse_args()


def main() -> None:
    args = parse_args()
    try:
        if not args.input.exists():
            logger.error("Input file not found: %s", args.input)
            sys.exit(1)
        profile(args.input, args.dataset_type, args.outdir, args.sample_rows, args.seed)
    except Exception:
        logger.exception("Profiling failed")
        sys.exit(1)


if __name__ == "__main__":
    main()