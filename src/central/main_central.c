/**
 * @file main_central.c
 * @brief Main application for BLE Central Device (STM32WB07)
 * 
 * This application implements a BLE 5.0 central hub that:
 * - Connects to up to 6 peripheral sensor devices
 * - Receives data notifications every 10 seconds
 * - Manages connections and reconnects on failure
 * - Optimizes power consumption
 * 
 * Power Optimization Strategy for Central:
 * 1. Use long connection intervals (1 second) during idle periods
 * 2. Data arrives via notifications - no polling needed
 * 3. Enter STOP mode between connection events
 * 4. BLE radio wakes CPU only when data arrives
 */

#include "ble_central.h"
#include "stm32wb07_hal.h"
#include <string.h>
#include <stdio.h>

/*============================================================================
 * CONFIGURATION
 *============================================================================*/

/* Expected number of peripherals */
#define EXPECTED_PERIPHERALS        6

/* Reconnection attempt interval */
#define RECONNECT_INTERVAL_MS       5000

/* Data timeout - rescan if no data received */
#define DATA_TIMEOUT_MS             30000

/* Debug output enable */
#define DEBUG_ENABLED               1

/*============================================================================
 * APPLICATION STATES
 *============================================================================*/

typedef enum {
    APP_STATE_INIT,
    APP_STATE_SCANNING,
    APP_STATE_CONNECTING,
    APP_STATE_RUNNING,
    APP_STATE_LOW_POWER,
    APP_STATE_ERROR
} app_state_t;

/*============================================================================
 * PRIVATE VARIABLES
 *============================================================================*/

static app_state_t g_app_state = APP_STATE_INIT;

/* Statistics per peripheral */
typedef struct {
    uint32_t packets_received;
    uint32_t last_packet_time;
    int16_t  last_temperature;
    uint16_t last_battery;
    bool     connected;
} peripheral_stats_t;

static peripheral_stats_t g_stats[MAX_NUM_CONNECTIONS];

/* Aggregated data buffer */
static sensor_data_t g_sensor_data[MAX_NUM_CONNECTIONS];
static bool g_data_updated[MAX_NUM_CONNECTIONS];

/*============================================================================
 * PRIVATE FUNCTION DECLARATIONS
 *============================================================================*/

static void app_init(void);
static void app_main_loop(void);
static void on_data_received(uint8_t conn_id, uint8_t *data, uint16_t len);
static void on_connection_change(uint8_t conn_id, bool connected);
static void on_error(ble_error_t error);
static void print_status(void);
static void check_connections(void);
static void process_aggregated_data(void);

/*============================================================================
 * MAIN ENTRY POINT
 *============================================================================*/

int main(void)
{
    /* Initialize application */
    app_init();

    /* Main loop */
    while (1) {
        app_main_loop();
    }

    return 0;
}

/*============================================================================
 * APPLICATION INITIALIZATION
 *============================================================================*/

static void app_init(void)
{
    ble_error_t ret;

    /* Initialize debug output */
    hal_uart_init(115200);
    hal_debug_print("\n\n========================================\n");
    hal_debug_print("=== BLE Central Hub Starting ===\n");
    hal_debug_print("========================================\n\n");

    /* Initialize power management */
    power_config_t power_cfg = {
        .enable_deepstop = true,
        .retain_sram = true,
        .retain_registers = true,
        .wakeup_sources = WAKEUP_SOURCE_RTC | WAKEUP_SOURCE_BLE
    };
    
    if (hal_power_init(&power_cfg) != 0) {
        hal_debug_print("ERROR: Power init failed\n");
        g_app_state = APP_STATE_ERROR;
        return;
    }

    /* Initialize watchdog */
    hal_watchdog_init(30000);  /* 30 second watchdog */

    /* Clear statistics */
    memset(g_stats, 0, sizeof(g_stats));
    memset(g_sensor_data, 0, sizeof(g_sensor_data));
    memset(g_data_updated, 0, sizeof(g_data_updated));

    /* Initialize BLE central */
    ret = ble_central_init(on_data_received, on_connection_change, on_error);
    if (ret != BLE_OK) {
        hal_debug_print("ERROR: BLE init failed (code=%d)\n", ret);
        g_app_state = APP_STATE_ERROR;
        return;
    }

    /* Start scanning for peripherals with matching name pattern */
    hal_debug_print("Scanning for peripherals with pattern: %s*\n", PERIPHERAL_NAME_PREFIX);
    
    ret = ble_central_connect_by_name(PERIPHERAL_NAME_PREFIX);
    if (ret != BLE_OK) {
        hal_debug_print("ERROR: Scan start failed\n");
        g_app_state = APP_STATE_ERROR;
        return;
    }

    g_app_state = APP_STATE_SCANNING;

    hal_debug_print("Initialization complete, scanning for peripherals...\n\n");
}

