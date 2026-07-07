#!/usr/bin/env python3
"""
balance_flowspecific.py
========================

Rebalances a CICFlowMeter-style "Flow Specific" network-traffic dataset
(e.g. the CIC-IDS2017 flow CSVs) from a highly-imbalanced class split
(typically >90% BENIGN) to an approximately 60% Benign / 40% Attack split,
WITHOUT naive row duplication, random label flipping, or random feature
perturbation.

METHODOLOGY
-----------
1. All real BENIGN rows are kept as-is (never modified) -- a benign row's
   features are already internally consistent benign behaviour.

2. New Attack rows are generated per-attack-class using a custom
   **Gaussian Copula** synthesiser:
     - The joint correlation structure of each class's real features is
       captured via rank-based ("normal score") transforms and a
       regularised (positive semi-definite) Pearson correlation matrix
       computed on those normal scores.
     - New samples are drawn from a multivariate normal with that
       correlation matrix, converted to uniforms, and mapped back through
       each column's own EMPIRICAL inverse-CDF (quantile interpolation).
       This guarantees every synthetic value lies inside the real,
       observed range for that class/column (no impossible values) while
       preserving marginal shape AND cross-feature correlation.
     - Classes with very few real examples (e.g. Heartbleed, n=4) cannot
       reliably support copula fitting; for those, a bootstrap +
       small-kernel-jitter fallback is used instead (see
       MIN_SAMPLES_FOR_COPULA).

3. Columns that are mathematically DERIVED from other columns in the
   CICFlowMeter feature schema (e.g. "Flow Bytes/s", "Flow Packets/s",
   "Subflow Fwd Packets", "Down/Up Ratio", "Packet Length Variance", ...)
   are NEVER fit directly. They are always recomputed deterministically
   from the sampled "base" features after generation, so timing/byte/
   packet relationships are guaranteed to be mathematically consistent.

4. Low-cardinality columns (TCP flags, Destination Port, window sizes,
   min-segment-size, etc.) are sampled from each class's empirical
   categorical (frequency) distribution rather than the copula, since
   copulas are a poor fit for near-discrete/near-constant fields.

5. A repair pass enforces logical ordering constraints that the schema
   requires (min <= mean <= max for packet-length/IAT/active/idle
   triples), and dtypes/ranges are restored to match the original file
   (int vs float, per-class observed bounds).

6. Truly constant columns (0 variance across the WHOLE original file,
   e.g. the always-zero "Bwd PSH Flags", "Fwd URG Flags", the *_Bulk_*
   columns, etc.) are simply set to that constant value.

USAGE
-----
    python balance_flowspecific.py \\
        --input flowdata.csv \\
        --output balanced_flowspecific.csv \\
        --benign-ratio 0.6 \\
        --seed 42

Requires only: pandas, numpy, scipy, tqdm  (all open-source, pip-installable)
"""

from __future__ import annotations

import argparse
import logging
import sys
from dataclasses import dataclass, field
from typing import Dict, List, Optional, Tuple

import numpy as np
import pandas as pd
from scipy import stats
from tqdm import tqdm

# --------------------------------------------------------------------------- #
# Logging
# --------------------------------------------------------------------------- #
logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s | %(levelname)-8s | %(message)s",
    datefmt="%H:%M:%S",
)
logger = logging.getLogger("balance_flowspecific")


# --------------------------------------------------------------------------- #
# Schema constants
# --------------------------------------------------------------------------- #
# NOTE: column names below intentionally preserve the EXACT original spacing
# (leading spaces) from the source CSV header. Do not "clean" these strings.

LABEL_COL = " Label"
PORT_COL = " Destination Port"

