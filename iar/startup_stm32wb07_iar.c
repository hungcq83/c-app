/**
 * @file startup_stm32wb07_iar.c
 * @brief Startup code for STM32WB07 - IAR Embedded Workbench
 * 
 * This file provides:
 * - Vector table
 * - Reset handler
 * - Default interrupt handlers
 * 
 * For production, use the startup file from STM32CubeWB0 package.
 */

#include <stdint.h>

/*============================================================================
 * EXTERNAL DECLARATIONS
 *============================================================================*/

/* Main application entry point */
extern int main(void);

/* Linker symbols */
extern uint32_t __ICFEDIT_region_RAM_end__;

/* C library initialization */
extern void __iar_program_start(void);

/*============================================================================
 * FORWARD DECLARATIONS
 *============================================================================*/

void Reset_Handler(void);
void Default_Handler(void);

/* Cortex-M0+ Core Handlers */
void NMI_Handler(void);
void HardFault_Handler(void);
void SVC_Handler(void);
void PendSV_Handler(void);
void SysTick_Handler(void);

/* STM32WB07 Peripheral Handlers */
void FLASH_IRQHandler(void);
void RCC_IRQHandler(void);
void PVD_IRQHandler(void);
void I2C1_IRQHandler(void);
void I2C2_IRQHandler(void);
void SPI1_IRQHandler(void);
void SPI2_IRQHandler(void);
void USART1_IRQHandler(void);
void LPUART1_IRQHandler(void);
void TIM1_IRQHandler(void);
void TIM2_IRQHandler(void);
void RTC_IRQHandler(void);
void ADC_IRQHandler(void);
void PKA_IRQHandler(void);
void GPIOA_IRQHandler(void);
void GPIOB_IRQHandler(void);
void DMA_IRQHandler(void);
void BLE_TX_RX_IRQHandler(void);
void BLE_AES_IRQHandler(void);
void BLE_ERROR_IRQHandler(void);
void RADIO_CTRL_IRQHandler(void);
void MR_BLE_IRQHandler(void);
void CPU_WKUP_IRQHandler(void);
void BLE_WKUP_IRQHandler(void);
void BLE_RXTX_SEQ_IRQHandler(void);

/*============================================================================
 * VECTOR TABLE
 *============================================================================*/

/* The vector table is placed at the start of flash by the linker script */
#pragma location = ".intvec"
const void* __vector_table[] = {
    /* Initial Stack Pointer */
    &__ICFEDIT_region_RAM_end__,
    
    /* Cortex-M0+ Core Handlers */
    Reset_Handler,              /* Reset Handler */
    NMI_Handler,                /* NMI Handler */
    HardFault_Handler,          /* Hard Fault Handler */
    0,                          /* Reserved */
    0,                          /* Reserved */
    0,                          /* Reserved */
    0,                          /* Reserved */
    0,                          /* Reserved */
    0,                          /* Reserved */
    0,                          /* Reserved */
    SVC_Handler,                /* SVCall Handler */
    0,                          /* Reserved */
    0,                          /* Reserved */
    PendSV_Handler,             /* PendSV Handler */
    SysTick_Handler,            /* SysTick Handler */
    
    /* STM32WB07 External Interrupts */
    FLASH_IRQHandler,           /* Flash */
    RCC_IRQHandler,             /* RCC */
    PVD_IRQHandler,             /* PVD through EXTI */
    I2C1_IRQHandler,            /* I2C1 */
    I2C2_IRQHandler,            /* I2C2 */
    SPI1_IRQHandler,            /* SPI1 */
    SPI2_IRQHandler,            /* SPI2 */
    USART1_IRQHandler,          /* USART1 */
    LPUART1_IRQHandler,         /* LPUART1 */
    TIM1_IRQHandler,            /* TIM1 */
    TIM2_IRQHandler,            /* TIM2 */
    RTC_IRQHandler,             /* RTC */
    ADC_IRQHandler,             /* ADC */
    PKA_IRQHandler,             /* PKA */
    GPIOA_IRQHandler,           /* GPIOA */
    GPIOB_IRQHandler,           /* GPIOB */
    DMA_IRQHandler,             /* DMA */
    BLE_TX_RX_IRQHandler,       /* BLE TX/RX */
    BLE_AES_IRQHandler,         /* BLE AES */
    BLE_ERROR_IRQHandler,       /* BLE Error */
    RADIO_CTRL_IRQHandler,      /* Radio Control */
    MR_BLE_IRQHandler,          /* BLE */
    CPU_WKUP_IRQHandler,        /* CPU Wake-up */
    BLE_WKUP_IRQHandler,        /* BLE Wake-up */
    BLE_RXTX_SEQ_IRQHandler     /* BLE RX/TX Sequence */
};

/*============================================================================
 * RESET HANDLER
 *============================================================================*/

void Reset_Handler(void)
{
    /* Call IAR's initialization which handles:
     * - .data initialization (copy from ROM to RAM)
     * - .bss zero initialization
     * - C++ static constructors
     * - Then calls main()
     */
    __iar_program_start();
}

/*============================================================================
 * DEFAULT HANDLER
 *============================================================================*/

void Default_Handler(void)
{
    /* Infinite loop for unhandled interrupts */
    while (1) {
        /* You can add breakpoint or error logging here */
    }
}

/*============================================================================
 * WEAK HANDLER DEFINITIONS
 * Override these in your application as needed
 *============================================================================*/

#pragma weak NMI_Handler = Default_Handler
#pragma weak HardFault_Handler = Default_Handler
#pragma weak SVC_Handler = Default_Handler
#pragma weak PendSV_Handler = Default_Handler
#pragma weak SysTick_Handler = Default_Handler

#pragma weak FLASH_IRQHandler = Default_Handler
#pragma weak RCC_IRQHandler = Default_Handler
#pragma weak PVD_IRQHandler = Default_Handler
#pragma weak I2C1_IRQHandler = Default_Handler
#pragma weak I2C2_IRQHandler = Default_Handler
#pragma weak SPI1_IRQHandler = Default_Handler
#pragma weak SPI2_IRQHandler = Default_Handler
#pragma weak USART1_IRQHandler = Default_Handler
#pragma weak LPUART1_IRQHandler = Default_Handler
#pragma weak TIM1_IRQHandler = Default_Handler
#pragma weak TIM2_IRQHandler = Default_Handler
#pragma weak RTC_IRQHandler = Default_Handler
#pragma weak ADC_IRQHandler = Default_Handler
#pragma weak PKA_IRQHandler = Default_Handler
#pragma weak GPIOA_IRQHandler = Default_Handler
#pragma weak GPIOB_IRQHandler = Default_Handler
#pragma weak DMA_IRQHandler = Default_Handler
#pragma weak BLE_TX_RX_IRQHandler = Default_Handler
#pragma weak BLE_AES_IRQHandler = Default_Handler
#pragma weak BLE_ERROR_IRQHandler = Default_Handler
#pragma weak RADIO_CTRL_IRQHandler = Default_Handler
#pragma weak MR_BLE_IRQHandler = Default_Handler
#pragma weak CPU_WKUP_IRQHandler = Default_Handler
#pragma weak BLE_WKUP_IRQHandler = Default_Handler
#pragma weak BLE_RXTX_SEQ_IRQHandler = Default_Handler