/*============================================================================
 * MAIN LOOP
 *============================================================================*/

static void app_main_loop(void)
{
    static uint32_t last_status_time = 0;
    static uint32_t last_check_time = 0;
    uint32_t current_time = hal_get_tick_ms();

    /* Process BLE events */
    ble_central_process();

    /* Refresh watchdog */
    hal_watchdog_refresh();

    switch (g_app_state) {
        case APP_STATE_SCANNING:
            /*
             * Waiting for peripherals to be discovered and connected
             */
            if (ble_central_get_connection_count() >= EXPECTED_PERIPHERALS) {
                hal_debug_print("\nAll %d peripherals connected!\n\n", EXPECTED_PERIPHERALS);
                g_app_state = APP_STATE_RUNNING;
            } else if (ble_central_get_connection_count() > 0) {
                g_app_state = APP_STATE_CONNECTING;
            }
            break;

        case APP_STATE_CONNECTING:
            /*
             * Some peripherals connected, waiting for more
             */
            if (ble_central_get_connection_count() >= EXPECTED_PERIPHERALS) {
                hal_debug_print("\nAll %d peripherals connected!\n\n", EXPECTED_PERIPHERALS);
                g_app_state = APP_STATE_RUNNING;
            }
            break;

        case APP_STATE_RUNNING:
            /*
             * All peripherals connected, receiving data
             */
            
            /* Check if all expected data has arrived */
            {
                bool all_updated = true;
                for (int i = 0; i < EXPECTED_PERIPHERALS; i++) {
                    if (!g_data_updated[i]) {
                        all_updated = false;
                        break;
                    }
                }
                
                if (all_updated) {
                    process_aggregated_data();
                    
                    /* Clear update flags */
                    memset(g_data_updated, 0, sizeof(g_data_updated));
                }
            }

            /* Check connection health periodically */
            if (current_time - last_check_time >= 5000) {
                check_connections();
                last_check_time = current_time;
            }

            /* Can enter low power mode - BLE will wake on data */
            if (ble_central_get_connection_count() == EXPECTED_PERIPHERALS) {
                g_app_state = APP_STATE_LOW_POWER;
            }
            break;

        case APP_STATE_LOW_POWER:
            /*
             * Low power mode - wait for BLE events
             */
            
            /* Still process any pending BLE events */
            ble_central_process();

            /* Check connection health periodically */
            if (current_time - last_check_time >= 5000) {
                check_connections();
                last_check_time = current_time;
                
                if (ble_central_get_connection_count() < EXPECTED_PERIPHERALS) {
                    g_app_state = APP_STATE_SCANNING;
                    ble_central_start_scan(0);
                }
            }

            /* 
             * Enter STOP mode - CPU will sleep but BLE radio remains active
             * Wake on any BLE event (notification, connection event, etc.)
             */
            hal_power_enter_low_power(POWER_MODE_STOP, 1000);  /* 1 second max sleep */
            break;

        case APP_STATE_ERROR:
            /* Blink LED or indicate error */
            hal_debug_print("System in error state, resetting...\n");
            hal_delay_ms(5000);
            hal_system_reset();
            break;

        default:
            break;
    }

    /* Print status periodically (every 30 seconds in running state) */
    if ((g_app_state == APP_STATE_RUNNING || g_app_state == APP_STATE_LOW_POWER) &&
        current_time - last_status_time >= 30000) {
        print_status();
        last_status_time = current_time;
    }
}