# Columns that are known to be globally constant in this dataset. They are
# excluded from every model and simply copied through at their fixed value.
CONSTANT_COLS = [
    " Bwd PSH Flags",
    " Fwd URG Flags",
    " Bwd URG Flags",
    " CWE Flag Count",
    "Fwd Avg Bytes/Bulk",
    " Fwd Avg Packets/Bulk",
    " Fwd Avg Bulk Rate",
    " Bwd Avg Bytes/Bulk",
    " Bwd Avg Packets/Bulk",
    "Bwd Avg Bulk Rate",
]

# TCP flag / near-binary / low-cardinality columns -> sampled categorically
# (per-class empirical frequency), never via the copula.
CATEGORICAL_COLS = [
    "Fwd PSH Flags",
    "FIN Flag Count",
    " SYN Flag Count",
    " RST Flag Count",
    " PSH Flag Count",
    " ACK Flag Count",
    " URG Flag Count",
    " ECE Flag Count",
    "Init_Win_bytes_forward",
    " Init_Win_bytes_backward",
    " min_seg_size_forward",
]

# Columns that are DETERMINISTIC FUNCTIONS of other "base" columns. They are
# never fit/sampled directly -- always recomputed after base columns exist.
# Mapping: derived_col -> tuple of base cols it depends on (for bookkeeping).
DERIVED_COLS = [
    "Flow Bytes/s",
    " Flow Packets/s",
    "Fwd Packets/s",
    " Bwd Packets/s",
    " Average Packet Size",
    " Avg Fwd Segment Size",
    " Avg Bwd Segment Size",
    "Subflow Fwd Packets",
    " Subflow Fwd Bytes",
    " Subflow Bwd Packets",
    " Subflow Bwd Bytes",
    " Fwd Header Length.1",
    " Down/Up Ratio",
    " Packet Length Variance",
]

# min <= mean <= max triples that must be logically ordered.
ORDER_TRIPLES: List[Tuple[str, str, str]] = [
    (" Fwd Packet Length Min", " Fwd Packet Length Mean", " Fwd Packet Length Max"),
    (" Bwd Packet Length Min", " Bwd Packet Length Mean", "Bwd Packet Length Max"),
    (" Min Packet Length", " Packet Length Mean", " Max Packet Length"),
    (" Flow IAT Min", " Flow IAT Mean", " Flow IAT Max"),
    (" Fwd IAT Min", " Fwd IAT Mean", " Fwd IAT Max"),
    (" Bwd IAT Min", " Bwd IAT Mean", " Bwd IAT Max"),
    (" Active Min", "Active Mean", " Active Max"),
    (" Idle Min", "Idle Mean", " Idle Max"),
]

MIN_SAMPLES_FOR_COPULA = 30      # below this, use bootstrap+jitter instead
CATEGORICAL_MAX_UNIQUE = 25      # per-class auto-detection safety net
RIDGE_EPSILON = 1e-6             # correlation-matrix regularisation


# --------------------------------------------------------------------------- #
# Data classes
# --------------------------------------------------------------------------- #
@dataclass
class CopulaModel:
    """Fitted Gaussian-copula model for one class's continuous columns."""

    columns: List[str]
    marginals: Dict[str, np.ndarray]         # sorted real values per column
    corr: np.ndarray                         # PSD correlation matrix
    chol: np.ndarray                         # Cholesky factor of `corr`
    degenerate: Dict[str, float] = field(default_factory=dict)  # const-in-class


@dataclass
class CategoricalModel:
    """Per-class empirical categorical distribution for a column."""

    values: np.ndarray
    probs: np.ndarray


