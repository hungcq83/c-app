/**
 * @file ble_central.c
 * @brief BLE Central Device Implementation for STM32WB07
 * 
 * This file implements a BLE 5.0 central that:
 * - Scans and connects to up to 6 peripheral devices
 * - Receives sensor data notifications every 10 seconds
 * - Manages multiple connections efficiently
 * - Uses LE 2M PHY for minimum latency
 * - Optimizes power by adjusting connection parameters
 */

#include "ble_central.h"
#include "stm32wb07_hal.h"
#include <string.h>
#include <stdio.h>

/*============================================================================
 * BLE STACK INCLUDES (STM32WB07 Specific)
 *============================================================================*/

/* Note: These are placeholder includes - actual includes depend on ST's BLE stack */
/* #include "bluenrg_lp_stack.h" */
/* #include "bluenrg_lp_gap.h" */
/* #include "bluenrg_lp_gatt.h" */

/*============================================================================
 * PRIVATE DEFINES
 *============================================================================*/

/* Maximum pending connection attempts */
#define MAX_PENDING_CONNECTIONS     2

/* Service discovery timeout */
#define DISCOVERY_TIMEOUT_MS        5000

/* Connection attempt timeout */
#define CONNECTION_TIMEOUT_MS       10000

/*============================================================================
 * PRIVATE VARIABLES
 *============================================================================*/

static central_context_t g_central_ctx;
static bool g_initialized = false;

/* Target addresses for connection */
static struct {
    uint8_t address[6];
    uint8_t address_type;
    bool pending;
} g_pending_connections[MAX_PENDING_CONNECTIONS];

/* Name pattern for auto-connect */
static char g_target_name_pattern[PERIPHERAL_NAME_MAX_LEN];
static bool g_auto_connect_enabled = false;

/* Service UUID for filtering */
static const uint8_t g_target_service_uuid[16] = CUSTOM_SERVICE_UUID;
static const uint8_t g_data_char_uuid[16] = SENSOR_DATA_CHAR_UUID;
static const uint8_t g_ctrl_char_uuid[16] = CONTROL_CHAR_UUID;

/*============================================================================
 * PRIVATE FUNCTION DECLARATIONS
 *============================================================================*/

static ble_error_t init_ble_stack(void);
static ble_error_t init_gap(void);
static int find_peripheral_by_handle(uint8_t conn_handle);
static int find_free_peripheral_slot(void);
static void handle_scan_result(const uint8_t *address, uint8_t address_type,
                               int8_t rssi, const uint8_t *data, uint8_t data_len);
static void handle_connection_complete(uint8_t status, uint8_t conn_handle,
                                       const uint8_t *address, uint8_t address_type);
static void handle_disconnection(uint8_t conn_handle, uint8_t reason);
static void handle_discovery_complete(uint8_t conn_handle, uint8_t status);
static void handle_notification_received(uint8_t conn_handle, uint16_t attr_handle,
                                         const uint8_t *data, uint16_t len);
static void handle_phy_update(uint8_t conn_handle, uint8_t tx_phy, uint8_t rx_phy);
static bool is_target_device(const uint8_t *adv_data, uint8_t adv_len);
static void process_received_data(uint8_t conn_handle, const sensor_data_t *data);

/*============================================================================
 * PUBLIC FUNCTIONS
 *============================================================================*/

