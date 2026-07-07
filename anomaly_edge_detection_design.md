# Anomaly Edge Detection — Design Document

**Version:** 0.2 (Draft — simplified)
**Owner:** _TBD_
**Status:** For review
**Scope:** Edge-optimized C framework for anomaly detection over network flow data and
general time-series data.

---

## 1. Purpose & Background

Edge devices (gateways, IoT sensors, small network appliances) need to flag anomalous
network behavior — DoS/DDoS floods, C&C beaconing, port scans, protocol drift — without
shipping raw traffic to a backend. This means the detection logic must run under tight
CPU, memory, and disk budgets, with **no external library dependencies** and a **pure C**
implementation.

This revision simplifies the module layout, adds an explicit **80/20 train/test split**
requirement, and adds a **threshold-sweep evaluation harness** that produces one CSV row
per (algorithm, threshold) combination — matching the target report format in §8.

---

## 2. Goals & Non-Goals

### 2.1 Goals
- Implement **exactly five** algorithms, no more, no less:
  1. Euclidean Distance (centroid-based)
  2. Manhattan Distance (centroid-based)
  3. Mahalanobis Distance (covariance-aware centroid-based)
  4. Streaming Isolation Forest
  5. Holt-Winters (forecast-deviation based)
- **One unified implementation per algorithm** that works on either dataset — no
  per-dataset algorithm variants. Dataset differences are resolved once, upstream,
  into a common feature vector (§5).
- **Two feature-set variants evaluated, both under a 6 MB per-algorithm memory
  ceiling**: a Basic (8-feature) set and an Extended (12-feature) set that adds
  flag-count-derived features. Both are run and reported side by side (§5.5) so the
  trade-off between discriminative signal and memory cost is visible in the data,
  not assumed.
- **Two Holt-Winters target-signal variants evaluated**: `byte_rate` and `pkt_rate`,
  both run and reported side by side (§7.4) so the better-performing signal is picked
  from results, not assumed.
- **80/20 split**: first 80% of rows (in file order / timestamp order) used to build
  the baseline model (centroid, covariance, forest, HW level/trend/season); last 20%
  used purely for scoring/evaluation. No test-set row is ever used to update the model.
- **Threshold sweep**: each algorithm is evaluated across a fixed range of threshold
  values (config-driven), producing one metrics row per threshold, so precision/recall
  trade-offs are directly visible without re-running the binary.
- Single driver (`main.c`) that runs all five algorithms end-to-end in one pass over
  each dataset.
- Strict pure C, zero third-party library dependency.
- CSV metrics output matching the format in §8.

### 2.2 Non-Goals (unchanged)
- No GPU/SIMD-specific optimization.
- No online/dynamic algorithm hot-swapping at runtime.
- No PCAP ingestion — input is pre-extracted CSV only.
- No Valgrind / peak-heap cross-check step — removed in this revision. `Peak_RAM_KB`
  is now self-reported by the program (§7.3/§8.4), not obtained from an external profiler.

---

## 3. High-Level Architecture (Simplified)

