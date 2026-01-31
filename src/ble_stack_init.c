/**
 * @file ble_stack_init.c
 * @brief BLE Stack Initialization for STM32WB07
 * 
 * This file provides the BLE stack initialization and
 * main tick function.
 * 
 * Requires: STM32CubeWB0 SDK
 */

#include "ble_stack_config.h"
#include "stm32wb07_hal.h"

#include "bluenrg_lp_stack.h"
#include "bluenrg_lp_api.h"
#include "bleplat.h"
#include "nvm_db.h"
#include "pka_manager.h"
#include "rng_manager.h"
#include "aes_manager.h"
#include "crypto.h"

/*============================================================================
 * BLE STACK MEMORY ALLOCATION
 *============================================================================*/

/* BLE stack memory buffer */
#define BLE_DYN_ALLOC_SIZE          0x1000  /* 4KB for BLE stack */

ALIGN(4) static uint8_t ble_stack_buffer[BLE_DYN_ALLOC_SIZE];

/*============================================================================
 * BLE STACK INITIALIZATION
 *============================================================================*/

int ble_stack_init(void)
{
    tBleStatus ret;
    
    /* BLE stack initialization parameters */
    BLE_STACK_InitTypeDef BLE_STACK_InitParams = {
        .BLEStartRamAddress = (uint8_t*)ble_stack_buffer,
        .TotalBufferSize = BLE_DYN_ALLOC_SIZE,
        .NumAttrRecords = NUM_GATT_ATTRIBUTES,
        .MaxNumOfClientProcs = 0,
        .NumOfLinks = NUM_LINKS,
        .NumBlockCount = NUM_MBLOCKS,
        .ATT_MTU = BLE_ATT_MTU,
        .MaxConnEventLength = 0xFFFFFFFF,
        .SleepClockAccuracy = 500,  /* ppm */
        .NumOfAdvDataSet = 1,
        .NumOfAuxScanSlots = 0,
        .WhiteListSizeLog2 = 3,     /* 2^3 = 8 entries */
        .L2CAP_MPS = 247,
        .L2CAP_NumChannels = 3,
        .DebugFlags = 0
    };

    /* Initialize BLE stack */
    ret = BLE_STACK_Init(&BLE_STACK_InitParams);
    
    if (ret != BLE_STATUS_SUCCESS) {
        hal_debug_print("ERROR: BLE stack init failed: 0x%02X\n", ret);
        return -1;
    }

    hal_debug_print("BLE stack initialized successfully\n");
    hal_debug_print("  Memory used: %d bytes\n", BLE_DYN_ALLOC_SIZE);
    hal_debug_print("  Max connections: %d\n", NUM_LINKS);
    hal_debug_print("  ATT MTU: %d\n", BLE_ATT_MTU);

    return 0;
}

uint32_t ble_stack_tick(void)
{
    /* Process BLE stack and return time until next required processing */
    return BTLE_StackTick();
}

/*============================================================================
 * REQUIRED PLATFORM CALLBACKS
 * These are called by the BLE stack
 *============================================================================*/

/**
 * @brief Get random numbers from hardware RNG
 */
void BLEPLAT_RngGetRandom16(uint16_t* num)
{
    *num = (uint16_t)(hal_rng_get() & 0xFFFF);
}

void BLEPLAT_RngGetRandom32(uint32_t* num)
{
    *num = hal_rng_get();
}

/**
 * @brief Get current time in microseconds
 */
uint64_t BLEPLAT_GetCurrentSysTime(void)
{
    /* Convert milliseconds to microseconds */
    return (uint64_t)hal_get_tick_ms() * 1000;
}

/**
 * @brief Memory allocation for BLE stack
 */
void* BLEPLAT_MemCpy(void* dst, const void* src, uint32_t size)
{
    return memcpy(dst, src, size);
}

void* BLEPLAT_MemSet(void* dst, int value, uint32_t size)
{
    return memset(dst, value, size);
}

int BLEPLAT_MemCmp(const void* s1, const void* s2, uint32_t size)
{
    return memcmp(s1, s2, size);
}

/*============================================================================
 * NVM (Non-Volatile Memory) CALLBACKS
 * Used for storing bonding information
 *============================================================================*/

/**
 * @brief Read from NVM
 */
NVMDB_status_t NVMDB_ReadRecord(uint8_t id, uint8_t offset, uint8_t *data, uint8_t size)
{
    /* For this example, we don't use NVM storage */
    return NVMDB_STATUS_NOT_FOUND;
}

/**
 * @brief Write to NVM
 */
NVMDB_status_t NVMDB_WriteRecord(uint8_t id, uint8_t offset, const uint8_t *data, uint8_t size)
{
    /* For this example, we don't use NVM storage */
    return NVMDB_STATUS_OK;
}

/**
 * @brief Erase NVM record
 */
NVMDB_status_t NVMDB_EraseRecord(uint8_t id)
{
    return NVMDB_STATUS_OK;
}

/**
 * @brief Tick for NVM operations
 */
void NVMDB_Tick(void)
{
    /* Nothing to do */
}