ble_error_t ble_central_init(data_received_cb_t data_cb,
                             connection_cb_t conn_cb,
                             error_cb_t err_cb)
{
    ble_error_t ret;

    if (g_initialized) {
        return BLE_ERROR_INIT;
    }

    /* Clear context */
    memset(&g_central_ctx, 0, sizeof(g_central_ctx));
    memset(g_pending_connections, 0, sizeof(g_pending_connections));

    /* Initialize context */
    for (int i = 0; i < MAX_NUM_CONNECTIONS; i++) {
        g_central_ctx.peripherals[i].conn_handle = CONN_HANDLE_INVALID;
        g_central_ctx.peripherals[i].state = CONN_STATE_DISCONNECTED;
    }

    g_central_ctx.data_callback = data_cb;
    g_central_ctx.connection_callback = conn_cb;
    g_central_ctx.error_callback = err_cb;
    g_central_ctx.power_mode = POWER_MODE_RUN;

    /* Initialize hardware */
    if (hal_system_init() != 0) {
        return BLE_ERROR_INIT;
    }

    /* Initialize RTC */
    if (hal_rtc_init() != 0) {
        return BLE_ERROR_INIT;
    }

    /* Initialize RNG */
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

    g_initialized = true;

    hal_debug_print("Central initialized\n");

    return BLE_OK;
}

void ble_central_deinit(void)
{
    if (!g_initialized) {
        return;
    }

    /* Stop scanning */
    ble_central_stop_scan();

    /* Disconnect all */
    ble_central_disconnect_all();

    g_initialized = false;
}

ble_error_t ble_central_start_scan(uint32_t duration_ms)
{
    if (!g_initialized) {
        return BLE_ERROR_INIT;
    }

    if (g_central_ctx.scanning) {
        return BLE_OK;
    }

    /*
     * Configure scanning parameters
     * 
     * STM32WB07 BLE Stack API Calls (Placeholder):
     * 
     * ret = aci_gap_set_scan_configuration(
     *     DUPLICATE_FILTER_ENABLED,
     *     SCAN_ACCEPT_ALL,        // Accept all advertisements
     *     LE_1M_PHY_BIT,          // Scan on 1M PHY
     *     SCAN_TYPE_ACTIVE,       // Active scanning
     *     SCAN_INTERVAL,          // Scan interval
     *     SCAN_WINDOW             // Scan window
     * );
     * 
     * ret = aci_gap_start_procedure(
     *     GAP_GENERAL_DISCOVERY_PROC,
     *     LE_1M_PHY_BIT,
     *     duration_ms / 10,       // Duration in 10ms units
     *     0                       // No timeout
     * );
     */

    g_central_ctx.scanning = true;

    hal_debug_print("Scanning started (duration=%lu ms)\n", duration_ms);

    return BLE_OK;
}

ble_error_t ble_central_stop_scan(void)
{
    if (!g_initialized || !g_central_ctx.scanning) {
        return BLE_OK;
    }

    /*
     * STM32WB07 BLE Stack API Call (Placeholder):
     * ret = aci_gap_terminate_proc(GAP_GENERAL_DISCOVERY_PROC);
     */

    g_central_ctx.scanning = false;

    hal_debug_print("Scanning stopped\n");

    return BLE_OK;
}

bool ble_central_is_scanning(void)
{
    return g_central_ctx.scanning;
}

ble_error_t ble_central_connect(const uint8_t *address, uint8_t address_type)
{
    if (!g_initialized) {
        return BLE_ERROR_INIT;
    }

    if (g_central_ctx.connected_count >= MAX_NUM_CONNECTIONS) {
        return BLE_ERROR_NO_RESOURCES;
    }

    /* Check if already connected to this device */
    for (int i = 0; i < MAX_NUM_CONNECTIONS; i++) {
        if (g_central_ctx.peripherals[i].state >= CONN_STATE_CONNECTING &&
            memcmp(g_central_ctx.peripherals[i].address, address, 6) == 0) {
            return BLE_OK; /* Already connected or connecting */
        }
    }

    /* Stop scanning before connecting */
    ble_central_stop_scan();

    /*
     * Initiate connection
     * 
     * STM32WB07 BLE Stack API Call (Placeholder):
     * 
     * ret = aci_gap_create_connection(
     *     LE_1M_PHY_BIT,                    // Initiating PHY
     *     address_type,                      // Peer address type
     *     address,                           // Peer address
     *     PUBLIC_ADDR,                       // Own address type
     *     CONN_INTERVAL_ACTIVE_MIN,          // Connection interval min
     *     CONN_INTERVAL_ACTIVE_MAX,          // Connection interval max
     *     SLAVE_LATENCY_ACTIVE,              // Slave latency
     *     SUPERVISION_TIMEOUT,               // Supervision timeout
     *     CE_LENGTH_MIN,                     // CE length min
     *     CE_LENGTH_MAX                      // CE length max
     * );
     */

    /* Find free slot and mark as connecting */
    int slot = find_free_peripheral_slot();
    if (slot < 0) {
        return BLE_ERROR_NO_RESOURCES;
    }

    memcpy(g_central_ctx.peripherals[slot].address, address, 6);
    g_central_ctx.peripherals[slot].address_type = address_type;
    g_central_ctx.peripherals[slot].state = CONN_STATE_CONNECTING;

    hal_debug_print("Connecting to %02X:%02X:%02X:%02X:%02X:%02X\n",
                    address[5], address[4], address[3],
                    address[2], address[1], address[0]);

    return BLE_OK;
}

