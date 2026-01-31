/**
 * @file ble_config.h
 * @brief BLE 5.0 Configuration for STM32WB07 - Central and 6 Peripherals
 * 
 * Optimized for:
 * - Minimum power consumption
 * - Low latency data transfer
 * - 10-second data transmission interval
 */

#ifndef BLE_CONFIG_H
#define BLE_CONFIG_H

#include <stdint.h>
#include <stdbool.h>

/*============================================================================
 * BLE STACK CONFIGURATION
 *============================================================================*/

/* Maximum number of simultaneous connections (6 peripherals + margin) */
#define MAX_NUM_CONNECTIONS                 6

/* BLE 5.0 Features */
#define BLE_STACK_VERSION                   0x50  /* BLE 5.0 */
#define ENABLE_LE_2M_PHY                    1
#define ENABLE_LE_CODED_PHY                 0     /* Disabled for lower latency */
#define ENABLE_EXTENDED_ADVERTISING         1
#define ENABLE_DATA_LENGTH_EXTENSION        1

/* ATT/GATT Configuration */
#define MAX_ATT_MTU                         247   /* Maximum for BLE 5.0 */
#define ATT_VALUE_MAX_LEN                   240
#define PREPARE_WRITE_LIST_SIZE             0
#define MBLOCKS_COUNT                       128

/*============================================================================
 * CONNECTION PARAMETERS - OPTIMIZED FOR BATTERY & LATENCY
 *============================================================================*/

/**
 * Connection Interval Strategy:
 * - During data transfer: Short interval for low latency (15ms)
 * - During idle: Long interval for power saving (1000ms)
 * 
 * BLE Connection Interval is in units of 1.25ms
 */

/* Active data transfer mode - Low latency */
#define CONN_INTERVAL_ACTIVE_MIN            12    /* 15ms (12 * 1.25ms) */
#define CONN_INTERVAL_ACTIVE_MAX            12    /* 15ms */

/* Idle/Sleep mode - Power saving */
#define CONN_INTERVAL_IDLE_MIN              800   /* 1000ms (800 * 1.25ms) */
#define CONN_INTERVAL_IDLE_MAX              800   /* 1000ms */

/* Slave latency: Number of connection events peripheral can skip */
#define SLAVE_LATENCY_ACTIVE                0     /* No skipping during active */
#define SLAVE_LATENCY_IDLE                  4     /* Can skip 4 events when idle */

/* Supervision timeout (in 10ms units) */
#define SUPERVISION_TIMEOUT                 500   /* 5 seconds */

/* Connection event length (time allocated per connection event) */
#define CE_LENGTH_MIN                       0
#define CE_LENGTH_MAX                       0xFFFF

/*============================================================================
 * ADVERTISING PARAMETERS
 *============================================================================*/

/* Advertising intervals (in 0.625ms units) */
#define ADV_INTERVAL_FAST_MIN               48    /* 30ms - Fast connection */
#define ADV_INTERVAL_FAST_MAX               96    /* 60ms */
#define ADV_INTERVAL_SLOW_MIN               1600  /* 1000ms - Power saving */
#define ADV_INTERVAL_SLOW_MAX               3200  /* 2000ms */

/* Fast advertising duration before switching to slow (seconds) */
#define FAST_ADV_DURATION                   30

/* Advertising type */
#define ADV_TYPE_CONNECTABLE                0x00
#define ADV_FILTER_NONE                     0x00

/*============================================================================
 * SCAN PARAMETERS (Central Only)
 *============================================================================*/

/* Scan intervals and windows (in 0.625ms units) */
#define SCAN_INTERVAL                       160   /* 100ms */
#define SCAN_WINDOW                         80    /* 50ms - 50% duty cycle */
#define SCAN_TYPE_ACTIVE                    0x01

/* Connection timeout for establishing connection */
#define CONNECTION_TIMEOUT                  10000 /* 10 seconds in ms */

/*============================================================================
 * PHY CONFIGURATION - BLE 5.0 2M PHY FOR LOW LATENCY
 *============================================================================*/

