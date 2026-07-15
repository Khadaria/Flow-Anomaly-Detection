/******************************************************************************
 * File: rrcf.c
 *
 * Purpose:
 * Implements the Robust Random Cut Forest anomaly detection algorithm.
 * Parses raw CSV lines to extract dataset-specific features, then calculates 
 * an aggregated anomaly score across multiple decision trees. Detects anomalies 
 * using a thresholding approach. Integrates directly with the framework using 
 * the algo_interface_t.
 ******************************************************************************/
#include "rrcf.h"
#include "../benchmark/benchmark.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

/*=========================================================
                Internal Utilities
=========================================================*/

/*
 * rrcf_parse_columns()
 *
 * Parses a single CSV line into an array of string tokens.
 *
 * Parameters:
 *   line     - Null-terminated string representing a single CSV row.
 *   columns  - Output 2D array to store parsed tokens.
 *   max_cols - Maximum number of columns to extract.
 *
 * Return:
 *   The number of columns parsed.
 */




 int rrcf_parse_columns(char *line, char columns[MAX_COLS][MAX_COL_LEN], int max_cols)
{
    char *token = strtok(line, ",");
    int column = 0;

    while (token && column < max_cols) {
        strncpy(columns[column], token, MAX_COL_LEN - 1);
        columns[column][MAX_COL_LEN - 1] = '\0';
        token = strtok(NULL, ",");
        column++;
    }
    return column;
}

/*=========================================================
                Parameter Helpers
=========================================================*/

/*
 * rrcf_get_default_params()
 *
 * Returns default RRCF configuration parameters for the Flow dataset.
 *
 * Return:
 *   RRCFParams populated with default values.
 */
RRCFParams rrcf_get_default_params(void)
{
    RRCFParams params = {
        .num_trees      = 10,
        .threshold_high = 15.5,
        .threshold_low  = 12.0,
        .anomaly_window = 3,
        .debug_rows     = 10
    };
    return params;
}

/*
 * rrcf_alt_get_default_params()
 *
 * Returns default RRCF configuration parameters for the Time-Series dataset.
 *
 * Return:
 *   RRCFAltParams populated with default values.
 */
RRCFAltParams rrcf_alt_get_default_params(void)
{
    RRCFAltParams params = {
        .num_trees  = 40,
        .threshold  = 4.9,
        .debug_rows = 10
    };
    return params;
}

/*
 * rrcf_validate_param()
 *
 * Clamps an integer parameter to a specified range, optionally falling back 
 * to a default value if it's out of bounds.
 *
 * Parameters:
 *   value       - Pointer to the integer to validate.
 *   min         - Minimum allowed value.
 *   max         - Maximum allowed value.
 *   default_val - Fallback value if out of range.
 *
 * Return:
 *   1 if valid; 0 if clamped to default.
 */
int rrcf_validate_param(int *value, int min, int max, int default_val)
{
    if (*value < min || *value > max) {
        printf("Warning: Value %d out of range [%d-%d], using default: %d\n",
               *value, min, max, default_val);
        *value = default_val;
        return 0;
    }
    return 1;
}

/*
 * rrcf_validate_double()
 *
 * Clamps a floating-point parameter to a specified range, guarding against
 * NaN and Inf, falling back to a default value if necessary.
 *
 * Parameters:
 *   value       - Pointer to the double to validate.
 *   min         - Minimum allowed value.
 *   max         - Maximum allowed value.
 *   default_val - Fallback value if out of range.
 *
 * Return:
 *   1 if valid; 0 if clamped to default.
 */
double rrcf_validate_double(double *value, double min, double max, double default_val)
{
    if (*value < min || *value > max || isnan(*value) || isinf(*value)) {
        printf("Warning: Value %.2f out of range [%.2f-%.2f], using default: %.2f\n",
               *value, min, max, default_val);
        *value = default_val;
        return 0;
    }
    return 1;
}

/*
 * rrcf_get_user_params()
 *
 * Prompts the user interactively (stdin) for configuration parameters 
 * for the Flow dataset.
 *
 * Return:
 *   Populated RRCFParams struct.
 */
