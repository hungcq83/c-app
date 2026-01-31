/**
 * @file ble_peripheral.c
 * @brief BLE Peripheral Device Implementation for STM32WB07
 * 
 * This file implements a BLE 5.0 peripheral that:
 * - Advertises and connects to a central device
 * - Transmits sensor data every 10 seconds
 * - Optimizes power consumption between transmissions
 * - Uses LE 2M PHY for minimum latency
 * 
 * Requires: STM32CubeWB0 SDK
 */

#include "ble_peripheral.h"
#include "stm32wb07_hal.h"
#include <string.h>
#include <stdio.h>

/*============================================================================
 * STM32WB07 BLE STACK INCLUDES
 *============================================================================*/

#include "bluenrg_lp_stack.h"
#include "bluenrg_lp_api.h"
#include "bluenrg_lp_events.h"
#include "gap_profile.h"
#include "hci_const.h"
#include "osal.h"

/*============================================================================
 * PRIVATE DEFINES
 *============================================================================*/

/* BLE Status codes */
#define BLE_STATUS_SUCCESS              0x00

/* GAP Roles */
#define GAP_PERIPHERAL_ROLE             0x01

/* Address types */
#define PUBLIC_ADDR                     0x00
#define STATIC_RANDOM_ADDR              0x01

/* Advertising properties */
#define ADV_PROP_CONNECTABLE            0x01
#define ADV_PROP_SCANNABLE              0x02
#define ADV_PROP_LEGACY                 0x10

/* PHY definitions */
#define LE_1M_PHY                       0x01
#define LE_2M_PHY                       0x02
#define LE_1M_PHY_BIT                   0x01
#define LE_2M_PHY_BIT                   0x02

/* Advertising channels */
#define ADV_CH_37                       0x01
#define ADV_CH_38                       0x02
#define ADV_CH_39                       0x04
#define ADV_CH_ALL                      (ADV_CH_37 | ADV_CH_38 | ADV_CH_39)

/* UUID types */
#define UUID_TYPE_16                    0x01
#define UUID_TYPE_128                   0x02

/* Service types */
#define PRIMARY_SERVICE                 0x01
#define SECONDARY_SERVICE               0x02

/* Attribute permissions */
#define ATTR_PERMISSION_NONE            0x00
#define ATTR_PERMISSION_AUTHEN_READ     0x01
#define ATTR_PERMISSION_AUTHOR_READ     0x02
#define ATTR_PERMISSION_ENCRY_READ      0x04
#define ATTR_PERMISSION_AUTHEN_WRITE    0x08
#define ATTR_PERMISSION_AUTHOR_WRITE    0x10
#define ATTR_PERMISSION_ENCRY_WRITE     0x20

/* GATT event masks */
#define GATT_NOTIFY_ATTRIBUTE_WRITE     0x01
#define GATT_NOTIFY_WRITE_REQ_AND_WAIT_FOR_APPL_RESP  0x02
#define GATT_NOTIFY_READ_REQ_AND_WAIT_FOR_APPL_RESP   0x04

/* Disconnect reasons */
#define HCI_REMOTE_USER_TERMINATED_CONNECTION   0x13

/*============================================================================
 * PRIVATE VARIABLES
 *============================================================================*/

static peripheral_context_t g_peripheral_ctx;
static bool g_initialized = false;

/* GATT Service and Characteristic Handles */
static uint16_t g_gap_service_handle;
static uint16_t g_dev_name_char_handle;
static uint16_t g_appearance_char_handle;
static uint16_t g_service_handle;
static uint16_t g_data_char_handle;
static uint16_t g_ctrl_char_handle;

/* Service UUID */
static const uint8_t g_service_uuid[16] = CUSTOM_SERVICE_UUID;
static const uint8_t g_data_char_uuid[16] = SENSOR_DATA_CHAR_UUID;
static const uint8_t g_ctrl_char_uuid[16] = CONTROL_CHAR_UUID;

