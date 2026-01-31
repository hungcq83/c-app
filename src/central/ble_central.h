/**
 * @file ble_central.h
 * @brief BLE Central Device Interface
 * 
 * Interface for central device that connects to up to 6 peripherals
 * and receives sensor data every 10 seconds.
 */

#ifndef BLE_CENTRAL_H
#define BLE_CENTRAL_H

#include <stdint.h>
#include <stdbool.h>
#include "ble_types.h"
#include "ble_config.h"

/*============================================================================
 * CENTRAL INITIALIZATION
 *============================================================================*/

/**
 * @brief Initialize the BLE central
 * @param data_cb Data received callback
 * @param conn_cb Connection state callback
 * @param err_cb Error callback
 * @return BLE_OK on success
 */
ble_error_t ble_central_init(data_received_cb_t data_cb,
                             connection_cb_t conn_cb,
                             error_cb_t err_cb);

/**
 * @brief Deinitialize BLE central
 */
void ble_central_deinit(void);

/*============================================================================
 * SCANNING
 *============================================================================*/

/**
 * @brief Start scanning for peripherals
 * @param duration_ms Scan duration (0 for continuous)
 * @return BLE_OK on success
 */
ble_error_t ble_central_start_scan(uint32_t duration_ms);

/**
 * @brief Stop scanning
 * @return BLE_OK on success
 */
ble_error_t ble_central_stop_scan(void);

/**
 * @brief Check if currently scanning
 * @return true if scanning
 */
bool ble_central_is_scanning(void);

/*============================================================================
 * CONNECTION MANAGEMENT
 *============================================================================*/

/**
 * @brief Connect to a peripheral device
 * @param address BLE address (6 bytes)
 * @param address_type Public (0) or Random (1) address
 * @return BLE_OK on success
 */
ble_error_t ble_central_connect(const uint8_t *address, uint8_t address_type);

/**
 * @brief Connect to peripheral by name pattern
 * @param name_pattern Device name pattern to match
 * @return BLE_OK on success (will start scan if needed)
 */
ble_error_t ble_central_connect_by_name(const char *name_pattern);

/**
 * @brief Disconnect from a peripheral
 * @param conn_id Connection identifier
 * @return BLE_OK on success
 */
ble_error_t ble_central_disconnect(uint8_t conn_id);

/**
 * @brief Disconnect all peripherals
 * @return BLE_OK on success
 */
ble_error_t ble_central_disconnect_all(void);

/**
 * @brief Get number of connected peripherals
 * @return Number of connected peripherals (0-6)
 */
uint8_t ble_central_get_connection_count(void);

/**
 * @brief Get peripheral information
 * @param conn_id Connection identifier
 * @return Pointer to peripheral info or NULL
 */
const peripheral_info_t* ble_central_get_peripheral_info(uint8_t conn_id);

/**
 * @brief Request connection parameter update for a peripheral
 * @param conn_id Connection identifier
 * @param active_mode Use active (low latency) or idle (power saving) parameters
 * @return BLE_OK on success
 */
ble_error_t ble_central_request_conn_update(uint8_t conn_id, bool active_mode);

/**
 * @brief Request PHY update to LE 2M for a peripheral
 * @param conn_id Connection identifier
 * @return BLE_OK on success
 */
ble_error_t ble_central_request_phy_update(uint8_t conn_id);

/*============================================================================
 * GATT OPERATIONS
 *============================================================================*/

/**
 * @brief Discover services on a peripheral
 * @param conn_id Connection identifier
 * @return BLE_OK on success
 */
ble_error_t ble_central_discover_services(uint8_t conn_id);

/**
 * @brief Enable notifications for sensor data characteristic
 * @param conn_id Connection identifier
 * @return BLE_OK on success
 */
ble_error_t ble_central_enable_notifications(uint8_t conn_id);

/**
 * @brief Disable notifications for sensor data characteristic
 * @param conn_id Connection identifier
 * @return BLE_OK on success
 */
ble_error_t ble_central_disable_notifications(uint8_t conn_id);

/**
 * @brief Write control command to peripheral
 * @param conn_id Connection identifier
 * @param cmd Command byte
 * @param data Optional command data
 * @param len Data length
 * @return BLE_OK on success
 */
ble_error_t ble_central_send_command(uint8_t conn_id, uint8_t cmd, 
                                     const uint8_t *data, uint16_t len);

/*============================================================================
 * POWER MANAGEMENT
 *============================================================================*/

/**
 * @brief Set central power mode
 * @param mode Target power mode
 * @return BLE_OK on success
 */
ble_error_t ble_central_set_power_mode(power_mode_t mode);

/**
 * @brief Get current power mode
 * @return Current power mode
 */
power_mode_t ble_central_get_power_mode(void);

/*============================================================================
 * EVENT PROCESSING
 *============================================================================*/

/**
 * @brief Process BLE events
 * Must be called periodically from main loop
 */
void ble_central_process(void);

/**
 * @brief Get central context
 * @return Pointer to central context
 */
central_context_t* ble_central_get_context(void);

#endif /* BLE_CENTRAL_H */