RRCFParams rrcf_get_user_params(void)
{
    RRCFParams params = rrcf_get_default_params();

    printf("\n==================================\n");
    printf("RRCF PARAMETER INPUT\n");
    printf("(Enter values or press Enter for defaults)\n");
    printf("==================================\n\n");

    printf("Number of Trees (range: 5-50, default: %d):\n", params.num_trees);
    printf("> ");
    if (scanf("%d", &params.num_trees) != 1)
        params.num_trees = rrcf_get_default_params().num_trees;
    rrcf_validate_param(&params.num_trees, 5, 50, rrcf_get_default_params().num_trees);

    printf("\nHigh Anomaly Threshold (range: 5.0-15.0, default: %.1f):\n", params.threshold_high);
    printf("> ");
    if (scanf("%lf", &params.threshold_high) != 1)
        params.threshold_high = rrcf_get_default_params().threshold_high;
    rrcf_validate_double(&params.threshold_high, 5.0, 15.0, rrcf_get_default_params().threshold_high);

    printf("\nLow Anomaly Threshold (range: 5.0-15.0, default: %.1f):\n", params.threshold_low);
    printf("> ");
    if (scanf("%lf", &params.threshold_low) != 1)
        params.threshold_low = rrcf_get_default_params().threshold_low;
    rrcf_validate_double(&params.threshold_low, 5.0, 15.0, rrcf_get_default_params().threshold_low);

    printf("\nAnomaly Window for Prediction (range: 1-10, default: %d):\n", params.anomaly_window);
    printf("> ");
    if (scanf("%d", &params.anomaly_window) != 1)
        params.anomaly_window = rrcf_get_default_params().anomaly_window;
    rrcf_validate_param(&params.anomaly_window, 1, 10, rrcf_get_default_params().anomaly_window);

    printf("\nNumber of Debug Output Rows (range: 1-50, default: %d):\n", params.debug_rows);
    printf("> ");
    if (scanf("%d", &params.debug_rows) != 1)
        params.debug_rows = rrcf_get_default_params().debug_rows;
    rrcf_validate_param(&params.debug_rows, 1, 50, rrcf_get_default_params().debug_rows);

    printf("\n==================================\n");
    printf("PARAMETERS ACCEPTED\n");
    printf("==================================\n");
    printf("Num Trees: %d\n", params.num_trees);
    printf("High Threshold: %.1f\n", params.threshold_high);
    printf("Low Threshold: %.1f\n", params.threshold_low);
    printf("Anomaly Window: %d\n", params.anomaly_window);
    printf("Debug Rows: %d\n", params.debug_rows);
    printf("==================================\n\n");

    return params;
}

/*
 * rrcf_alt_get_user_params()
 *
 * Prompts the user interactively (stdin) for configuration parameters 
 * for the Time-Series dataset.
 *
 * Return:
 *   Populated RRCFAltParams struct.
 */
RRCFAltParams rrcf_alt_get_user_params(void)
{
    RRCFAltParams params = rrcf_alt_get_default_params();

    printf("\n==================================\n");
    printf("RRCF ALTERNATE PARAMETER INPUT\n");
    printf("(Enter values or press Enter for defaults)\n");
    printf("==================================\n\n");

    printf("Number of Trees (range: 10-100, default: %d):\n", params.num_trees);
    printf("> ");
    if (scanf("%d", &params.num_trees) != 1)
        params.num_trees = rrcf_alt_get_default_params().num_trees;
    rrcf_validate_param(&params.num_trees, 10, 100, rrcf_alt_get_default_params().num_trees);

    printf("\nAttack Threshold (range: 1.0-10.0, default: %.1f):\n", params.threshold);
    printf("> ");
    if (scanf("%lf", &params.threshold) != 1)
        params.threshold = rrcf_alt_get_default_params().threshold;
    rrcf_validate_double(&params.threshold, 1.0, 10.0, rrcf_alt_get_default_params().threshold);

    printf("\nNumber of Debug Output Rows (range: 1-50, default: %d):\n", params.debug_rows);
    printf("> ");
    if (scanf("%d", &params.debug_rows) != 1)
        params.debug_rows = rrcf_alt_get_default_params().debug_rows;
    rrcf_validate_param(&params.debug_rows, 1, 50, rrcf_alt_get_default_params().debug_rows);

    printf("\n==================================\n");
    printf("PARAMETERS ACCEPTED\n");
    printf("==================================\n");
    printf("Num Trees: %d\n", params.num_trees);
    printf("Threshold: %.1f\n", params.threshold);
    printf("Debug Rows: %d\n", params.debug_rows);
    printf("==================================\n\n");

    return params;
}

/*=========================================================
                Random / Normalization Helpers
=========================================================*/

/*
 * rrcf_random_double()
 *
 * Generates a uniform random double between min and max.
 *
 * Parameters:
 *   min - Minimum value.
 *   max - Maximum value.
 *
 * Return:
 *   Random double.
 */
double rrcf_random_double(double min, double max)
{
    return min + ((double)rand() / RAND_MAX) * (max - min);
}

