/******************************************************************************
 * File: dataset_loader.c
 *
 * Purpose:
 * Implements CSV parsing and dataset loading logic. Includes automatic
 * schema inference based on column headers and mapping of heterogeneous
 * dataset columns into the standard 12-feature array expected by the 
 * anomaly detection algorithms.
 ******************************************************************************/
#include "dataset_loader.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_LINE_LEN 4096
#define MAX_COLS 128
#define EPS 1e-6f
/*=========================================================
                Parsing Utilities
=========================================================*/

/*
 * parse_label()
 *
 * Converts a string label to a binary anomalous indicator.
 * "benign" (case-insensitive) translates to 0. Anything else (e.g., "malicious", "attack")
 * translates to 1 (anomalous).
 *
 * Parameters:
 *   str - Null-terminated label string from the CSV.
 *
 * Return:
 *   0 if benign, 1 if anomalous.
 */
static uint8_t parse_label(const char *str) {
    while (*str && isspace((unsigned char)*str)) str++;
    const char *benign = "benign";
    for (size_t i = 0; i < 6; i++) {
        if (tolower((unsigned char)str[i]) != benign[i]) return 1;
    }
    return 0;
}
/*
 * parse_float()
 *
 * Safely parses a string into a float, stripping leading whitespace.
 * Handles missing values (e.g., '-') by returning 0.0f.
 *
 * Parameters:
 *   str - Null-terminated string from the CSV column.
 *
 * Return:
 *   The parsed float value, or 0.0f if empty/invalid.
 */
static float parse_float(const char *str) {
    while (*str && isspace((unsigned char)*str)) str++;
    if (!str || *str == '-' || *str == '\0') return 0.0f;
    return (float)atof(str);
}
/*
 * trim_whitespace()
 *
 * Removes leading and trailing whitespace from a string in-place.
 *
 * Parameters:
 *   str - Pointer to the string to trim. Modifies the memory directly.
 *
 * Return:
 *   None
 */
static void trim_whitespace(char *str) {
    char *end;
    char *start = str;
    while(isspace((unsigned char)*start)) start++;
    if(start != str) memmove(str, start, strlen(start) + 1);
    if(*str == 0) return;
    end = str + strlen(str) - 1;
    while(end > str && isspace((unsigned char)*end)) end--;
    end[1] = '\0';
}
/*=========================================================
                Dataset Loading
=========================================================*/

/*
 * load_dataset()
 *
 * Performs a two-pass load of the CSV file:
 *   1. Reads headers to infer schema (Flow vs Timeseries), maps indices,
 *      and counts the number of valid data rows to allocate memory.
 *   2. Allocates a contiguous block of Sample structs, then reads the data,
 *      converts strings to floats, and normalizes into the `Sample.x` array.
 *
 * Timeseries Schema Normalization:
 *   Timeseries data often has raw packet/byte counts. This function synthesizes
 *   rate-based features (e.g., byte_rate, pkt_rate, avg_pkt_size) to align
 *   with the generic feature space expected by algorithms.
 *
 * Parameters:
 *   filepath     - Path to the CSV file.
 *   num_features - Number of features to map.
 *
 * Return:
 *   Populated Dataset struct. If a failure occurs, ds.samples will be NULL.
 */