```
┌───────────────────────────────────────────────────────────────────────┐
│                          main() — main.c                              │
├───────────────────────────────────────────────────────────────────────┤
│ 1. Parse CLI args: -d DATAFILE  [-o OUT.csv]                          │
│ 2. csv_load()      -> detect schema (flow | timeseries), parse rows   │
│ 3. vectorize()      -> common float x[N_FEATURES] per row (§5)        │
│ 4. split_dataset()  -> first 80% = train[], last 20% = test[]         │
│ 5. For each feature_set in {Basic8, Extended12} (§5.5):                │
│      re-vectorize train[]/test[] at this N_FEATURES                   │
│      For each of the 5 algorithms (Euclidean, Manhattan, Mahalanobis, │
│      Holt-Winters, Isolation Forest):                                 │
│        a. train_<algo>(train[], n_train)   -> builds baseline model   │
│           (asserts tracked memory < MAX_MODEL_MEMORY_BYTES, §5.5/§8.4)│
│        b. hw_signals = (algo == Holt-Winters) ? {byte_rate, pkt_rate} │
│                                                : {n/a}                 │
│           For each hw_signal in hw_signals:                           │
│             For each threshold in config.<algo>_thresholds[]:         │
│               - reset per-threshold counters (TP/FP/TN/FN, timers)    │
│               - For each row in test[]:                               │
│                   t0 = now()                                          │
│                   score = score_<algo>(x)                             │
│                   y_pred = (score > threshold) ? 1 : 0                │
│                   t1 = now()                                          │
│                   metrics_update(y_pred, y_true, t1-t0)               │
│               - metrics_finalize() -> Accuracy/Precision/Recall/F1    │
│               - write one CSV row (§8)                                │
│        c. free_<algo>(model)                                          │
│ 6. Close CSV report                                                    │
└───────────────────────────────────────────────────────────────────────┘
        │                    │                              │
        ▼                    ▼                              ▼
 ┌─────────────┐     ┌───────────────┐              ┌───────────────┐
 │  config.h   │     │   main.c      │              │  iforest.h/.c │
 │  config.c   │     │ (euclidean,   │              │ (isolation    │
 │             │     │  manhattan,   │              │  forest only) │
 │ thresholds, │     │  mahalanobis, │              │               │
 │ train ratio,│     │  holt-winters │              │               │
 │ tree/window │     │  live here)   │              │               │
 │ sizes, etc. │     └───────────────┘              └───────────────┘
 └─────────────┘
```

**Why Isolation Forest gets its own file and the other four don't:** Euclidean,
Manhattan, Mahalanobis, and Holt-Winters are all small, single-pass, centroid/state
update functions (a few dozen lines each) that share the same `sample_t` input and the
same `train_*`/`score_*`/`free_*` calling convention — keeping them in `main.c` avoids
header-splitting overhead for logic that's genuinely simple. Isolation Forest is the one
algorithm with real internal data structures (tree nodes, recursive build/path-length
walk, reservoir sampling) and its own memory-owning lifecycle, so it is split out into
`iforest.h` / `iforest.c` to keep `main.c` readable.

---

## 4. Directory / Module Layout

```
anomaly-edge/
├── src/
│   ├── main.h                # sample_t, algo result structs, function prototypes
│   ├── main.c                # driver: CLI, csv_load, vectorize, split, train/score
│   │                          #  loops for Euclidean/Manhattan/Mahalanobis/Holt-Winters
│   ├── iforest.h              # isolation-forest structs (tree/node) + prototypes
│   ├── iforest.c              # isolation-forest build, path length, score
│   ├── config.h                # ALL macros: thresholds, ratios, window/tree sizes
│   └── config.c                # threshold-range arrays, default-value resolution
├── test/
│   └── data/                   # small fixture CSVs (flow + timeseries)
├── docs/
│   └── anomaly_edge_detection_design.md   (this file)
└── Makefile
```

Everything under `include/`, `core/`, `algos/`, `util/` from the previous revision is
collapsed into this flat 6-file layout. Struct definitions still live only in headers
(`main.h`, `iforest.h`).

---

## 5. Unified Feature Handling (Both Datasets, One Code Path)

Both datasets are reduced, once, to the **same fixed-size feature vector** so that a
single `train_euclidean()` / `score_euclidean()` (etc.) works regardless of which file
was loaded. This is the key simplification requested: **one implementation per
algorithm**, not one per (algorithm × dataset).

### 5.1 Common vector

```c
#define N_FEATURES 8   /* defined in config.h, see rationale below */

typedef struct {
    float   x[N_FEATURES];
    uint8_t y_true;     /* 0 = benign/normal, 1 = anomalous */
    double  ts;          /* epoch seconds, used by Holt-Winters ordering */
} sample_t;
```

### 5.2 The 8 "best" common features

Chosen because a value for each one is either **directly present** or **cheaply
derivable** from *both* the flow CSV and the timeseries/conn-log CSV — this is what
lets one algorithm implementation handle both formats without branching per feature.