ble_error_t ble_central_connect_by_name(const char *name_pattern)
{
    if (!g_initialized) {
        return BLE_ERROR_INIT;
    }

    strncpy(g_target_name_pattern, name_pattern, PERIPHERAL_NAME_MAX_LEN - 1);
    g_target_name_pattern[PERIPHERAL_NAME_MAX_LEN - 1] = '\0';
    g_auto_connect_enabled = true;

    /* Start scanning to find matching devices */
    return ble_central_start_scan(0);
}

ble_error_t ble_central_disconnect(uint8_t conn_id)
{
    if (!g_initialized) {
        return BLE_ERROR_INIT;
    }

    if (conn_id >= MAX_NUM_CONNECTIONS) {
        return BLE_ERROR_INVALID_PARAM;
    }

    peripheral_info_t *peripheral = &g_central_ctx.peripherals[conn_id];
    
    if (peripheral->state < CONN_STATE_CONNECTED) {
        return BLE_OK;
    }

    /*
     * STM32WB07 BLE Stack API Call (Placeholder):
     * ret = aci_gap_terminate(peripheral->conn_handle,
     *                         HCI_REMOTE_USER_TERMINATED_CONNECTION);
     */

    return BLE_OK;
}

ble_error_t ble_central_disconnect_all(void)
{
    for (int i = 0; i < MAX_NUM_CONNECTIONS; i++) {
        ble_central_disconnect(i);
    }
    return BLE_OK;
}

uint8_t ble_central_get_connection_count(void)
{
    return g_central_ctx.connected_count;
}

const peripheral_info_t* ble_central_get_peripheral_info(uint8_t conn_id)
{
    if (conn_id >= MAX_NUM_CONNECTIONS) {
        return NULL;
    }
    return &g_central_ctx.peripherals[conn_id];
}

ble_error_t ble_central_request_conn_update(uint8_t conn_id, bool active_mode)
{
    if (conn_id >= MAX_NUM_CONNECTIONS) {
        return BLE_ERROR_INVALID_PARAM;
    }

    peripheral_info_t *peripheral = &g_central_ctx.peripherals[conn_id];
    
    if (peripheral->state < CONN_STATE_CONNECTED) {
        return BLE_ERROR_CONNECTION;
    }

    uint16_t interval_min, interval_max;
    uint16_t latency;

    if (active_mode) {
        interval_min = CONN_INTERVAL_ACTIVE_MIN;
        interval_max = CONN_INTERVAL_ACTIVE_MAX;
        latency = SLAVE_LATENCY_ACTIVE;
    } else {
        interval_min = CONN_INTERVAL_IDLE_MIN;
        interval_max = CONN_INTERVAL_IDLE_MAX;
        latency = SLAVE_LATENCY_IDLE;
    }

    /*
     * STM32WB07 BLE Stack API Call (Placeholder):
     * ret = aci_gap_start_connection_update(
     *     peripheral->conn_handle,
     *     interval_min,
     *     interval_max,
     *     latency,
     *     SUPERVISION_TIMEOUT,
     *     CE_LENGTH_MIN,
     *     CE_LENGTH_MAX
     * );
     */

    return BLE_OK;
}

