/**
 * @file stm32wb07_hal.c
 * @brief STM32WB07 Hardware Abstraction Layer Implementation
 * 
 * This file provides the hardware abstraction for the STM32WB07 MCU.
 * It includes power management, RTC, GPIO, UART, and other peripherals.
 * 
 * Requires: STM32CubeWB0 SDK
 */

#include "stm32wb07_hal.h"
#include "compiler.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/*============================================================================
 * STM32WB07 HAL/LL INCLUDES
 *============================================================================*/

#include "stm32wb0x.h"
#include "stm32wb0x_hal.h"
#include "stm32wb0x_ll_pwr.h"
#include "stm32wb0x_ll_rcc.h"
#include "stm32wb0x_ll_rtc.h"
#include "stm32wb0x_ll_gpio.h"
#include "stm32wb0x_ll_usart.h"
#include "stm32wb0x_ll_adc.h"
#include "stm32wb0x_ll_rng.h"
#include "stm32wb0x_ll_iwdg.h"
#include "stm32wb0x_ll_bus.h"
#include "stm32wb0x_ll_cortex.h"
#include "stm32wb0x_ll_system.h"

/* BLE stack includes for power management integration */
#include "bluenrg_lp_stack.h"
#include "bleplat.h"
#include "rf_driver_ll_radio_2g4.h"

/*============================================================================
 * PRIVATE DEFINES
 *============================================================================*/

/* System tick frequency */
#define SYSTICK_FREQ_HZ             1000

/* Debug UART */
#define DEBUG_USART                 USART1
#define DEBUG_USART_BAUDRATE        115200
#define DEBUG_TX_GPIO_PORT          GPIOA
#define DEBUG_TX_GPIO_PIN           LL_GPIO_PIN_9
#define DEBUG_RX_GPIO_PORT          GPIOA
#define DEBUG_RX_GPIO_PIN           LL_GPIO_PIN_10
#define DEBUG_GPIO_AF               LL_GPIO_AF_0

/* ADC configuration */
#define ADC_RESOLUTION_BITS         12
#define ADC_VREF_MV                 3300

/* Temperature sensor calibration */
#define TEMP_CAL1_ADDR              ((uint16_t*)0x1FFF7A2C)  /* Calibration at 30°C */
#define TEMP_CAL1_TEMP              30
#define TEMP_AVG_SLOPE              2500  /* µV/°C */

/*============================================================================
 * PRIVATE VARIABLES
 *============================================================================*/

static volatile uint32_t g_tick_count = 0;
static power_config_t g_power_config;
static bool g_initialized = false;

/* Debug output buffer */
static char g_debug_buffer[256];

/* RTC handle */
static RTC_HandleTypeDef g_hrtc;

/* ADC handle */
static ADC_HandleTypeDef g_hadc;

/*============================================================================
 * PRIVATE FUNCTION DECLARATIONS
 *============================================================================*/

static void system_clock_config(void);
static void gpio_clock_enable(void);

/*============================================================================
 * SYSTEM INITIALIZATION
 *============================================================================*/

int hal_system_init(void)
{
    if (g_initialized) {
        return 0;
    }

    /* Reset all peripherals, initialize Flash and SysTick */
    HAL_Init();

    /* Configure system clock */
    system_clock_config();

    /* Enable GPIO clocks */
    gpio_clock_enable();

    g_initialized = true;

    return 0;
}

void hal_system_reset(void)
{
    NVIC_SystemReset();
}

static void system_clock_config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    /* Configure HSI and LSE oscillators */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI | RCC_OSCILLATORTYPE_LSE;
    RCC_OscInitStruct.HSIState = RCC_HSI_ON;
    RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.LSEState = RCC_LSE_ON;
    
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        /* Initialization error */
        while (1);
    }

    /* Configure system clock */
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
    
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_1) != HAL_OK) {
        while (1);
    }

    /* Configure SysTick for 1ms interrupts */
    HAL_SYSTICK_Config(HAL_RCC_GetHCLKFreq() / SYSTICK_FREQ_HZ);
    HAL_SYSTICK_CLKSourceConfig(SYSTICK_CLKSOURCE_HCLK);
}

static void gpio_clock_enable(void)
{
    /* Enable GPIO clocks */
    LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOA);
    LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOB);
}

/*============================================================================
 * DELAY FUNCTIONS
 *============================================================================*/

void hal_delay_ms(uint32_t ms)
{
    HAL_Delay(ms);
}

