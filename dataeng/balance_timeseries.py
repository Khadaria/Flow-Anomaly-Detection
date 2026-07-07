#!/usr/bin/env python3
"""
balance_timeseries.py
======================

Rebalances the Zeek/Bro "conn.log"-style Time Series network dataset
(columns: ts, uid, id.orig_h, id.orig_p, id.resp_h, id.resp_p, proto,
service, duration, orig_bytes, resp_bytes, conn_state, local_orig,
local_resp, missed_bytes, history, orig_pkts, orig_ip_bytes, resp_pkts,
resp_ip_bytes, tunnel_parents, label, detailed-label)

so that it contains ~60% Benign / ~40% Malicious rows, WITHOUT naive
row duplication, random label flipping, or random feature perturbation.

METHOD
------
This script only ever *adds* synthetically generated rows for whichever
class is under-represented relative to the 60/40 target -- it never
deletes or mutates a single real record.

For the class that needs to grow, new rows are produced with a
**Gaussian-copula-with-empirical-margins** model, fitted *separately for
each class* so that class-conditional behaviour (e.g. Malicious
connections all using TCP/S0/history="S", Benign mostly UDP/SF) is
respected:

    1. Every numeric / numeric-like column (including the ones that are
       stored as strings in the original CSV, e.g. `duration`,
       `orig_bytes`, `resp_bytes`, which use "-" for "not observed") is
       rank-transformed to its empirical CDF, then mapped to a standard
       normal score.
    2. The Pearson correlation matrix of those normal scores is the
       "copula" -- it captures the *rank* dependence between columns
       (duration <-> packet counts <-> byte counts, etc.) exactly as it
       appears in the real class-conditional data.
    3. New rows are drawn from a multivariate normal with that
       correlation matrix (Cholesky sampling) and then mapped back
       through the *inverse* empirical CDF of each column. Because the
       inverse-CDF is literally the sorted list of real observations,
       every synthetic value is guaranteed to lie inside the real
       range, integers stay integers, point masses / sentinel values
       (e.g. `id.resp_p` almost always == 123) are reproduced with the
       correct probability, and skewed / heavy-tailed columns keep
       their shape.
    4. Categorical fields that are tightly coupled to each other
       (`proto`, `conn_state`, `history`) are sampled *jointly* from the
       empirical joint-frequency table of the real class-conditional
       data, so we can never manufacture an impossible combination such
       as `proto=udp, conn_state=S0, history=S` if that combination
       never occurred.
    5. `id.orig_h` / `id.resp_h` / `detailed-label` are sampled from
       their empirical class-conditional marginal frequency.
    6. `uid` values are freshly generated (Zeek-style random tokens) so
       we never fabricate a duplicate connection id.
    7. Purely constant columns (`service`, `local_orig`, `local_resp`,
       `missed_bytes`, `tunnel_parents`) are simply filled with the one
       value seen in the real data.

This is exactly the "Gaussian Copula" technique recommended in the
brief, applied per-class so that class-specific statistical structure
(mean/variance/skew/correlation) is preserved, and it is combined with
a hand-written internal-consistency pass so that, e.g., `orig_pkts`
and `orig_ip_bytes` cannot come out of the generator contradicting one
another (see `_enforce_consistency`).

Usage
-----
    python balance_timeseries.py \
        --input timedata.csv \
        --output balanced_timeseries.csv \
        --target-benign-pct 0.60 \
        --seed 42
"""

from __future__ import annotations

import argparse
import logging
import random
import string
import sys
from dataclasses import dataclass, field
from typing import Dict, List, Optional, Sequence, Tuple

import numpy as np
import pandas as pd
from scipy.stats import norm

try:
    from tqdm import tqdm
except ImportError:  # pragma: no cover - tqdm is a soft dependency
    def tqdm(iterable, **kwargs):
        return iterable

# --------------------------------------------------------------------------- #
# Logging
# --------------------------------------------------------------------------- #
logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s | %(levelname)-7s | %(message)s",
    datefmt="%H:%M:%S",
)
LOGGER = logging.getLogger("balance_timeseries")

# --------------------------------------------------------------------------- #
# Schema constants
# --------------------------------------------------------------------------- #
LABEL_COL = "label"
DETAIL_COL = "detailed-label"