ble_error_t ble_central_request_phy_update(uint8_t conn_id)
{
    if (conn_id >= MAX_NUM_CONNECTIONS) {
        return BLE_ERROR_INVALID_PARAM;
    }

    peripheral_info_t *peripheral = &g_central_ctx.peripherals[conn_id];
    
    if (peripheral->state < CONN_STATE_CONNECTED) {
        return BLE_ERROR_CONNECTION;
    }

    /*
     * STM32WB07 BLE Stack API Call (Placeholder):
     * ret = hci_le_set_phy(
     *     peripheral->conn_handle,
     *     0,                    // All PHYs
     *     PREFERRED_PHY_TX,     // LE 2M
     *     PREFERRED_PHY_RX,     // LE 2M
     *     PHY_OPTIONS
     * );
     */

    return BLE_OK;
}

ble_error_t ble_central_discover_services(uint8_t conn_id)
{
    if (conn_id >= MAX_NUM_CONNECTIONS) {
        return BLE_ERROR_INVALID_PARAM;
    }

    peripheral_info_t *peripheral = &g_central_ctx.peripherals[conn_id];
    
    if (peripheral->state != CONN_STATE_CONNECTED) {
        return BLE_ERROR_CONNECTION;
    }

    peripheral->state = CONN_STATE_DISCOVERING;
    g_central_ctx.discovering_count++;

    /*
     * Start service discovery
     * 
     * STM32WB07 BLE Stack API Call (Placeholder):
     * 
     * UUID_t service_uuid;
     * service_uuid.UUID_Type = UUID_TYPE_128;
     * memcpy(service_uuid.UUID_128, g_target_service_uuid, 16);
     * 
     * ret = aci_gatt_disc_primary_service_by_uuid(
     *     peripheral->conn_handle,
     *     UUID_TYPE_128,
     *     &service_uuid
     * );
     */

    hal_debug_print("Starting service discovery for conn %d\n", conn_id);

    return BLE_OK;
}

ble_error_t ble_central_enable_notifications(uint8_t conn_id)
{
    if (conn_id >= MAX_NUM_CONNECTIONS) {
        return BLE_ERROR_INVALID_PARAM;
    }

    peripheral_info_t *peripheral = &g_central_ctx.peripherals[conn_id];
    
    if (peripheral->state != CONN_STATE_READY &&
        peripheral->state != CONN_STATE_CONNECTED) {
        return BLE_ERROR_CONNECTION;
    }

    if (peripheral->cccd_handle == 0) {
        return BLE_ERROR_GATT;
    }

    /*
     * Write to CCCD to enable notifications
     * 
     * STM32WB07 BLE Stack API Call (Placeholder):
     * 
     * uint8_t enable_notif[2] = {0x01, 0x00};  // Enable notifications
     * 
     * ret = aci_gatt_write_char_desc(
     *     peripheral->conn_handle,
     *     peripheral->cccd_handle,
     *     2,
     *     enable_notif
     * );
     */

    peripheral->notifications_enabled = true;

    hal_debug_print("Enabled notifications for conn %d\n", conn_id);

    return BLE_OK;
}

ble_error_t ble_central_disable_notifications(uint8_t conn_id)
{
    if (conn_id >= MAX_NUM_CONNECTIONS) {
        return BLE_ERROR_INVALID_PARAM;
    }

    peripheral_info_t *peripheral = &g_central_ctx.peripherals[conn_id];

    if (peripheral->cccd_handle == 0) {
        return BLE_ERROR_GATT;
    }

    /*
     * Write to CCCD to disable notifications
     * 
     * uint8_t disable_notif[2] = {0x00, 0x00};
     * 
     * ret = aci_gatt_write_char_desc(
     *     peripheral->conn_handle,
     *     peripheral->cccd_handle,
     *     2,
     *     disable_notif
     * );
     */

    peripheral->notifications_enabled = false;

    return BLE_OK;
}

