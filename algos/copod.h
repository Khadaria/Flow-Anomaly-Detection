/*
 * copod.h
 *
 * Author: Vanshika Vishnawat
 * Description:
 *   COPOD declarations and context for the anomaly_detector framework.
 */

#ifndef COPOD_H
#define COPOD_H

#include "../config.h"
#include "../datasets/dataset_loader.h"
#include "algo_interface.h"

#ifndef MAX_COLS
#define MAX_COLS 128
#define MAX_COL_LEN 256
#endif

#ifndef RUN_MODE_DEFINED
#define RUN_MODE_DEFINED
typedef int RunMode;
#define MODE_FLOW 0
#define MODE_TS 1
#endif

#ifndef ALGO_OPS_DEFINED
#define ALGO_OPS_DEFINED
typedef struct {
    int prediction;
    int actual;
    float anomaly_score;
} AlgoResult;
typedef void ParamList; /* dummy */
float param_get(const ParamList *p, const char *key, float def);
#endif

/* ================================
 * Column indices (FLOW / TS)
 * ================================ */

/* Replace these with the exact indices you already use. */
#define COPOD_FLOW_COL_DURATION        7
#define COPOD_FLOW_COL_TOTAL_FWD_PKTS  8
#define COPOD_FLOW_COL_TOTAL_BWD_PKTS  9
#define COPOD_FLOW_COL_FLOW_BYTES_SEC  10
#define COPOD_FLOW_COL_FLOW_PKTS_SEC   11
#define COPOD_FLOW_COL_FLOW_IAT_MEAN   12
#define COPOD_FLOW_COL_FLOW_IAT_STD    13
#define COPOD_FLOW_COL_PKT_LEN_STD     14
#define COPOD_FLOW_COL_RST_FLAG        15
#define COPOD_FLOW_COL_ACK_FLAG        16
#define COPOD_FLOW_COL_AVG_PKT_SIZE    17
#define COPOD_FLOW_COL_LABEL           18

#define COPOD_TS_COL_DURATION          4
#define COPOD_TS_COL_ORIG_BYTES        5
#define COPOD_TS_COL_RESP_BYTES        6
#define COPOD_TS_COL_ORIG_PKTS         7
#define COPOD_TS_COL_RESP_PKTS         8
#define COPOD_TS_COL_LABEL             9

#define COPOD_FLOW_NUM_FEATURES 7
#define COPOD_TS_NUM_FEATURES   5

/* ================================
 * Row feature structures
 * ================================ */

typedef struct {
    double f[COPOD_FLOW_NUM_FEATURES];
    int    actual_attack;
} COPODFlowRow;

typedef struct {
    double f[COPOD_TS_NUM_FEATURES];
    int    actual_attack;
} COPODTSRow;

/* ================================
 * Parameter structure
 * ================================ */

typedef struct {
    RunMode mode;
    int     max_rows;      /* kept for compatibility, not used in plugin */
    int     percentile;    /* used only by batch COPOD if you re-enable it */
    int     debug_rows;    /* number of rows to print for debugging */
} COPODParams;

/* ================================
 * COPOD context (opaque to framework)
 * ================================ */

typedef struct {
    RunMode    mode;
    COPODParams params;

    int   row_count;
    float last_score;

    /* No large buffers here; plugin uses simple per-row scoring. */
} COPODCtx;

/* ================================
 * Public API used by framework
 * ================================ */

COPODParams copod_get_default_params(RunMode mode);
COPODParams copod_get_user_params(RunMode mode);

void *copod_init(const ParamList *params, RunMode mode);
void  copod_destroy(void *ctxp);

AlgoResult copod_update(
    void *ctxp,
    char columns[MAX_COLS][MAX_COL_LEN],
    int column_count
);

size_t copod_model_bytes(void *ctxp);

#endif /* COPOD_H */