| # | Common feature      | Flow dataset source                              | Timeseries dataset source (derived)                       |
|---|----------------------|---------------------------------------------------|-------------------------------------------------------------|
| 1 | `duration`            | `Flow Duration` (µs → seconds)                    | `duration` (`-` → `0.0`)                                    |
| 2 | `total_pkts`          | `Total Fwd Packets + Total Backward Packets`      | `orig_pkts + resp_pkts`                                     |
| 3 | `total_bytes`         | `Total Length of Fwd Packets + ...Bwd Packets`    | `orig_bytes + resp_bytes` (`-` → 0)                          |
| 4 | `byte_rate`           | `Flow Bytes/s`                                     | `total_bytes / (duration + EPS)`                             |
| 5 | `pkt_rate`            | `Flow Packets/s`                                   | `total_pkts / (duration + EPS)`                              |
| 6 | `iat_mean`            | `Flow IAT Mean`                                    | `duration / (total_pkts + EPS)`  (proxy — conn.log has no per-packet IAT) |
| 7 | `down_up_ratio`       | `Down/Up Ratio` (as given)                         | `resp_bytes / (orig_bytes + EPS)`                             |
| 8 | `dest_port`           | `Destination Port`                                 | `id.resp_p`                                                   |

`vectorize()` in `main.c` is the single seam that knows about the two source schemas;
everything downstream (`train_*`, `score_*`, Isolation Forest) only ever sees
`sample_t.x[0..N_FEATURES-1]`, where `N_FEATURES` is whichever feature-set variant
(§5.5) is active for the current run. This keeps `N_FEATURES` small relative to the
~78 raw flow columns so Mahalanobis's O(n²) covariance stays cheap by construction, and
no per-dataset feature-count branching is needed anywhere else.

### 5.5 Extended feature set (12 features) — evaluated alongside Basic (8)

Rather than assume 8 features are "enough," both a Basic and an Extended feature set
are implemented and swept through the full evaluation in §8, so the report itself shows
whether the extra four features earn their memory cost.

`config.h` selects the active variant at build/run time:

```c
#define FEATURE_SET_BASIC      8
#define FEATURE_SET_EXTENDED   12
```

The four additional features, present natively only on the flow dataset, use a
**neutral default of `0`** on the timeseries dataset (documented per-feature below —
`0` is a defensible "flag not observed" value for every one of these, since the
timeseries schema has no TCP-flag columns at all):

| # | Extended feature   | Flow dataset source        | Timeseries dataset value |
|---|----------------------|------------------------------|-----------------------------|
| 9 | `syn_flag_count`      | `SYN Flag Count`              | `0` (neutral default)        |
|10 | `ack_flag_count`       | `ACK Flag Count`               | `0` (neutral default)        |
|11 | `psh_flag_count`        | `PSH Flag Count`                | `0` (neutral default)        |
|12 | `init_win_bytes_fwd`     | `Init_Win_bytes_forward`         | `0` (neutral default)        |

**Memory budget check (why both variants comfortably clear the 6 MB ceiling):** the
only algorithm whose memory scales with `N_FEATURES` in a way that matters is
Mahalanobis (`O(n²)` covariance matrix) and Isolation Forest (`O(trees × subsample ×
node_size)`, where `node_size` grows by one `float` split-value slot per extra
feature dimension used for splitting). At `N_FEATURES = 12`:
- Mahalanobis covariance: `12 × 12 × sizeof(float)` = 576 bytes — negligible.
- Isolation Forest: `IFOREST_NUM_TREES(10) × (2×IFOREST_SUBSAMPLE_SIZE(256)) nodes ×
  ~32 bytes/node` ≈ 164 KB — still far under budget even with the extra split-feature
  index field extended features require.
- Euclidean/Manhattan centroid and Holt-Winters level/trend/season state grow linearly
  and negligibly (`12 × sizeof(float)` = 48 bytes).

`config.h` defines `MAX_MODEL_MEMORY_BYTES (6 * 1024 * 1024)` and each `train_<algo>`
asserts its final tracked allocation stays under this ceiling before returning the
model — a hard guard rather than a hope, even though the actual usage (well under
1 MB for every algorithm at `N_FEATURES = 12`) leaves wide headroom.

