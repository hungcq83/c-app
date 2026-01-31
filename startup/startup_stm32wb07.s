/**
 * STM32WB07 Startup Code
 * 
 * This is a minimal startup file for STM32WB07.
 * For production, use the startup file from STM32CubeWB0 package.
 */

  .syntax unified
  .cpu cortex-m0plus
  .fpu softvfp
  .thumb

.global  g_pfnVectors
.global  Default_Handler

/* Start address for the initialization values of the .data section */
.word  _sidata
/* Start address for the .data section */
.word  _sdata
/* End address for the .data section */
.word  _edata
/* Start address for the .bss section */
.word  _sbss
/* End address for the .bss section */
.word  _ebss

/**
 * @brief  Reset Handler - Entry point
 */
  .section  .text.Reset_Handler
  .weak  Reset_Handler
  .type  Reset_Handler, %function
Reset_Handler:
  ldr   r0, =_estack
  mov   sp, r0          /* Set stack pointer */

/* Copy the data segment initializers from flash to SRAM */
  ldr r0, =_sdata
  ldr r1, =_edata
  ldr r2, =_sidata
  movs r3, #0
  b LoopCopyDataInit

CopyDataInit:
  ldr r4, [r2, r3]
  str r4, [r0, r3]
  adds r3, r3, #4

LoopCopyDataInit:
  adds r4, r0, r3
  cmp r4, r1
  bcc CopyDataInit
  
/* Zero fill the bss segment */
  ldr r2, =_sbss
  ldr r4, =_ebss
  movs r3, #0
  b LoopFillZerobss

FillZerobss:
  str  r3, [r2]
  adds r2, r2, #4

LoopFillZerobss:
  cmp r2, r4
  bcc FillZerobss

/* Call static constructors */
  bl __libc_init_array
  
/* Call the application's entry point */
  bl  main

LoopForever:
  b LoopForever

.size  Reset_Handler, .-Reset_Handler

/**
 * @brief  Default handler for unused interrupts
 */
  .section  .text.Default_Handler,"ax",%progbits
Default_Handler:
Infinite_Loop:
  b  Infinite_Loop
  .size  Default_Handler, .-Default_Handler

/**
 * @brief  Vector Table
 */
  .section  .isr_vector,"a",%progbits
  .type  g_pfnVectors, %object
  .size  g_pfnVectors, .-g_pfnVectors

g_pfnVectors:
  .word  _estack                    /* Top of Stack */
  .word  Reset_Handler              /* Reset Handler */
  .word  NMI_Handler                /* NMI Handler */
  .word  HardFault_Handler          /* Hard Fault Handler */
  .word  0                          /* Reserved */
  .word  0                          /* Reserved */
  .word  0                          /* Reserved */
  .word  0                          /* Reserved */
  .word  0                          /* Reserved */
  .word  0                          /* Reserved */
  .word  0                          /* Reserved */
  .word  SVC_Handler                /* SVCall Handler */
  .word  0                          /* Reserved */
  .word  0                          /* Reserved */
  .word  PendSV_Handler             /* PendSV Handler */
  .word  SysTick_Handler            /* SysTick Handler */

  /* External Interrupts - STM32WB07 specific */
  .word  FLASH_IRQHandler           /* Flash */
  .word  RCC_IRQHandler             /* RCC */
  .word  PVD_IRQHandler             /* PVD through EXTI */
  .word  I2C1_IRQHandler            /* I2C1 */
  .word  I2C2_IRQHandler            /* I2C2 (if available) */
  .word  SPI1_IRQHandler            /* SPI1 */
  .word  SPI2_IRQHandler            /* SPI2 (if available) */
  .word  USART1_IRQHandler          /* USART1 */
  .word  LPUART1_IRQHandler         /* LPUART1 */
  .word  TIM1_IRQHandler            /* TIM1 */
  .word  TIM2_IRQHandler            /* TIM2 */
  .word  RTC_IRQHandler             /* RTC */
  .word  ADC_IRQHandler             /* ADC */
  .word  PKA_IRQHandler             /* PKA */
  .word  GPIOA_IRQHandler           /* GPIOA */
  .word  GPIOB_IRQHandler           /* GPIOB */
  .word  DMA_IRQHandler             /* DMA */
  .word  BLE_TX_RX_IRQHandler       /* BLE TX/RX */
  .word  BLE_AES_IRQHandler         /* BLE AES */
  .word  BLE_ERROR_IRQHandler       /* BLE Error */
  .word  RADIO_CTRL_IRQHandler      /* Radio Control */
  .word  MR_BLE_IRQHandler          /* BLE */
  .word  CPU_WKUP_IRQHandler        /* CPU Wake-up */
  .word  BLE_WKUP_IRQHandler        /* BLE Wake-up */
  .word  BLE_RXTX_SEQ_IRQHandler    /* BLE RX/TX Sequence */

