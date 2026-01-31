/**
 * @file main_peripheral.c
 * @brief Main application for BLE Peripheral Device (STM32WB07)
 * 
 * This application implements a low-power BLE 5.0 peripheral that:
 * - Transmits sensor data every 10 seconds
 * - Minimizes power consumption between transmissions
 * - Uses LE 2M PHY for lowest latency
 * 
 * Power Optimization Strategy:
 * 1. After transmitting data, request long connection interval (1 second)
 * 2. Enter STOP mode with RTC wake-up
 * 3. Wake up ~100ms before next transmission
 * 4. Request short connection interval for low-latency transfer
 * 5. Transmit data
 * 6. Repeat
 * 
 * Requires: STM32CubeWB0 SDK
 */

#include "ble_peripheral.h"
#include "ble_stack_config.h"
#include "stm32wb07_hal.h"
#include <string.h>

/*============================================================================
 * CONFIGURATION
 *============================================================================*/

/* Set this to the peripheral ID (0-5) for each device */
#ifndef PERIPHERAL_ID
#define PERIPHERAL_ID           0
#endif

/* Debug output enable */
#define DEBUG_ENABLED           1

/*============================================================================
 * PRIVATE VARIABLES
 *============================================================================*/

/* Application state */
typedef enum {
    APP_STATE_INIT,
    APP_STATE_ADVERTISING,
    APP_STATE_CONNECTED,
    APP_STATE_SLEEPING,
    APP_STATE_TRANSMITTING,
    APP_STATE_ERROR
} app_state_t;

static app_state_t g_app_state = APP_STATE_INIT;
static uint32_t g_last_tx_time = 0;
static bool g_data_pending = false;

/* Simulated sensor data */
static sensor_data_t g_sensor_data;

/*============================================================================
 * PRIVATE FUNCTION DECLARATIONS
 *============================================================================*/

static void app_init(void);
static void app_main_loop(void);
static void on_connection_change(uint8_t conn_id, bool connected);
static void on_error(ble_error_t error);
static void read_sensors(sensor_data_t *data);
static void enter_low_power(void);
static void handle_data_transmission(void);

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
    hal_debug_print("\n\n=== BLE Peripheral %d Starting ===\n", PERIPHERAL_ID);
    hal_debug_print("Firmware built: %s %s\n", __DATE__, __TIME__);

    /* Initialize BLE stack first */
    if (ble_stack_init() != 0) {
        hal_debug_print("ERROR: BLE stack init failed\n");
        g_app_state = APP_STATE_ERROR;
        return;
    }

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

    /* Initialize ADC for sensor reading */
    if (hal_adc_init() != 0) {
        hal_debug_print("ERROR: ADC init failed\n");
        g_app_state = APP_STATE_ERROR;
        return;
    }

    /* Initialize BLE peripheral */
    ret = ble_peripheral_init(PERIPHERAL_ID, on_connection_change, on_error);
    if (ret != BLE_OK) {
        hal_debug_print("ERROR: BLE init failed (code=%d)\n", ret);
        g_app_state = APP_STATE_ERROR;
        return;
    }

    /* Start advertising */
    ret = ble_peripheral_start_advertising(true);  /* Fast advertising initially */
    if (ret != BLE_OK) {
        hal_debug_print("ERROR: Advertising start failed\n");
        g_app_state = APP_STATE_ERROR;
        return;
    }

    g_app_state = APP_STATE_ADVERTISING;
    g_last_tx_time = hal_get_tick_ms();

    hal_debug_print("Initialization complete, advertising...\n");
}

/*============================================================================
 * MAIN LOOP
 *============================================================================*/

static void app_main_loop(void)
{
    uint32_t current_time = hal_get_tick_ms();

    /* Process BLE events */
    ble_peripheral_process();

    /* Refresh watchdog */
    hal_watchdog_refresh();

    switch (g_app_state) {
        case APP_STATE_ADVERTISING:
            /*
             * In advertising state, we can still save power
             * by using slow advertising intervals after initial period
             */
            if ((current_time - g_last_tx_time) > (FAST_ADV_DURATION * 1000)) {
                /* Switch to slow advertising */
                ble_peripheral_stop_advertising();
                ble_peripheral_start_advertising(false);  /* Slow mode */
            }
            break;

        case APP_STATE_CONNECTED:
            /*
             * Connected - check if it's time to transmit
             */
            if (current_time - g_last_tx_time >= DATA_TX_INTERVAL_MS) {
                g_data_pending = true;
            }

            if (g_data_pending && ble_peripheral_notifications_enabled()) {
                g_app_state = APP_STATE_TRANSMITTING;
                handle_data_transmission();
            } else if (!g_data_pending) {
                /* Nothing to do - enter low power */
                g_app_state = APP_STATE_SLEEPING;
                enter_low_power();
            }
            break;

        case APP_STATE_SLEEPING:
            /*
             * Woke up from sleep - check why
             * Either it's time to transmit or there's a BLE event
             */
            current_time = hal_get_tick_ms();
            
            if (current_time - g_last_tx_time >= DATA_TX_INTERVAL_MS) {
                g_data_pending = true;
            }

            if (ble_peripheral_is_connected()) {
                g_app_state = APP_STATE_CONNECTED;
            } else {
                g_app_state = APP_STATE_ADVERTISING;
                ble_peripheral_start_advertising(false);
            }
            break;

        case APP_STATE_TRANSMITTING:
            /* Handled in handle_data_transmission() */
            break;

        case APP_STATE_ERROR:
            /* Blink LED or indicate error */
            hal_delay_ms(1000);
            hal_system_reset();
            break;

        default:
            break;
    }
}

