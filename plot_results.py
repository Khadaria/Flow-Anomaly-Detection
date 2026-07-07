import pandas as pd
import matplotlib.pyplot as plt
import seaborn as sns
import os

# Create plots directory if it doesn't exist
os.makedirs('plots', exist_ok=True)

# Load data
df = pd.read_csv('results.csv')

# Set aesthetic style
sns.set_theme(style="whitegrid")

def plot_metric(metric, title, ylabel, filename):
    plt.figure(figsize=(14, 7))
    # Grouped bar chart by dataset
    ax = sns.barplot(data=df, x='Algorithm', y=metric, hue='Dataset', palette='viridis')
    plt.title(title, fontsize=16)
    plt.ylabel(ylabel, fontsize=12)
    plt.xlabel('Algorithm', fontsize=12)
    plt.xticks(rotation=45, ha='right')
    plt.tight_layout()
    plt.savefig(f'plots/{filename}')
    plt.close()

# Plot F1 Score
plot_metric('F1_Score', 'F1 Score by Algorithm and Dataset', 'F1 Score', 'f1_score.png')

# Plot Latency (Log scale because differences might be huge)
plt.figure(figsize=(14, 7))
ax = sns.barplot(data=df, x='Algorithm', y='Latency_ms', hue='Dataset', palette='mako')
plt.title('Prediction Latency by Algorithm and Dataset (Log Scale)', fontsize=16)
plt.ylabel('Latency (ms)', fontsize=12)
plt.xlabel('Algorithm', fontsize=12)
plt.xticks(rotation=45, ha='right')
ax.set_yscale('log')
plt.tight_layout()
plt.savefig('plots/latency.png')
plt.close()

# Plot CPU usage
plot_metric('CPU_us', 'CPU Usage (us per sample) by Algorithm and Dataset', 'CPU Time (us)', 'cpu_usage.png')

# Plot Peak RAM
plot_metric('Peak_RAM_KB', 'Peak RAM Usage (KB) by Algorithm and Dataset', 'RAM (KB)', 'ram_usage.png')

print("Plots generated successfully in the 'plots/' directory!")
