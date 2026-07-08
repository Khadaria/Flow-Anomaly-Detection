# Flow Anomaly Detection Dashboard - GUI Demo Script

## 1. Introduction (0:00 - 0:30)
**Action:** Launch the GUI and leave it on the default Dark Theme.
**Talking Points:**
* "Welcome to the Flow Anomaly Detection Dashboard."
* "This desktop application is designed to provide a seamless, interactive way to evaluate and compare our anomaly detection algorithms."
* "The interface is divided into easy-to-navigate sections: Configuration on the sides, Execution monitoring on the bottom left, and Data/Visualizations in the center."

## 2. Configuration & Setup (0:30 - 1:30)
**Action:** Point out the **Dataset Panel** and **Algorithm Panel** on the left sidebar.
**Talking Points:**
* "On the left, we configure our experiment. First, we select the dataset we want to analyze (e.g., the Flow or Time-Series dataset)."
* *Click to select a dataset.*
* "Next, we select which algorithms we want to benchmark. We have 15 different algorithms integrated."
* *Select a few distinct algorithms, such as Isolation Forest, K-Means, and EWMA.*

**Action:** Direct attention to the **Hyperparameter Panel** on the right sidebar.
**Talking Points:**
* "On the right side, we have the Hyperparameter Panel."
* "This panel dynamically updates based on our selected dataset and algorithms, allowing us to quickly fine-tune model parameters without touching any code."

## 3. Running the Experiment (1:30 - 2:00)
**Action:** Click the green **Run** button (or press F5) in the Toolbar.
**Talking Points:**
* "Let's run the experiment."
* *Point to the Execution Panel at the bottom left.* "Down here, we have the execution console where we can monitor progress and view real-time logs from the backend."
* *Point to the Status Bar at the bottom.* "The status bar also tracks the current state, showing us exactly how many algorithms and datasets are actively being processed."

## 4. Analyzing Results & Visualizations (2:00 - 3:30)
**Action:** Wait for the run to finish (Toast notification will appear). Point to the **Results Panel** (top center).
**Talking Points:**
* "Once the experiment finishes, the raw metrics instantly populate in our central Results table."
* "This gives us a granular look at True/False Positives, Accuracy, F1 Scores, Latency, and Peak RAM usage across the board."

**Action:** Scroll through the **Graphs Panel** (bottom center).
**Talking Points:**
* "Below the table, the Dashboard automatically generates beautiful visualizations."
* "These dynamic plots make it incredibly easy to compare execution time, precision vs. recall, and system resource usage between our selected models at a glance."

## 5. Exporting & QoL Features (3:30 - 4:15)
**Action:** Click the **Theme Toggle** button in the top Toolbar (Sun/Moon icon).
**Talking Points:**
* "The application also includes some neat quality-of-life features, like a fully integrated Light and Dark mode."

**Action:** Open the **File** or **Toolbar** icons for exporting.
**Talking Points:**
* "When we're done analyzing, we can quickly save our configuration for later, export the tabular results to a CSV, or export all these generated plots directly to PNGs for reports."

## 6. Conclusion (4:15 - 4:30)
**Action:** Close menus and show the full dashboard again.
**Talking Points:**
* "Overall, this GUI provides a comprehensive, user-friendly frontend to our high-performance anomaly detection framework. Thank you for watching."