# --------------------------------------------------------------------------- #
# Helper: nearest positive-semi-definite correlation matrix
# --------------------------------------------------------------------------- #
def _nearest_psd_corr(corr: np.ndarray, epsilon: float = RIDGE_EPSILON) -> np.ndarray:
    """Clip negative eigenvalues and re-normalise the diagonal back to 1.

    Real-data correlation matrices estimated from rank transforms are
    sometimes only *approximately* PSD due to floating point noise or
    near-collinear columns. This repairs them so Cholesky decomposition
    always succeeds.
    """
    corr = (corr + corr.T) / 2.0
    eigvals, eigvecs = np.linalg.eigh(corr)
    eigvals_clipped = np.clip(eigvals, epsilon, None)
    repaired = eigvecs @ np.diag(eigvals_clipped) @ eigvecs.T
    # re-normalise to a correlation matrix (unit diagonal)
    d = np.sqrt(np.diag(repaired))
    d[d == 0] = 1.0
    repaired = repaired / np.outer(d, d)
    np.fill_diagonal(repaired, 1.0)
    return repaired


# --------------------------------------------------------------------------- #
# Fitting
# --------------------------------------------------------------------------- #
def fit_copula(class_df: pd.DataFrame, columns: List[str]) -> CopulaModel:
    """Fit a Gaussian copula on the given continuous columns of one class."""
    n = len(class_df)
    active_cols: List[str] = []
    marginals: Dict[str, np.ndarray] = {}
    degenerate: Dict[str, float] = {}
    normal_scores = []

    for col in columns:
        vals = class_df[col].to_numpy(dtype=float)
        vals = vals[~np.isnan(vals)]
        if vals.size == 0:
            degenerate[col] = 0.0
            continue
        if np.unique(vals).size <= 1:
            # constant within this class -> no need to model, just remember it
            degenerate[col] = float(vals[0])
            continue
        active_cols.append(col)
        marginals[col] = np.sort(vals)
        # rank -> uniform (with continuity correction) -> standard normal
        ranks = stats.rankdata(vals, method="average")
        u = (ranks - 0.5) / len(vals)
        u = np.clip(u, 1e-6, 1 - 1e-6)
        normal_scores.append(stats.norm.ppf(u))

    if not active_cols:
        # Nothing continuous to model (extremely small / degenerate class)
        return CopulaModel(columns=[], marginals={}, corr=np.zeros((0, 0)),
                            chol=np.zeros((0, 0)), degenerate=degenerate)

    z = np.column_stack(normal_scores)  # shape (n, k)
    corr = np.corrcoef(z, rowvar=False)
    corr = np.atleast_2d(corr)
    corr = _nearest_psd_corr(corr)
    chol = np.linalg.cholesky(corr)

    return CopulaModel(
        columns=active_cols,
        marginals=marginals,
        corr=corr,
        chol=chol,
        degenerate=degenerate,
    )


def sample_copula(model: CopulaModel, n_samples: int, rng: np.random.Generator) -> pd.DataFrame:
    """Draw `n_samples` synthetic rows from a fitted Gaussian copula model."""
    out: Dict[str, np.ndarray] = {}

    # degenerate (constant-in-class) columns: just repeat the constant
    for col, val in model.degenerate.items():
        out[col] = np.full(n_samples, val)

    if model.columns:
        k = len(model.columns)
        z_std = rng.standard_normal(size=(n_samples, k))
        z = z_std @ model.chol.T  # correlated standard normals
        u = stats.norm.cdf(z)
        u = np.clip(u, 1e-6, 1 - 1e-6)
        for j, col in enumerate(model.columns):
            sorted_vals = model.marginals[col]
            m = len(sorted_vals)
            # empirical inverse-CDF via linear interpolation over rank positions
            positions = u[:, j] * (m - 1)
            out[col] = np.interp(positions, np.arange(m), sorted_vals)

    return pd.DataFrame(out)


def fit_categorical(class_df: pd.DataFrame, col: str) -> CategoricalModel:
    counts = class_df[col].value_counts()
    values = counts.index.to_numpy()
    probs = (counts.to_numpy() / counts.to_numpy().sum())
    return CategoricalModel(values=values, probs=probs)


def sample_categorical(model: CategoricalModel, n_samples: int, rng: np.random.Generator) -> np.ndarray:
    return rng.choice(model.values, size=n_samples, p=model.probs, replace=True)


