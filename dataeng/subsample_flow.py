import argparse
import logging
import sys
import pandas as pd

logging.basicConfig(level=logging.INFO, format="%(asctime)s | %(levelname)-8s | %(message)s", datefmt="%H:%M:%S")
logger = logging.getLogger("subsample")

def main():
    parser = argparse.ArgumentParser(description="Subsample a dataset while preserving class distribution.")
    parser.add_argument("--input", default="balanced_flowspecific.csv", help="Input CSV file")
    parser.add_argument("--output", default="balanced_flowspecific_20k.csv", help="Output CSV file")
    parser.add_argument("--rows", type=int, default=20000, help="Target number of rows")
    parser.add_argument("--seed", type=int, default=42, help="Random seed")
    args = parser.parse_args()

    logger.info(f"Reading '{args.input}' ...")
    try:
        df = pd.read_csv(args.input, low_memory=False)
    except Exception as e:
        logger.error(f"Failed to read {args.input}: {e}")
        sys.exit(1)

    # Find the label column (case and space insensitive)
    label_candidates = [c for c in df.columns if c.strip().lower() == "label"]
    if not label_candidates:
        logger.error("Could not find a Label column.")
        sys.exit(1)
    
    label_col = label_candidates[0]
    
    counts = df[label_col].value_counts()
    total_rows = len(df)
    
    logger.info(f"Original dataset shape: {df.shape}")
    logger.info("Original class distribution:")
    for k, v in counts.items():
        logger.info(f"  {k}: {v} ({v / total_rows * 100:.2f}%)")

    # Calculate proportions
    proportions = counts / total_rows
    sample_sizes = (proportions * args.rows).round().astype(int)
    
    # Adjust rounding error if it doesn't sum exactly to the requested number of rows
    diff = args.rows - sample_sizes.sum()
    if diff != 0:
        largest = sample_sizes.idxmax()
        sample_sizes[largest] += diff
    
    logger.info(f"\nTarget distribution for {args.rows} sampled rows:")
    for k, v in sample_sizes.items():
        logger.info(f"  {k}: {v} ({v / args.rows * 100:.2f}%)")

    sampled_dfs = []
    for cls, n_sample in sample_sizes.items():
        cls_df = df[df[label_col] == cls]
        # If we need more samples than what exists for this class, take what exists
        n_sample = min(n_sample, len(cls_df))
        sampled_dfs.append(cls_df.sample(n=n_sample, random_state=args.seed))
    
    # Concat and shuffle the resulting dataframe
    final_df = pd.concat(sampled_dfs).sample(frac=1.0, random_state=args.seed).reset_index(drop=True)
    
    logger.info(f"\nWriting {len(final_df)} rows to '{args.output}' ...")
    final_df.to_csv(args.output, index=False)
    logger.info("Done.")

if __name__ == "__main__":
    main()
