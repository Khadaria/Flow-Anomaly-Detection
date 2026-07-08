import optuna
import subprocess
import re
import csv
import sys
import os

optuna.logging.set_verbosity(optuna.logging.WARNING)

DATASETS = {
    1: "Flow",
    2: "TimeSeries"
}

EXE_PATH = os.path.join(".", "main.exe")

def load_optuna_baselines():
    baselines = {}
    if os.path.exists("optuna_best_hyperparams.csv"):
        with open("optuna_best_hyperparams.csv", "r") as f:
            reader = csv.DictReader(f)
            for row in reader:
                algo = row["Algorithm"]
                ds = 1 if row["Dataset"] == "Flow" else 2
                hyper_str = row["Best_Hyperparams"]
                
                params = {}
                if hyper_str and hyper_str != "None":
                    pairs = hyper_str.split(" | ")
                    for pair in pairs:
                        k, v = pair.split("=")
                        try:
                            if "." in v or "e" in v.lower():
                                params[k] = float(v)
                            else:
                                params[k] = int(v)
                        except ValueError:
                            params[k] = v
                baselines[(algo, ds)] = params
    return baselines

def run_experiment(algo_id, dataset_id, params):
    input_lines = [str(algo_id), str(dataset_id)] + [str(p) for p in params] + [""]
    input_str = "\n".join(input_lines) + "\n"
    
    try:
        process = subprocess.Popen(
            [EXE_PATH], 
            stdin=subprocess.PIPE, 
            stdout=subprocess.PIPE, 
            stderr=subprocess.PIPE, 
            text=True
        )
        stdout, stderr = process.communicate(input=input_str)
        
        f1_score = -1.0
        for line in stdout.split('\n'):
            match = re.search(r"^F1 Score\s+([\d\.]+)", line.strip())
            if match:
                f1_score = float(match.group(1))
                break
                
        return f1_score
    except Exception as e:
        return -1.0

def objective(trial, algo_id, dataset_id):
    params = []
    
    if algo_id == 1: # Euclidean
        params.append(trial.suggest_float("Threshold", 1e-3, 1e8, log=True))
    elif algo_id == 2: # Manhattan
        params.append(trial.suggest_float("Threshold", 1e-3, 1e8, log=True))
    elif algo_id == 3: # Mahalanobis
        params.append(trial.suggest_float("Threshold", 1e-3, 1e5, log=True))
        params.append(trial.suggest_float("Epsilon", 1e-8, 1e-2, log=True))
    elif algo_id == 4: # Holt-Winters
        params.append(trial.suggest_float("Threshold", 1e-3, 1e8, log=True))
        params.append(trial.suggest_float("Alpha", 0.001, 1.0))
        params.append(trial.suggest_float("Beta", 0.001, 1.0))
        params.append(trial.suggest_categorical("Signal", [0, 1]))
    elif algo_id == 5: # Isolation Forest
        params.append(trial.suggest_float("Threshold", 0.01, 1.0))
        params.append(trial.suggest_int("Num Trees", 10, 300))
        params.append(trial.suggest_int("Subsample Size", 64, 1024))
    elif algo_id == 6: # COPOD
        params.append(trial.suggest_int("Max Rows", 1000, 1000000, log=True))
        params.append(trial.suggest_int("Percentile", 80, 99))
    elif algo_id == 7: # RRCF
        params.append(trial.suggest_int("Num Trees", 10, 200))
        params.append(trial.suggest_float("Threshold", 1e-3, 1e8, log=True))
        params.append(trial.suggest_int("Anomaly Window", 1, 20))
    elif algo_id == 8: # Page-Hinkley
        params.append(trial.suggest_int("Min Instances", 10, 100))
        params.append(trial.suggest_float("Threshold", 1e-3, 1e8, log=True))
        params.append(trial.suggest_float("Alpha", 0.9, 0.9999))
        params.append(trial.suggest_float("Delta", 0.0001, 0.1, log=True))
    elif algo_id == 9: # Bloom Filter
        pass
    elif algo_id == 10: # ADWIN
        params.append(trial.suggest_float("Delta", 1e-5, 0.1, log=True))
        params.append(trial.suggest_float("Threshold", 1e-3, 1e8, log=True))
    elif algo_id == 11: # CUSUM
        params.append(trial.suggest_float("Threshold", 1e-3, 1e8, log=True))
        params.append(trial.suggest_float("Drift", 0.001, 1.0, log=True))
    elif algo_id == 12: # K-Means
        params.append(trial.suggest_int("K", 2, 10))
        params.append(trial.suggest_int("Warmup Rows", 50, 1000))
        params.append(trial.suggest_float("Threshold", 1e-3, 1e8, log=True))
    elif algo_id == 13: # Reservoir Sampling
        params.append(trial.suggest_int("Reservoir Size", 10, 1000))
        params.append(trial.suggest_float("Threshold", 1e-3, 1e8, log=True))
    elif algo_id == 14: # Count-Min Sketch
        params.append(trial.suggest_int("Width", 500, 10000))
        params.append(trial.suggest_int("Depth", 2, 10))
        params.append(trial.suggest_float("Threshold", 0.001, 0.5, log=True))
    elif algo_id == 15: # EWMA
        params.append(trial.suggest_float("Alpha", 0.001, 0.5, log=True))
        params.append(trial.suggest_float("Z-score Threshold", 0.1, 1e8, log=True))
        
    return run_experiment(algo_id, dataset_id, params)