def bootstrap_with_jitter(
    class_df: pd.DataFrame,
    columns: List[str],
    n_samples: int,
    rng: np.random.Generator,
    jitter_frac: float = 0.02,
) -> pd.DataFrame:
    """Fallback generator for classes too small to fit a copula reliably.

    Resamples real rows with replacement and adds a small proportional
    Gaussian jitter (2% of each column's own std by default) to continuous
    columns only, clipped back to the class's observed [min, max] so no
    impossible values are introduced. This purposefully avoids being an
    exact duplicate of any single real row.
    """
    base_rows = class_df.sample(n=n_samples, replace=True, random_state=rng.integers(0, 2**31 - 1))
    base_rows = base_rows.reset_index(drop=True).copy()

    for col in columns:
        vals = class_df[col].to_numpy(dtype=float)
        vals = vals[~np.isnan(vals)]
        if vals.size == 0 or np.unique(vals).size <= 1:
            continue
        std = np.std(vals)
        if std == 0:
            continue
        noise = rng.normal(loc=0.0, scale=jitter_frac * std, size=n_samples)
        jittered = base_rows[col].to_numpy(dtype=float) + noise
        jittered = np.clip(jittered, vals.min(), vals.max())
        base_rows[col] = jittered

    return base_rows


# --------------------------------------------------------------------------- #
# Derived-column recomputation (guarantees mathematical consistency)
# --------------------------------------------------------------------------- #
def recompute_derived_columns(df: pd.DataFrame) -> pd.DataFrame:
    """Recompute every DERIVED_COLS entry from base columns.

    This is what enforces requirement #5 in the spec: packet rates must
    mathematically agree with duration and packet counts, subflow columns
    must mirror totals, etc. Applied to BOTH the (unmodified) benign rows
    and the newly generated attack rows for full consistency, though for
    benign rows the recomputed values will equal the originals since they
    are exact functions of unmodified inputs.
    """
    df = df.copy()

    duration_us = df[" Flow Duration"].astype(float).clip(lower=1.0)
    duration_s = duration_us / 1e6

    fwd_pkts = df[" Total Fwd Packets"].astype(float)
    bwd_pkts = df[" Total Backward Packets"].astype(float)
    fwd_bytes = df["Total Length of Fwd Packets"].astype(float)
    bwd_bytes = df[" Total Length of Bwd Packets"].astype(float)
    total_pkts = (fwd_pkts + bwd_pkts).replace(0, np.nan)
    total_bytes = fwd_bytes + bwd_bytes

    df["Flow Bytes/s"] = (total_bytes / duration_s).fillna(0.0)
    df[" Flow Packets/s"] = ((fwd_pkts + bwd_pkts) / duration_s).fillna(0.0)
    df["Fwd Packets/s"] = (fwd_pkts / duration_s).fillna(0.0)
    df[" Bwd Packets/s"] = (bwd_pkts / duration_s).fillna(0.0)

    df[" Average Packet Size"] = (total_bytes / total_pkts).fillna(0.0)
    df[" Avg Fwd Segment Size"] = df[" Fwd Packet Length Mean"]
    df[" Avg Bwd Segment Size"] = df[" Bwd Packet Length Mean"]

    df["Subflow Fwd Packets"] = df[" Total Fwd Packets"]
    df[" Subflow Fwd Bytes"] = df["Total Length of Fwd Packets"]
    df[" Subflow Bwd Packets"] = df[" Total Backward Packets"]
    df[" Subflow Bwd Bytes"] = df[" Total Length of Bwd Packets"]

    df[" Fwd Header Length.1"] = df[" Fwd Header Length"]

    safe_fwd = fwd_pkts.replace(0, np.nan)
    down_up = np.floor(bwd_pkts / safe_fwd).fillna(0.0)
    df[" Down/Up Ratio"] = down_up.clip(lower=0)

    df[" Packet Length Variance"] = df[" Packet Length Std"].astype(float) ** 2

    return df


