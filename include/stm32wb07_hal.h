/**
 * @file stm32wb07_hal.h
 * @brief STM32WB07 Hardware Abstraction Layer for BLE Application
 * 
 * This header provides the interface to STM32WB07 specific hardware
 * including power management, RTC, and BLE radio control.
 */

#ifndef STM32WB07_HAL_H
#define STM32WB07_HAL_H

#include <stdint.h>
#include <stdbool.h>
#include "ble_config.h"

/*============================================================================
 * SYSTEM CLOCK CONFIGURATION
 *============================================================================*/

/* Clock sources */
#define CLK_SOURCE_HSI          0   /* 64 MHz High Speed Internal */
#define CLK_SOURCE_HSE          1   /* 32 MHz High Speed External */
#define CLK_SOURCE_LSE          2   /* 32.768 kHz Low Speed External */
#define CLK_SOURCE_LSI          3   /* 32 kHz Low Speed Internal */

/* System clock frequencies */
#define SYSCLK_FREQ_64MHZ       64000000UL
#define SYSCLK_FREQ_32MHZ       32000000UL
#define SYSCLK_FREQ_16MHZ       16000000UL

/* BLE requires 32 MHz for radio operation */
#define BLE_RADIO_CLK_FREQ      32000000UL

/*============================================================================
 * POWER MANAGEMENT
 *============================================================================*/

/**
 * @brief Power domain configuration
 */
typedef struct {
    bool    enable_deepstop;      /* Enable DEEPSTOP mode */
    bool    retain_sram;          /* Retain SRAM in low power */
    bool    retain_registers;     /* Retain CPU registers */
    uint8_t wakeup_sources;       /* Bitmap of wake-up sources */
} power_config_t;

/**
 * @brief Initialize power management subsystem
 * @param config Power configuration
 * @return 0 on success, negative error code on failure
 */
int hal_power_init(const power_config_t *config);

/**
 * @brief Enter low power mode
 * @param mode Target power mode
 * @param timeout_ms Wake-up timeout in milliseconds (0 for indefinite)
 * @return Wake-up source that caused exit from low power
 */
uint8_t hal_power_enter_low_power(power_mode_t mode, uint32_t timeout_ms);

/**
 * @brief Configure wake-up source
 * @param source Wake-up source identifier
 * @param enable Enable or disable
 */
void hal_power_config_wakeup(uint8_t source, bool enable);

/**
 * @brief Get current power mode
 * @return Current power mode
 */
power_mode_t hal_power_get_mode(void);

/**
 * @brief Measure current battery voltage
 * @return Battery voltage in millivolts
 */
uint16_t hal_power_get_battery_mv(void);

/*============================================================================
 * RTC (Real Time Clock)
 *============================================================================*/

/**
 * @brief Initialize RTC
 * @return 0 on success
 */
int hal_rtc_init(void);

/**
 * @brief Set RTC wake-up timer
 * @param interval_ms Wake-up interval in milliseconds
 * @return 0 on success
 */
int hal_rtc_set_wakeup(uint32_t interval_ms);

/**
 * @brief Disable RTC wake-up timer
 */
void hal_rtc_disable_wakeup(void);

/**
 * @brief Get current RTC timestamp
 * @return Current timestamp in seconds
 */
uint32_t hal_rtc_get_timestamp(void);

/**
 * @brief Get millisecond tick count
 * @return Tick count in milliseconds
 */
uint32_t hal_get_tick_ms(void);

/*============================================================================
 * GPIO CONFIGURATION
 *============================================================================*/

/**
 * @brief GPIO port identifiers
 */
typedef enum {
    GPIO_PORT_A = 0,
    GPIO_PORT_B
} gpio_port_t;

/**
 * @brief GPIO mode configuration
 */
typedef enum {
    GPIO_MODE_INPUT,
    GPIO_MODE_OUTPUT,
    GPIO_MODE_AF,           /* Alternate function */
    GPIO_MODE_ANALOG
} gpio_mode_t;

/**
 * @brief GPIO pull configuration
 */
typedef enum {
    GPIO_PULL_NONE,
    GPIO_PULL_UP,
    GPIO_PULL_DOWN
} gpio_pull_t;

/**
 * @brief Configure GPIO pin
 * @param port GPIO port
 * @param pin Pin number
 * @param mode Pin mode
 * @param pull Pull configuration
 */
void hal_gpio_config(gpio_port_t port, uint8_t pin, gpio_mode_t mode, gpio_pull_t pull);

/**
 * @brief Set GPIO pin state
 * @param port GPIO port
 * @param pin Pin number
 * @param state High (true) or Low (false)
 */
void hal_gpio_write(gpio_port_t port, uint8_t pin, bool state);

/**
 * @brief Read GPIO pin state
 * @param port GPIO port
 * @param pin Pin number
 * @return Pin state
 */
bool hal_gpio_read(gpio_port_t port, uint8_t pin);

/*============================================================================
 * UART FOR DEBUG OUTPUT
 *============================================================================*/

/**
 * @brief Initialize debug UART
 * @param baudrate Baud rate
 * @return 0 on success
 */
int hal_uart_init(uint32_t baudrate);

/**
 * @brief Send data over UART
 * @param data Data buffer
 * @param len Data length
 */
void hal_uart_send(const uint8_t *data, uint16_t len);

/**
 * @brief Print debug message
 * @param fmt Format string
 */
void hal_debug_print(const char *fmt, ...);

/*============================================================================
 * ADC FOR SENSOR READING
 *============================================================================*/

/**
 * @brief Initialize ADC
 * @return 0 on success
 */
int hal_adc_init(void);

/**
 * @brief Read ADC channel
 * @param channel ADC channel number
 * @return ADC reading (12-bit)
 */
uint16_t hal_adc_read(uint8_t channel);

/**
 * @brief Read internal temperature sensor
 * @return Temperature in 0.01°C
 */
int16_t hal_adc_read_temperature(void);

/*============================================================================
 * RANDOM NUMBER GENERATOR
 *============================================================================*/

/**
 * @brief Initialize hardware RNG
 * @return 0 on success
 */
int hal_rng_init(void);

/**
 * @brief Get random number
 * @return 32-bit random number
 */
uint32_t hal_rng_get(void);

/*============================================================================
 * SYSTEM CONTROL
 *============================================================================*/

/**
 * @brief Initialize system clocks
 * @return 0 on success
 */
int hal_system_init(void);

/**
 * @brief Perform system reset
 */
void hal_system_reset(void);

/**
 * @brief Delay in milliseconds
 * @param ms Delay time
 */
void hal_delay_ms(uint32_t ms);

/**
 * @brief Delay in microseconds
 * @param us Delay time
 */
void hal_delay_us(uint32_t us);

/**
 * @brief Enable/disable interrupts
 */
void hal_enable_interrupts(void);
void hal_disable_interrupts(void);

/*============================================================================
 * WATCHDOG
 *============================================================================*/

/**
 * @brief Initialize watchdog timer
 * @param timeout_ms Watchdog timeout
 * @return 0 on success
 */
int hal_watchdog_init(uint32_t timeout_ms);

/**
 * @brief Refresh watchdog
 */
void hal_watchdog_refresh(void);

#endif /* STM32WB07_HAL_H */