ble_error_t ble_central_send_command(uint8_t conn_id, uint8_t cmd,
                                     const uint8_t *data, uint16_t len)
{
    if (conn_id >= MAX_NUM_CONNECTIONS) {
        return BLE_ERROR_INVALID_PARAM;
    }

    peripheral_info_t *peripheral = &g_central_ctx.peripherals[conn_id];

    if (peripheral->state < CONN_STATE_CONNECTED) {
        return BLE_ERROR_CONNECTION;
    }

    if (peripheral->ctrl_char_handle == 0) {
        return BLE_ERROR_GATT;
    }

    /* Build command packet */
    uint8_t cmd_data[4 + MAX_NOTIFICATION_SIZE];
    cmd_data[0] = cmd;
    
    if (data && len > 0) {
        uint16_t copy_len = MIN(len, sizeof(cmd_data) - 1);
        memcpy(&cmd_data[1], data, copy_len);
        len = copy_len + 1;
    } else {
        len = 1;
    }

    /*
     * Write command to control characteristic (no response)
     * 
     * STM32WB07 BLE Stack API Call (Placeholder):
     * 
     * ret = aci_gatt_write_without_resp(
     *     peripheral->conn_handle,
     *     peripheral->ctrl_char_handle + 1,  // Value handle
     *     len,
     *     cmd_data
     * );
     */

    return BLE_OK;
}

ble_error_t ble_central_set_power_mode(power_mode_t mode)
{
    g_central_ctx.power_mode = mode;
    
    /* Adjust all connection parameters based on mode */
    for (int i = 0; i < MAX_NUM_CONNECTIONS; i++) {
        if (g_central_ctx.peripherals[i].state >= CONN_STATE_CONNECTED) {
            ble_central_request_conn_update(i, mode == POWER_MODE_RUN);
        }
    }

    return BLE_OK;
}

power_mode_t ble_central_get_power_mode(void)
{
    return g_central_ctx.power_mode;
}

void ble_central_process(void)
{
    /*
     * Process BLE stack events
     * 
     * Placeholder for actual BLE event processing:
     * hci_user_evt_proc();
     */
    
    /* Check for connection timeouts */
    uint32_t current_time = hal_get_tick_ms();
    
    for (int i = 0; i < MAX_NUM_CONNECTIONS; i++) {
        peripheral_info_t *peripheral = &g_central_ctx.peripherals[i];
        
        /* Check for stale connections (no data for too long) */
        if (peripheral->state == CONN_STATE_READY) {
            if (current_time - peripheral->last_data_time > 60000) {  /* 1 minute */
                hal_debug_print("WARN: No data from peripheral %d for 60s\n", i);
            }
        }
    }
}

central_context_t* ble_central_get_context(void)
{
    return &g_central_ctx;
}

/*============================================================================
 * PRIVATE FUNCTIONS
 *============================================================================*/

static ble_error_t init_ble_stack(void)
{
    /*
     * Initialize the BLE stack for STM32WB07
     * 
     * BlueNRG_Stack_Init_Params_t init_params = {
     *     .num_links = MAX_NUM_CONNECTIONS,
     *     .att_mtu = MAX_ATT_MTU,
     *     ...
     * };
     * 
     * ret = BlueNRG_Stack_Initialization(&init_params);
     */

    hal_debug_print("BLE stack initialized\n");

    return BLE_OK;
}

static ble_error_t init_gap(void)
{
    /*
     * Initialize GAP for central role
     * 
     * ret = aci_gap_init(
     *     GAP_CENTRAL_ROLE,
     *     PRIVACY_DISABLED,
     *     strlen(CENTRAL_DEVICE_NAME),
     *     PUBLIC_ADDR,
     *     ...
     * );
     */

    hal_debug_print("GAP initialized: %s\n", CENTRAL_DEVICE_NAME);

    return BLE_OK;
}