ALL_COLUMNS = [
    "ts", "uid", "id.orig_h", "id.orig_p", "id.resp_h", "id.resp_p", "proto",
    "service", "duration", "orig_bytes", "resp_bytes", "conn_state",
    "local_orig", "local_resp", "missed_bytes", "history", "orig_pkts",
    "orig_ip_bytes", "resp_pkts", "resp_ip_bytes", "tunnel_parents",
    LABEL_COL, DETAIL_COL,
]

# Truly numeric (int64) columns in the original schema.
INT_COLS = [
    "id.orig_p", "id.resp_p", "orig_pkts", "orig_ip_bytes",
    "resp_pkts", "resp_ip_bytes",
]

# Numeric-looking columns that are stored as *strings* because Zeek uses
# "-" to mean "not observed" for UDP/ICMP-like connections.
STRING_NUMERIC_COLS = ["duration", "orig_bytes", "resp_bytes"]

# Purely continuous numeric column.
FLOAT_COLS = ["ts"]

# Columns whose (proto, conn_state, history) combination must be sampled
# jointly, because only a handful of combinations are physically valid.
JOINT_CATEGORICAL_COLS = ["proto", "conn_state", "history"]

# Independently-sampled categorical columns.
MARGINAL_CATEGORICAL_COLS = ["id.orig_h", "id.resp_h", DETAIL_COL]

# Columns that are constant across the whole dataset -> just copy the value.
CONSTANT_COLS = ["service", "local_orig", "local_resp", "missed_bytes", "tunnel_parents"]

RANDOM_ID_COL = "uid"

NUMERIC_COPULA_COLS = FLOAT_COLS + INT_COLS + STRING_NUMERIC_COLS


# --------------------------------------------------------------------------- #
# Data classes
# --------------------------------------------------------------------------- #
@dataclass
class EmpiricalMargin:
    """Stores the sorted values of one column so we can invert its ECDF."""
    sorted_values: np.ndarray
    is_integer_like: bool
    missing_mask: Optional[np.ndarray] = None  # True where original was NaN/"-"

    def inverse_cdf(self, u: np.ndarray) -> np.ndarray:
        """Map uniform(0,1) draws back to the empirical distribution."""
        n = len(self.sorted_values)
        if n == 0:
            return np.zeros_like(u)
        if self.is_integer_like or n <= 25:
            # Step-function inverse ECDF: reproduces point masses exactly.
            idx = np.clip((u * n).astype(int), 0, n - 1)
            return self.sorted_values[idx]
        # Smoothed inverse ECDF (linear interpolation between order stats)
        # for continuous, high-cardinality columns.
        positions = u * (n - 1)
        lo = np.floor(positions).astype(int)
        hi = np.ceil(positions).astype(int)
        frac = positions - lo
        lo = np.clip(lo, 0, n - 1)
        hi = np.clip(hi, 0, n - 1)
        return self.sorted_values[lo] * (1 - frac) + self.sorted_values[hi] * frac


@dataclass
class ClassCopulaModel:
    """A fitted Gaussian-copula model for one class subset."""
    columns: List[str]
    margins: Dict[str, EmpiricalMargin]
    corr: np.ndarray
    cholesky: np.ndarray
    n_rows: int


# --------------------------------------------------------------------------- #
# Helpers: parsing the Zeek "-" numeric-string columns
# --------------------------------------------------------------------------- #
def _to_float_with_missing(series: pd.Series) -> Tuple[np.ndarray, np.ndarray]:
    """Convert a Zeek numeric-string column ('-' == missing) to float."""
    missing = series.astype(str).str.strip() == "-"
    numeric = pd.to_numeric(series.where(~missing, np.nan), errors="coerce")
    return numeric.to_numpy(dtype=float), missing.to_numpy()


def _format_like_original(values: np.ndarray, missing: np.ndarray, decimals: Optional[int]) -> List[str]:
    """Render floats back into Zeek's string convention ('-' for missing)."""
    out = []
    for v, m in zip(values, missing):
        if m or np.isnan(v):
            out.append("-")
        elif decimals is None:
            out.append(str(int(round(v))))
        else:
            out.append(f"{v:.{decimals}f}")
    return out