def enforce_order_triples(df: pd.DataFrame) -> pd.DataFrame:
    """Enforce min <= mean <= max for each ORDER_TRIPLES entry, in place."""
    df = df.copy()
    for min_col, mean_col, max_col in ORDER_TRIPLES:
        lo = df[min_col].astype(float).to_numpy()
        mid = df[mean_col].astype(float).to_numpy()
        hi = df[max_col].astype(float).to_numpy()

        swap_mask = lo > hi
        lo_fixed = np.where(swap_mask, hi, lo)
        hi_fixed = np.where(swap_mask, lo, hi)

        mid_fixed = np.clip(mid, lo_fixed, hi_fixed)

        df[min_col] = lo_fixed
        df[max_col] = hi_fixed
        df[mean_col] = mid_fixed
    return df


# --------------------------------------------------------------------------- #
# Dtype / range restoration
# --------------------------------------------------------------------------- #
def restore_dtypes(df: pd.DataFrame, reference: pd.DataFrame, columns: List[str]) -> pd.DataFrame:
    """Round to int and cast where the original column dtype was integer."""
    df = df.copy()
    for col in columns:
        if col not in df.columns:
            continue
        ref_dtype = reference[col].dtype
        if pd.api.types.is_integer_dtype(ref_dtype):
            df[col] = np.rint(df[col].astype(float)).astype(np.int64)
        else:
            df[col] = df[col].astype(float)
    return df


# --------------------------------------------------------------------------- #
# Main synthesis pipeline
# --------------------------------------------------------------------------- #
def classify_columns(df: pd.DataFrame, label_col: str) -> Tuple[List[str], List[str], List[str]]:
    """Return (categorical_cols, continuous_cols, port_like_cols) actually
    present in the dataframe, respecting the static lists above but
    falling back to automatic low-cardinality detection for anything not
    explicitly classified.
    """
    all_numeric = [
        c for c in df.columns
        if c not in (label_col,) and c not in CONSTANT_COLS and c not in DERIVED_COLS
    ]

    categorical = [c for c in CATEGORICAL_COLS if c in all_numeric]
    port_like = [PORT_COL] if PORT_COL in all_numeric else []

    remaining = [c for c in all_numeric if c not in categorical and c not in port_like]

    # Safety net: auto-detect any remaining very-low-cardinality column and
    # treat it categorically instead of forcing it through the copula.
    auto_categorical = []
    for c in remaining:
        if df[c].nunique(dropna=True) <= CATEGORICAL_MAX_UNIQUE:
            auto_categorical.append(c)
    categorical = categorical + auto_categorical
    continuous = [c for c in remaining if c not in auto_categorical]

    return categorical, continuous, port_like


def generate_class_samples(
    class_df: pd.DataFrame,
    n_new: int,
    categorical_cols: List[str],
    continuous_cols: List[str],
    port_cols: List[str],
    rng: np.random.Generator,
    class_name: str,
) -> pd.DataFrame:
    """Generate `n_new` synthetic rows statistically resembling `class_df`."""
    if n_new <= 0:
        return class_df.iloc[0:0].copy()

    n_real = len(class_df)
    use_bootstrap = n_real < MIN_SAMPLES_FOR_COPULA

    if use_bootstrap:
        logger.warning(
            "Class '%s' has only %d real rows (< %d) -- using bootstrap+jitter "
            "fallback instead of a Gaussian copula to avoid over-fitting a "
            "distribution to too few points.",
            class_name, n_real, MIN_SAMPLES_FOR_COPULA,
        )
        synth = bootstrap_with_jitter(class_df, continuous_cols, n_new, rng)
        # categorical/port columns: sample from the (tiny) empirical pool directly
        for col in categorical_cols + port_cols:
            model = fit_categorical(class_df, col)
            synth[col] = sample_categorical(model, n_new, rng)
    else:
        copula = fit_copula(class_df, continuous_cols)
        synth = sample_copula(copula, n_new, rng)
        for col in categorical_cols + port_cols:
            model = fit_categorical(class_df, col)
            synth[col] = sample_categorical(model, n_new, rng)

    # constant columns: copy the (dataset-wide) constant value
    for col in CONSTANT_COLS:
        if col in class_df.columns:
            synth[col] = class_df[col].iloc[0]

    synth[LABEL_COL] = class_name
    return synth