void hal_delay_us(uint32_t us)
{
    /* For short delays, use cycle counting */
    uint32_t cycles = us * (SystemCoreClock / 1000000);
    
    while (cycles--) {
        NOP();
    }
}

uint32_t hal_get_tick_ms(void)
{
    return HAL_GetTick();
}

/*============================================================================
 * INTERRUPT CONTROL
 *============================================================================*/

void hal_enable_interrupts(void)
{
    ENABLE_INTERRUPTS();
}

void hal_disable_interrupts(void)
{
    DISABLE_INTERRUPTS();
}

/*============================================================================
 * POWER MANAGEMENT
 *============================================================================*/

int hal_power_init(const power_config_t *config)
{
    if (config == NULL) {
        return -1;
    }

    memcpy(&g_power_config, config, sizeof(power_config_t));

    /* Enable Power controller clock */
    LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_PWR);

    /* Configure low power mode settings */
    if (config->enable_deepstop) {
        /* Enable DEEPSTOP mode capability */
        LL_PWR_EnableDEEPSTOP2();
    }

    /* Configure SRAM retention */
    if (config->retain_sram) {
        LL_PWR_EnableRAMBankRet(LL_PWR_RAMRET_1);
    }

    /* Configure wake-up sources */
    if (config->wakeup_sources & WAKEUP_SOURCE_RTC) {
        /* RTC wake-up is configured in hal_rtc_init */
    }
    
    if (config->wakeup_sources & WAKEUP_SOURCE_BLE) {
        /* BLE wake-up is handled by the BLE stack */
    }

    return 0;
}

uint8_t hal_power_enter_low_power(power_mode_t mode, uint32_t timeout_ms)
{
    uint8_t wakeup_source = 0;

    switch (mode) {
        case POWER_MODE_RUN:
            /* Normal operation - nothing to do */
            break;

        case POWER_MODE_SLEEP:
            /* Enter SLEEP mode - wake on any interrupt */
            HAL_SuspendTick();
            HAL_PWR_EnterSLEEPMode(PWR_MAINREGULATOR_ON, PWR_SLEEPENTRY_WFI);
            HAL_ResumeTick();
            wakeup_source = WAKEUP_SOURCE_BLE;
            break;

        case POWER_MODE_STOP:
            /*
             * Enter STOP mode with BLE connection maintained
             * The BLE stack handles wake-up for connection events
             */
            {
                /* Let BLE stack handle low power */
                uint32_t sleep_time = BTLE_StackTick();
                
                if (sleep_time > 0 && sleep_time < timeout_ms) {
                    /* BLE stack needs to wake up sooner */
                    timeout_ms = sleep_time;
                }

                /* Check if we can actually sleep */
                if (timeout_ms > 10) {
                    HAL_SuspendTick();
                    
                    /* Enter STOP mode */
                    LL_PWR_SetPowerMode(LL_PWR_MODE_DEEPSTOP);
                    LL_LPM_EnableDeepSleep();
                    
                    __WFI();
                    
                    /* Clear SLEEPDEEP bit after wake-up */
                    LL_LPM_DisableDeepSleep();
                    
                    HAL_ResumeTick();
                }
                
                wakeup_source = WAKEUP_SOURCE_RTC | WAKEUP_SOURCE_BLE;
            }
            break;

        case POWER_MODE_STANDBY:
            /*
             * Enter DEEPSTOP/STANDBY mode
             * Note: BLE connection may be lost
             */
            HAL_SuspendTick();
            
            LL_PWR_SetPowerMode(LL_PWR_MODE_DEEPSTOP);
            LL_LPM_EnableDeepSleep();
            
            __WFI();
            
            LL_LPM_DisableDeepSleep();
            
            /* Re-initialize clocks after wake-up */
            system_clock_config();
            
            HAL_ResumeTick();
            
            wakeup_source = WAKEUP_SOURCE_RTC;
            break;
    }

    return wakeup_source;
}

void hal_power_config_wakeup(uint8_t source, bool enable)
{
    if (source & WAKEUP_SOURCE_RTC) {
        if (enable) {
            /* RTC wake-up enabled in hal_rtc_set_wakeup */
        } else {
            hal_rtc_disable_wakeup();
        }
    }
}

power_mode_t hal_power_get_mode(void)
{
    return POWER_MODE_RUN;
}