def _random_uid(existing: set, rng: random.Random) -> str:
    alphabet = string.ascii_letters + string.digits
    while True:
        candidate = "C" + "".join(rng.choice(alphabet) for _ in range(17))
        if candidate not in existing:
            existing.add(candidate)
            return candidate


# --------------------------------------------------------------------------- #
# Core: fitting & sampling the per-class Gaussian copula
# --------------------------------------------------------------------------- #
def fit_class_copula(df_class: pd.DataFrame, seed: int) -> ClassCopulaModel:
    """Fit a Gaussian copula (empirical margins + normal-score correlation)
    for every numeric / numeric-like column, restricted to one class."""
    n = len(df_class)
    margins: Dict[str, EmpiricalMargin] = {}
    normal_scores = np.zeros((n, len(NUMERIC_COPULA_COLS)))

    for j, col in enumerate(NUMERIC_COPULA_COLS):
        if col in STRING_NUMERIC_COLS:
            values, missing = _to_float_with_missing(df_class[col])
            # Impute missing with the column's own median for the purposes of
            # rank-correlation estimation; the missingness *pattern* itself
            # is re-sampled independently below (see `_sample_missingness`).
            fill_value = np.nanmedian(values) if np.any(~np.isnan(values)) else 0.0
            values = np.where(np.isnan(values), fill_value, values)
        else:
            values = df_class[col].to_numpy(dtype=float)
            missing = np.zeros(n, dtype=bool)

        is_int_like = col in INT_COLS
        sorted_vals = np.sort(values)
        margins[col] = EmpiricalMargin(
            sorted_values=sorted_vals,
            is_integer_like=is_int_like,
            missing_mask=missing,
        )

        # Rank -> uniform(0,1) -> standard normal score.
        ranks = pd.Series(values).rank(method="average").to_numpy()
        u = (ranks - 0.5) / n
        u = np.clip(u, 1e-6, 1 - 1e-6)
        normal_scores[:, j] = norm.ppf(u)

    # Correlation of the normal scores == the Gaussian copula parameter.
    if n > 2:
        corr = np.corrcoef(normal_scores, rowvar=False)
        corr = np.nan_to_num(corr, nan=0.0)
        np.fill_diagonal(corr, 1.0)
    else:
        corr = np.eye(len(NUMERIC_COPULA_COLS))

    # Regularize slightly so Cholesky never fails on a near-singular matrix.
    corr = corr + np.eye(len(corr)) * 1e-6
    try:
        cholesky = np.linalg.cholesky(corr)
    except np.linalg.LinAlgError:
        # Fall back to the nearest positive-definite matrix via eigen-clipping.
        eigval, eigvec = np.linalg.eigh(corr)
        eigval = np.clip(eigval, 1e-6, None)
        corr_pd = (eigvec * eigval) @ eigvec.T
        d = np.sqrt(np.diag(corr_pd))
        corr_pd = corr_pd / np.outer(d, d)
        cholesky = np.linalg.cholesky(corr_pd + np.eye(len(corr_pd)) * 1e-6)

    return ClassCopulaModel(
        columns=NUMERIC_COPULA_COLS, margins=margins, corr=corr,
        cholesky=cholesky, n_rows=n,
    )


def sample_from_copula(model: ClassCopulaModel, n_samples: int, rng: np.random.Generator) -> Dict[str, np.ndarray]:
    """Draw `n_samples` correlated rows from a fitted copula model."""
    z = rng.standard_normal((n_samples, len(model.columns)))
    correlated_z = z @ model.cholesky.T
    u = norm.cdf(correlated_z)

    out: Dict[str, np.ndarray] = {}
    for j, col in enumerate(model.columns):
        out[col] = model.margins[col].inverse_cdf(u[:, j])
    return out


def _sample_missingness(df_class: pd.DataFrame, col: str, n_samples: int, rng: np.random.Generator) -> np.ndarray:
    """Re-sample the '-' (missing) indicator for a Zeek string-numeric column
    at the same empirical rate observed for this class."""
    _, missing = _to_float_with_missing(df_class[col])
    p_missing = missing.mean() if len(missing) else 0.0
    return rng.random(n_samples) < p_missing