### 5.3 Schema auto-detection

`csv_load()` reads the header row once and decides the schema by checking for a
uniquely-identifying column name:

```c
if (header_has("Destination Port") && header_has("Flow Duration"))
    schema = SCHEMA_FLOW;
else if (header_has("id.orig_h") && header_has("id.resp_h"))
    schema = SCHEMA_TIMESERIES;
else
    schema = SCHEMA_UNKNOWN;   /* fatal error, unsupported input */
```

### 5.4 Label normalization (both schemas → one rule)

```c
/* flow dataset:      "BENIGN" -> 0, anything else -> 1            */
/* timeseries dataset: "Benign" -> 0, "Malicious" -> 1 (case-fold) */
uint8_t y = strcasecmp(label_str, "benign") == 0 ? 0 : 1;
```

---

## 6. Train/Test Split (80/20)

```c
/* config.h */
#define TRAIN_SPLIT_RATIO 0.80f   /* first 80% of rows -> baseline training  */

/* main.c */
n_total = csv_row_count;
n_train = (size_t)(n_total * TRAIN_SPLIT_RATIO);
n_test  = n_total - n_train;

train_set = samples[0 .. n_train-1];
test_set  = samples[n_train .. n_total-1];
```

- Split is **positional** (row order as read from the file), not randomly shuffled —
  keeps the time-ordering intact for Holt-Winters and keeps runs reproducible without a
  PRNG dependency.
- **Split is per-dataset-file, confirmed.** The flow CSV and the timeseries CSV are
  never concatenated or run together in one invocation — each file gets its own
  independent 80/20 split, its own trained models, and its own rows in the CSV report.
  There is no cross-file or globally time-ordered mode; this was a v0.2 open question,
  now settled.
- All five algorithms use exactly the same `train_set` / `test_set` split — no
  algorithm gets a different training window.
- Training never reads `y_true`; the baseline (centroid, covariance, HW level/trend, or
  forest) is built purely from feature vectors, so the split doubles as a fair
  unsupervised-baseline / supervised-evaluation boundary.
- `TRAIN_SPLIT_RATIO` is a macro in `config.h` — changeable without touching logic.

---

## 7. Algorithm Design (unchanged math, simplified placement)

All five share the same lifecycle:

```c
void  *train_<algo>(const sample_t *train_set, size_t n_train, const config_t *cfg);
float  score_<algo>(void *model, const sample_t *s);
void   free_<algo>(void *model);
```

`score_<algo>()` returns a raw distance/anomaly score; the **threshold decision**
(`score > threshold`) happens once, centrally, in the sweep loop in `main.c` — not
inside the algorithm — so the exact same trained model is reused across every threshold
value in the sweep (§8) instead of retraining per threshold.

### 7.1 Euclidean Distance
`train`: computes centroid `mu[N_FEATURES]` over `train_set`.
`score`: `sqrt(sum((x[i]-mu[i])^2))`.

### 7.2 Manhattan Distance
`train`: same centroid as 7.1 (shared helper `compute_centroid()`).
`score`: `sum(|x[i]-mu[i]|)`.

### 7.3 Mahalanobis Distance
`train`: centroid `mu` + covariance `S[N_FEATURES][N_FEATURES]` over `train_set`,
inverted once via hand-rolled Gauss-Jordan (bounded, `N_FEATURES = 8` keeps this cheap).
`score`: `sqrt((x-mu)^T * S^-1 * (x-mu))`.
Singular-matrix guard: fall back to diagonal-variance-only distance if determinant below
`MAHAL_EPS` (config.h), logged once, never crashes.

### 7.4 Holt-Winters
`train`: initializes level `L`, trend `T` (and season array if `HW_SEASON_LEN > 0`)
by running the standard update equations forward over `train_set`'s chosen scalar
signal.
`score`: `|y_t - forecast_t|` where `forecast_t = L_{t-1} + T_{t-1} (+ S_{t-m})`,
continuing to update `L`/`T`/`S` as it walks the test set (forecast-then-update, the
standard HW streaming pattern) — but **never reads `y_true`**, only the signal value.

