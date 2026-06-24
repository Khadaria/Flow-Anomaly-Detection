/*
 * File: algo_metadata_db.c
 * Purpose: Implementation of algorithm metadata database.
 * Description: Stores metadata locally and provides CSV/JSON export functionality.
 * Dependencies: algo_metadata_db.h, <stdio.h>, <string.h>
 */

#include "algo_metadata_db.h"
#include <stdio.h>
#include <string.h>

static algo_metadata_t g_meta_db[MAX_ALGOS];
static uint32_t g_meta_db_count = 0;

/*
 * metadata_init()
 *
 * Initializes the metadata database.
 *
 * Parameters:
 *    None
 *
 * Return:
 *    None
 */
void metadata_init(void)
{
    g_meta_db_count = 0;
    for (uint32_t i = 0; i < MAX_ALGOS; i++)
    {
        memset(&g_meta_db[i], 0, sizeof(algo_metadata_t));
    }
}

/*
 * metadata_add()
 *
 * Adds or updates metadata for an algorithm.
 *
 * Parameters:
 *    meta - pointer to the filled structure
 *
 * Return:
 *    1 on success, 0 on failure
 */
int metadata_add(const algo_metadata_t* meta)
{
    if (!meta) return 0;

    for (uint32_t i = 0; i < g_meta_db_count; i++)
    {
        if (strcmp(g_meta_db[i].algo_name, meta->algo_name) == 0)
        {
            g_meta_db[i] = *meta;
            return 1;
        }
    }

    if (g_meta_db_count < MAX_ALGOS)
    {
        g_meta_db[g_meta_db_count] = *meta;
        g_meta_db_count++;
        return 1;
    }

    return 0;
}

/*
 * metadata_save_csv()
 *
 * Exports metadata to a CSV file.
 *
 * Parameters:
 *    filepath - target file path
 *
 * Return:
 *    1 on success, 0 on failure
 */
int metadata_save_csv(const char* filepath)
{
    if (!filepath) return 0;

    FILE* f = fopen(filepath, "w");
    if (!f) return 0;

    fprintf(f, "Algorithm,Feature_Count,Rows_Processed,Anomalies_Detected,Threshold,Window_Size,Avg_Score,Model_Memory_Bytes\n");
    for (uint32_t i = 0; i < g_meta_db_count; i++)
    {
        fprintf(f, "%s,%u,%u,%llu,%.4f,%u,%.6f,%u\n",
                g_meta_db[i].algo_name,
                g_meta_db[i].feature_count,
                g_meta_db[i].rows_processed,
                (unsigned long long)g_meta_db[i].anomalies_detected,
                g_meta_db[i].threshold,
                g_meta_db[i].window_size,
                g_meta_db[i].average_score,
                g_meta_db[i].model_memory);
    }

    fclose(f);
    return 1;
}

/*
 * metadata_save_json()
 *
 * Exports metadata to a JSON file.
 *
 * Parameters:
 *    filepath - target file path
 *
 * Return:
 *    1 on success, 0 on failure
 */
int metadata_save_json(const char* filepath)
{
    if (!filepath) return 0;

    FILE* f = fopen(filepath, "w");
    if (!f) return 0;

    fprintf(f, "[\n");
    for (uint32_t i = 0; i < g_meta_db_count; i++)
    {
        fprintf(f, "  {\n");
        fprintf(f, "    \"algo_name\": \"%s\",\n", g_meta_db[i].algo_name);
        fprintf(f, "    \"feature_count\": %u,\n", g_meta_db[i].feature_count);
        fprintf(f, "    \"rows_processed\": %u,\n", g_meta_db[i].rows_processed);
        fprintf(f, "    \"anomalies_detected\": %llu,\n", (unsigned long long)g_meta_db[i].anomalies_detected);
        fprintf(f, "    \"threshold\": %.4f,\n", g_meta_db[i].threshold);
        fprintf(f, "    \"window_size\": %u,\n", g_meta_db[i].window_size);
        fprintf(f, "    \"average_score\": %.6f,\n", g_meta_db[i].average_score);
        fprintf(f, "    \"model_memory\": %u\n", g_meta_db[i].model_memory);
        fprintf(f, "  }%s\n", (i == g_meta_db_count - 1) ? "" : ",");
    }
    fprintf(f, "]\n");

    fclose(f);
    return 1;
}
