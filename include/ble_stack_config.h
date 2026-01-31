/**
 * @file ble_stack_config.h
 * @brief BLE Stack Configuration for STM32WB07
 * 
 * This file defines the BLE stack initialization parameters
 * and event callback declarations.
 * 
 * Requires: STM32CubeWB0 SDK
 */

#ifndef BLE_STACK_CONFIG_H
#define BLE_STACK_CONFIG_H

#include <stdint.h>
#include "ble_config.h"

/*============================================================================
 * BLE STACK CONFIGURATION PARAMETERS
 *============================================================================*/

/* Number of GATT attributes */
#define NUM_GATT_ATTRIBUTES             68

/* Number of GATT services */
#define NUM_GATT_SERVICES               4

/* Number of GATT characteristics */  
#define NUM_GATT_CHARACTERISTICS        8

/* ATT MTU size */
#define BLE_ATT_MTU                     MAX_ATT_MTU

/* Maximum number of links (connections) */
#define NUM_LINKS                       MAX_NUM_CONNECTIONS

/* Number of memory blocks for BLE stack */
#define NUM_MBLOCKS                     MBLOCKS_COUNT

/* BLE stack options */
#define BLE_STACK_OPTIONS               0

/*============================================================================
 * ADVERTISING DATA TYPE DEFINITIONS
 *============================================================================*/

/* AD Types */
#define AD_TYPE_FLAGS                               0x01
#define AD_TYPE_16_BIT_SERV_UUID                    0x02
#define AD_TYPE_16_BIT_SERV_UUID_CMPLT_LIST         0x03
#define AD_TYPE_32_BIT_SERV_UUID                    0x04
#define AD_TYPE_32_BIT_SERV_UUID_CMPLT_LIST         0x05
#define AD_TYPE_128_BIT_SERV_UUID                   0x06
#define AD_TYPE_128_BIT_SERV_UUID_CMPLT_LIST        0x07
#define AD_TYPE_SHORTENED_LOCAL_NAME                0x08
#define AD_TYPE_COMPLETE_LOCAL_NAME                 0x09
#define AD_TYPE_TX_POWER_LEVEL                      0x0A
#define AD_TYPE_CLASS_OF_DEVICE                     0x0D
#define AD_TYPE_SEC_MGR_TK_VALUE                    0x10
#define AD_TYPE_SEC_MGR_OOB_FLAGS                   0x11
#define AD_TYPE_SLAVE_CONN_INTERVAL                 0x12
#define AD_TYPE_SERV_SOLICIT_16_BIT_UUID_LIST       0x14
#define AD_TYPE_SERV_SOLICIT_128_BIT_UUID_LIST      0x15
#define AD_TYPE_SERVICE_DATA                        0x16
#define AD_TYPE_APPEARANCE                          0x19
#define AD_TYPE_ADVERTISING_INTERVAL                0x1A
#define AD_TYPE_LE_ROLE                             0x1C
#define AD_TYPE_SERV_SOLICIT_32_BIT_UUID_LIST       0x1F
#define AD_TYPE_URI                                 0x24
#define AD_TYPE_MANUFACTURER_SPECIFIC_DATA          0xFF

/* Flags AD Type values */
#define FLAG_BIT_LE_LIMITED_DISCOVERABLE_MODE       0x01
#define FLAG_BIT_LE_GENERAL_DISCOVERABLE_MODE       0x02
#define FLAG_BIT_BR_EDR_NOT_SUPPORTED               0x04
#define FLAG_BIT_LE_BR_EDR_CONTROLLER               0x08
#define FLAG_BIT_LE_BR_EDR_HOST                     0x10

/*============================================================================
 * GAP DEFINITIONS
 *============================================================================*/

/* GAP Modes */
#define GAP_MODE_NON_DISCOVERABLE                   0x00
#define GAP_MODE_LIMITED_DISCOVERABLE               0x01
#define GAP_MODE_GENERAL_DISCOVERABLE               0x02
#define GAP_MODE_BROADCAST                          0x03

/* Advertising filter policy */
#define ADV_NO_WHITE_LIST_USE                       0x00
#define ADV_WHITE_LIST_FOR_SCAN                     0x01
#define ADV_WHITE_LIST_FOR_CONN                     0x02
#define ADV_WHITE_LIST_FOR_ALL                      0x03