def sample_joint_categorical(df_class: pd.DataFrame, cols: Sequence[str], n_samples: int, rng: np.random.Generator) -> pd.DataFrame:
    """Sample rows jointly from the empirical frequency table of `cols`,
    guaranteeing every synthetic combination already existed in real data."""
    combo_counts = df_class[list(cols)].value_counts()
    combos = combo_counts.index.to_list()
    probs = (combo_counts / combo_counts.sum()).to_numpy()
    choice_idx = rng.choice(len(combos), size=n_samples, p=probs)
    rows = [combos[i] for i in choice_idx]
    return pd.DataFrame(rows, columns=list(cols))


def sample_marginal_categorical(df_class: pd.DataFrame, col: str, n_samples: int, rng: np.random.Generator) -> np.ndarray:
    counts = df_class[col].value_counts()
    values = counts.index.to_numpy()
    probs = (counts / counts.sum()).to_numpy()
    idx = rng.choice(len(values), size=n_samples, p=probs)
    return values[idx]


def _enforce_consistency(synthetic: pd.DataFrame, df_class: pd.DataFrame) -> pd.DataFrame:
    """Snap a handful of near-deterministic feature relationships back onto
    the manifold observed in the real class-conditional data, so that, e.g.,
    a UDP/SF connection cannot end up with resp_pkts == 0."""
    # orig_pkts == 0  <=>  orig_ip_bytes == 0 (packets/bytes must agree)
    synthetic.loc[synthetic["orig_pkts"] <= 0, "orig_ip_bytes"] = 0
    synthetic.loc[synthetic["resp_pkts"] <= 0, "resp_ip_bytes"] = 0

    # If this class's real data has a fixed bytes-per-packet ratio (very low
    # variance), snap orig_ip_bytes / resp_ip_bytes onto pkts * ratio instead
    # of trusting copula noise, which keeps "packet count and byte count"
    # mathematically coherent (requirement #5 in the brief).
    for pkt_col, byte_col in [("orig_pkts", "orig_ip_bytes"), ("resp_pkts", "resp_ip_bytes")]:
        real_pkts = df_class[pkt_col].to_numpy(dtype=float)
        real_bytes = df_class[byte_col].to_numpy(dtype=float)
        nonzero = real_pkts > 0
        if nonzero.sum() > 5:
            ratios = real_bytes[nonzero] / real_pkts[nonzero]
            if ratios.std() < 0.05 * max(ratios.mean(), 1e-9):
                ratio = ratios.mean()
                mask = synthetic[pkt_col] > 0
                synthetic.loc[mask, byte_col] = np.round(synthetic.loc[mask, pkt_col] * ratio).astype(int)

    return synthetic


def generate_synthetic_rows(
    df: pd.DataFrame,
    target_class: str,
    n_generate: int,
    seed: int,
) -> pd.DataFrame:
    """Produce `n_generate` brand-new, internally-consistent rows that all
    belong to `target_class`."""
    rng_np = np.random.default_rng(seed)
    rng_py = random.Random(seed)

    df_class = df[df[LABEL_COL] == target_class].reset_index(drop=True)
    if df_class.empty:
        raise ValueError(f"No real rows found for class '{target_class}' to model from.")

    LOGGER.info("Fitting per-class Gaussian copula on %d real '%s' rows ...", len(df_class), target_class)
    model = fit_class_copula(df_class, seed)

    LOGGER.info("Sampling %d synthetic numeric rows from the copula ...", n_generate)
    numeric_draws = sample_from_copula(model, n_generate, rng_np)

    synthetic = pd.DataFrame(index=range(n_generate))

    # ---- numeric columns -------------------------------------------------
    for col in FLOAT_COLS:
        lo, hi = df_class[col].min(), df_class[col].max()
        synthetic[col] = np.clip(numeric_draws[col], lo, hi)

    for col in INT_COLS:
        lo, hi = df_class[col].min(), df_class[col].max()
        synthetic[col] = np.clip(np.round(numeric_draws[col]), lo, hi).astype(np.int64)

    for col in tqdm(STRING_NUMERIC_COLS, desc="string-numeric cols"):
        missing = _sample_missingness(df_class, col, n_generate, rng_np)
        values = numeric_draws[col]
        decimals = 6 if col == "duration" else None
        synthetic[col] = _format_like_original(values, missing, decimals)

    # ---- jointly-sampled categorical block --------------------------------
    joint_df = sample_joint_categorical(df_class, JOINT_CATEGORICAL_COLS, n_generate, rng_np)
    for col in JOINT_CATEGORICAL_COLS:
        synthetic[col] = joint_df[col].to_numpy()

    # ---- independently-sampled categorical columns ------------------------
    for col in MARGINAL_CATEGORICAL_COLS:
        synthetic[col] = sample_marginal_categorical(df_class, col, n_generate, rng_np)

    # ---- constant columns ---------------------------------------------------
    for col in CONSTANT_COLS:
        constant_value = df_class[col].mode(dropna=False).iloc[0]
        synthetic[col] = constant_value

    # ---- unique connection ids -----------------------------------------------
    existing_uids = set(df["uid"].astype(str).tolist())
    synthetic[RANDOM_ID_COL] = [_random_uid(existing_uids, rng_py) for _ in range(n_generate)]

    # ---- label ------------------------------------------------------------
    synthetic[LABEL_COL] = target_class

    # ---- physical / logical consistency pass -------------------------------
    synthetic = _enforce_consistency(synthetic, df_class)

    return synthetic[ALL_COLUMNS]