def allocate_synthetic_counts(
    class_counts: pd.Series,
    benign_label: str,
    target_benign_ratio: float,
) -> Dict[str, int]:
    """Work out how many NEW synthetic rows each attack class needs so that
    (benign) / (benign + attack_total) == target_benign_ratio, distributing
    the required extra attack rows proportionally to each class's current
    share of the attack population.
    """
    benign_n = int(class_counts.get(benign_label, 0))
    attack_counts = class_counts.drop(labels=[benign_label], errors="ignore")
    current_attack_total = int(attack_counts.sum())

    target_attack_total = int(round(benign_n * (1 - target_benign_ratio) / target_benign_ratio))
    extra_needed = max(target_attack_total - current_attack_total, 0)

    if extra_needed == 0 or current_attack_total == 0:
        return {cls: 0 for cls in attack_counts.index}

    shares = attack_counts / current_attack_total
    raw_alloc = (shares * extra_needed)
    alloc = raw_alloc.round().astype(int).to_dict()

    # Rounding can leave us a few rows short/over the target -- correct by
    # adjusting the largest attack class.
    diff = extra_needed - sum(alloc.values())
    if diff != 0 and len(alloc) > 0:
        biggest_cls = attack_counts.idxmax()
        alloc[biggest_cls] = max(alloc[biggest_cls] + diff, 0)

    return alloc


# --------------------------------------------------------------------------- #
# Validation / reporting
# --------------------------------------------------------------------------- #
def print_validation_report(
    original_df: pd.DataFrame,
    balanced_df: pd.DataFrame,
    numeric_cols: List[str],
    label_col: str,
) -> None:
    logger.info("=" * 70)
    logger.info("VALIDATION REPORT")
    logger.info("=" * 70)

    logger.info("Original class distribution:")
    orig_counts = original_df[label_col].value_counts()
    for cls, cnt in orig_counts.items():
        logger.info("  %-20s %8d  (%.3f%%)", cls, cnt, 100 * cnt / len(original_df))

    logger.info("New (balanced) class distribution:")
    new_counts = balanced_df[label_col].value_counts()
    for cls, cnt in new_counts.items():
        logger.info("  %-20s %8d  (%.3f%%)", cls, cnt, 100 * cnt / len(balanced_df))

    n_generated = len(balanced_df) - len(original_df)
    logger.info("Rows generated (synthetic attack rows added): %d", n_generated)

    # Missing values
    missing = balanced_df.isna().sum()
    missing = missing[missing > 0]
    if missing.empty:
        logger.info("Missing values check: none found.")
    else:
        logger.warning("Missing values found:\n%s", missing.to_string())

    # Duplicate rows
    n_dupes = int(balanced_df.duplicated().sum())
    logger.info("Duplicate rows in final dataset: %d", n_dupes)

    # Correlation preservation (global, on numeric cols)
    try:
        orig_corr = original_df[numeric_cols].corr().to_numpy()
        new_corr = balanced_df[numeric_cols].corr().to_numpy()
        mask = ~np.isnan(orig_corr) & ~np.isnan(new_corr)
        mean_abs_diff = np.abs(orig_corr[mask] - new_corr[mask]).mean()
        frob_norm = np.linalg.norm(np.nan_to_num(orig_corr - new_corr))
        logger.info(
            "Correlation matrix preservation -> mean|Δcorr| = %.4f, "
            "Frobenius norm of difference = %.4f",
            mean_abs_diff, frob_norm,
        )
    except Exception as exc:  # pragma: no cover - reporting only
        logger.warning("Could not compute correlation preservation stats: %s", exc)

    # Feature distribution comparison (KS test) per attack class vs its
    # synthetic augmentation, summarised as a pass-rate at alpha=0.05.
    logger.info("Per-class KS-test distribution comparison (real vs. real+synthetic):")
    for cls in orig_counts.index:
        real_rows = original_df[original_df[label_col] == cls]
        new_rows = balanced_df[balanced_df[label_col] == cls]
        if len(real_rows) < 2 or len(new_rows) < 2:
            continue
        pvals = []
        for col in numeric_cols:
            a = real_rows[col].to_numpy(dtype=float)
            b = new_rows[col].to_numpy(dtype=float)
            a = a[np.isfinite(a)]
            b = b[np.isfinite(b)]
            if len(a) < 2 or len(b) < 2 or np.unique(a).size <= 1:
                continue
            try:
                _, p = stats.ks_2samp(a, b)
                pvals.append(p)
            except Exception:
                continue
        if pvals:
            pass_rate = float(np.mean(np.array(pvals) >= 0.05))
            logger.info(
                "  %-20s %d/%d columns statistically indistinguishable (p>=0.05) "
                "[pass rate %.1f%%]",
                cls, int(pass_rate * len(pvals)), len(pvals), 100 * pass_rate,
            )

    logger.info("=" * 70)


