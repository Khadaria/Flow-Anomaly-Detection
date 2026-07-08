import itertools
import subprocess
import re
import csv
import sys
import os

# Define the hyperparameter search space for each algorithm
ALGO_GRIDS = {
    1: { # Euclidean
        "name": "Euclidean",
        "params": ["Threshold"],
        "grid": [
            [0.5, 1.0, 1.5, 2.0, 2.5, 3.0]
        ]
    },
    2: { # Manhattan
        "name": "Manhattan",
        "params": ["Threshold"],
        "grid": [
            [1.0, 2.0, 3.0, 4.0, 5.0, 6.0]
        ]
    },
    3: { # Mahalanobis
        "name": "Mahalanobis",
        "params": ["Threshold", "Epsilon"],
        "grid": [
            [0.5, 1.0, 1.5, 2.0, 2.5],
            [1e-5, 1e-6, 1e-7]
        ]
    },
    4: { # Holt-Winters
        "name": "Holt-Winters",
        "params": ["Threshold", "Alpha", "Beta", "Signal"],
        "grid": [
            [0.1, 0.3, 0.5, 0.7, 0.9],
            [0.1, 0.2, 0.3],
            [0.05, 0.1, 0.2],
            [0, 1]
        ]
    },
    5: { # Isolation Forest
        "name": "Isolation Forest",
        "params": ["Threshold", "Number of Trees", "Subsample Size"],
        "grid": [
            [0.4, 0.5, 0.6, 0.7],
            [50, 100, 150],
            [128, 256, 512]
        ]
    },
    6: { # COPOD
        "name": "COPOD",
        "params": ["Max Rows", "Percentile"],
        "grid": [
            [10000, 50000, 100000],
            [90, 95, 99]
        ]
    },
    7: { # RRCF
        "name": "RRCF",
        "params": ["Number of Trees", "Threshold", "Anomaly Window"],
        "grid": [
            [25, 50, 100],
            [5.0, 10.0, 15.0],
            [2, 5, 10]
        ]
    },
    8: { # Page-Hinkley
        "name": "Page-Hinkley",
        "params": ["Min Instances", "Threshold", "Alpha", "Delta"],
        "grid": [
            [10, 30, 50],
            [25.0, 50.0, 75.0],
            [0.9, 0.99, 0.999],
            [0.001, 0.005, 0.01]
        ]
    },
    9: { # Bloom Filter
        "name": "Bloom Filter",
        "params": [],
        "grid": []
    },
    10: { # ADWIN
        "name": "ADWIN",
        "params": ["Delta", "Threshold"],
        "grid": [
            [0.001, 0.002, 0.005],
            [0.5, 1.0, 1.5]
        ]
    },
    11: { # CUSUM
        "name": "CUSUM",
        "params": ["Threshold", "Drift"],
        "grid": [
            [2.0, 5.0, 8.0],
            [0.01, 0.05, 0.1]
        ]
    },
    12: { # K-Means
        "name": "K-Means",
        "params": ["K", "Warmup Rows", "Threshold"],
        "grid": [
            [2, 3, 4],
            [100, 200, 500],
            [1.0, 1.5, 2.0]
        ]
    },
    13: { # Reservoir Sampling
        "name": "Reservoir Sampling",
        "params": ["Reservoir Size", "Threshold"],
        "grid": [
            [50, 100, 200],
            [0.5, 1.0, 1.5]
        ]
    },
    14: { # Count-Min Sketch
        "name": "Count-Min Sketch",
        "params": ["Width", "Depth", "Threshold"],
        "grid": [
            [1000, 2000, 5000],
            [3, 5, 7],
            [0.01, 0.02, 0.05]
        ]
    },
    15: { # EWMA
        "name": "EWMA",
        "params": ["Alpha", "Z-score Threshold"],
        "grid": [
            [0.01, 0.05, 0.1],
            [1.0, 1.5, 2.0]
        ]
    }
}

DATASETS = {
    1: "Flow",
    2: "TimeSeries"
}

EXE_PATH = os.path.join(".", "main.exe")

def run_experiment(algo_id, dataset_id, params):
    input_lines = [str(algo_id), str(dataset_id)] + [str(p) for p in params] + [""]
    input_str = "\n".join(input_lines) + "\n"
    
    try:
        process = subprocess.Popen([EXE_PATH], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        stdout, stderr = process.communicate(input=input_str)
        
        f1_score = -1.0
        for line in stdout.split('\n'):
            match = re.search(r"^F1 Score\s+([\d\.]+)", line.strip())
            if match:
                f1_score = float(match.group(1))
                break
                
        return f1_score
    except Exception as e:
        print(f"Error running experiment: {e}")
        return -1.0

def main():
    if not os.path.exists(EXE_PATH):
        print(f"Error: {EXE_PATH} not found. Make sure you compile the code first.")
        sys.exit(1)
        
    best_results = []
    
    for algo_id, config in ALGO_GRIDS.items():
        algo_name = config["name"]
        param_names = config["params"]
        grid = config["grid"]
        
        if not grid:
            combinations = [()]
        else:
            combinations = list(itertools.product(*grid))
            
        for dataset_id, dataset_name in DATASETS.items():
            print(f"Searching {algo_name} on {dataset_name} dataset... ({len(combinations)} combinations)")
            
            best_f1 = -1.0
            best_params = None
            
            for combo in combinations:
                f1 = run_experiment(algo_id, dataset_id, combo)
                if f1 > best_f1:
                    best_f1 = f1
                    best_params = combo
                    
            print(f"  Best F1: {best_f1:.4f} with params: {best_params}")
            
            result_entry = {
                "Algorithm": algo_name,
                "Dataset": dataset_name,
                "Best_F1_Score": best_f1,
                "Best_Hyperparams": " | ".join(f"{name}={val}" for name, val in zip(param_names, best_params)) if best_params else "None"
            }
            best_results.append(result_entry)
            
    # Save results to CSV
    output_file = "best_hyperparams.csv"
    with open(output_file, "w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=["Algorithm", "Dataset", "Best_F1_Score", "Best_Hyperparams"])
        writer.writeheader()
        writer.writerows(best_results)
        
    print(f"\nGrid search complete. Results saved to {output_file}.")

if __name__ == "__main__":
    main()