/* PHY preferences */
#define PREFERRED_PHY_TX                    0x02  /* LE 2M PHY */
#define PREFERRED_PHY_RX                    0x02  /* LE 2M PHY */
#define PHY_OPTIONS                         0x00  /* No preference for coded */

/*============================================================================
 * DATA TRANSFER CONFIGURATION
 *============================================================================*/

/* Data transmission interval */
#define DATA_TX_INTERVAL_MS                 10000 /* 10 seconds */

/* Sensor data structure size */
#define SENSOR_DATA_SIZE                    20    /* Bytes per reading */

/* Maximum payload per notification */
#define MAX_NOTIFICATION_SIZE               240

/*============================================================================
 * POWER MANAGEMENT
 *============================================================================*/

/* Sleep modes */
typedef enum {
    POWER_MODE_RUN,           /* Full operation */
    POWER_MODE_SLEEP,         /* CPU sleep, peripherals on */
    POWER_MODE_STOP,          /* Low power, BLE active */
    POWER_MODE_STANDBY        /* Deep sleep, BLE maintains connection */
} power_mode_t;

/* Wake-up sources */
#define WAKEUP_SOURCE_RTC                   (1 << 0)
#define WAKEUP_SOURCE_BLE                   (1 << 1)
#define WAKEUP_SOURCE_GPIO                  (1 << 2)

/* RTC wake-up interval for data transmission */
#define RTC_WAKEUP_INTERVAL_MS              10000 /* 10 seconds */

/*============================================================================
 * UUID DEFINITIONS
 *============================================================================*/

/* Custom Service UUID - 128-bit */
#define CUSTOM_SERVICE_UUID                 { 0x12, 0x34, 0x56, 0x78, \
                                              0x9A, 0xBC, 0xDE, 0xF0, \
                                              0x12, 0x34, 0x56, 0x78, \
                                              0x9A, 0xBC, 0xDE, 0x01 }

/* Sensor Data Characteristic UUID */
#define SENSOR_DATA_CHAR_UUID               { 0x12, 0x34, 0x56, 0x78, \
                                              0x9A, 0xBC, 0xDE, 0xF0, \
                                              0x12, 0x34, 0x56, 0x78, \
                                              0x9A, 0xBC, 0xDE, 0x02 }

/* Control Characteristic UUID */
#define CONTROL_CHAR_UUID                   { 0x12, 0x34, 0x56, 0x78, \
                                              0x9A, 0xBC, 0xDE, 0xF0, \
                                              0x12, 0x34, 0x56, 0x78, \
                                              0x9A, 0xBC, 0xDE, 0x03 }

/*============================================================================
 * DEVICE IDENTIFICATION
 *============================================================================*/

/* Peripheral device name prefix */
#define PERIPHERAL_NAME_PREFIX              "SENSOR_"
#define PERIPHERAL_NAME_MAX_LEN             16

/* Central device name */
#define CENTRAL_DEVICE_NAME                 "HUB_CENTRAL"

/* Manufacturer ID */
#define MANUFACTURER_ID                     0x0483  /* ST Microelectronics */

/*============================================================================
 * ERROR CODES
 *============================================================================*/

typedef enum {
    BLE_OK = 0,
    BLE_ERROR_INIT,
    BLE_ERROR_CONNECTION,
    BLE_ERROR_GATT,
    BLE_ERROR_TIMEOUT,
    BLE_ERROR_NO_RESOURCES,
    BLE_ERROR_INVALID_PARAM,
    BLE_ERROR_POWER
} ble_error_t;

/*============================================================================
 * CALLBACK FUNCTION TYPES
 *============================================================================*/

typedef void (*data_received_cb_t)(uint8_t conn_id, uint8_t *data, uint16_t len);
typedef void (*connection_cb_t)(uint8_t conn_id, bool connected);
typedef void (*error_cb_t)(ble_error_t error);

#endif /* BLE_CONFIG_H */