/* Advertising data */
static uint8_t g_adv_data[31];
static uint8_t g_adv_data_len;
static uint8_t g_scan_resp_data[31];
static uint8_t g_scan_resp_len;

/* Advertising handle */
static uint8_t g_adv_handle = 0;

/*============================================================================
 * PRIVATE FUNCTION DECLARATIONS
 *============================================================================*/

static ble_error_t init_ble_stack(void);
static ble_error_t init_gap(void);
static ble_error_t init_gatt_service(void);
static void build_advertising_data(void);
static void handle_connection_event(uint8_t conn_handle, const uint8_t *address);
static void handle_disconnection_event(uint8_t conn_handle, uint8_t reason);
static void handle_phy_update_event(uint8_t tx_phy, uint8_t rx_phy);
static void handle_conn_param_update_event(uint16_t interval, uint16_t latency, uint16_t timeout);
static void handle_notification_change(bool enabled);

/*============================================================================
 * PUBLIC FUNCTIONS
 *============================================================================*/

ble_error_t ble_peripheral_init(uint8_t peripheral_id,
                                connection_cb_t conn_cb,
                                error_cb_t err_cb)
{
    ble_error_t ret;

    if (g_initialized) {
        return BLE_ERROR_INIT;
    }

    if (peripheral_id >= MAX_NUM_CONNECTIONS) {
        return BLE_ERROR_INVALID_PARAM;
    }

    /* Clear context */
    memset(&g_peripheral_ctx, 0, sizeof(g_peripheral_ctx));
    
    /* Initialize context */
    g_peripheral_ctx.peripheral_id = peripheral_id;
    g_peripheral_ctx.conn_handle = CONN_HANDLE_INVALID;
    g_peripheral_ctx.state = CONN_STATE_DISCONNECTED;
    g_peripheral_ctx.connection_callback = conn_cb;
    g_peripheral_ctx.error_callback = err_cb;
    g_peripheral_ctx.power_mode = POWER_MODE_RUN;

    /* Initialize hardware */
    if (hal_system_init() != 0) {
        return BLE_ERROR_INIT;
    }

    /* Initialize RTC for timed wake-ups */
    if (hal_rtc_init() != 0) {
        return BLE_ERROR_INIT;
    }

    /* Initialize RNG for BLE addresses */
    if (hal_rng_init() != 0) {
        return BLE_ERROR_INIT;
    }

    /* Initialize BLE stack */
    ret = init_ble_stack();
    if (ret != BLE_OK) {
        return ret;
    }

    /* Initialize GAP */
    ret = init_gap();
    if (ret != BLE_OK) {
        return ret;
    }

    /* Initialize GATT service */
    ret = init_gatt_service();
    if (ret != BLE_OK) {
        return ret;
    }

    g_initialized = true;
    
    hal_debug_print("Peripheral %d initialized\n", peripheral_id);
    
    return BLE_OK;
}

void ble_peripheral_deinit(void)
{
    if (!g_initialized) {
        return;
    }

    /* Stop advertising if active */
    if (g_peripheral_ctx.advertising) {
        ble_peripheral_stop_advertising();
    }

    /* Disconnect if connected */
    if (g_peripheral_ctx.state >= CONN_STATE_CONNECTED) {
        ble_peripheral_disconnect();
    }

    g_initialized = false;
}