uint16_t hal_power_get_battery_mv(void)
{
    uint16_t adc_value;
    uint32_t voltage;

    /* Enable VBAT channel */
    LL_ADC_SetCommonPathInternalCh(__LL_ADC_COMMON_INSTANCE(ADC1), 
                                   LL_ADC_PATH_INTERNAL_VBAT);

    /* Read VBAT channel */
    adc_value = hal_adc_read(LL_ADC_CHANNEL_VBAT);

    /* Convert to voltage (VBAT has internal /3 divider) */
    voltage = __LL_ADC_CALC_DATA_TO_VOLTAGE(ADC_VREF_MV, adc_value, 
                                            LL_ADC_RESOLUTION_12B);
    voltage = voltage * 3;  /* Compensate for /3 divider */

    return (uint16_t)voltage;
}

/*============================================================================
 * RTC (Real Time Clock)
 *============================================================================*/

int hal_rtc_init(void)
{
    RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

    /* Enable RTC clock from LSE */
    PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_RTC;
    PeriphClkInit.RTCClockSelection = RCC_RTCCLKSOURCE_LSE;
    
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK) {
        return -1;
    }

    /* Enable RTC clock */
    __HAL_RCC_RTC_ENABLE();

    /* Initialize RTC */
    g_hrtc.Instance = RTC;
    g_hrtc.Init.HourFormat = RTC_HOURFORMAT_24;
    g_hrtc.Init.AsynchPrediv = 127;
    g_hrtc.Init.SynchPrediv = 255;
    g_hrtc.Init.OutPut = RTC_OUTPUT_DISABLE;
    g_hrtc.Init.OutPutPolarity = RTC_OUTPUT_POLARITY_HIGH;
    g_hrtc.Init.OutPutType = RTC_OUTPUT_TYPE_OPENDRAIN;
    
    if (HAL_RTC_Init(&g_hrtc) != HAL_OK) {
        return -1;
    }

    return 0;
}

int hal_rtc_set_wakeup(uint32_t interval_ms)
{
    uint32_t wakeup_counter;
    
    /* Disable wake-up timer first */
    HAL_RTCEx_DeactivateWakeUpTimer(&g_hrtc);

    /* Calculate counter value
     * With RTC clock = 32768 Hz and /16 prescaler: 2048 Hz
     * Counter = interval_ms * 2048 / 1000
     */
    wakeup_counter = (interval_ms * 2048) / 1000;
    
    if (wakeup_counter > 0xFFFF) {
        wakeup_counter = 0xFFFF;
    }

    /* Set wake-up timer */
    if (HAL_RTCEx_SetWakeUpTimer_IT(&g_hrtc, wakeup_counter, 
                                     RTC_WAKEUPCLOCK_RTCCLK_DIV16) != HAL_OK) {
        return -1;
    }

    return 0;
}

void hal_rtc_disable_wakeup(void)
{
    HAL_RTCEx_DeactivateWakeUpTimer(&g_hrtc);
}

uint32_t hal_rtc_get_timestamp(void)
{
    RTC_TimeTypeDef time;
    RTC_DateTypeDef date;
    uint32_t timestamp;

    HAL_RTC_GetTime(&g_hrtc, &time, RTC_FORMAT_BIN);
    HAL_RTC_GetDate(&g_hrtc, &date, RTC_FORMAT_BIN);

    /* Simple timestamp calculation (not full Unix timestamp) */
    timestamp = ((uint32_t)date.Date * 86400) +
                ((uint32_t)time.Hours * 3600) +
                ((uint32_t)time.Minutes * 60) +
                (uint32_t)time.Seconds;

    return timestamp;
}

/*============================================================================
 * GPIO
 *============================================================================*/

void hal_gpio_config(gpio_port_t port, uint8_t pin, gpio_mode_t mode, gpio_pull_t pull)
{
    GPIO_TypeDef *gpio = (port == GPIO_PORT_A) ? GPIOA : GPIOB;
    LL_GPIO_InitTypeDef gpio_init = {0};
    
    gpio_init.Pin = (1 << pin);
    
    switch (pull) {
        case GPIO_PULL_UP:
            gpio_init.Pull = LL_GPIO_PULL_UP;
            break;
        case GPIO_PULL_DOWN:
            gpio_init.Pull = LL_GPIO_PULL_DOWN;
            break;
        default:
            gpio_init.Pull = LL_GPIO_PULL_NO;
            break;
    }

    switch (mode) {
        case GPIO_MODE_INPUT:
            gpio_init.Mode = LL_GPIO_MODE_INPUT;
            break;
        case GPIO_MODE_OUTPUT:
            gpio_init.Mode = LL_GPIO_MODE_OUTPUT;
            gpio_init.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
            gpio_init.Speed = LL_GPIO_SPEED_FREQ_LOW;
            break;
        case GPIO_MODE_AF:
            gpio_init.Mode = LL_GPIO_MODE_ALTERNATE;
            break;
        case GPIO_MODE_ANALOG:
            gpio_init.Mode = LL_GPIO_MODE_ANALOG;
            break;
    }

    LL_GPIO_Init(gpio, &gpio_init);
}