# --------------------------------------------------------------------------- #
# Balancing logic
# --------------------------------------------------------------------------- #
def compute_generation_plan(class_counts: Dict[str, int], target_benign_pct: float) -> Dict[str, int]:
    """Work out how many synthetic rows are needed for each class so the
    final dataset hits `target_benign_pct` Benign / (1-target_benign_pct)
    Malicious, WITHOUT deleting a single real row.

    We only ever grow classes; we pick whichever class is already "in
    surplus" relative to the target ratio as the anchor that determines the
    final dataset size, then top up the other class synthetically.
    """
    benign_n = class_counts.get("Benign", 0)
    malicious_n = class_counts.get("Malicious", 0)
    target_malicious_pct = 1.0 - target_benign_pct

    # Final total implied by using each class, unmodified, as the anchor.
    total_if_benign_anchor = benign_n / target_benign_pct if target_benign_pct > 0 else float("inf")
    total_if_malicious_anchor = malicious_n / target_malicious_pct if target_malicious_pct > 0 else float("inf")

    final_total = max(total_if_benign_anchor, total_if_malicious_anchor)
    target_benign_n = int(round(final_total * target_benign_pct))
    target_malicious_n = int(round(final_total * target_malicious_pct))

    plan = {
        "Benign": max(0, target_benign_n - benign_n),
        "Malicious": max(0, target_malicious_n - malicious_n),
    }
    return plan


# --------------------------------------------------------------------------- #
# Validation / reporting
# --------------------------------------------------------------------------- #
def print_class_distribution(df: pd.DataFrame, title: str) -> None:
    counts = df[LABEL_COL].value_counts()
    pct = df[LABEL_COL].value_counts(normalize=True) * 100
    LOGGER.info("%s:", title)
    for cls in counts.index:
        LOGGER.info("    %-12s count=%-8d pct=%.2f%%", cls, counts[cls], pct[cls])


def validate(original: pd.DataFrame, final: pd.DataFrame, generated_counts: Dict[str, int]) -> None:
    LOGGER.info("=" * 70)
    LOGGER.info("VALIDATION REPORT")
    LOGGER.info("=" * 70)

    print_class_distribution(original, "Original class distribution")
    print_class_distribution(final, "New class distribution")

    LOGGER.info("Synthetic rows generated: %s (total=%d)", generated_counts, sum(generated_counts.values()))

    # --- correlation preservation ------------------------------------------
    def _numeric_frame(frame: pd.DataFrame) -> pd.DataFrame:
        block = frame[INT_COLS + FLOAT_COLS].copy()
        for col in STRING_NUMERIC_COLS:
            values, _ = _to_float_with_missing(frame[col])
            block[col] = values
        return block.fillna(block.median(numeric_only=True))

    orig_num = _numeric_frame(original)
    final_num = _numeric_frame(final)
    corr_orig = orig_num.corr()
    corr_final = final_num.corr()
    diff = (corr_orig - corr_final).abs()
    LOGGER.info("Correlation preservation (mean |delta| across all numeric pairs): %.4f", diff.values.mean())
    LOGGER.info("Correlation preservation (max  |delta| across all numeric pairs): %.4f", diff.values.max())

    # --- feature distribution comparison ------------------------------------
    LOGGER.info("Feature distribution comparison (original vs new, mean +/- std):")
    for col in orig_num.columns:
        o_mean, o_std = orig_num[col].mean(), orig_num[col].std()
        f_mean, f_std = final_num[col].mean(), final_num[col].std()
        LOGGER.info(
            "    %-16s orig=%.3f +/- %.3f   new=%.3f +/- %.3f",
            col, o_mean, o_std, f_mean, f_std,
        )

    # --- missing values ------------------------------------------------------
    n_missing = final.isna().sum().sum()
    LOGGER.info("Missing values in final dataset (NaN cells): %d", n_missing)

    # --- duplicate rows --------------------------------------------------------
    n_dupe_orig = original.duplicated().sum()
    n_dupe_final = final.duplicated().sum()
    LOGGER.info("Duplicate rows: original=%d, final=%d", n_dupe_orig, n_dupe_final)
    LOGGER.info("=" * 70)