ble_error_t ble_peripheral_start_advertising(bool fast_mode)
{
    tBleStatus status;
    
    if (!g_initialized) {
        return BLE_ERROR_INIT;
    }

    if (g_peripheral_ctx.advertising) {
        return BLE_OK; /* Already advertising */
    }

    /* Build advertising data */
    build_advertising_data();

    uint16_t adv_interval_min, adv_interval_max;
    
    if (fast_mode) {
        adv_interval_min = ADV_INTERVAL_FAST_MIN;
        adv_interval_max = ADV_INTERVAL_FAST_MAX;
    } else {
        adv_interval_min = ADV_INTERVAL_SLOW_MIN;
        adv_interval_max = ADV_INTERVAL_SLOW_MAX;
    }

    /* Set advertising configuration */
    Advertising_Set_Parameters_t adv_params;
    adv_params.Advertising_Handle = g_adv_handle;
    adv_params.Duration = 0;  /* Continuous */
    adv_params.Max_Extended_Advertising_Events = 0;
    
    status = aci_gap_set_advertising_configuration(
        g_adv_handle,
        GAP_MODE_GENERAL_DISCOVERABLE,
        ADV_PROP_CONNECTABLE | ADV_PROP_SCANNABLE | ADV_PROP_LEGACY,
        adv_interval_min,
        adv_interval_max,
        ADV_CH_ALL,
        PUBLIC_ADDR,
        NULL,  /* No peer address */
        ADV_NO_WHITE_LIST_USE,
        0,     /* TX power: 0 dBm */
        LE_1M_PHY,
        0,     /* Secondary max skip */
        LE_1M_PHY,
        0,     /* Advertising SID */
        0      /* No scan request notification */
    );
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("ERROR: Set advertising config failed: 0x%02X\n", status);
        return BLE_ERROR_INIT;
    }

    /* Set advertising data */
    status = aci_gap_set_advertising_data(
        g_adv_handle,
        ADV_COMPLETE_DATA,
        g_adv_data_len,
        g_adv_data
    );
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("ERROR: Set advertising data failed: 0x%02X\n", status);
        return BLE_ERROR_INIT;
    }

    /* Set scan response data */
    status = aci_gap_set_scan_response_data(
        g_adv_handle,
        g_scan_resp_len,
        g_scan_resp_data
    );
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("ERROR: Set scan response failed: 0x%02X\n", status);
        return BLE_ERROR_INIT;
    }

    /* Enable advertising */
    status = aci_gap_set_advertising_enable(ENABLE, 1, &adv_params);
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("ERROR: Enable advertising failed: 0x%02X\n", status);
        return BLE_ERROR_INIT;
    }

    g_peripheral_ctx.advertising = true;
    g_peripheral_ctx.state = CONN_STATE_DISCONNECTED;

    hal_debug_print("Advertising started (%s mode)\n", fast_mode ? "fast" : "slow");

    return BLE_OK;
}

ble_error_t ble_peripheral_stop_advertising(void)
{
    tBleStatus status;
    
    if (!g_initialized || !g_peripheral_ctx.advertising) {
        return BLE_OK;
    }

    Advertising_Set_Parameters_t adv_params;
    adv_params.Advertising_Handle = g_adv_handle;
    adv_params.Duration = 0;
    adv_params.Max_Extended_Advertising_Events = 0;
    
    status = aci_gap_set_advertising_enable(DISABLE, 1, &adv_params);
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("ERROR: Disable advertising failed: 0x%02X\n", status);
        return BLE_ERROR_INIT;
    }

    g_peripheral_ctx.advertising = false;

    hal_debug_print("Advertising stopped\n");

    return BLE_OK;
}

bool ble_peripheral_is_advertising(void)
{
    return g_peripheral_ctx.advertising;
}

bool ble_peripheral_is_connected(void)
{
    return g_peripheral_ctx.state >= CONN_STATE_CONNECTED;
}

uint8_t ble_peripheral_get_conn_handle(void)
{
    return g_peripheral_ctx.conn_handle;
}

ble_error_t ble_peripheral_disconnect(void)
{
    tBleStatus status;
    
    if (!g_initialized || !ble_peripheral_is_connected()) {
        return BLE_OK;
    }

    status = aci_gap_terminate(
        g_peripheral_ctx.conn_handle,
        HCI_REMOTE_USER_TERMINATED_CONNECTION
    );
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("ERROR: Terminate connection failed: 0x%02X\n", status);
        return BLE_ERROR_CONNECTION;
    }

    return BLE_OK;
}