/*
 * rrcf_alt_random_double()
 *
 * Alternate wrapper to generate a uniform random double.
 *
 * Parameters:
 *   min - Minimum value.
 *   max - Maximum value.
 *
 * Return:
 *   Random double.
 */
double rrcf_alt_random_double(double min, double max)
{
    return min + ((double)rand() / RAND_MAX) * (max - min);
}

/*
 * rrcf_normalize()
 *
 * Divides a value by a maximum bound, guarding against division by zero.
 *
 * Parameters:
 *   value   - The value to normalize.
 *   max_val - The maximum bounding value.
 *
 * Return:
 *   Normalized value in [0.0, 1.0].
 */
double rrcf_normalize(double value, double max_val)
{
    if (max_val == 0) return 0;
    return value / max_val;
}

/*=========================================================
                Label Helpers
=========================================================*/

/*
 * rrcf_is_attack_label()
 *
 * Determines whether a string label represents a malicious attack or a benign flow.
 *
 * Parameters:
 *   label - Raw string label from the dataset.
 *
 * Return:
 *   1 if attack; 0 if benign.
 */
int rrcf_is_attack_label(const char *label)
{
    if (!label) return 0;
    return strstr(label, "BENIGN") == NULL && strstr(label, "Benign") == NULL;
}

/*=========================================================
                Flow Scoring (CICIDS)
=========================================================*/

/*
 * rrcf_compute_score()
 *
 * Calculates the anomaly score for a single CICIDS flow row using an ensemble 
 * of random cuts. Extracts features, normalizes them via log functions, and 
 * runs them through simulated decision boundaries.
 *
 * Parameters:
 *   columns   - The parsed CSV string array.
 *   column    - Total number of columns.
 *   num_trees - Size of the randomized ensemble.
 *
 * Return:
 *   Averaged anomaly score across all trees.
 */
double rrcf_compute_score(const char columns[MAX_COLS][MAX_COL_LEN], int column, int num_trees)
{
    if (column <= RRCF_FLOW_COL_LABEL) return NAN;

    double flow_duration   = strtod(columns[RRCF_FLOW_COL_FLOW_DURATION], NULL);
    double total_fwd       = strtod(columns[RRCF_FLOW_COL_TOTAL_FWD_PKTS], NULL);
    double total_bwd       = strtod(columns[RRCF_FLOW_COL_TOTAL_BWD_PKTS], NULL);
    double flow_bytes_sec  = strtod(columns[RRCF_FLOW_COL_FLOW_BYTES_SEC], NULL);
    double flow_packets_sec= strtod(columns[RRCF_FLOW_COL_FLOW_PACKETS_SEC], NULL);
    double flow_iat_mean   = strtod(columns[RRCF_FLOW_COL_FLOW_IAT_MEAN], NULL);
    double flow_iat_std    = strtod(columns[RRCF_FLOW_COL_FLOW_IAT_STD], NULL);
    double packet_len_std  = strtod(columns[RRCF_FLOW_COL_PKT_LEN_STD], NULL);
    double avg_packet_size = strtod(columns[RRCF_FLOW_COL_AVG_PKT_SIZE], NULL);
    double rst_flag        = strtod(columns[RRCF_FLOW_COL_RST_FLAG], NULL);
    double ack_flag        = strtod(columns[RRCF_FLOW_COL_ACK_FLAG], NULL);

    if (isnan(flow_bytes_sec) || isinf(flow_bytes_sec)) return NAN;
    if (isnan(flow_packets_sec) || isinf(flow_packets_sec)) return NAN;

    double n1 = log(1 + flow_duration);
    double n2 = log(1 + flow_bytes_sec);
    double n3 = log(1 + flow_packets_sec);
    double n4 = avg_packet_size / 1500.0;
    double n5 = log(1 + flow_iat_mean);
    double n6 = log(1 + flow_iat_std);
    double n7 = packet_len_std / 1000.0;
    double flow_balance = fabs(total_fwd - total_bwd) / (total_fwd + total_bwd + 1);

    double anomaly_score = 0.0;

    /* Single pass over trees, no extra round and no random offsets */
    for (int t = 0; t < num_trees; t++) {
        double score = 0.0;

        double cut1 = rrcf_random_double(4, 10);
        double cut2 = rrcf_random_double(3, 9);
        double cut3 = rrcf_random_double(2, 8);

        if (n1 > cut1) score += 1.5;
        if (n2 > cut2) score += 2.0;
        if (n3 > cut3) score += 2.5;

        score += (flow_balance * 2.0);
        score += (n5 * 0.5);
        score += (n6 * 0.5);
        score += (n7 * 1.0);
        score += (rst_flag * 5.0);
        score += (ack_flag * 0.3);
        score += (n4 * 0.8);

        anomaly_score += score;
    }

    anomaly_score /= num_trees;
    return anomaly_score;
}

