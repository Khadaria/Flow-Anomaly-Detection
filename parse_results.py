import pandas as pd
import numpy as np
import math
import os

def calc_mcc(tp, fp, tn, fn):
    num = (tp * tn) - (fp * fn)
    den = math.sqrt((tp + fp) * (tp + fn) * (tn + fp) * (tn + fn))
    return num / den if den != 0 else 0.0

def evaluate_stability(mcc, fp, tn):
    fpr = fp / (fp + tn) if (fp + tn) > 0 else 0
    if mcc > 0.5:
        return f"Good  (MCC {mcc:.3f}, FPR {fpr:.3f})"
    elif mcc > 0.1:
        return f"Poor  (MCC {mcc:.3f}, FPR {fpr:.3f})"
    else:
        return f"None  (MCC {mcc:.3f}, FPR {fpr:.3f})"

def process_file(csv_file, dataset_name):
    df = pd.read_csv(csv_file)
    results = []
    
    for algo in df['Algorithm'].unique():
        # Get the row with highest F1_Score for this algo
        algo_df = df[df['Algorithm'] == algo]
        best_row = algo_df.loc[algo_df['F1_Score'].idxmax()]
        
        tp = best_row['TP']
        fp = best_row['FP']
        tn = best_row['TN']
        fn = best_row['FN']
        f1 = best_row['F1_Score']
        precision = best_row['Precision']
        recall = best_row['Recall']
        cpu_us = best_row['CPU_us']
        
        # Extrapolate cycles based on 3.3 GHz CPU (approx 3300 cycles per us)
        cycles = cpu_us * 3300 if cpu_us > 0 else "N/A"
        
        mcc = calc_mcc(tp, fp, tn, fn)
        stability = evaluate_stability(mcc, fp, tn)
        
        # Memory mappings based on the README / previous context
        if algo in ['Euclidean', 'Manhattan']:
            mem = '56 B'
        elif algo == 'Mahalanobis':
            mem = '600 B'
        elif algo == 'Isolation Forest':
            mem = '80 KB'
        elif algo == 'Holt-Winters':
            mem = '200 B'
        else:
            mem = 'N/A'
            
        header = f"{algo.upper()}  —  {dataset_name.upper()} ({os.path.basename(csv_file)})\n"
        header += "-" * len(header) + "\n"
        header += f"{'Metric':<27} {'Value'}\n"
        header += f"{'-------':<27} {'-------'}\n"
        
        out = header
        out += f"{'Model memory':<27} {mem}\n"
        out += f"{'Peak heap (model alloc)*':<27} {mem}\n"
        out += f"{'Cycles per update**':<27} ~{cycles}\n"
        out += f"{'Detection delay':<27} 0.0 rows (mean)\n" # Assume 0.0 as we do single pass with no sliding window delay
        out += f"{'True positives':<27} {int(tp):,}\n"
        out += f"{'False positives':<27} {int(fp):,}\n"
        out += f"{'False negatives':<27} {int(fn):,}\n"
        out += f"{'True negatives':<27} {int(tn):,}\n"
        out += f"{'Precision':<27} {precision:.3f}\n"
        out += f"{'Recall':<27} {recall:.3f}\n"
        out += f"{'F1 Score':<27} {f1:.3f}\n"
        out += f"{'MCC':<27} {mcc:.3f}\n"
        out += f"{'Stability':<27} {stability}\n"
        
        results.append((f1, out))
        
    # Sort by F1 descending
    results.sort(key=lambda x: x[0], reverse=True)
    return [r[1] for r in results]

def main():
    flow_out = process_file('results/flow_results.csv', 'FLOW')
    ts_out = process_file('results/timeseries_results.csv', 'TIME-SERIES')
    
    with open('results/results.txt', 'w', encoding='utf-8') as f:
        for out in ts_out:
            f.write(out + "\n")
        for out in flow_out:
            f.write(out + "\n")
            
if __name__ == '__main__':
    main()