ble_error_t ble_peripheral_request_conn_update(bool active_mode)
{
    tBleStatus status;
    
    if (!ble_peripheral_is_connected()) {
        return BLE_ERROR_CONNECTION;
    }

    uint16_t interval_min, interval_max;
    uint16_t latency;

    if (active_mode) {
        /* Low latency for data transfer */
        interval_min = CONN_INTERVAL_ACTIVE_MIN;
        interval_max = CONN_INTERVAL_ACTIVE_MAX;
        latency = SLAVE_LATENCY_ACTIVE;
    } else {
        /* Power saving during idle */
        interval_min = CONN_INTERVAL_IDLE_MIN;
        interval_max = CONN_INTERVAL_IDLE_MAX;
        latency = SLAVE_LATENCY_IDLE;
    }

    status = aci_l2cap_connection_parameter_update_req(
        g_peripheral_ctx.conn_handle,
        interval_min,
        interval_max,
        latency,
        SUPERVISION_TIMEOUT
    );
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("WARN: Connection update request failed: 0x%02X\n", status);
        return BLE_ERROR_CONNECTION;
    }

    hal_debug_print("Requested connection update (%s mode)\n", 
                    active_mode ? "active" : "idle");

    return BLE_OK;
}

ble_error_t ble_peripheral_request_phy_update(void)
{
    tBleStatus status;
    
    if (!ble_peripheral_is_connected()) {
        return BLE_ERROR_CONNECTION;
    }

    /* Request LE 2M PHY for minimum latency */
    status = hci_le_set_phy(
        g_peripheral_ctx.conn_handle,
        0,                  /* All PHYs preference (let controller decide) */
        LE_2M_PHY_BIT,      /* TX PHY: LE 2M */
        LE_2M_PHY_BIT,      /* RX PHY: LE 2M */
        0                   /* No preference for coded PHY */
    );
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("WARN: PHY update request failed: 0x%02X\n", status);
        return BLE_ERROR_CONNECTION;
    }

    hal_debug_print("Requested PHY update to LE 2M\n");

    return BLE_OK;
}

ble_error_t ble_peripheral_send_data(const sensor_data_t *data)
{
    tBleStatus status;
    
    if (!g_initialized) {
        return BLE_ERROR_INIT;
    }

    if (!ble_peripheral_is_connected()) {
        return BLE_ERROR_CONNECTION;
    }

    if (!g_peripheral_ctx.notifications_enabled) {
        return BLE_ERROR_GATT;
    }

    /* Prepare data with checksum */
    sensor_data_t tx_data;
    memcpy(&tx_data, data, sizeof(sensor_data_t));
    tx_data.peripheral_id = g_peripheral_ctx.peripheral_id;
    tx_data.timestamp = hal_rtc_get_timestamp();
    tx_data.checksum = calc_checksum((uint8_t*)&tx_data, sizeof(sensor_data_t) - 1);

    /* Update characteristic value and send notification */
    status = aci_gatt_update_char_value_ext(
        g_peripheral_ctx.conn_handle,
        g_service_handle,
        g_data_char_handle,
        0x01,  /* Notification flag */
        sizeof(sensor_data_t),
        0,     /* Offset */
        sizeof(sensor_data_t),
        (uint8_t*)&tx_data
    );
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("ERROR: Send data failed: 0x%02X\n", status);
        return BLE_ERROR_GATT;
    }

    g_peripheral_ctx.tx_count++;

    hal_debug_print("Sent sensor data (count: %lu)\n", g_peripheral_ctx.tx_count);

    return BLE_OK;
}

bool ble_peripheral_notifications_enabled(void)
{
    return g_peripheral_ctx.notifications_enabled;
}

ble_error_t ble_peripheral_set_power_mode(power_mode_t mode)
{
    g_peripheral_ctx.power_mode = mode;

    switch (mode) {
        case POWER_MODE_RUN:
            /* Full operation - nothing special to do */
            break;

        case POWER_MODE_SLEEP:
            /* CPU sleep, can wake on any interrupt */
            break;

        case POWER_MODE_STOP:
            /* 
             * STOP mode - ultra low power with BLE connection maintained
             * STM32WB07 can maintain BLE connection in STOP mode
             */
            break;

        case POWER_MODE_STANDBY:
            /* 
             * STANDBY mode - lowest power, only RTC/BLE wake-up
             * Connection may be lost, need to re-advertise
             */
            break;
    }

    return BLE_OK;
}