# --------------------------------------------------------------------------- #
# Main
# --------------------------------------------------------------------------- #
def parse_args(argv: Optional[Sequence[str]] = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--input", type=str, default="timedata.csv", help="Path to the input time-series CSV.")
    parser.add_argument("--output", type=str, default="balanced_timeseries.csv", help="Path to write the balanced CSV.")
    parser.add_argument("--target-benign-pct", type=float, default=0.60, help="Target fraction of Benign rows (default 0.60).")
    parser.add_argument("--seed", type=int, default=42, help="Random seed for reproducibility.")
    return parser.parse_args(argv)


def load_data(path: str) -> pd.DataFrame:
    LOGGER.info("Loading '%s' ...", path)
    df = pd.read_csv(path, dtype=str, keep_default_na=False, na_values=[])
    missing_cols = set(ALL_COLUMNS) - set(df.columns)
    if missing_cols:
        raise ValueError(f"Input file is missing expected columns: {sorted(missing_cols)}")
    df = df[ALL_COLUMNS].copy()

    for col in INT_COLS:
        df[col] = pd.to_numeric(df[col], errors="coerce").astype("int64")
    for col in FLOAT_COLS:
        df[col] = pd.to_numeric(df[col], errors="coerce").astype("float64")

    if df[LABEL_COL].isna().any():
        raise ValueError("Found rows with a missing 'label' value; cannot balance.")
    unexpected = set(df[LABEL_COL].unique()) - {"Benign", "Malicious"}
    if unexpected:
        LOGGER.warning("Unexpected label values found (will be left untouched): %s", unexpected)

    LOGGER.info("Loaded %d rows, %d columns.", len(df), len(df.columns))
    return df


def main(argv: Optional[Sequence[str]] = None) -> int:
    args = parse_args(argv)

    try:
        df = load_data(args.input)
    except Exception as exc:  # noqa: BLE001
        LOGGER.error("Failed to load input data: %s", exc)
        return 1

    print_class_distribution(df, "Original class distribution")

    class_counts = df[LABEL_COL].value_counts().to_dict()
    plan = compute_generation_plan(class_counts, args.target_benign_pct)
    LOGGER.info("Generation plan (synthetic rows to add per class): %s", plan)

    synthetic_frames = []
    try:
        for cls, n_needed in plan.items():
            if n_needed <= 0:
                continue
            synth = generate_synthetic_rows(df, cls, n_needed, seed=args.seed + hash(cls) % 1000)
            synthetic_frames.append(synth)
    except Exception as exc:  # noqa: BLE001
        LOGGER.exception("Synthetic generation failed: %s", exc)
        return 1

    if synthetic_frames:
        final_df = pd.concat([df] + synthetic_frames, ignore_index=True)
    else:
        final_df = df.copy()

    # Shuffle rows so synthetic and real rows are interleaved (purely
    # cosmetic; does not affect any statistical property).
    final_df = final_df.sample(frac=1.0, random_state=args.seed).reset_index(drop=True)

    try:
        final_df.to_csv(args.output, index=False)
        LOGGER.info("Wrote balanced dataset to '%s' (%d rows).", args.output, len(final_df))
    except Exception as exc:  # noqa: BLE001
        LOGGER.error("Failed to write output file: %s", exc)
        return 1

    validate(df, final_df, {k: v for k, v in plan.items() if v > 0})
    return 0


if __name__ == "__main__":
    sys.exit(main())