static int find_peripheral_by_handle(uint8_t conn_handle)
{
    for (int i = 0; i < MAX_NUM_CONNECTIONS; i++) {
        if (g_central_ctx.peripherals[i].conn_handle == conn_handle) {
            return i;
        }
    }
    return -1;
}

static int find_free_peripheral_slot(void)
{
    for (int i = 0; i < MAX_NUM_CONNECTIONS; i++) {
        if (g_central_ctx.peripherals[i].state == CONN_STATE_DISCONNECTED) {
            return i;
        }
    }
    return -1;
}

static bool is_target_device(const uint8_t *adv_data, uint8_t adv_len)
{
    /* Parse advertising data to find service UUID or device name */
    uint8_t idx = 0;
    
    while (idx < adv_len) {
        uint8_t len = adv_data[idx];
        if (len == 0 || idx + len >= adv_len) {
            break;
        }
        
        uint8_t type = adv_data[idx + 1];
        
        /* Check for complete 128-bit service UUID */
        if (type == 0x07 && len == 17) {
            if (memcmp(&adv_data[idx + 2], g_target_service_uuid, 16) == 0) {
                return true;
            }
        }
        
        /* Check for device name if auto-connect by name is enabled */
        if (g_auto_connect_enabled && (type == 0x09 || type == 0x08)) {
            char name[32];
            uint8_t name_len = len - 1;
            if (name_len >= sizeof(name)) {
                name_len = sizeof(name) - 1;
            }
            memcpy(name, &adv_data[idx + 2], name_len);
            name[name_len] = '\0';
            
            if (strstr(name, g_target_name_pattern) != NULL) {
                return true;
            }
        }
        
        idx += len + 1;
    }
    
    return false;
}

static void handle_scan_result(const uint8_t *address, uint8_t address_type,
                               int8_t rssi, const uint8_t *data, uint8_t data_len)
{
    /* Check if this is a target device */
    if (!is_target_device(data, data_len)) {
        return;
    }

    /* Check if already connected */
    for (int i = 0; i < MAX_NUM_CONNECTIONS; i++) {
        if (g_central_ctx.peripherals[i].state >= CONN_STATE_CONNECTING &&
            memcmp(g_central_ctx.peripherals[i].address, address, 6) == 0) {
            return; /* Already connected or connecting */
        }
    }

    hal_debug_print("Found target device: %02X:%02X:%02X:%02X:%02X:%02X (RSSI=%d)\n",
                    address[5], address[4], address[3],
                    address[2], address[1], address[0], rssi);

    /* Connect if we have room */
    if (g_central_ctx.connected_count < MAX_NUM_CONNECTIONS) {
        ble_central_connect(address, address_type);
    }
}