/*=========================================================
                Metrics and Debug
=========================================================*/

/*
 * rrcf_update_confusion_matrix()
 *
 * Updates the confusion matrix counters given the true label and the model's prediction.
 *
 * Parameters:
 *   actual_attack    - The ground-truth label (1 for attack, 0 for benign).
 *   predicted_attack - The model prediction (1 for attack, 0 for benign).
 *   TP, TN, FP, FN   - Pointers to the respective counters to increment.
 *
 * Return:
 *   None
 */
void rrcf_update_confusion_matrix(
    int actual_attack,
    int predicted_attack,
    int *TP,
    int *TN,
    int *FP,
    int *FN
)
{
    if (actual_attack && predicted_attack) (*TP)++;
    else if (!actual_attack && !predicted_attack) (*TN)++;
    else if (!actual_attack && predicted_attack) (*FP)++;
    else if (actual_attack && !predicted_attack) (*FN)++;
}

/*
 * rrcf_print_debug_row()
 *
 * Prints a debug trace for a processed row, including the raw score 
 * and prediction vs actual ground truth.
 *
 * Parameters:
 *   row_count        - Current sample index.
 *   score            - Raw anomaly score computed by the model.
 *   actual_attack    - The ground-truth label.
 *   predicted_attack - The model prediction.
 *   debug_limit      - Maximum number of rows to print before silencing output.
 *
 * Return:
 *   None
 */
void rrcf_print_debug_row(
    int row_count,
    double score,
    int actual_attack,
    int predicted_attack,
    int debug_limit
)
{
    if (row_count <= debug_limit) {
        printf("\nROW %d\n", row_count);
        printf("Anomaly Score : %.4f\n", score);
        printf("Actual        : %s\n", actual_attack ? "ATTACK" : "BENIGN");
        printf("Prediction    : %s\n", predicted_attack ? "ATTACK" : "BENIGN");
    }
}

/*
 * rrcf_calculate_metrics()
 *
 * Helper to compute evaluation metrics based on a confusion matrix.
 *
 * Parameters:
 *   TP        - True Positives.
 *   TN        - True Negatives.
 *   FP        - False Positives.
 *   FN        - False Negatives.
 *   accuracy  - (Output) Calculated accuracy percentage.
 *   precision - (Output) Calculated precision (0.0 to 1.0).
 *   recall    - (Output) Calculated recall (0.0 to 1.0).
 *   f1        - (Output) Calculated F1 score (0.0 to 1.0).
 *
 * Return:
 *   None
 */
void rrcf_calculate_metrics(
    int TP, int TN, int FP, int FN,
    double *accuracy, double *precision,
    double *recall, double *f1
)
{
    int total = TP + TN + FP + FN;
    if (total == 0) {
        *accuracy  = 0;
        *precision = 0;
        *recall    = 0;
        *f1        = 0;
        return;
    }

    *accuracy  = ((double)(TP + TN) / total) * 100;
    *precision = (TP + FP) == 0 ? 0 : ((double)TP / (TP + FP));
    *recall    = (TP + FN) == 0 ? 0 : ((double)TP / (TP + FN));
    *f1        = (*precision + *recall) == 0 ? 0 : (2 * *precision * *recall) / (*precision + *recall);
}
/*
 * rrcf_get_memory_usage_kb()
 *
 * Retrieves the current resident memory usage of the process.
 *
 * Platform implementation:
 *   - Windows: Uses GetProcessMemoryInfo() to obtain the working set size.
 *   - Linux: Parses the VmRSS field from /proc/self/status.
 *
 * Return:
 *   Memory usage in kilobytes.
 */
size_t rrcf_get_memory_usage_kb(void)
{
#ifdef _WIN32

    PROCESS_MEMORY_COUNTERS memCounter;
    GetProcessMemoryInfo(GetCurrentProcess(), &memCounter, sizeof(memCounter));
    return (size_t)(memCounter.WorkingSetSize / 1024);

#else

    FILE *fp = fopen("/proc/self/status", "r");
    if (!fp)
        return 0;

    char line[256];
    size_t memory = 0;

    while (fgets(line, sizeof(line), fp)) {
        if (strncmp(line, "VmRSS:", 6) == 0) {
            sscanf(line + 6, "%zu", &memory);
            break;
        }
    }

    fclose(fp);
    return memory;

#endif
}