**Target-signal variant: both `byte_rate` and `pkt_rate` are run, not just one.**
Rather than picking a default up front, `config.h` exposes:

```c
typedef enum { HW_SIGNAL_BYTE_RATE, HW_SIGNAL_PKT_RATE } hw_signal_t;
```

and the driver runs Holt-Winters twice per dataset file — once trained/scored on
`byte_rate`, once on `pkt_rate` — each producing its own tagged rows in the CSV report
(`HW_Signal` column, §8.2). Whichever signal yields the better F1 at its best threshold,
per dataset, is the one the design recommends as the operational default once real
results are in; until then neither is assumed superior.

### 7.5 Streaming Isolation Forest (`iforest.h` / `iforest.c`)
`train`: builds `IFOREST_NUM_TREES` trees (config.h, default 10) from reservoir-sampled
subsets of `train_set` sized `IFOREST_SUBSAMPLE_SIZE` (config.h, default 256), each tree
height-capped at `ceil(log2(subsample_size))`.
`score`: average path length across all trees → normalized anomaly score
`s(x) = 2^(-E(h(x))/c(n))` (closed-form harmonic-number approximation for `c(n)`, no
library call).

---

## 8. Threshold Sweep & CSV Report Format

### 8.1 Threshold ranges (config.h)

```c
/* config.h — one range per algorithm, start/stop/step, all overridable */
static const float EUCLID_THRESHOLDS[]   = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
static const float MANHATTAN_THRESHOLDS[]= {2.0f, 4.0f, 6.0f, 8.0f, 10.0f};
static const float MAHAL_THRESHOLDS[]    = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
static const float HW_THRESHOLDS[]       = {10.0f, 60.0f, 110.0f, 160.0f, 210.0f,
                                             260.0f, 310.0f, 360.0f, 410.0f, 460.0f};
static const float IFOREST_THRESHOLDS[]  = {0.45f, 0.50f, 0.55f, 0.60f, 0.65f, 0.70f};
```

Each array's length and values are config-owned constants (per the "macro for every
hard-coded value" rule) — new thresholds are added by editing `config.c`, never
`main.c`.

### 8.2 Per-threshold metrics captured

For every `(dataset, algorithm, feature-set, [HW signal,] threshold)` combination, one
row is written with:

| Column          | Meaning                                                              |
|------------------|-----------------------------------------------------------------------|
| `Dataset`          | `flow` or `timeseries` — which input file this row came from          |
| `Algorithm`       | Algorithm name string                                                 |
| `Feature_Set`       | `Basic8` or `Extended12` (§5.5) — which feature-vector variant was used |
| `HW_Signal`          | `byte_rate` or `pkt_rate` for Holt-Winters rows; `-` for all other algorithms (§7.4) |
| `Threshold`        | Threshold value used for this row                                     |
| `TP,FP,TN,FN`       | Confusion matrix counts over `test_set`                               |
| `Accuracy`          | `(TP+TN)/(TP+TN+FP+FN)`                                                |
| `Precision`         | `TP/(TP+FP)` (0 if denominator 0)                                      |
| `Recall`             | `TP/(TP+FN)` (0 if denominator 0)                                      |
| `F1_Score`           | `2*P*R/(P+R)` (0 if denominator 0)                                     |
| `Latency_ms`          | Total wall-clock time to score all of `test_set` at this threshold, ms |
| `CPU_us`               | Total CPU time (`getrusage` utime+stime delta), microseconds          |
| `Peak_RAM_KB`           | Self-reported resident model size (`sizeof` of live structures) at scoring time, KB |
| `Disk_IO_Bytes`          | Bytes written if model persistence is enabled (`0` by default — no persistence in v0.2) |

### 8.3 Example output (format target)