/*============================================================================
 * DATA HANDLING
 *============================================================================*/

static void on_data_received(uint8_t conn_id, uint8_t *data, uint16_t len)
{
    if (conn_id >= MAX_NUM_CONNECTIONS) {
        return;
    }

    if (len != sizeof(sensor_data_t)) {
        hal_debug_print("WARN: Invalid data size from peripheral %d\n", conn_id);
        return;
    }

    const sensor_data_t *sensor_data = (const sensor_data_t *)data;
    
    /* Store data */
    memcpy(&g_sensor_data[conn_id], sensor_data, sizeof(sensor_data_t));
    g_data_updated[conn_id] = true;

    /* Update statistics */
    g_stats[conn_id].packets_received++;
    g_stats[conn_id].last_packet_time = hal_get_tick_ms();
    g_stats[conn_id].last_temperature = sensor_data->temperature;
    g_stats[conn_id].last_battery = sensor_data->battery_mv;

    hal_debug_print("[P%d] Data: T=%.2f°C, H=%.2f%%, P=%.1fhPa, Bat=%dmV\n",
                    sensor_data->peripheral_id,
                    sensor_data->temperature / 100.0f,
                    sensor_data->humidity / 100.0f,
                    sensor_data->pressure / 10.0f,
                    sensor_data->battery_mv);

    /* Check for low battery warning */
    if (sensor_data->status & STATUS_FLAG_LOW_BATTERY) {
        hal_debug_print("[P%d] WARNING: Low battery!\n", sensor_data->peripheral_id);
    }
}

static void on_connection_change(uint8_t conn_id, bool connected)
{
    if (conn_id >= MAX_NUM_CONNECTIONS) {
        return;
    }

    g_stats[conn_id].connected = connected;

    if (connected) {
        hal_debug_print(">>> Peripheral %d connected (%d/%d)\n", 
                        conn_id, ble_central_get_connection_count(), EXPECTED_PERIPHERALS);
    } else {
        hal_debug_print("<<< Peripheral %d disconnected (%d/%d)\n",
                        conn_id, ble_central_get_connection_count(), EXPECTED_PERIPHERALS);
        
        /* Clear data for this peripheral */
        g_data_updated[conn_id] = false;
        
        /* If we lost a connection, go back to connecting state */
        if (g_app_state == APP_STATE_RUNNING || g_app_state == APP_STATE_LOW_POWER) {
            g_app_state = APP_STATE_CONNECTING;
        }
    }
}

static void on_error(ble_error_t error)
{
    hal_debug_print("BLE Error: %d\n", error);
    
    switch (error) {
        case BLE_ERROR_INIT:
            g_app_state = APP_STATE_ERROR;
            break;
            
        case BLE_ERROR_CONNECTION:
            /* Connection error - try to reconnect */
            break;
            
        default:
            break;
    }
}

/*============================================================================
 * CONNECTION MANAGEMENT
 *============================================================================*/

static void check_connections(void)
{
    uint32_t current_time = hal_get_tick_ms();
    uint8_t connected_count = ble_central_get_connection_count();

    hal_debug_print("Connection check: %d/%d peripherals connected\n",
                    connected_count, EXPECTED_PERIPHERALS);

    /* Check each peripheral */
    for (int i = 0; i < MAX_NUM_CONNECTIONS; i++) {
        const peripheral_info_t *info = ble_central_get_peripheral_info(i);
        
        if (info->state == CONN_STATE_READY) {
            /* Check if we've received data recently */
            if (g_stats[i].last_packet_time > 0 &&
                current_time - g_stats[i].last_packet_time > DATA_TIMEOUT_MS) {
                hal_debug_print("WARN: No data from peripheral %d for %lu ms\n",
                                i, current_time - g_stats[i].last_packet_time);
            }
        }
    }

    /* If not all peripherals connected, ensure scanning is active */
    if (connected_count < EXPECTED_PERIPHERALS && !ble_central_is_scanning()) {
        hal_debug_print("Starting scan for missing peripherals...\n");
        ble_central_start_scan(0);
    }
}