power_mode_t ble_peripheral_get_power_mode(void)
{
    return g_peripheral_ctx.power_mode;
}

uint8_t ble_peripheral_deep_sleep_until_next_tx(void)
{
    uint32_t time_until_next_tx;

    /*
     * Calculate time until next transmission
     * Subtract some margin for wake-up and sensor reading
     */
    time_until_next_tx = DATA_TX_INTERVAL_MS - 100; /* 100ms margin */

    /* Request idle connection parameters for power saving */
    if (ble_peripheral_is_connected()) {
        ble_peripheral_request_conn_update(false);
    }

    /* Configure RTC wake-up */
    hal_rtc_set_wakeup(time_until_next_tx);

    /* Enter low power mode */
    uint8_t wakeup_source = hal_power_enter_low_power(POWER_MODE_STOP, time_until_next_tx);

    /* Disable RTC wake-up */
    hal_rtc_disable_wakeup();

    /* If connected, request active parameters for data transfer */
    if (ble_peripheral_is_connected()) {
        ble_peripheral_request_conn_update(true);
    }

    return wakeup_source;
}

void ble_peripheral_process(void)
{
    /* Process BLE stack events */
    BTLE_StackTick();
}

peripheral_context_t* ble_peripheral_get_context(void)
{
    return &g_peripheral_ctx;
}

/*============================================================================
 * PRIVATE FUNCTIONS
 *============================================================================*/

static ble_error_t init_ble_stack(void)
{
    tBleStatus status;
    uint8_t bdaddr[6];
    
    /* Generate random static address based on peripheral ID */
    uint32_t random = hal_rng_get();
    bdaddr[0] = (random >> 0) & 0xFF;
    bdaddr[1] = (random >> 8) & 0xFF;
    bdaddr[2] = (random >> 16) & 0xFF;
    bdaddr[3] = (random >> 24) & 0xFF;
    bdaddr[4] = g_peripheral_ctx.peripheral_id;
    bdaddr[5] = 0xC0 | (g_peripheral_ctx.peripheral_id & 0x0F);  /* Static random address MSBs */

    /* Initialize BLE stack */
    status = aci_hal_write_config_data(
        CONFIG_DATA_PUBADDR_OFFSET,
        6,
        bdaddr
    );
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("ERROR: Write config data failed: 0x%02X\n", status);
        return BLE_ERROR_INIT;
    }

    /* Set TX power */
    status = aci_hal_set_tx_power_level(0, 24);  /* 0 dBm */
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("WARN: Set TX power failed: 0x%02X\n", status);
    }

    hal_debug_print("BLE stack initialized\n");

    return BLE_OK;
}

static ble_error_t init_gap(void)
{
    tBleStatus status;
    char device_name[PERIPHERAL_NAME_MAX_LEN];
    
    /* Create unique device name */
    snprintf(device_name, sizeof(device_name), "%s%d", 
             PERIPHERAL_NAME_PREFIX, g_peripheral_ctx.peripheral_id);

    /* Initialize GAP */
    status = aci_gap_init(
        GAP_PERIPHERAL_ROLE,
        0x00,  /* Privacy disabled */
        strlen(device_name),
        STATIC_RANDOM_ADDR,
        &g_gap_service_handle,
        &g_dev_name_char_handle,
        &g_appearance_char_handle
    );
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("ERROR: GAP init failed: 0x%02X\n", status);
        return BLE_ERROR_INIT;
    }

    /* Set device name */
    status = aci_gatt_update_char_value(
        g_gap_service_handle,
        g_dev_name_char_handle,
        0,
        strlen(device_name),
        (uint8_t*)device_name
    );
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("WARN: Set device name failed: 0x%02X\n", status);
    }

    /* Set authentication requirements (no security for this example) */
    status = aci_gap_set_authentication_requirement(
        NO_BONDING,
        MITM_PROTECTION_NOT_REQUIRED,
        SC_IS_NOT_SUPPORTED,
        KEYPRESS_IS_NOT_SUPPORTED,
        7,      /* Min encryption key size */
        16,     /* Max encryption key size */
        DONOT_USE_FIXED_PIN_FOR_PAIRING,
        0       /* Fixed PIN (not used) */
    );
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("WARN: Set auth requirement failed: 0x%02X\n", status);
    }

    hal_debug_print("GAP initialized: %s\n", device_name);

    return BLE_OK;
}