def main():
    if not os.path.exists(EXE_PATH):
        print(f"Error: {EXE_PATH} not found.")
        sys.exit(1)
        
    baselines = load_optuna_baselines()
    best_results = []
    
    algo_names = {
        1: "Euclidean", 2: "Manhattan", 3: "Mahalanobis", 4: "Holt-Winters",
        5: "Isolation Forest", 6: "COPOD", 7: "RRCF", 8: "Page-Hinkley",
        9: "Bloom Filter", 10: "ADWIN", 11: "CUSUM", 12: "K-Means",
        13: "Reservoir Sampling", 14: "Count-Min Sketch", 15: "EWMA"
    }

    n_trials = 250

    for algo_id, algo_name in algo_names.items():
        for dataset_id, dataset_name in DATASETS.items():
            print(f"Optimizing {algo_name} on {dataset_name} dataset... (Trials: {n_trials})")
            
            if algo_id == 9:
                f1 = run_experiment(algo_id, dataset_id, [])
                best_results.append({
                    "Algorithm": algo_name,
                    "Dataset": dataset_name,
                    "Best_F1_Score": f1,
                    "Best_Hyperparams": "None"
                })
                print(f"  Best F1: {f1:.4f}")
                continue
                
            study = optuna.create_study(direction="maximize")
            seed_params = baselines.get((algo_name, dataset_id), {})
            if seed_params:
                try:
                    study.enqueue_trial(seed_params)
                except Exception as e:
                    print(f"Error enqueueing trial: {e}")
            
            # Using n_jobs for parallel execution
            study.optimize(lambda trial: objective(trial, algo_id, dataset_id), n_trials=n_trials, n_jobs=4)
            
            best_f1 = study.best_value
            best_params = study.best_params
            
            print(f"  Best F1: {best_f1:.4f} with params: {best_params}")
            
            param_str = " | ".join(f"{k}={v}" for k, v in best_params.items())
            
            best_results.append({
                "Algorithm": algo_name,
                "Dataset": dataset_name,
                "Best_F1_Score": best_f1,
                "Best_Hyperparams": param_str
            })
            
    output_file = "optuna_best_hyperparams.csv"
    with open(output_file, "w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=["Algorithm", "Dataset", "Best_F1_Score", "Best_Hyperparams"])
        writer.writeheader()
        writer.writerows(best_results)
        
    print(f"\nOptimization complete. Results saved to {output_file}.")

if __name__ == "__main__":
    main()