```csv
Dataset,Algorithm,Feature_Set,HW_Signal,Threshold,TP,FP,TN,FN,Accuracy,Precision,Recall,F1_Score,Latency_ms,CPU_us,Peak_RAM_KB,Disk_IO_Bytes
flow,Euclidean,Basic8,-,1.00,0,0,440031,252672,0.6352,0.0000,0.0000,0.0000,34.58,34578,164,0
flow,Euclidean,Extended12,-,1.00,0,0,440031,252672,0.6352,0.0000,0.0000,0.0000,36.90,36901,244,0
flow,Manhattan,Basic8,-,2.00,0,0,440031,252672,0.6352,0.0000,0.0000,0.0000,34.90,34898,164,0
flow,Mahalanobis,Basic8,-,1.00,0,0,440031,252672,0.6352,0.0000,0.0000,0.0000,407.10,407101,164,0
flow,Mahalanobis,Extended12,-,1.00,0,0,440031,252672,0.6352,0.0000,0.0000,0.0000,455.20,455203,244,0
flow,Holt-Winters,Basic8,byte_rate,10.00,0,0,440031,252672,0.6352,0.0000,0.0000,0.0000,81.57,81567,164,0
flow,Holt-Winters,Basic8,pkt_rate,10.00,0,0,440031,252672,0.6352,0.0000,0.0000,0.0000,80.90,80904,164,0
flow,Isolation Forest,Basic8,-,0.45,0,0,440031,252672,0.6352,0.0000,0.0000,0.0000,1117.33,1117328,168,0
flow,Isolation Forest,Extended12,-,0.45,0,0,440031,252672,0.6352,0.0000,0.0000,0.0000,1145.02,1145021,192,0
timeseries,Euclidean,Basic8,-,1.00,...
```

`main.c` writes rows grouped by `Dataset` (flow, then timeseries), then by algorithm in
the order Euclidean → Manhattan → Mahalanobis → Holt-Winters → Isolation Forest, then
by `Feature_Set` (Basic8, then Extended12), then — for Holt-Winters only — by
`HW_Signal` (byte_rate, then pkt_rate), and finally threshold-ascending. This keeps
output order fully deterministic and diff-friendly across runs, and keeps every
variant comparison (feature set, HW signal) a contiguous block in the file for easy
spreadsheet pivoting.

### 8.4 Timing/memory measurement rules

- `Latency_ms` / `CPU_us` are measured **once per threshold**, over the full
  `test_set` pass at that threshold — not per-row — since the scoring cost itself does
  not change with threshold (only the compare-and-count step does); this keeps the
  sweep honest about where time is actually spent while still giving one number per row
  as the target format requires.
- `Peak_RAM_KB` reflects the trained model's footprint (centroid/covariance/HW
  state/forest), which is **threshold-independent** — the same value repeats across
  all threshold rows for a given algorithm, matching the pattern in the target example
  (`164` repeats for Euclidean, `8` repeats for Isolation Forest).
- No Valgrind step: `Peak_RAM_KB` comes from `sizeof(model)` plus any heap allocations
  tracked through a simple running counter incremented/decremented in each algorithm's
  own malloc/free calls inside `train_<algo>`/`free_<algo>` — see `config.h`'s
  `MEM_TRACK_ENABLED` macro to toggle this accounting on/off.
- **Memory ceiling enforcement**: every `train_<algo>` call, for either feature-set
  variant, asserts its tracked allocation against `MAX_MODEL_MEMORY_BYTES` (6 MB,
  §5.5) before returning. If a run ever exceeds it, the row is written with an
  `OOM_GUARD_TRIPPED` marker in `Disk_IO_Bytes`'s place rather than silently
  proceeding — though per the §5.5 analysis, no algorithm/feature-set combination is
  expected to come remotely close to this ceiling in practice.

---

## 9. Coding Standards (unchanged)

1. **Function header block** above every non-static and non-trivial static function:
   ```c
   /*
    * function_name()
    *   Brief description about what it does.
    *   Parameters :
    *   Return :
    */
   ```
2. **Macros for every hard-coded value** — thresholds, split ratio, tree/subsample
   sizes, HW smoothing constants, epsilon guards — all in `config.h`, grouped and
   commented.