static ble_error_t init_gatt_service(void)
{
    tBleStatus status;
    Service_UUID_t service_uuid;
    Char_UUID_t char_uuid;

    /* Add custom service */
    service_uuid.Service_UUID_Type = UUID_TYPE_128;
    memcpy(service_uuid.Service_UUID_128.Value, g_service_uuid, 16);
    
    status = aci_gatt_add_service(
        UUID_TYPE_128,
        &service_uuid,
        PRIMARY_SERVICE,
        10,  /* Max attribute records */
        &g_service_handle
    );
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("ERROR: Add service failed: 0x%02X\n", status);
        return BLE_ERROR_GATT;
    }

    /* Add sensor data characteristic (Read + Notify) */
    char_uuid.Char_UUID_Type = UUID_TYPE_128;
    memcpy(char_uuid.Char_UUID_128.Value, g_data_char_uuid, 16);
    
    status = aci_gatt_add_char(
        g_service_handle,
        UUID_TYPE_128,
        &char_uuid,
        sizeof(sensor_data_t),
        CHAR_PROP_READ | CHAR_PROP_NOTIFY,
        ATTR_PERMISSION_NONE,
        GATT_NOTIFY_ATTRIBUTE_WRITE,
        16,  /* Encryption key size */
        1,   /* Variable length */
        &g_data_char_handle
    );
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("ERROR: Add data char failed: 0x%02X\n", status);
        return BLE_ERROR_GATT;
    }

    /* Add control characteristic (Write) */
    char_uuid.Char_UUID_Type = UUID_TYPE_128;
    memcpy(char_uuid.Char_UUID_128.Value, g_ctrl_char_uuid, 16);
    
    status = aci_gatt_add_char(
        g_service_handle,
        UUID_TYPE_128,
        &char_uuid,
        4,  /* Max length */
        CHAR_PROP_WRITE | CHAR_PROP_WRITE_NO_RSP,
        ATTR_PERMISSION_NONE,
        GATT_NOTIFY_ATTRIBUTE_WRITE,
        16,
        0,  /* Fixed length */
        &g_ctrl_char_handle
    );
    
    if (status != BLE_STATUS_SUCCESS) {
        hal_debug_print("ERROR: Add ctrl char failed: 0x%02X\n", status);
        return BLE_ERROR_GATT;
    }

    g_peripheral_ctx.service_handle = g_service_handle;
    g_peripheral_ctx.data_char_handle = g_data_char_handle;
    g_peripheral_ctx.ctrl_char_handle = g_ctrl_char_handle;

    hal_debug_print("GATT service initialized (handle: 0x%04X)\n", g_service_handle);

    return BLE_OK;
}