/* Advertising data operation */
#define ADV_COMPLETE_DATA                           0x03
#define ADV_UNCHANGED_DATA                          0x04

/* Security/Bonding */
#define NO_BONDING                                  0x00
#define BONDING                                     0x01

/* MITM protection */
#define MITM_PROTECTION_NOT_REQUIRED                0x00
#define MITM_PROTECTION_REQUIRED                    0x01

/* Secure Connections */
#define SC_IS_NOT_SUPPORTED                         0x00
#define SC_IS_SUPPORTED                             0x01
#define SC_IS_MANDATORY                             0x02

/* Keypress notification */
#define KEYPRESS_IS_NOT_SUPPORTED                   0x00
#define KEYPRESS_IS_SUPPORTED                       0x01

/* Fixed PIN */
#define DONOT_USE_FIXED_PIN_FOR_PAIRING             0x00
#define USE_FIXED_PIN_FOR_PAIRING                   0x01

/*============================================================================
 * BLE STACK INITIALIZATION
 *============================================================================*/

/**
 * @brief Initialize the BLE stack
 * @return 0 on success, error code on failure
 * 
 * This function should be called before any BLE operations.
 * It initializes the BLE radio and protocol stack.
 */
int ble_stack_init(void);

/**
 * @brief Process BLE stack events
 * @return Time in ms until next required processing
 * 
 * This function should be called periodically from the main loop.
 * It processes pending BLE events and returns the time until
 * the next required call.
 */
uint32_t ble_stack_tick(void);

/*============================================================================
 * BLE EVENT CALLBACK DECLARATIONS
 * These are implemented in the application (ble_peripheral.c or ble_central.c)
 *============================================================================*/

/**
 * @brief Connection complete event
 */
void hci_le_connection_complete_event(uint8_t Status,
                                      uint16_t Connection_Handle,
                                      uint8_t Role,
                                      uint8_t Peer_Address_Type,
                                      uint8_t Peer_Address[6],
                                      uint16_t Conn_Interval,
                                      uint16_t Conn_Latency,
                                      uint16_t Supervision_Timeout,
                                      uint8_t Master_Clock_Accuracy);

/**
 * @brief Enhanced connection complete event (BLE 5.0)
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
                                               uint8_t Master_Clock_Accuracy);

/**
 * @brief Disconnection complete event
 */
void hci_disconnection_complete_event(uint8_t Status,
                                      uint16_t Connection_Handle,
                                      uint8_t Reason);

/**
 * @brief PHY update complete event
 */
void hci_le_phy_update_complete_event(uint8_t Status,
                                      uint16_t Connection_Handle,
                                      uint8_t TX_PHY,
                                      uint8_t RX_PHY);

/**
 * @brief Connection parameter update complete event
 */
void hci_le_connection_update_complete_event(uint8_t Status,
                                             uint16_t Connection_Handle,
                                             uint16_t Conn_Interval,
                                             uint16_t Conn_Latency,
                                             uint16_t Supervision_Timeout);

/**
 * @brief GATT attribute modified event
 */
void aci_gatt_attribute_modified_event(uint16_t Connection_Handle,
                                       uint16_t Attr_Handle,
                                       uint16_t Offset,
                                       uint16_t Attr_Data_Length,
                                       uint8_t Attr_Data[]);

/**
 * @brief GATT TX pool available event
 */
void aci_gatt_tx_pool_available_event(uint16_t Connection_Handle,
                                      uint16_t Available_Buffers);

/**
 * @brief Advertising report event (for central scanning)
 */
void hci_le_advertising_report_event(uint8_t Num_Reports,
                                     uint8_t Event_Type[],
                                     uint8_t Address_Type[],
                                     uint8_t Address[][6],
                                     uint8_t Length_Data[],
                                     uint8_t Data[],
                                     uint8_t RSSI[]);

/**
 * @brief Extended advertising report event (BLE 5.0)
 */
void hci_le_extended_advertising_report_event(uint8_t Num_Reports,
                                              void *Report);

#endif /* BLE_STACK_CONFIG_H */
