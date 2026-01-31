/**
 * @file power_optimization.h
 * @brief Power Optimization Module for BLE 5.0 Application
 * 
 * This module provides strategies and utilities for optimizing
 * power consumption while maintaining low latency for data transfer.
 */

#ifndef POWER_OPTIMIZATION_H
#define POWER_OPTIMIZATION_H

#include <stdint.h>
#include <stdbool.h>
#include "ble_config.h"

/*============================================================================
 * POWER OPTIMIZATION STRATEGIES
 *============================================================================*/

/**
 * Power Optimization Strategy for BLE 5.0 with 10-second Data Interval
 * ====================================================================
 * 
 * PERIPHERAL DEVICE STRATEGY:
 * ---------------------------
 * 
 * Time (ms)    Action                              Power State
 * ---------    ------                              -----------
 * 0            Data transmission complete          Active (high)
 * 50           Request idle connection params      Transitioning
 * 100          Enter STOP mode                     Low power (~10µA)
 * 9800         RTC wake-up                         Active
 * 9850         Request active connection params    Active
 * 9900         Read sensors                        Active
 * 10000        Transmit data                       Active (high)
 * 
 * Connection Parameters:
 * - Active (during TX): 15ms interval, 0 latency
 * - Idle (sleeping): 1000ms interval, 4 latency
 * 
 * CENTRAL DEVICE STRATEGY:
 * ------------------------
 * 
 * The central is always receiving, so power savings come from:
 * 1. Long connection intervals (data arrives via notification)
 * 2. LE 2M PHY (faster transmission = shorter radio on time)
 * 3. STOP mode between connection events
 * 
 * SHARED OPTIMIZATIONS:
 * --------------------
 * 
 * 1. LE 2M PHY:
 *    - 2x data rate compared to LE 1M
 *    - Half the radio on-time for same data
 *    - Supported by BLE 5.0
 * 
 * 2. Data Length Extension (DLE):
 *    - Up to 251 bytes per packet (vs 27 in BLE 4.0)
 *    - Fewer packets needed for same data
 *    - Less protocol overhead
 * 
 * 3. Connection Interval Management:
 *    - Short interval only during active transfer
 *    - Long interval during idle (saves power)
 *    - Slave latency allows skipping events
 * 
 * 4. Power Modes:
 *    - STOP mode maintains BLE connection
 *    - CPU sleeps, radio handles connection
 *    - Wake on RTC or BLE event
 */

/*============================================================================
 * POWER PROFILE DEFINITIONS
 *============================================================================*/

typedef enum {
    POWER_PROFILE_ULTRA_LOW,      /* Maximum power saving, higher latency */
    POWER_PROFILE_BALANCED,       /* Good balance of power and latency */
    POWER_PROFILE_LOW_LATENCY,    /* Minimum latency, higher power */
    POWER_PROFILE_CUSTOM          /* User-defined parameters */
} power_profile_t;

/* Profile parameters */
typedef struct {
    uint16_t conn_interval_min;   /* Connection interval min (1.25ms units) */
    uint16_t conn_interval_max;   /* Connection interval max (1.25ms units) */
    uint16_t slave_latency;       /* Number of events to skip */
    uint16_t supervision_timeout; /* Timeout (10ms units) */
    uint8_t  tx_phy;              /* TX PHY preference */
    uint8_t  rx_phy;              /* RX PHY preference */
    power_mode_t sleep_mode;      /* Sleep mode to use */
} power_profile_params_t;

/* Pre-defined profiles */
extern const power_profile_params_t PROFILE_ULTRA_LOW_POWER;
extern const power_profile_params_t PROFILE_BALANCED;
extern const power_profile_params_t PROFILE_LOW_LATENCY;

/*============================================================================
 * POWER ESTIMATION
 *============================================================================*/

/**
 * @brief Estimate average current consumption
 * @param profile Power profile in use
 * @param data_interval_ms Data transmission interval in ms
 * @param data_size_bytes Size of data transmitted
 * @param num_connections Number of active connections (central only)
 * @return Estimated average current in microamps
 */
uint32_t power_estimate_current_ua(power_profile_t profile,
                                   uint32_t data_interval_ms,
                                   uint16_t data_size_bytes,
                                   uint8_t num_connections);

/**
 * @brief Estimate battery life
 * @param battery_capacity_mah Battery capacity in mAh
 * @param avg_current_ua Average current in microamps
 * @return Estimated battery life in hours
 */
uint32_t power_estimate_battery_life_hours(uint16_t battery_capacity_mah,
                                           uint32_t avg_current_ua);

/*============================================================================
 * RUNTIME POWER MANAGEMENT
 *============================================================================*/

/**
 * @brief Initialize power optimization module
 * @param profile Initial power profile
 * @return 0 on success
 */
int power_opt_init(power_profile_t profile);

/**
 * @brief Set power profile
 * @param profile Target profile
 * @return 0 on success
 */
int power_opt_set_profile(power_profile_t profile);

/**
 * @brief Get current profile parameters
 * @return Pointer to current profile parameters
 */
const power_profile_params_t* power_opt_get_params(void);

/**
 * @brief Notify that data transfer is starting
 * Call this before sending/receiving data to optimize for low latency
 */
void power_opt_notify_transfer_start(void);

/**
 * @brief Notify that data transfer is complete
 * Call this after data transfer to switch to power saving mode
 */
void power_opt_notify_transfer_complete(void);

/**
 * @brief Get recommended sleep duration
 * Based on time until next expected data transfer
 * @param time_until_next_transfer_ms Time until next transfer
 * @return Recommended sleep duration in ms
 */
uint32_t power_opt_get_sleep_duration(uint32_t time_until_next_transfer_ms);

/*============================================================================
 * LATENCY OPTIMIZATION
 *============================================================================*/

/**
 * Latency Components in BLE Data Transfer
 * ========================================
 * 
 * 1. Connection Interval Latency:
 *    - Data must wait until next connection event
 *    - Average: interval / 2
 *    - With 15ms interval: 7.5ms average
 * 
 * 2. PHY Transmission Time:
 *    - LE 1M: 8 µs per byte (+ overhead)
 *    - LE 2M: 4 µs per byte (+ overhead)
 *    - For 20 bytes: 328 µs (2M) vs 416 µs (1M)
 * 
 * 3. Protocol Overhead:
 *    - Preamble, access address, CRC
 *    - ~150 µs for LE 2M
 * 
 * 4. Processing Latency:
 *    - Stack processing: ~1-2ms
 *    - Application callback: ~0.5ms
 * 
 * Total Expected Latency (LE 2M, 15ms interval):
 * - Best case: ~2ms (data arrives just as event starts)
 * - Average case: ~10ms (half interval + processing)
 * - Worst case: ~17ms (just missed event + full interval + processing)
 */

/**
 * @brief Calculate minimum achievable latency
 * @param interval_ms Connection interval in ms
 * @param phy PHY type (1 = 1M, 2 = 2M)
 * @param data_size Data size in bytes
 * @return Minimum latency in microseconds
 */
uint32_t latency_calculate_min_us(uint16_t interval_ms, uint8_t phy, uint16_t data_size);

/**
 * @brief Calculate average expected latency
 * @param interval_ms Connection interval in ms
 * @param phy PHY type
 * @param data_size Data size in bytes
 * @return Average latency in microseconds
 */
uint32_t latency_calculate_avg_us(uint16_t interval_ms, uint8_t phy, uint16_t data_size);

#endif /* POWER_OPTIMIZATION_H */