static void build_advertising_data(void)
{
    uint8_t idx = 0;
    char device_name[PERIPHERAL_NAME_MAX_LEN];

    snprintf(device_name, sizeof(device_name), "%s%d", 
             PERIPHERAL_NAME_PREFIX, g_peripheral_ctx.peripheral_id);

    /* Build advertising data */
    
    /* Flags */
    g_adv_data[idx++] = 2;                          /* Length */
    g_adv_data[idx++] = AD_TYPE_FLAGS;
    g_adv_data[idx++] = FLAG_BIT_LE_GENERAL_DISCOVERABLE_MODE | FLAG_BIT_BR_EDR_NOT_SUPPORTED;

    /* Complete 128-bit Service UUIDs */
    g_adv_data[idx++] = 17;                         /* Length */
    g_adv_data[idx++] = AD_TYPE_128_BIT_SERV_UUID_CMPLT_LIST;
    memcpy(&g_adv_data[idx], g_service_uuid, 16);
    idx += 16;

    g_adv_data_len = idx;

    /* Build scan response data */
    idx = 0;

    /* Complete Local Name */
    uint8_t name_len = strlen(device_name);
    g_scan_resp_data[idx++] = name_len + 1;         /* Length */
    g_scan_resp_data[idx++] = AD_TYPE_COMPLETE_LOCAL_NAME;
    memcpy(&g_scan_resp_data[idx], device_name, name_len);
    idx += name_len;

    /* Manufacturer Specific Data */
    g_scan_resp_data[idx++] = 4;                    /* Length */
    g_scan_resp_data[idx++] = AD_TYPE_MANUFACTURER_SPECIFIC_DATA;
    g_scan_resp_data[idx++] = (MANUFACTURER_ID & 0xFF);
    g_scan_resp_data[idx++] = (MANUFACTURER_ID >> 8);
    g_scan_resp_data[idx++] = g_peripheral_ctx.peripheral_id;

    g_scan_resp_len = idx;
}

/*============================================================================
 * BLE EVENT HANDLERS
 * These functions are called by the BLE stack when events occur
 *============================================================================*/

/**
 * @brief Handle connection complete event
 */
static void handle_connection_event(uint8_t conn_handle, const uint8_t *address)
{
    g_peripheral_ctx.conn_handle = conn_handle;
    g_peripheral_ctx.state = CONN_STATE_CONNECTED;
    g_peripheral_ctx.advertising = false;

    hal_debug_print("Connected: handle=%d, addr=%02X:%02X:%02X:%02X:%02X:%02X\n",
                    conn_handle,
                    address[5], address[4], address[3],
                    address[2], address[1], address[0]);

    /* Request LE 2M PHY for lower latency */
    ble_peripheral_request_phy_update();

    /* Notify application */
    if (g_peripheral_ctx.connection_callback) {
        g_peripheral_ctx.connection_callback(conn_handle, true);
    }
}

/**
 * @brief Handle disconnection complete event
 */
static void handle_disconnection_event(uint8_t conn_handle, uint8_t reason)
{
    g_peripheral_ctx.conn_handle = CONN_HANDLE_INVALID;
    g_peripheral_ctx.state = CONN_STATE_DISCONNECTED;
    g_peripheral_ctx.notifications_enabled = false;

    hal_debug_print("Disconnected: reason=0x%02X\n", reason);

    /* Notify application */
    if (g_peripheral_ctx.connection_callback) {
        g_peripheral_ctx.connection_callback(conn_handle, false);
    }

    /* Restart advertising */
    ble_peripheral_start_advertising(true);
}

/**
 * @brief Handle PHY update complete event
 */
static void handle_phy_update_event(uint8_t tx_phy, uint8_t rx_phy)
{
    g_peripheral_ctx.phy_tx = tx_phy;
    g_peripheral_ctx.phy_rx = rx_phy;

    hal_debug_print("PHY updated: TX=%d, RX=%d\n", tx_phy, rx_phy);
}

/**
 * @brief Handle connection parameter update event
 */
static void handle_conn_param_update_event(uint16_t interval, uint16_t latency, uint16_t timeout)
{
    hal_debug_print("Connection params: interval=%d (%.2fms), latency=%d, timeout=%d\n",
                    interval, interval * 1.25f, latency, timeout);
}

/**
 * @brief Handle notification enable/disable
 */
static void handle_notification_change(bool enabled)
{
    g_peripheral_ctx.notifications_enabled = enabled;
    g_peripheral_ctx.state = enabled ? CONN_STATE_READY : CONN_STATE_CONNECTED;

    hal_debug_print("Notifications %s\n", enabled ? "enabled" : "disabled");
}