void hal_gpio_write(gpio_port_t port, uint8_t pin, bool state)
{
    GPIO_TypeDef *gpio = (port == GPIO_PORT_A) ? GPIOA : GPIOB;
    
    if (state) {
        LL_GPIO_SetOutputPin(gpio, (1 << pin));
    } else {
        LL_GPIO_ResetOutputPin(gpio, (1 << pin));
    }
}

bool hal_gpio_read(gpio_port_t port, uint8_t pin)
{
    GPIO_TypeDef *gpio = (port == GPIO_PORT_A) ? GPIOA : GPIOB;
    return LL_GPIO_IsInputPinSet(gpio, (1 << pin));
}

/*============================================================================
 * UART
 *============================================================================*/

int hal_uart_init(uint32_t baudrate)
{
    LL_USART_InitTypeDef usart_init = {0};
    LL_GPIO_InitTypeDef gpio_init = {0};

    /* Enable USART1 clock */
    LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_USART1);

    /* Configure TX pin */
    gpio_init.Pin = DEBUG_TX_GPIO_PIN;
    gpio_init.Mode = LL_GPIO_MODE_ALTERNATE;
    gpio_init.Speed = LL_GPIO_SPEED_FREQ_HIGH;
    gpio_init.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
    gpio_init.Pull = LL_GPIO_PULL_NO;
    gpio_init.Alternate = DEBUG_GPIO_AF;
    LL_GPIO_Init(DEBUG_TX_GPIO_PORT, &gpio_init);

    /* Configure RX pin */
    gpio_init.Pin = DEBUG_RX_GPIO_PIN;
    gpio_init.Mode = LL_GPIO_MODE_ALTERNATE;
    gpio_init.Pull = LL_GPIO_PULL_UP;
    gpio_init.Alternate = DEBUG_GPIO_AF;
    LL_GPIO_Init(DEBUG_RX_GPIO_PORT, &gpio_init);

    /* Configure USART */
    usart_init.PrescalerValue = LL_USART_PRESCALER_DIV1;
    usart_init.BaudRate = baudrate;
    usart_init.DataWidth = LL_USART_DATAWIDTH_8B;
    usart_init.StopBits = LL_USART_STOPBITS_1;
    usart_init.Parity = LL_USART_PARITY_NONE;
    usart_init.TransferDirection = LL_USART_DIRECTION_TX_RX;
    usart_init.HardwareFlowControl = LL_USART_HWCONTROL_NONE;
    usart_init.OverSampling = LL_USART_OVERSAMPLING_16;
    
    LL_USART_Init(DEBUG_USART, &usart_init);
    LL_USART_Enable(DEBUG_USART);

    return 0;
}

void hal_uart_send(const uint8_t *data, uint16_t len)
{
    for (uint16_t i = 0; i < len; i++) {
        while (!LL_USART_IsActiveFlag_TXE(DEBUG_USART)) {
            /* Wait for TX empty */
        }
        LL_USART_TransmitData8(DEBUG_USART, data[i]);
    }

    /* Wait for transmission complete */
    while (!LL_USART_IsActiveFlag_TC(DEBUG_USART)) {
        /* Wait */
    }
}

void hal_debug_print(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    
    int len = vsnprintf(g_debug_buffer, sizeof(g_debug_buffer), fmt, args);
    
    if (len > 0) {
        hal_uart_send((uint8_t *)g_debug_buffer, len);
    }
    
    va_end(args);
}

/*============================================================================
 * ADC
 *============================================================================*/