/*============================================================================
 * DATA PROCESSING
 *============================================================================*/

static void process_aggregated_data(void)
{
    /*
     * This function is called when all peripherals have sent their data
     * You can aggregate, analyze, or forward the data here
     */
    
    hal_debug_print("\n=== Aggregated Data from All Sensors ===\n");

    int32_t total_temp = 0;
    uint32_t total_humidity = 0;
    uint32_t total_pressure = 0;
    uint16_t min_battery = 0xFFFF;
    uint8_t low_battery_count = 0;

    for (int i = 0; i < EXPECTED_PERIPHERALS; i++) {
        sensor_data_t *data = &g_sensor_data[i];
        
        total_temp += data->temperature;
        total_humidity += data->humidity;
        total_pressure += data->pressure;
        
        if (data->battery_mv < min_battery) {
            min_battery = data->battery_mv;
        }
        
        if (data->status & STATUS_FLAG_LOW_BATTERY) {
            low_battery_count++;
        }
    }

    /* Calculate averages */
    int16_t avg_temp = total_temp / EXPECTED_PERIPHERALS;
    uint16_t avg_humidity = total_humidity / EXPECTED_PERIPHERALS;
    uint16_t avg_pressure = total_pressure / EXPECTED_PERIPHERALS;

    hal_debug_print("Average Temperature: %.2f C\n", avg_temp / 100.0f);
    hal_debug_print("Average Humidity: %.2f %%\n", avg_humidity / 100.0f);
    hal_debug_print("Average Pressure: %.1f hPa\n", avg_pressure / 10.0f);
    hal_debug_print("Minimum Battery: %d mV\n", min_battery);
    
    if (low_battery_count > 0) {
        hal_debug_print("WARNING: %d sensors have low battery!\n", low_battery_count);
    }

    hal_debug_print("=========================================\n\n");

    /*
     * Here you could:
     * - Store data to flash/EEPROM
     * - Send aggregated data over another communication channel
     * - Trigger alerts based on thresholds
     * - Update a display
     */
}

/*============================================================================
 * STATUS REPORTING
 *============================================================================*/

static void print_status(void)
{
    uint32_t current_time = hal_get_tick_ms();

    hal_debug_print("\n--- System Status ---\n");
    hal_debug_print("Uptime: %lu seconds\n", current_time / 1000);
    hal_debug_print("State: %d\n", g_app_state);
    hal_debug_print("Connected: %d/%d peripherals\n\n",
                    ble_central_get_connection_count(), EXPECTED_PERIPHERALS);

    hal_debug_print("Peripheral Statistics:\n");
    for (int i = 0; i < MAX_NUM_CONNECTIONS; i++) {
        const peripheral_info_t *info = ble_central_get_peripheral_info(i);
        
        if (info->state >= CONN_STATE_CONNECTED) {
            uint32_t time_since_data = 0;
            if (g_stats[i].last_packet_time > 0) {
                time_since_data = (current_time - g_stats[i].last_packet_time) / 1000;
            }
            
            hal_debug_print("  [%d] Packets: %lu, Last: %lus ago, RSSI: %d dBm, "
                            "PHY: TX=%d/RX=%d\n",
                            i,
                            g_stats[i].packets_received,
                            time_since_data,
                            info->rssi,
                            info->phy_tx,
                            info->phy_rx);
        } else {
            hal_debug_print("  [%d] Disconnected\n", i);
        }
    }
    hal_debug_print("---------------------\n\n");
}

/*============================================================================
 * INTERRUPT HANDLERS
 *============================================================================*/

/*
 * Same interrupt handlers as peripheral - see main_peripheral.c
 * 
 * void BLE_WKUP_IRQHandler(void) { ... }
 * void CPU_WKUP_IRQHandler(void) { ... }
 * void BLE_TX_RX_IRQHandler(void) { ... }
 */