static void handle_connection_complete(uint8_t status, uint8_t conn_handle,
                                       const uint8_t *address, uint8_t address_type)
{
    int slot = -1;

    /* Find the peripheral slot for this address */
    for (int i = 0; i < MAX_NUM_CONNECTIONS; i++) {
        if (g_central_ctx.peripherals[i].state == CONN_STATE_CONNECTING &&
            memcmp(g_central_ctx.peripherals[i].address, address, 6) == 0) {
            slot = i;
            break;
        }
    }

    if (slot < 0) {
        /* Unknown connection, find free slot */
        slot = find_free_peripheral_slot();
        if (slot < 0) {
            hal_debug_print("ERROR: No free slot for connection\n");
            return;
        }
        memcpy(g_central_ctx.peripherals[slot].address, address, 6);
        g_central_ctx.peripherals[slot].address_type = address_type;
    }

    peripheral_info_t *peripheral = &g_central_ctx.peripherals[slot];

    if (status == 0) {
        peripheral->conn_handle = conn_handle;
        peripheral->state = CONN_STATE_CONNECTED;
        peripheral->last_data_time = hal_get_tick_ms();
        g_central_ctx.connected_count++;

        hal_debug_print("Connected to peripheral %d (handle=%d)\n", slot, conn_handle);

        /* Request LE 2M PHY */
        ble_central_request_phy_update(slot);

        /* Start service discovery */
        ble_central_discover_services(slot);

        /* Notify application */
        if (g_central_ctx.connection_callback) {
            g_central_ctx.connection_callback(slot, true);
        }
    } else {
        peripheral->state = CONN_STATE_ERROR;
        hal_debug_print("Connection failed: status=0x%02X\n", status);

        if (g_central_ctx.error_callback) {
            g_central_ctx.error_callback(BLE_ERROR_CONNECTION);
        }
    }

    /* Resume scanning if not all peripherals connected */
    if (g_auto_connect_enabled && 
        g_central_ctx.connected_count < MAX_NUM_CONNECTIONS) {
        ble_central_start_scan(0);
    }
}

static void handle_disconnection(uint8_t conn_handle, uint8_t reason)
{
    int slot = find_peripheral_by_handle(conn_handle);
    
    if (slot < 0) {
        return;
    }

    peripheral_info_t *peripheral = &g_central_ctx.peripherals[slot];

    hal_debug_print("Peripheral %d disconnected (reason=0x%02X)\n", slot, reason);

    /* Reset peripheral state */
    peripheral->conn_handle = CONN_HANDLE_INVALID;
    peripheral->state = CONN_STATE_DISCONNECTED;
    peripheral->notifications_enabled = false;
    peripheral->service_handle = 0;
    peripheral->data_char_handle = 0;
    peripheral->ctrl_char_handle = 0;
    peripheral->cccd_handle = 0;

    if (g_central_ctx.connected_count > 0) {
        g_central_ctx.connected_count--;
    }

    /* Notify application */
    if (g_central_ctx.connection_callback) {
        g_central_ctx.connection_callback(slot, false);
    }

    /* Try to reconnect if auto-connect is enabled */
    if (g_auto_connect_enabled) {
        ble_central_connect(peripheral->address, peripheral->address_type);
    }
}

static void handle_discovery_complete(uint8_t conn_handle, uint8_t status)
{
    int slot = find_peripheral_by_handle(conn_handle);
    
    if (slot < 0) {
        return;
    }

    peripheral_info_t *peripheral = &g_central_ctx.peripherals[slot];

    if (g_central_ctx.discovering_count > 0) {
        g_central_ctx.discovering_count--;
    }

    if (status == 0) {
        peripheral->state = CONN_STATE_READY;
        
        hal_debug_print("Discovery complete for peripheral %d\n", slot);
        hal_debug_print("  Service handle: 0x%04X\n", peripheral->service_handle);
        hal_debug_print("  Data char handle: 0x%04X\n", peripheral->data_char_handle);
        hal_debug_print("  Ctrl char handle: 0x%04X\n", peripheral->ctrl_char_handle);

        /* Enable notifications */
        ble_central_enable_notifications(slot);

        /* Switch to idle connection parameters to save power */
        ble_central_request_conn_update(slot, false);
    } else {
        peripheral->state = CONN_STATE_ERROR;
        
        hal_debug_print("Discovery failed for peripheral %d (status=0x%02X)\n", 
                        slot, status);
    }
}