3. **Struct definitions live in headers** (`main.h`, `iforest.h`) — never in `.c` files.
4. **Parameter resolution rule**: if a tunable is not supplied (CLI/config override) or
   an invalid value is supplied, fall back to the `config.h` macro default; otherwise
   use the supplied value. Implemented once in `config.c`:
   `resolve_param_f(const char *key, float supplied, float macro_default, int is_valid)`.
5. **Comments explain why**, not just what — especially numerical-stability choices
   (Mahalanobis epsilon guard, Welford-style running variance for Holt-Winters
   residuals).
6. **No unused variables/macros** — `-Wall -Wextra -Werror`, build fails on warnings.
7. **Detailed argument docs**: every public function's header block documents each
   parameter's unit, valid range, and behavior on out-of-range input.

---

## 10. CLI Surface

```
anomaly_detector -d DATAFILE [-o report.csv]

  -d   path to input CSV (flow or timeseries schema, auto-detected)
  -o   output CSV path for the threshold-sweep report (default: stdout)
```

No `-a` (algorithm select) or `-f` (feature select) flags in this revision — the binary
always runs all five algorithms, over the same fixed 8-feature vector, across each
algorithm's configured threshold range, in a single invocation. This matches the
simplified, single-binary workflow requested.

---

## 11. Testing Strategy

- **Unit tests** (`test/test_*.c`, `assert()`-based, no framework): schema
  auto-detection on both fixture files, label normalization for both schemas,
  `vectorize()` correctness (spot-check a few known rows by hand), centroid/covariance
  math, Gauss-Jordan inversion correctness, Isolation Forest path-length sanity on a
  synthetic separable dataset.
- **Fixture data** (`test/data/`): small curated subsets of both provided CSVs, enough
  rows to exercise the 80/20 split meaningfully (e.g. ≥50 rows per file).
- **Golden-output regression**: pin an expected CSV sweep output for the fixture set so
  future refactors can't silently change scoring behavior.

---

## 12. Open Questions

1. ~~Is `N_FEATURES = 8` sufficient, or should we bump to ~12?~~ **Resolved:** both
   Basic8 and Extended12 are implemented and run side by side (§5.5); the CSV report's
   `Feature_Set` column lets the better variant be picked from actual results per
   algorithm/dataset, all comfortably within the 6 MB ceiling.
2. ~~Holt-Winters target signal: `byte_rate` vs `pkt_rate`?~~ **Resolved:** both are
   implemented and run side by side (§7.4); the CSV report's `HW_Signal` column lets
   the better one be picked from actual results per dataset.
3. ~~Per-file split vs globally time-ordered?~~ **Resolved:** per-dataset-file, always
   — the two datasets are never merged or run in one invocation (§6).
4. `IFOREST_NUM_TREES = 10` / `IFOREST_SUBSAMPLE_SIZE = 256` remain placeholder
   defaults for now, left as-is pending a target edge hardware profile (RAM ceiling,
   clock speed) to tune realistically. Not blocking — both values already sit well
   under the 6 MB ceiling (§5.5), so they can be revisited later without any
   architectural change.

---

## 13. Summary

This revision collapses the module layout to five files (`main.h/.c`, `iforest.h/.c`,
`config.h/.c`), unifies both datasets into a common feature vector so every algorithm
has exactly one implementation, and enforces an explicit per-dataset-file 80/20
train/test split with no retraining across thresholds. It replaces the single-run
evaluation matrix with a full threshold-sweep CSV report, extended to also sweep two
feature-set variants (Basic8 vs Extended12, both under a hard 6 MB per-model memory
ceiling) and, for Holt-Winters, two target-signal variants (`byte_rate` vs
`pkt_rate`) — so the report's `Feature_Set` and `HW_Signal` columns let the better
configuration be chosen from evidence rather than assumption, while
`IFOREST_NUM_TREES`/`IFOREST_SUBSAMPLE_SIZE` remain placeholder defaults pending a
target hardware profile.