/**
 * @brief  Weak definitions for interrupt handlers
 *         Override these in your application as needed
 */
  .weak      NMI_Handler
  .thumb_set NMI_Handler,Default_Handler
  
  .weak      HardFault_Handler
  .thumb_set HardFault_Handler,Default_Handler
  
  .weak      SVC_Handler
  .thumb_set SVC_Handler,Default_Handler
  
  .weak      PendSV_Handler
  .thumb_set PendSV_Handler,Default_Handler
  
  .weak      SysTick_Handler
  .thumb_set SysTick_Handler,Default_Handler

  .weak      FLASH_IRQHandler
  .thumb_set FLASH_IRQHandler,Default_Handler
  
  .weak      RCC_IRQHandler
  .thumb_set RCC_IRQHandler,Default_Handler
  
  .weak      PVD_IRQHandler
  .thumb_set PVD_IRQHandler,Default_Handler
  
  .weak      I2C1_IRQHandler
  .thumb_set I2C1_IRQHandler,Default_Handler
  
  .weak      I2C2_IRQHandler
  .thumb_set I2C2_IRQHandler,Default_Handler
  
  .weak      SPI1_IRQHandler
  .thumb_set SPI1_IRQHandler,Default_Handler
  
  .weak      SPI2_IRQHandler
  .thumb_set SPI2_IRQHandler,Default_Handler
  
  .weak      USART1_IRQHandler
  .thumb_set USART1_IRQHandler,Default_Handler
  
  .weak      LPUART1_IRQHandler
  .thumb_set LPUART1_IRQHandler,Default_Handler
  
  .weak      TIM1_IRQHandler
  .thumb_set TIM1_IRQHandler,Default_Handler
  
  .weak      TIM2_IRQHandler
  .thumb_set TIM2_IRQHandler,Default_Handler
  
  .weak      RTC_IRQHandler
  .thumb_set RTC_IRQHandler,Default_Handler
  
  .weak      ADC_IRQHandler
  .thumb_set ADC_IRQHandler,Default_Handler
  
  .weak      PKA_IRQHandler
  .thumb_set PKA_IRQHandler,Default_Handler
  
  .weak      GPIOA_IRQHandler
  .thumb_set GPIOA_IRQHandler,Default_Handler
  
  .weak      GPIOB_IRQHandler
  .thumb_set GPIOB_IRQHandler,Default_Handler
  
  .weak      DMA_IRQHandler
  .thumb_set DMA_IRQHandler,Default_Handler
  
  .weak      BLE_TX_RX_IRQHandler
  .thumb_set BLE_TX_RX_IRQHandler,Default_Handler
  
  .weak      BLE_AES_IRQHandler
  .thumb_set BLE_AES_IRQHandler,Default_Handler
  
  .weak      BLE_ERROR_IRQHandler
  .thumb_set BLE_ERROR_IRQHandler,Default_Handler
  
  .weak      RADIO_CTRL_IRQHandler
  .thumb_set RADIO_CTRL_IRQHandler,Default_Handler
  
  .weak      MR_BLE_IRQHandler
  .thumb_set MR_BLE_IRQHandler,Default_Handler
  
  .weak      CPU_WKUP_IRQHandler
  .thumb_set CPU_WKUP_IRQHandler,Default_Handler
  
  .weak      BLE_WKUP_IRQHandler
  .thumb_set BLE_WKUP_IRQHandler,Default_Handler
  
  .weak      BLE_RXTX_SEQ_IRQHandler
  .thumb_set BLE_RXTX_SEQ_IRQHandler,Default_Handler