/*=========================================================
                Alternate TS Mode Helpers
=========================================================*/

/*
 * rrcf_alt_get_default_row()
 *
 * Creates a zero-initialized RRCFTimeSeriesRow struct.
 *
 * Return:
 *   Initialized row struct.
 */
RRCFTimeSeriesRow rrcf_alt_get_default_row(void)
{
    RRCFTimeSeriesRow row;
    memset(&row, 0, sizeof(row));
    return row;
}

/*
 * rrcf_alt_compute_features()
 *
 * Parses CSV string tokens into the RRCFTimeSeriesRow numeric fields.
 * Calculates imbalance metrics and resolves the string label into a binary attack flag.
 *
 * Parameters:
 *   row          - Pointer to the row struct to populate.
 *   columns      - Array of string tokens.
 *   column_count - Total number of columns available.
 *
 * Return:
 *   None
 */
void rrcf_alt_compute_features(RRCFTimeSeriesRow *row,
                               const char columns[MAX_COLS][MAX_COL_LEN],
                               int column_count)
{
    if (!row || column_count <= RRCF_TS_COL_LABEL) return;

    row->duration   = atof(columns[RRCF_TS_COL_DURATION]);
    row->orig_bytes = atof(columns[RRCF_TS_COL_ORIG_BYTES]);
    row->resp_bytes = atof(columns[RRCF_TS_COL_RESP_BYTES]);
    row->orig_pkts  = atof(columns[RRCF_TS_COL_ORIG_PKTS]);
    row->resp_pkts  = atof(columns[RRCF_TS_COL_RESP_PKTS]);

    row->imbalance =
        fabs(row->orig_pkts - row->resp_pkts) /
        (row->orig_pkts + row->resp_pkts + 1);

    strncpy(row->label, columns[RRCF_TS_COL_LABEL], sizeof(row->label) - 1);
    row->label[sizeof(row->label) - 1] = '\0';

    row->actual_attack =
        (strstr(row->label, "Benign") == NULL) &&
        (strstr(row->label, "BENIGN") == NULL);
}

/*
 * rrcf_alt_compute_anomaly_score()
 *
 * Calculates the anomaly score for a Time-Series row using randomized 
 * decision trees. Normalizes values via log and aggregates scores from cuts.
 *
 * Parameters:
 *   row       - Pointer to the populated row struct.
 *   num_trees - Size of the randomized ensemble.
 *
 * Return:
 *   Averaged anomaly score across all trees.
 */
double rrcf_alt_compute_anomaly_score(const RRCFTimeSeriesRow *row, int num_trees)
{
    double n1 = log(1 + row->duration);
    double n2 = log(1 + row->orig_bytes);
    double n3 = log(1 + row->resp_bytes);
    double n4 = log(1 + row->orig_pkts);
    double n5 = log(1 + row->resp_pkts);
    double anomaly_score = 0;

    for (int t = 0; t < num_trees; t++) {
        double score = 0;
        double cut1 = rrcf_alt_random_double(1, 8);
        double cut2 = rrcf_alt_random_double(1, 8);
        double cut3 = rrcf_alt_random_double(1, 8);

        if (n1 > cut1) score += 1.0;
        if (n2 > cut2) score += 3.5;
        if (n3 > cut3) score += 3.0;

        score += (n4 * 2.0);
        score += (n5 * 1.8);
        score += (row->imbalance * 7.0);
        score += rrcf_alt_random_double(0, 0.5);

        anomaly_score += score;
    }

    return anomaly_score / num_trees;
}

/*
 * rrcf_alt_predict_attack()
 *
 * Binary classification of the anomaly score based on a threshold.
 *
 * Parameters:
 *   anomaly_score - Raw score computed from the ensemble.
 *   threshold     - Cutoff threshold.
 *
 * Return:
 *   1 if attack; 0 if benign.
 */
int rrcf_alt_predict_attack(double anomaly_score, double threshold)
{
    return anomaly_score > threshold;
}

/*
 * rrcf_alt_update_confusion_matrix()
 *
 * Updates confusion matrix counters for the alternate TS mode.
 * Identical logic to the main flow confusion matrix updater.
 */
void rrcf_alt_update_confusion_matrix(
    int actual_attack,
    int predicted_attack,
    int *TP,
    int *TN,
    int *FP,
    int *FN
)
{
    if (actual_attack && predicted_attack) (*TP)++;
    else if (!actual_attack && !predicted_attack) (*TN)++;
    else if (!actual_attack && predicted_attack) (*FP)++;
    else if (actual_attack && !predicted_attack) (*FN)++;
}