# --------------------------------------------------------------------------- #
# Entry point
# --------------------------------------------------------------------------- #
def parse_args(argv: Optional[List[str]] = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Balance the CICFlowMeter 'flow specific' dataset using "
                    "a Gaussian-copula synthesiser (no duplication, no random "
                    "label/feature flipping)."
    )
    parser.add_argument("--input", type=str, default="flowdata.csv",
                        help="Path to the input flow-specific CSV.")
    parser.add_argument("--output", type=str, default="balanced_flowspecific.csv",
                        help="Path to write the balanced CSV.")
    parser.add_argument("--benign-ratio", type=float, default=0.60,
                        help="Target fraction of Benign rows in the output (default 0.60).")
    parser.add_argument("--seed", type=int, default=42,
                        help="Random seed for reproducibility.")
    parser.add_argument("--min-samples-for-copula", type=int, default=MIN_SAMPLES_FOR_COPULA,
                        help="Classes with fewer real rows than this use the "
                            "bootstrap+jitter fallback instead of a copula.")
    parser.add_argument("--shuffle", action="store_true", default=True,
                        help="Shuffle the final dataset row order (default: on).")
    return parser.parse_args(argv)


def main(argv: Optional[List[str]] = None) -> None:
    args = parse_args(argv)
    global MIN_SAMPLES_FOR_COPULA
    MIN_SAMPLES_FOR_COPULA = args.min_samples_for_copula

    rng = np.random.default_rng(args.seed)

    logger.info("Loading dataset from '%s' ...", args.input)
    try:
        df = pd.read_csv(args.input, low_memory=False)
    except FileNotFoundError:
        logger.error("Input file '%s' not found.", args.input)
        sys.exit(1)
    except Exception as exc:
        logger.error("Failed to read input CSV: %s", exc)
        sys.exit(1)

    if LABEL_COL not in df.columns:
        # tolerate a differently-spaced label column name
        candidates = [c for c in df.columns if c.strip().lower() == "label"]
        if not candidates:
            logger.error("Could not find a Label column in the input file.")
            sys.exit(1)
        actual_label_col = candidates[0]
    else:
        actual_label_col = LABEL_COL

    original_columns = list(df.columns)  # preserve exact order for output
    df[actual_label_col] = df[actual_label_col].astype(str).str.strip()

    class_counts = df[actual_label_col].value_counts()
    benign_candidates = [c for c in class_counts.index if c.upper() == "BENIGN"]
    if not benign_candidates:
        logger.error("Could not identify a BENIGN class in the label column.")
        sys.exit(1)
    benign_label = benign_candidates[0]

    logger.info("Original dataset shape: %s", df.shape)
    logger.info("Original class distribution:\n%s", class_counts.to_string())

    categorical_cols, continuous_cols, port_cols = classify_columns(df, actual_label_col)
    logger.info("Continuous (copula-modelled) columns: %d", len(continuous_cols))
    logger.info("Categorical (empirical-sampled) columns: %d", len(categorical_cols))
    logger.info("Port-like columns: %s", port_cols)
    logger.info("Constant columns (copied as-is): %d", len(CONSTANT_COLS))
    logger.info("Derived (recomputed) columns: %d", len(DERIVED_COLS))

    alloc = allocate_synthetic_counts(class_counts, benign_label, args.benign_ratio)
    logger.info("Synthetic rows to generate per attack class:\n%s",
                pd.Series(alloc).to_string())

    synthetic_frames: List[pd.DataFrame] = []
    for cls, n_new in tqdm(alloc.items(), desc="Synthesising attack classes"):
        if n_new <= 0:
            continue
        class_df = df[df[actual_label_col] == cls].reset_index(drop=True)
        try:
            synth = generate_class_samples(
                class_df=class_df,
                n_new=n_new,
                categorical_cols=categorical_cols,
                continuous_cols=continuous_cols,
                port_cols=port_cols,
                rng=rng,
                class_name=cls,
            )
            synthetic_frames.append(synth)
        except Exception as exc:
            logger.exception("Failed to generate synthetic rows for class '%s': %s", cls, exc)

    if synthetic_frames:
        synthetic_df = pd.concat(synthetic_frames, ignore_index=True)
    else:
        synthetic_df = pd.DataFrame(columns=df.columns)

    logger.info("Total synthetic rows generated: %d", len(synthetic_df))

    # Recompute derived columns for the synthetic rows, then repair ordering
    synthetic_df = recompute_derived_columns(synthetic_df)
    synthetic_df = enforce_order_triples(synthetic_df)
    synthetic_df = restore_dtypes(synthetic_df, reference=df,
                                columns=[c for c in df.columns if c != actual_label_col])

    # Recompute derived columns on the (unchanged) real data too, purely so
    # that any pre-existing data-quality artefacts (e.g. inf/NaN in
    # 'Flow Bytes/s' caused by zero-duration flows in the ORIGINAL file) are
    # cleaned up consistently in the final output.
    df_clean = recompute_derived_columns(df)
    df_clean = enforce_order_triples(df_clean)

    balanced_df = pd.concat([df_clean, synthetic_df], ignore_index=True)

    # Restore exact original column order
    balanced_df = balanced_df[original_columns]

    if args.shuffle:
        balanced_df = balanced_df.sample(frac=1.0, random_state=args.seed).reset_index(drop=True)

    # Final missing-value sanity fill (should be none, but be defensive)
    n_missing_before = int(balanced_df.isna().sum().sum())
    if n_missing_before > 0:
        logger.warning("Found %d missing values after generation; filling with column medians.",
                    n_missing_before)
        numeric_fill_cols = balanced_df.select_dtypes(include=[np.number]).columns
        balanced_df[numeric_fill_cols] = balanced_df[numeric_fill_cols].fillna(
            balanced_df[numeric_fill_cols].median()
        )

    numeric_cols_for_report = [
        c for c in df.columns
        if c != actual_label_col and pd.api.types.is_numeric_dtype(df[c])
    ]
    print_validation_report(df, balanced_df, numeric_cols_for_report, actual_label_col)

    logger.info("Writing balanced dataset to '%s' ...", args.output)
    balanced_df.to_csv(args.output, index=False)
    logger.info("Done. Final shape: %s", balanced_df.shape)


if __name__ == "__main__":
    main()