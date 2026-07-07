/******************************************************************************
 * File: holt_winters.h
 *
 * Purpose:
 * Header file for the Holt-Winters Double Exponential Smoothing algorithm.
 * Applies forecasting to time-series signals to detect anomalies when the 
 * observed value deviates significantly from the forecasted value.
 ******************************************************************************/
#ifndef ALGO_HOLT_WINTERS_H
#define ALGO_HOLT_WINTERS_H

#include "algo_interface.h"

/*
 * algo_holt_winters
 *
 * Exported interface object registering the Holt-Winters algorithm.
 */
extern const algo_interface_t algo_holt_winters;

#endif /* ALGO_HOLT_WINTERS_H */