/*
 * rrcf_alt_print_row_debug()
 *
 * Prints a debug trace for a processed time-series row.
 *
 * Parameters:
 *   row_count   - Current sample index.
 *   row         - The evaluated row.
 *   debug_limit - Maximum number of rows to print before silencing output.
 *
 * Return:
 *   None
 */
void rrcf_alt_print_row_debug(int row_count,
                              const RRCFTimeSeriesRow *row,
                              int debug_limit)
{
    if (row_count > debug_limit) return;

    printf("\nROW %d\n", row_count);
    printf("Anomaly Score : %.4f\n", row->anomaly_score);
    printf("Actual        : %s\n", row->actual_attack ? "ATTACK" : "BENIGN");
    printf("Prediction    : %s\n", row->predicted_attack ? "ATTACK" : "BENIGN");
}

/*
 * rrcf_alt_print_final_results()
 *
 * Prints the final classification metrics, processing summary, and 
 * performance profiler statistics to standard output.
 *
 * Parameters:
 *   row_count     - Total number of rows parsed.
 *   anomaly_count - Total number of predicted anomalies.
 *   TP, TN, FP, FN- Confusion matrix results.
 *   start         - Execution start timestamp.
 *   end           - Execution end timestamp.
 *
 * Return:
 *   None
 */
void rrcf_alt_print_final_results(
    int row_count,
    int anomaly_count,
    int TP,
    int TN,
    int FP,
    int FN,
    clock_t start,
    clock_t end
)
{
    int total = TP + TN + FP + FN;
    if (total == 0) {
        printf("\nERROR: No valid rows processed!\n");
        return;
    }

    double accuracy  = ((double)(TP + TN) / total) * 100;
    double precision = (TP + FP) == 0 ? 0 : ((double)TP / (TP + FP));
    double recall    = (TP + FN) == 0 ? 0 : ((double)TP / (TP + FN));
    double f1        = (precision + recall) == 0 ? 0 : (2 * precision * recall) / (precision + recall);
    double cpu_time  = ((double)(end - start)) / CLOCKS_PER_SEC;

    size_t memory = rrcf_get_memory_usage_kb();

    printf("\n==================================\n");
    printf("RRCF ALTERNATE IDS RESULTS\n");
    printf("==================================\n");
    printf("Rows Processed : %d\n", row_count);
    printf("Anomalies      : %d\n", anomaly_count);
    printf("\nTP : %d", TP);
    printf("\nTN : %d", TN);
    printf("\nFP : %d", FP);
    printf("\nFN : %d\n", FN);
    printf("\nAccuracy  : %.2f%%", accuracy);
    printf("\nPrecision : %.4f", precision);
    printf("\nRecall    : %.4f", recall);
    printf("\nF1 Score  : %.4f\n", f1);
    printf("\nCPU Time Used : %.4f seconds", cpu_time);
    printf("\nMemory Usage  : %zu KB\n", memory);
    printf("==================================\n");
}

/*=========================================================
                Framework Plugin Wrapper
=========================================================*/

/*
 * rrcf_init()
 *
 * Allocates and initializes the plugin state context, populating it with 
 * parameters based on the specific schema execution mode (FLOW or TS).
 *
 * Parameters:
 *   params - Dictionary of overridden parameters (dummy implementation in this file).
 *   mode   - Identifies if it's MODE_FLOW or MODE_TS.
 *
 * Return:
 *   Opaque pointer to the allocated RRCFCtx.
 */
void *rrcf_init(
    const ParamList *params,
    RunMode mode){
    RRCFCtx *ctx = (RRCFCtx *)track_calloc(1, sizeof(RRCFCtx));
    if (!ctx) return NULL;

    ctx->mode = mode;

    if (mode == MODE_FLOW) {
        ctx->flow_params = rrcf_get_default_params();
        ctx->flow_params.num_trees =
            (int)param_get(params, "num_trees", ctx->flow_params.num_trees);
        ctx->flow_params.threshold_high =
            param_get(params, "threshold_high", ctx->flow_params.threshold_high);
        ctx->flow_params.threshold_low =
            param_get(params, "threshold_low", ctx->flow_params.threshold_low);
        ctx->flow_params.anomaly_window =
            (int)param_get(params, "anomaly_window", ctx->flow_params.anomaly_window);
        ctx->flow_params.debug_rows =
            (int)param_get(params, "debug_rows", ctx->flow_params.debug_rows);
    } else {
        ctx->ts_params = rrcf_alt_get_default_params();
        ctx->ts_params.num_trees =
            (int)param_get(params, "num_trees", ctx->ts_params.num_trees);
        ctx->ts_params.threshold =
            param_get(params, "threshold", ctx->ts_params.threshold);
        ctx->ts_params.debug_rows =
            (int)param_get(params, "debug_rows", ctx->ts_params.debug_rows);
    }

    ctx->row_count        = 0;
    ctx->recent_anomalies = 0;

    return ctx;
}

