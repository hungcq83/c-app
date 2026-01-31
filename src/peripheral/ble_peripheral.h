/**
 * @file ble_peripheral.h
 * @brief BLE Peripheral Device Interface
 * 
 * Interface for peripheral devices that connect to the central hub
 * and transmit sensor data every 10 seconds.
 */

#ifndef BLE_PERIPHERAL_H
#define BLE_PERIPHERAL_H

#include <stdint.h>
#include <stdbool.h>
#include "ble_types.h"
#include "ble_config.h"

/*============================================================================
 * PERIPHERAL INITIALIZATION
 *============================================================================*/

/**
 * @brief Initialize the BLE peripheral
 * @param peripheral_id Unique ID for this peripheral (0-5)
 * @param conn_cb Connection state callback
 * @param err_cb Error callback
 * @return BLE_OK on success
 */
ble_error_t ble_peripheral_init(uint8_t peripheral_id,
                                connection_cb_t conn_cb,
                                error_cb_t err_cb);

/**
 * @brief Deinitialize BLE peripheral
 */
void ble_peripheral_deinit(void);

/*============================================================================
 * ADVERTISING CONTROL
 *============================================================================*/

/**
 * @brief Start advertising
 * @param fast_mode Use fast advertising intervals (true) or slow (false)
 * @return BLE_OK on success
 */
ble_error_t ble_peripheral_start_advertising(bool fast_mode);

/**
 * @brief Stop advertising
 * @return BLE_OK on success
 */
ble_error_t ble_peripheral_stop_advertising(void);

/**
 * @brief Check if currently advertising
 * @return true if advertising
 */
bool ble_peripheral_is_advertising(void);

/*============================================================================
 * CONNECTION MANAGEMENT
 *============================================================================*/

/**
 * @brief Check if connected to central
 * @return true if connected
 */
bool ble_peripheral_is_connected(void);

/**
 * @brief Get current connection handle
 * @return Connection handle or CONN_HANDLE_INVALID
 */
uint8_t ble_peripheral_get_conn_handle(void);

/**
 * @brief Disconnect from central
 * @return BLE_OK on success
 */
ble_error_t ble_peripheral_disconnect(void);

/**
 * @brief Request connection parameter update
 * @param active_mode Use active (low latency) or idle (power saving) parameters
 * @return BLE_OK on success
 */
ble_error_t ble_peripheral_request_conn_update(bool active_mode);

/**
 * @brief Request PHY update to LE 2M
 * @return BLE_OK on success
 */
ble_error_t ble_peripheral_request_phy_update(void);

/*============================================================================
 * DATA TRANSMISSION
 *============================================================================*/

/**
 * @brief Send sensor data to central
 * @param data Pointer to sensor data structure
 * @return BLE_OK on success
 */
ble_error_t ble_peripheral_send_data(const sensor_data_t *data);

/**
 * @brief Check if notifications are enabled
 * @return true if central has enabled notifications
 */
bool ble_peripheral_notifications_enabled(void);

/*============================================================================
 * POWER MANAGEMENT
 *============================================================================*/

/**
 * @brief Set peripheral power mode
 * @param mode Target power mode
 * @return BLE_OK on success
 */
ble_error_t ble_peripheral_set_power_mode(power_mode_t mode);

/**
 * @brief Get current power mode
 * @return Current power mode
 */
power_mode_t ble_peripheral_get_power_mode(void);

/**
 * @brief Enter deep sleep until next data transmission
 * This configures RTC wake-up and enters lowest power mode
 * @return Wake-up source
 */
uint8_t ble_peripheral_deep_sleep_until_next_tx(void);

/*============================================================================
 * EVENT PROCESSING
 *============================================================================*/

/**
 * @brief Process BLE events
 * Must be called periodically from main loop
 */
void ble_peripheral_process(void);

/**
 * @brief Get peripheral context
 * @return Pointer to peripheral context
 */
peripheral_context_t* ble_peripheral_get_context(void);

#endif /* BLE_PERIPHERAL_H */
