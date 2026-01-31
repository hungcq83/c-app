/**
 * @file ble_types.h
 * @brief Common data types for BLE application
 */

#ifndef BLE_TYPES_H
#define BLE_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include "compiler.h"
#include "ble_config.h"

/*============================================================================
 * SENSOR DATA STRUCTURES
 *============================================================================*/

/**
 * @brief Sensor data packet structure
 * Transmitted every 10 seconds from peripheral to central
 * 
 * Note: Uses compiler abstraction for packed attribute (GCC/IAR compatible)
 */
#if defined(COMPILER_IAR)
__packed typedef struct {
#else
typedef struct __attribute__((packed)) {
#endif
    uint8_t  peripheral_id;        /* Peripheral identifier (0-5) */
    uint32_t timestamp;            /* Unix timestamp or tick count */
    int16_t  temperature;          /* Temperature in 0.01°C units */
    uint16_t humidity;             /* Humidity in 0.01% units */
    uint16_t pressure;             /* Pressure in 0.1 hPa units */
    int16_t  accel_x;              /* Accelerometer X in mg */
    int16_t  accel_y;              /* Accelerometer Y in mg */
    int16_t  accel_z;              /* Accelerometer Z in mg */
    uint16_t battery_mv;           /* Battery voltage in mV */
    uint8_t  status;               /* Status flags */
    uint8_t  checksum;             /* Simple XOR checksum */
} sensor_data_t;

/* Status flags */
#define STATUS_FLAG_LOW_BATTERY     (1 << 0)
#define STATUS_FLAG_SENSOR_ERROR    (1 << 1)
#define STATUS_FLAG_FIRST_READING   (1 << 2)
#define STATUS_FLAG_CALIBRATING     (1 << 3)

/*============================================================================
 * CONNECTION MANAGEMENT
 *============================================================================*/

/**
 * @brief Connection state enumeration
 */
typedef enum {
    CONN_STATE_DISCONNECTED = 0,
    CONN_STATE_CONNECTING,
    CONN_STATE_CONNECTED,
    CONN_STATE_DISCOVERING,        /* Service discovery in progress */
    CONN_STATE_READY,              /* Ready for data transfer */
    CONN_STATE_UPDATING,           /* Connection update in progress */
    CONN_STATE_ERROR
} conn_state_t;

/**
 * @brief Peripheral information (used by Central)
 */
typedef struct {
    uint8_t       conn_handle;           /* BLE connection handle */
    uint8_t       address[6];            /* BLE MAC address */
    uint8_t       address_type;          /* Public or random address */
    conn_state_t  state;                 /* Current connection state */
    uint16_t      service_handle;        /* GATT service handle */
    uint16_t      data_char_handle;      /* Data characteristic handle */
    uint16_t      ctrl_char_handle;      /* Control characteristic handle */
    uint16_t      cccd_handle;           /* Client Characteristic Config */
    uint8_t       phy_tx;                /* Current TX PHY */
    uint8_t       phy_rx;                /* Current RX PHY */
    int8_t        rssi;                  /* Last RSSI reading */
    uint32_t      last_data_time;        /* Timestamp of last data received */
    uint32_t      packets_received;      /* Total packets received */
    uint32_t      packets_lost;          /* Estimated lost packets */
    bool          notifications_enabled; /* Notifications enabled flag */
} peripheral_info_t;

/**
 * @brief Central device context
 */
typedef struct {
    peripheral_info_t   peripherals[MAX_NUM_CONNECTIONS];
    uint8_t             connected_count;
    uint8_t             discovering_count;
    bool                scanning;
    power_mode_t        power_mode;
    data_received_cb_t  data_callback;
    connection_cb_t     connection_callback;
    error_cb_t          error_callback;
} central_context_t;

/*============================================================================
 * PERIPHERAL CONTEXT
 *============================================================================*/

/**
 * @brief Peripheral device context
 */
typedef struct {
    uint8_t         peripheral_id;        /* Device ID (0-5) */
    uint8_t         conn_handle;          /* Connection handle when connected */
    conn_state_t    state;                /* Current state */
    uint16_t        service_handle;       /* Service handle */
    uint16_t        data_char_handle;     /* Data characteristic handle */
    uint16_t        ctrl_char_handle;     /* Control characteristic handle */
    bool            notifications_enabled;
    bool            advertising;
    power_mode_t    power_mode;
    uint8_t         phy_tx;
    uint8_t         phy_rx;
    sensor_data_t   sensor_data;          /* Latest sensor data */
    uint32_t        tx_count;             /* Transmission counter */
    connection_cb_t connection_callback;
    error_cb_t      error_callback;
} peripheral_context_t;

/*============================================================================
 * GATT SERVICE STRUCTURE
 *============================================================================*/

/**
 * @brief GATT characteristic properties
 */
#define CHAR_PROP_READ          (1 << 1)
#define CHAR_PROP_WRITE_NO_RSP  (1 << 2)
#define CHAR_PROP_WRITE         (1 << 3)
#define CHAR_PROP_NOTIFY        (1 << 4)
#define CHAR_PROP_INDICATE      (1 << 5)

/**
 * @brief GATT permission flags
 */
#define GATT_PERM_READ          (1 << 0)
#define GATT_PERM_WRITE         (1 << 4)

/*============================================================================
 * BLE EVENT TYPES
 *============================================================================*/

typedef enum {
    BLE_EVT_CONNECTED,
    BLE_EVT_DISCONNECTED,
    BLE_EVT_CONN_PARAM_UPDATE,
    BLE_EVT_PHY_UPDATE,
    BLE_EVT_MTU_EXCHANGE,
    BLE_EVT_DATA_RECEIVED,
    BLE_EVT_NOTIFICATION_ENABLED,
    BLE_EVT_NOTIFICATION_DISABLED,
    BLE_EVT_TX_COMPLETE,
    BLE_EVT_SCAN_RESULT,
    BLE_EVT_DISCOVERY_COMPLETE,
    BLE_EVT_ERROR
} ble_event_type_t;

/**
 * @brief Generic BLE event structure
 */
typedef struct {
    ble_event_type_t type;
    uint8_t          conn_handle;
    union {
        struct {
            uint8_t address[6];
            uint8_t address_type;
        } connected;
        struct {
            uint8_t reason;
        } disconnected;
        struct {
            uint16_t interval;
            uint16_t latency;
            uint16_t timeout;
        } conn_param;
        struct {
            uint8_t tx_phy;
            uint8_t rx_phy;
        } phy_update;
        struct {
            uint16_t mtu;
        } mtu_exchange;
        struct {
            uint8_t *data;
            uint16_t length;
            uint16_t handle;
        } data_received;
        struct {
            uint8_t  address[6];
            int8_t   rssi;
            uint8_t  data[31];
            uint8_t  data_len;
        } scan_result;
        struct {
            ble_error_t error;
        } error;
    };
} ble_event_t;

/*============================================================================
 * UTILITY MACROS
 *============================================================================*/

#define ARRAY_SIZE(x)           (sizeof(x) / sizeof((x)[0]))
#define MIN(a, b)               ((a) < (b) ? (a) : (b))
#define MAX(a, b)               ((a) > (b) ? (a) : (b))

/* Connection handle validation */
#define CONN_HANDLE_INVALID     0xFF
#define IS_VALID_CONN_HANDLE(h) ((h) != CONN_HANDLE_INVALID)

/* Calculate checksum for sensor data */
static inline uint8_t calc_checksum(const uint8_t *data, uint16_t len) {
    uint8_t checksum = 0;
    for (uint16_t i = 0; i < len; i++) {
        checksum ^= data[i];
    }
    return checksum;
}

#endif /* BLE_TYPES_H */