/*
 * rrcf_destroy()
 *
 * Deallocates the RRCF context memory.
 *
 * Parameters:
 *   ctx - Opaque pointer to the RRCFCtx.
 *
 * Return:
 *   None
 */
void rrcf_destroy(void *ctx)
{
    track_free(ctx, sizeof(RRCFCtx));
}
void rrcf_plugin_destroy(void *ctxp)
{
    rrcf_destroy(ctxp);
}

/*
 * rrcf_update_row()
 *
 * Core loop step for RRCF. Parses the string column data, extracts features, 
 * calculates the raw anomaly score, and executes threshold-based classification. 
 * Supports both FLOW and TS schemas.
 *
 * Parameters:
 *   ctxp         - Opaque pointer to the RRCFCtx.
 *   columns      - Array of parsed CSV string tokens.
 *   column_count - Total parsed tokens.
 *
 * Return:
 *   AlgoResult containing prediction flag, actual flag, and raw score.
 */
 AlgoResult rrcf_update_row(
    void *ctxp,
    char columns[MAX_COLS][MAX_COL_LEN],
    int column_count)
{
    RRCFCtx *ctx = (RRCFCtx *)ctxp;

    AlgoResult result =
{
    .prediction = 0,
    .actual = -1,
    .anomaly_score = 0.0f
};

    if (!ctx || column_count <= 0)
        return result;

    ctx->row_count++;

    if (ctx->mode == MODE_FLOW) {
        if (column_count <= RRCF_FLOW_COL_LABEL)
            return result;

        char temp[MAX_COLS][MAX_COL_LEN];
        for (int i = 0; i < column_count && i < MAX_COLS; i++) {
            strncpy(temp[i], columns[i], MAX_COL_LEN - 1);
            temp[i][MAX_COL_LEN - 1] = '\0';
        }

        double score = rrcf_compute_score(temp, column_count, ctx->flow_params.num_trees);
        ctx->last_score = score;
        if (isnan(score) || isinf(score))
            return result;

        const char *label = columns[RRCF_FLOW_COL_LABEL];
        int actual_attack = rrcf_is_attack_label(label);
        int predicted_attack = 0;

        if (score > ctx->flow_params.threshold_high) {
            ctx->recent_anomalies += 2;
        } else if (score > ctx->flow_params.threshold_low) {
            ctx->recent_anomalies += 1;
        } else {
            /* Stronger decay: subtract 2 instead of 1, but never below 0 */
            if (ctx->recent_anomalies > 0) {
                ctx->recent_anomalies -= 2;
                if (ctx->recent_anomalies < 0)
                    ctx->recent_anomalies = 0;
            }
        }

/* Require a slightly larger window, or adjust anomaly_window up */
if (ctx->recent_anomalies >= ctx->flow_params.anomaly_window)
    predicted_attack = 1;

        result.prediction    = predicted_attack;
        result.actual        = actual_attack;
        result.anomaly_score = score;

        if (ctx->row_count <= ctx->flow_params.debug_rows) {
            rrcf_print_debug_row(
                ctx->row_count,
                score,
                actual_attack,
                predicted_attack,
                ctx->flow_params.debug_rows
            );
        }

    } else {
        if (column_count <= RRCF_TS_COL_LABEL)
            return result;

        RRCFTimeSeriesRow row = rrcf_alt_get_default_row();
        char temp[MAX_COLS][MAX_COL_LEN];
        for (int i = 0; i < column_count && i < MAX_COLS; i++) {
            strncpy(temp[i], columns[i], MAX_COL_LEN - 1);
            temp[i][MAX_COL_LEN - 1] = '\0';
        }

        rrcf_alt_compute_features(&row, temp, column_count);
        row.anomaly_score =
            rrcf_alt_compute_anomaly_score(&row, ctx->ts_params.num_trees);
        ctx->last_score = row.anomaly_score;
            row.predicted_attack =
            rrcf_alt_predict_attack(row.anomaly_score, ctx->ts_params.threshold);

        result.prediction    = row.predicted_attack;
        result.actual        = row.actual_attack;
        result.anomaly_score = row.anomaly_score;

        if (ctx->row_count <= ctx->ts_params.debug_rows) {
            rrcf_alt_print_row_debug(
                ctx->row_count,
                &row,
                ctx->ts_params.debug_rows
            );
        }
    }

    return result;
}