/*============================================================================
 * DATA TRANSMISSION
 *============================================================================*/

static void handle_data_transmission(void)
{
    ble_error_t ret;

    hal_debug_print("Preparing to transmit data...\n");

    /*
     * Step 1: Request active (low latency) connection parameters
     * This ensures quick transmission
     */
    ret = ble_peripheral_request_conn_update(true);
    if (ret != BLE_OK) {
        hal_debug_print("WARN: Connection update request failed\n");
    }

    /* Small delay for connection parameter update to take effect */
    hal_delay_ms(50);

    /*
     * Step 2: Read sensor data
     */
    read_sensors(&g_sensor_data);

    /*
     * Step 3: Transmit data
     */
    ret = ble_peripheral_send_data(&g_sensor_data);
    
    if (ret == BLE_OK) {
        hal_debug_print("Data transmitted successfully\n");
        g_last_tx_time = hal_get_tick_ms();
        g_data_pending = false;
    } else {
        hal_debug_print("ERROR: Data transmission failed (code=%d)\n", ret);
    }

    /*
     * Step 4: Request idle (power saving) connection parameters
     */
    ret = ble_peripheral_request_conn_update(false);
    if (ret != BLE_OK) {
        hal_debug_print("WARN: Connection update to idle failed\n");
    }

    /* Return to connected state */
    g_app_state = APP_STATE_CONNECTED;
}

/*============================================================================
 * LOW POWER MANAGEMENT
 *============================================================================*/

static void enter_low_power(void)
{
    uint32_t current_time = hal_get_tick_ms();
    uint32_t time_since_last_tx = current_time - g_last_tx_time;
    uint32_t sleep_duration;

    /*
     * Calculate how long we can sleep
     * Wake up 200ms before next transmission to allow for:
     * - Connection parameter update
     * - Sensor reading
     * - Any retransmissions if needed
     */
    if (time_since_last_tx < DATA_TX_INTERVAL_MS - 200) {
        sleep_duration = DATA_TX_INTERVAL_MS - 200 - time_since_last_tx;
    } else {
        /* Almost time to transmit, don't sleep */
        return;
    }

    hal_debug_print("Entering low power for %lu ms\n", sleep_duration);

    /*
     * Configure RTC wake-up
     */
    hal_rtc_set_wakeup(sleep_duration);

    /*
     * Enter STOP mode
     * The STM32WB07 can maintain BLE connection in STOP mode
     * The BLE radio will wake up the CPU for connection events
     */
    uint8_t wakeup_source = hal_power_enter_low_power(POWER_MODE_STOP, sleep_duration);

    hal_debug_print("Woke up (source=0x%02X)\n", wakeup_source);

    /* Disable RTC wake-up */
    hal_rtc_disable_wakeup();
}

/*============================================================================
 * SENSOR READING
 *============================================================================*/

static void read_sensors(sensor_data_t *data)
{
    /*
     * Read sensor values
     * This is a placeholder - actual implementation depends on
     * the sensors connected to the STM32WB07
     */

    memset(data, 0, sizeof(sensor_data_t));

    data->peripheral_id = PERIPHERAL_ID;
    data->timestamp = hal_rtc_get_timestamp();
    
    /* Read internal temperature sensor */
    data->temperature = hal_adc_read_temperature();
    
    /* Placeholder values for other sensors */
    data->humidity = 5000;      /* 50.00% */
    data->pressure = 10132;     /* 1013.2 hPa */
    
    /* Accelerometer (would require I2C/SPI sensor) */
    data->accel_x = 0;
    data->accel_y = 0;
    data->accel_z = 1000;       /* 1g */
    
    /* Battery voltage */
    data->battery_mv = hal_power_get_battery_mv();
    
    /* Status */
    data->status = 0;
    if (data->battery_mv < 2200) {
        data->status |= STATUS_FLAG_LOW_BATTERY;
    }

    hal_debug_print("Sensor data: temp=%d, battery=%d mV\n", 
                    data->temperature, data->battery_mv);
}

/*============================================================================
 * CALLBACK HANDLERS
 *============================================================================*/

static void on_connection_change(uint8_t conn_id, bool connected)
{
    if (connected) {
        hal_debug_print("Connected to central (conn_id=%d)\n", conn_id);
        g_app_state = APP_STATE_CONNECTED;
        
        /* Reset transmission timer on new connection */
        g_last_tx_time = hal_get_tick_ms();
        g_data_pending = true;  /* Send initial data immediately */
    } else {
        hal_debug_print("Disconnected from central\n");
        g_app_state = APP_STATE_ADVERTISING;
        
        /* Peripheral will auto-start advertising on disconnect */
    }
}

static void on_error(ble_error_t error)
{
    hal_debug_print("BLE Error: %d\n", error);
    
    /* For critical errors, reset the system */
    if (error == BLE_ERROR_INIT) {
        hal_delay_ms(1000);
        hal_system_reset();
    }
}

/*============================================================================
 * INTERRUPT HANDLERS
 *============================================================================*/

/*
 * These would be implemented in the actual STM32WB07 project
 * and should call the appropriate BLE stack functions
 * 
 * void BLE_WKUP_IRQHandler(void)
 * {
 *     HAL_VTIMER_WakeUpCallback();
 * }
 * 
 * void CPU_WKUP_IRQHandler(void)
 * {
 *     HAL_VTIMER_TimeoutCallback();
 * }
 * 
 * void BLE_TX_RX_IRQHandler(void)
 * {
 *     HAL_VTIMER_RadioTimerIsr();
 *     BLE_STACK_RadioHandler();
 * }
 */
