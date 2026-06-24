/*
 * File: metrics_db.c
 * Purpose: Implementation of metrics persistence.
 * Description: Stores metrics in memory and writes them out to CSV/JSON.
 * Dependencies: metrics_db.h, <stdio.h>, <string.h>
 */

#include "metrics_db.h"
#include <stdio.h>
#include <string.h>

static algo_metrics_t g_metrics_db[MAX_ALGOS];
static uint32_t g_metrics_db_count = 0;

/*
 * metrics_db_init()
 *
 * Initializes the metrics database.
 *
 * Parameters:
 *    None
 *
 * Return:
 *    None
 */
void metrics_db_init(void)
{
    g_metrics_db_count = 0;
    for (uint32_t i = 0; i < MAX_ALGOS; i++)
    {
        memset(&g_metrics_db[i], 0, sizeof(algo_metrics_t));
    }
}

/*
 * metrics_db_add()
 *
 * Adds or updates a metrics entry for a given algorithm.
 *
 * Parameters:
 *    metrics - pointer to the filled structure
 *
 * Return:
 *    1 on success, 0 on failure
 */
int metrics_db_add(const algo_metrics_t* metrics)
{
    if (!metrics) return 0;

    for (uint32_t i = 0; i < g_metrics_db_count; i++)
    {
        if (strcmp(g_metrics_db[i].algo_name, metrics->algo_name) == 0)
        {
            g_metrics_db[i] = *metrics;
            return 1;
        }
    }

    if (g_metrics_db_count < MAX_ALGOS)
    {
        g_metrics_db[g_metrics_db_count] = *metrics;
        g_metrics_db_count++;
        return 1;
    }

    return 0;
}

/*
 * metrics_db_save_csv()
 *
 * Exports the metrics database to a CSV file.
 *
 * Parameters:
 *    filepath - target file path
 *
 * Return:
 *    1 on success, 0 on failure
 */
int metrics_db_save_csv(const char* filepath)
{
    if (!filepath) return 0;

    FILE* f = fopen(filepath, "w");
    if (!f) return 0;

    fprintf(f, "Algorithm,TP,FP,TN,FN,Precision,Recall,F1_Score,Model_Memory_Bytes,Rows_Processed\n");
    for (uint32_t i = 0; i < g_metrics_db_count; i++)
    {
        fprintf(f, "%s,%llu,%llu,%llu,%llu,%.4f,%.4f,%.4f,%u,%llu\n",
                g_metrics_db[i].algo_name,
                (unsigned long long)g_metrics_db[i].tp,
                (unsigned long long)g_metrics_db[i].fp,
                (unsigned long long)g_metrics_db[i].tn,
                (unsigned long long)g_metrics_db[i].fn,
                g_metrics_db[i].precision,
                g_metrics_db[i].recall,
                g_metrics_db[i].f1_score,
                g_metrics_db[i].model_memory,
                (unsigned long long)g_metrics_db[i].rows_processed);
    }

    fclose(f);
    return 1;
}

/*
 * metrics_db_save_json()
 *
 * Exports the metrics database to a JSON file.
 *
 * Parameters:
 *    filepath - target file path
 *
 * Return:
 *    1 on success, 0 on failure
 */
int metrics_db_save_json(const char* filepath)
{
    if (!filepath) return 0;

    FILE* f = fopen(filepath, "w");
    if (!f) return 0;

    fprintf(f, "[\n");
    for (uint32_t i = 0; i < g_metrics_db_count; i++)
    {
        fprintf(f, "  {\n");
        fprintf(f, "    \"algo_name\": \"%s\",\n", g_metrics_db[i].algo_name);
        fprintf(f, "    \"tp\": %llu,\n", (unsigned long long)g_metrics_db[i].tp);
        fprintf(f, "    \"fp\": %llu,\n", (unsigned long long)g_metrics_db[i].fp);
        fprintf(f, "    \"tn\": %llu,\n", (unsigned long long)g_metrics_db[i].tn);
        fprintf(f, "    \"fn\": %llu,\n", (unsigned long long)g_metrics_db[i].fn);
        fprintf(f, "    \"precision\": %.4f,\n", g_metrics_db[i].precision);
        fprintf(f, "    \"recall\": %.4f,\n", g_metrics_db[i].recall);
        fprintf(f, "    \"f1_score\": %.4f,\n", g_metrics_db[i].f1_score);
        fprintf(f, "    \"model_memory\": %u,\n", g_metrics_db[i].model_memory);
        fprintf(f, "    \"rows_processed\": %llu\n", (unsigned long long)g_metrics_db[i].rows_processed);
        fprintf(f, "  }%s\n", (i == g_metrics_db_count - 1) ? "" : ",");
    }
    fprintf(f, "]\n");

    fclose(f);
    return 1;
}