/*
 * rrcf_score()
 *
 * Standalone runner utility to retrieve the raw score from the last processed row.
 *
 * Parameters:
 *   ctxp - Opaque pointer to the RRCFCtx.
 *
 * Return:
 *   The score value as a float.
 */
float rrcf_score(void *ctxp)
{
    RRCFCtx *ctx = (RRCFCtx *)ctxp;

    if (!ctx)
        return 0.0f;

    return (float)ctx->last_score;
}
/* (Standalone disabled) */

/*=========================================================
                Framework Interfaces (algo_interface_t)
=========================================================*/

/*
 * rrcf_interface_init()
 *
 * Framework compliant init function. Maps the schema_t enum to the 
 * internal RunMode and initializes the context.
 *
 * Parameters:
 *   config - Unused.
 *   schema - Schema type (SCHEMA_TIMESERIES or others mapped to FLOW).
 *
 * Return:
 *   Opaque pointer to the allocated RRCFCtx.
 */
void *rrcf_interface_init(const AlgorithmConfig *config, schema_t schema) {
    RunMode mode = (schema == SCHEMA_TIMESERIES) ? MODE_TS : MODE_FLOW;
    RRCFCtx *ctx = (RRCFCtx *)rrcf_init(NULL, mode);
    if (ctx && config) {
        if (mode == MODE_TS) {
            ctx->ts_params.num_trees = config->rrcf.num_trees;
            ctx->ts_params.threshold = config->rrcf.threshold;
            ctx->ts_params.debug_rows = config->rrcf.debug_rows;
        } else {
            ctx->flow_params.num_trees = config->rrcf.num_trees;
            ctx->flow_params.threshold_high = config->rrcf.threshold_high;
            ctx->flow_params.threshold_low = config->rrcf.threshold_low;
            ctx->flow_params.anomaly_window = config->rrcf.anomaly_window;
            ctx->flow_params.debug_rows = config->rrcf.debug_rows;
        }
    }
    return ctx;
}

/*
 * rrcf_interface_train()
 *
 * "Trains" the RRCF ensemble. By design, this implementation operates online 
 * but does not strictly rebuild trees in this simplified C port. It processes 
 * historical data essentially as a burn-in pass.
 *
 * Parameters:
 *   state   - Opaque pointer to the RRCFCtx.
 *   samples - Array of historical samples.
 *   count   - Number of samples.
 *
 * Return:
 *   None
 */
void rrcf_interface_train(void *state, const Sample *samples, size_t count) {
    for (size_t i = 0; i < count; i++) {
        char temp[1024];
        strncpy(temp, samples[i].raw_csv_line, sizeof(temp) - 1);
        temp[sizeof(temp)-1] = '\0';
        
        char columns[MAX_COLS][MAX_COL_LEN];
        int c = rrcf_parse_columns(temp, columns, MAX_COLS);
        
        rrcf_update_row(state, columns, c);
    }
}

/*
 * rrcf_interface_predict()
 *
 * Predicts whether a new sample is anomalous by running it through the 
 * RRCF ensemble evaluation loop.
 *
 * Parameters:
 *   state  - Opaque pointer to the RRCFCtx.
 *   sample - The incoming sample.
 *
 * Return:
 *   Prediction struct containing the score and binary prediction label.
 */
Prediction rrcf_interface_predict(void *state, const Sample *sample) {
    Prediction p = {0, 0.0f};
    char temp[1024];
    strncpy(temp, sample->raw_csv_line, sizeof(temp) - 1);
    temp[sizeof(temp)-1] = '\0';
    
    char columns[MAX_COLS][MAX_COL_LEN];
    int c = rrcf_parse_columns(temp, columns, MAX_COLS);
    
    AlgoResult res = rrcf_update_row(state, columns, c);
    p.score = res.anomaly_score;
    p.y_pred = res.prediction;
    return p;
}

/*
 * rrcf_interface_cleanup()
 *
 * Framework compliant cleanup function. Calls rrcf_destroy.
 *
 * Parameters:
 *   state - Opaque pointer to the RRCFCtx.
 *
 * Return:
 *   None
 */
void rrcf_interface_cleanup(void *state) {
    rrcf_destroy(state);
}

const algo_interface_t rrcf_interface = {
    .name = "RRCF",
    .init = rrcf_interface_init,
    .train = rrcf_interface_train,
    .predict = rrcf_interface_predict,
    .cleanup = rrcf_interface_cleanup
};