/*============================================================================
 * BLE STACK CALLBACK HANDLERS
 * These are called by the BLE stack - implement in your application
 *============================================================================*/

/**
 * @brief Connection complete event callback
 */
void hci_le_connection_complete_event(uint8_t Status,
                                      uint16_t Connection_Handle,
                                      uint8_t Role,
                                      uint8_t Peer_Address_Type,
                                      uint8_t Peer_Address[6],
                                      uint16_t Conn_Interval,
                                      uint16_t Conn_Latency,
                                      uint16_t Supervision_Timeout,
                                      uint8_t Master_Clock_Accuracy)
{
    if (Status == BLE_STATUS_SUCCESS) {
        handle_connection_event((uint8_t)Connection_Handle, Peer_Address);
    } else {
        hal_debug_print("Connection failed: 0x%02X\n", Status);
    }
}

/**
 * @brief Enhanced connection complete event callback (BLE 5.0)
 */
void hci_le_enhanced_connection_complete_event(uint8_t Status,
                                               uint16_t Connection_Handle,
                                               uint8_t Role,
                                               uint8_t Peer_Address_Type,
                                               uint8_t Peer_Address[6],
                                               uint8_t Local_Resolvable_Private_Address[6],
                                               uint8_t Peer_Resolvable_Private_Address[6],
                                               uint16_t Conn_Interval,
                                               uint16_t Conn_Latency,
                                               uint16_t Supervision_Timeout,
                                               uint8_t Master_Clock_Accuracy)
{
    if (Status == BLE_STATUS_SUCCESS) {
        handle_connection_event((uint8_t)Connection_Handle, Peer_Address);
    }
}

/**
 * @brief Disconnection complete event callback
 */
void hci_disconnection_complete_event(uint8_t Status,
                                      uint16_t Connection_Handle,
                                      uint8_t Reason)
{
    if (Status == BLE_STATUS_SUCCESS) {
        handle_disconnection_event((uint8_t)Connection_Handle, Reason);
    }
}

/**
 * @brief PHY update complete event callback
 */
void hci_le_phy_update_complete_event(uint8_t Status,
                                      uint16_t Connection_Handle,
                                      uint8_t TX_PHY,
                                      uint8_t RX_PHY)
{
    if (Status == BLE_STATUS_SUCCESS) {
        handle_phy_update_event(TX_PHY, RX_PHY);
    }
}

/**
 * @brief Connection parameter update complete callback
 */
void hci_le_connection_update_complete_event(uint8_t Status,
                                             uint16_t Connection_Handle,
                                             uint16_t Conn_Interval,
                                             uint16_t Conn_Latency,
                                             uint16_t Supervision_Timeout)
{
    if (Status == BLE_STATUS_SUCCESS) {
        handle_conn_param_update_event(Conn_Interval, Conn_Latency, Supervision_Timeout);
    }
}

/**
 * @brief GATT attribute modified event callback
 */
void aci_gatt_attribute_modified_event(uint16_t Connection_Handle,
                                       uint16_t Attr_Handle,
                                       uint16_t Offset,
                                       uint16_t Attr_Data_Length,
                                       uint8_t Attr_Data[])
{
    /* Check if this is CCCD modification (notifications enable/disable) */
    /* CCCD is at characteristic handle + 2 */
    if (Attr_Handle == g_data_char_handle + 2) {
        uint16_t cccd_value = Attr_Data[0] | ((uint16_t)Attr_Data[1] << 8);
        handle_notification_change(cccd_value == 0x0001);
    }
    
    /* Check if this is control characteristic write */
    if (Attr_Handle == g_ctrl_char_handle + 1) {
        hal_debug_print("Received control command: 0x%02X\n", Attr_Data[0]);
        /* Handle control commands here */
    }
}

/**
 * @brief GATT TX pool available event
 */
void aci_gatt_tx_pool_available_event(uint16_t Connection_Handle,
                                      uint16_t Available_Buffers)
{
    /* TX buffer available - can send more data if needed */
}