int hal_adc_init(void)
{
    /* Enable ADC clock */
    LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_ADC);

    /* Configure ADC */
    LL_ADC_SetResolution(ADC1, LL_ADC_RESOLUTION_12B);
    LL_ADC_SetDataAlignment(ADC1, LL_ADC_DATA_ALIGN_RIGHT);
    LL_ADC_SetSequencersScanMode(ADC1, LL_ADC_SEQ_SCAN_DISABLE);
    
    /* Configure sampling time */
    LL_ADC_SetChannelSamplingTime(ADC1, LL_ADC_CHANNEL_TEMPSENSOR, 
                                  LL_ADC_SAMPLINGTIME_160CYCLES);
    LL_ADC_SetChannelSamplingTime(ADC1, LL_ADC_CHANNEL_VBAT, 
                                  LL_ADC_SAMPLINGTIME_160CYCLES);

    /* Enable ADC */
    LL_ADC_Enable(ADC1);
    
    /* Wait for ADC ready */
    while (!LL_ADC_IsActiveFlag_ADRDY(ADC1)) {
        /* Wait */
    }

    return 0;
}

uint16_t hal_adc_read(uint8_t channel)
{
    /* Configure channel */
    LL_ADC_REG_SetSequencerRanks(ADC1, LL_ADC_REG_RANK_1, channel);

    /* Start conversion */
    LL_ADC_REG_StartConversion(ADC1);

    /* Wait for conversion complete */
    while (!LL_ADC_IsActiveFlag_EOC(ADC1)) {
        /* Wait */
    }

    /* Read result */
    return LL_ADC_REG_ReadConversionData12(ADC1);
}

int16_t hal_adc_read_temperature(void)
{
    uint16_t adc_value;
    int32_t temperature;

    /* Enable temperature sensor */
    LL_ADC_SetCommonPathInternalCh(__LL_ADC_COMMON_INSTANCE(ADC1), 
                                   LL_ADC_PATH_INTERNAL_TEMPSENSOR);
    
    /* Wait for temperature sensor stabilization */
    hal_delay_us(120);

    /* Read temperature sensor */
    adc_value = hal_adc_read(LL_ADC_CHANNEL_TEMPSENSOR);

    /* Calculate temperature using calibration data */
    temperature = __LL_ADC_CALC_TEMPERATURE(ADC_VREF_MV, adc_value, 
                                            LL_ADC_RESOLUTION_12B);

    /* Return in 0.01°C units */
    return (int16_t)(temperature * 100);
}

/*============================================================================
 * RANDOM NUMBER GENERATOR
 *============================================================================*/

int hal_rng_init(void)
{
    /* Enable RNG clock */
    LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_RNG);

    /* Enable RNG */
    LL_RNG_Enable(RNG);

    return 0;
}

uint32_t hal_rng_get(void)
{
    /* Wait for random number ready */
    while (!LL_RNG_IsActiveFlag_DRDY(RNG)) {
        /* Wait */
    }

    return LL_RNG_ReadRandData32(RNG);
}

/*============================================================================
 * WATCHDOG
 *============================================================================*/

int hal_watchdog_init(uint32_t timeout_ms)
{
    uint32_t prescaler;
    uint32_t reload;

    /* IWDG clock is ~32 kHz LSI */
    /* With /256 prescaler: 125 Hz */
    prescaler = LL_IWDG_PRESCALER_256;
    reload = (timeout_ms * 125) / 1000;
    
    if (reload > 4095) {
        reload = 4095;
    }
    if (reload < 1) {
        reload = 1;
    }

    /* Enable IWDG */
    LL_IWDG_Enable(IWDG);
    LL_IWDG_EnableWriteAccess(IWDG);
    LL_IWDG_SetPrescaler(IWDG, prescaler);
    LL_IWDG_SetReloadCounter(IWDG, reload);

    /* Wait for registers to be updated */
    while (LL_IWDG_IsActiveFlag_PVU(IWDG) || 
           LL_IWDG_IsActiveFlag_RVU(IWDG)) {
        /* Wait */
    }

    /* Initial refresh */
    LL_IWDG_ReloadCounter(IWDG);

    return 0;
}

void hal_watchdog_refresh(void)
{
    LL_IWDG_ReloadCounter(IWDG);
}

/*============================================================================
 * INTERRUPT HANDLERS
 *============================================================================*/

/**
 * @brief SysTick interrupt handler
 */
void SysTick_Handler(void)
{
    HAL_IncTick();
}

/**
 * @brief RTC wake-up interrupt handler
 */
void RTC_IRQHandler(void)
{
    if (LL_RTC_IsActiveFlag_WUT(RTC)) {
        LL_RTC_ClearFlag_WUT(RTC);
        NVIC_ClearPendingIRQ(RTC_IRQn);
    }
}