Dataset load_dataset(const char *filepath, size_t num_features) {
    Dataset ds;
    ds.samples = NULL;
    ds.count = 0;
    ds.schema = SCHEMA_UNKNOWN;
    ds.num_features = num_features;

    if (!filepath) return ds;
    
    FILE *fp = fopen(filepath, "r");
    if (!fp) {
        fprintf(stderr, "ERROR: Could not open %s\n", filepath);
        return ds;
    }
    
    char line[MAX_LINE_LEN];
    if (!fgets(line, sizeof(line), fp)) {
        fclose(fp);
        return ds;
    }
    
    /* Parse header */
    char *header_cols[MAX_COLS];
    size_t num_cols = 0;
    
    char *token = strtok(line, ",");
    while (token && num_cols < MAX_COLS) {
        trim_whitespace(token);
        header_cols[num_cols] = (char*)malloc(strlen(token) + 1);
        strcpy(header_cols[num_cols], token);
        num_cols++;
        token = strtok(NULL, ",");
    }
    
    /* Auto-detect schema */
    schema_t schema = SCHEMA_UNKNOWN;
    int flow_dur_idx = -1, dest_port_idx = -1;
    int id_resp_h_idx = -1, id_orig_h_idx = -1;
    
    for (size_t i = 0; i < num_cols; i++) {
        if (strcmp(header_cols[i], "Flow Duration") == 0) flow_dur_idx = (int)i;
        if (strcmp(header_cols[i], "Destination Port") == 0) dest_port_idx = (int)i;
        if (strcmp(header_cols[i], "id.orig_h") == 0) id_orig_h_idx = (int)i;
        if (strcmp(header_cols[i], "id.resp_h") == 0) id_resp_h_idx = (int)i;
    }
    
    if (flow_dur_idx >= 0 && dest_port_idx >= 0) {
        schema = SCHEMA_FLOW;
    } else if (id_orig_h_idx >= 0 && id_resp_h_idx >= 0) {
        schema = SCHEMA_TIMESERIES;
    } else {
        fprintf(stderr, "FATAL: Could not detect schema\n");
        fclose(fp);
        for (size_t i = 0; i < num_cols; i++) free(header_cols[i]);
        return ds;
    }
    ds.schema = schema;
    
    /* Map indices */
    int idx_dur = -1, idx_fwd_pkts = -1, idx_bwd_pkts = -1, idx_fwd_bytes = -1, idx_bwd_bytes = -1;
    int idx_byte_rate = -1, idx_pkt_rate = -1, idx_iat_mean = -1, idx_down_up = -1, idx_port = -1;
    int idx_syn = -1, idx_ack = -1, idx_psh = -1, idx_init_win = -1, idx_label = -1;
    int idx_orig_pkts = -1, idx_resp_pkts = -1, idx_orig_bytes = -1, idx_resp_bytes = -1, idx_duration = -1, idx_ts = -1;
    
    for (size_t i = 0; i < num_cols; i++) {
        if (schema == SCHEMA_FLOW) {
            if (strcmp(header_cols[i], "Flow Duration") == 0) idx_dur = (int)i;
            else if (strcmp(header_cols[i], "Total Fwd Packets") == 0) idx_fwd_pkts = (int)i;
            else if (strcmp(header_cols[i], "Total Backward Packets") == 0) idx_bwd_pkts = (int)i;
            else if (strcmp(header_cols[i], "Total Length of Fwd Packets") == 0) idx_fwd_bytes = (int)i;
            else if (strcmp(header_cols[i], "Total Length of Bwd Packets") == 0) idx_bwd_bytes = (int)i;
            else if (strcmp(header_cols[i], "Flow Bytes/s") == 0) idx_byte_rate = (int)i;
            else if (strcmp(header_cols[i], "Flow Packets/s") == 0) idx_pkt_rate = (int)i;
            else if (strcmp(header_cols[i], "Flow IAT Mean") == 0) idx_iat_mean = (int)i;
            else if (strcmp(header_cols[i], "Down/Up Ratio") == 0) idx_down_up = (int)i;
            else if (strcmp(header_cols[i], "Destination Port") == 0) idx_port = (int)i;
            else if (strcmp(header_cols[i], "SYN Flag Count") == 0) idx_syn = (int)i;
            else if (strcmp(header_cols[i], "ACK Flag Count") == 0) idx_ack = (int)i;
            else if (strcmp(header_cols[i], "PSH Flag Count") == 0) idx_psh = (int)i;
            else if (strcmp(header_cols[i], "Init_Win_bytes_forward") == 0) idx_init_win = (int)i;
            else if (strcmp(header_cols[i], "Label") == 0) idx_label = (int)i;
        } else {
            if (strcmp(header_cols[i], "duration") == 0) idx_duration = (int)i;
            else if (strcmp(header_cols[i], "orig_pkts") == 0) idx_orig_pkts = (int)i;
            else if (strcmp(header_cols[i], "resp_pkts") == 0) idx_resp_pkts = (int)i;
            else if (strcmp(header_cols[i], "orig_bytes") == 0) idx_orig_bytes = (int)i;
            else if (strcmp(header_cols[i], "resp_bytes") == 0) idx_resp_bytes = (int)i;
            else if (strcmp(header_cols[i], "id.resp_p") == 0) idx_port = (int)i;
            else if (strcmp(header_cols[i], "label") == 0) idx_label = (int)i;
            else if (strcmp(header_cols[i], "ts") == 0) idx_ts = (int)i;
        }
    }
    
    for (size_t i = 0; i < num_cols; i++) {
        free(header_cols[i]);
    }
    
    /* First pass: count rows */
    size_t row_count = 0;
    while (fgets(line, sizeof(line), fp)) {
        if (strlen(line) > 2) row_count++;
    }
    
    Sample *samples = (Sample*)calloc(row_count, sizeof(Sample));
    if (!samples) {
        fclose(fp);
        return ds;
    }
    
    /* Second pass: load data */
    rewind(fp);
    fgets(line, sizeof(line), fp); /* Skip header */
    
    size_t curr_row = 0;
    while (fgets(line, sizeof(line), fp) && curr_row < row_count) {
        char line_copy[MAX_LINE_LEN];
        strncpy(line_copy, line, sizeof(line_copy));
        char *row_cols[MAX_COLS] = {0};
        size_t c = 0;
        char *ptr = line;
        
        while (*ptr && c < MAX_COLS) {
            row_cols[c++] = ptr;
            while (*ptr && *ptr != ',' && *ptr != '\n') ptr++;
            if (*ptr) {
                *ptr = '\0';
                ptr++;
            }
        }
        
        Sample *s = &samples[curr_row];
        strncpy(s->raw_csv_line, line_copy, sizeof(s->raw_csv_line) - 1);
        s->raw_csv_line[sizeof(s->raw_csv_line) - 1] = '\0';
        
        if (schema == SCHEMA_FLOW) {
            float duration = (idx_dur >= 0) ? (parse_float(row_cols[idx_dur]) / 1000000.0f) : 0.0f;
            float fwd_pkts = (idx_fwd_pkts >= 0) ? parse_float(row_cols[idx_fwd_pkts]) : 0.0f;
            float bwd_pkts = (idx_bwd_pkts >= 0) ? parse_float(row_cols[idx_bwd_pkts]) : 0.0f;
            float fwd_bytes = (idx_fwd_bytes >= 0) ? parse_float(row_cols[idx_fwd_bytes]) : 0.0f;
            float bwd_bytes = (idx_bwd_bytes >= 0) ? parse_float(row_cols[idx_bwd_bytes]) : 0.0f;
            
            s->x[0] = duration;
            s->x[1] = fwd_pkts + bwd_pkts;
            s->x[2] = fwd_bytes + bwd_bytes;
            s->x[3] = (idx_byte_rate >= 0) ? parse_float(row_cols[idx_byte_rate]) : 0.0f;
            s->x[4] = (idx_pkt_rate >= 0) ? parse_float(row_cols[idx_pkt_rate]) : 0.0f;
            s->x[5] = (idx_iat_mean >= 0) ? parse_float(row_cols[idx_iat_mean]) : 0.0f;
            s->x[6] = (idx_down_up >= 0) ? parse_float(row_cols[idx_down_up]) : 0.0f;
            s->x[7] = (idx_port >= 0) ? parse_float(row_cols[idx_port]) : 0.0f;
            
            if (num_features > 8) {
                s->x[8]  = (idx_syn >= 0) ? parse_float(row_cols[idx_syn]) : 0.0f;
                s->x[9]  = (idx_ack >= 0) ? parse_float(row_cols[idx_ack]) : 0.0f;
                s->x[10] = (idx_psh >= 0) ? parse_float(row_cols[idx_psh]) : 0.0f;
                s->x[11] = (idx_init_win >= 0) ? parse_float(row_cols[idx_init_win]) : 0.0f;
            }
            
            if (idx_label >= 0) {
                s->y_true = parse_label(row_cols[idx_label]);
            }
        } else {
            /* Timeseries schema mapping */
            float duration = (idx_duration >= 0) ? parse_float(row_cols[idx_duration]) : 0.0f;
            float orig_pkts = (idx_orig_pkts >= 0) ? parse_float(row_cols[idx_orig_pkts]) : 0.0f;
            float resp_pkts = (idx_resp_pkts >= 0) ? parse_float(row_cols[idx_resp_pkts]) : 0.0f;
            float orig_bytes = (idx_orig_bytes >= 0) ? parse_float(row_cols[idx_orig_bytes]) : 0.0f;
            float resp_bytes = (idx_resp_bytes >= 0) ? parse_float(row_cols[idx_resp_bytes]) : 0.0f;
            
            s->x[0] = duration;
            s->x[1] = orig_pkts + resp_pkts;
            s->x[2] = orig_bytes + resp_bytes;
            s->x[3] = (orig_bytes + resp_bytes) / (duration + EPS);
            s->x[4] = (orig_pkts + resp_pkts) / (duration + EPS);
            s->x[5] = duration / (orig_pkts + resp_pkts + EPS);
            s->x[6] = resp_bytes / (orig_bytes + EPS);
            s->x[7] = (idx_port >= 0) ? parse_float(row_cols[idx_port]) : 0.0f;
            
            if (num_features > 8) {
                s->x[8] = 0.0f;
                s->x[9] = 0.0f;
                s->x[10] = 0.0f;
                s->x[11] = 0.0f;
            }
            
            if (idx_label >= 0) {
                s->y_true = parse_label(row_cols[idx_label]);
            }
            if (idx_ts >= 0) {
                s->ts = (double)parse_float(row_cols[idx_ts]);
            }
        }
        curr_row++;
    }
    
    fclose(fp);
    ds.samples = samples;
    ds.count = curr_row;
    return ds;
}
/*
 * free_dataset()
 *
 * Safely deallocates the dynamically allocated sample array and resets
 * the dataset struct to zero-state to prevent dangling pointers.
 *
 * Parameters:
 *   dataset - Pointer to the dataset to clean up.
 *
 * Return:
 *   None
 */
void free_dataset(Dataset *dataset) {
    if (dataset && dataset->samples) {
        free(dataset->samples);
        dataset->samples = NULL;
        dataset->count = 0;
    }
}