static void handle_notification_received(uint8_t conn_handle, uint16_t attr_handle,
                                         const uint8_t *data, uint16_t len)
{
    int slot = find_peripheral_by_handle(conn_handle);
    
    if (slot < 0) {
        return;
    }

    peripheral_info_t *peripheral = &g_central_ctx.peripherals[slot];

    /* Verify this is the data characteristic */
    if (attr_handle != peripheral->data_char_handle + 1) {
        return;
    }

    /* Verify data length */
    if (len != sizeof(sensor_data_t)) {
        hal_debug_print("WARN: Invalid data length from peripheral %d\n", slot);
        return;
    }

    /* Process received data */
    const sensor_data_t *sensor_data = (const sensor_data_t *)data;
    process_received_data(conn_handle, sensor_data);

    /* Update statistics */
    peripheral->last_data_time = hal_get_tick_ms();
    peripheral->packets_received++;

    /* Notify application */
    if (g_central_ctx.data_callback) {
        g_central_ctx.data_callback(slot, (uint8_t *)data, len);
    }
}

static void handle_phy_update(uint8_t conn_handle, uint8_t tx_phy, uint8_t rx_phy)
{
    int slot = find_peripheral_by_handle(conn_handle);
    
    if (slot < 0) {
        return;
    }

    peripheral_info_t *peripheral = &g_central_ctx.peripherals[slot];
    peripheral->phy_tx = tx_phy;
    peripheral->phy_rx = rx_phy;

    hal_debug_print("Peripheral %d PHY updated: TX=%d, RX=%d\n", slot, tx_phy, rx_phy);
}

static void process_received_data(uint8_t conn_handle, const sensor_data_t *data)
{
    /* Verify checksum */
    uint8_t calculated_checksum = calc_checksum((const uint8_t *)data, 
                                                sizeof(sensor_data_t) - 1);
    
    if (calculated_checksum != data->checksum) {
        hal_debug_print("WARN: Checksum mismatch (expected=0x%02X, got=0x%02X)\n",
                        calculated_checksum, data->checksum);
        return;
    }

    /* Log received data */
    hal_debug_print("Data from peripheral %d:\n", data->peripheral_id);
    hal_debug_print("  Temperature: %.2f C\n", data->temperature / 100.0f);
    hal_debug_print("  Humidity: %.2f %%\n", data->humidity / 100.0f);
    hal_debug_print("  Pressure: %.1f hPa\n", data->pressure / 10.0f);
    hal_debug_print("  Battery: %d mV\n", data->battery_mv);
    
    if (data->status & STATUS_FLAG_LOW_BATTERY) {
        hal_debug_print("  WARNING: Low battery!\n");
    }
}

/*============================================================================
 * BLE STACK CALLBACK HANDLERS
 *============================================================================*/

/*
 * These would be registered with the BLE stack:
 * 
 * void hci_le_connection_complete_event(...)
 * {
 *     handle_connection_complete(Status, Connection_Handle, 
 *                                Peer_Address, Peer_Address_Type);
 * }
 * 
 * void hci_disconnection_complete_event(...)
 * {
 *     handle_disconnection(Connection_Handle, Reason);
 * }
 * 
 * void aci_gap_proc_complete_event(uint8_t Procedure_Code, uint8_t Status, ...)
 * {
 *     if (Procedure_Code == GAP_GENERAL_DISCOVERY_PROC) {
 *         g_central_ctx.scanning = false;
 *     }
 * }
 * 
 * void hci_le_advertising_report_event(...)
 * {
 *     handle_scan_result(Address, Address_Type, RSSI, Data, Data_Length);
 * }
 * 
 * void aci_gatt_proc_complete_event(uint16_t Connection_Handle, uint8_t Error_Code)
 * {
 *     handle_discovery_complete(Connection_Handle, Error_Code);
 * }
 * 
 * void aci_gatt_notification_event(uint16_t Connection_Handle,
 *                                  uint16_t Attribute_Handle,
 *                                  uint8_t Attribute_Value_Length,
 *                                  uint8_t Attribute_Value[])
 * {
 *     handle_notification_received(Connection_Handle, Attribute_Handle,
 *                                  Attribute_Value, Attribute_Value_Length);
 * }
 * 
 * void hci_le_phy_update_complete_event(...)
 * {
 *     handle_phy_update(Connection_Handle, TX_PHY, RX_PHY);
 * }
 */
