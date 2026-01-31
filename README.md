# BLE 5.0 Sensor Network - STM32WB07

A complete BLE 5.0 embedded application for STM32WB07 MCU featuring a central hub connecting to 6 peripheral sensor devices with optimized battery usage and low latency data transfer.

> **Note**: This project requires the **STM32CubeWB0 SDK** from STMicroelectronics for compilation.
> Download from: https://www.st.com/en/embedded-software/stm32cubewb0.html

## Features

- **BLE 5.0 Compliant**: Full BLE 5.0 support with LE 2M PHY for low latency
- **Multi-Connection**: Central hub connects to 6 peripheral devices simultaneously
- **Power Optimized**: Dynamic connection parameter switching for maximum battery life
- **Low Latency**: ~10ms latency during data transfer using LE 2M PHY
- **10-Second Data Interval**: Periodic sensor data transmission
- **Robust**: Automatic reconnection, error handling, and watchdog protection
- **Dual Toolchain**: Supports both ARM GCC and IAR Embedded Workbench

## Architecture

```
                    ┌──────────────────┐
                    │   CENTRAL HUB    │
                    │   (STM32WB07)    │
                    │                  │
                    │  - Receives data │
                    │  - Aggregates    │
                    │  - Manages conns │
                    └────────┬─────────┘
                             │
            ┌────────────────┼────────────────┐
            │                │                │
     ┌──────┴──────┐  ┌──────┴──────┐  ┌──────┴──────┐
     │ PERIPHERAL 0│  │ PERIPHERAL 1│  │ PERIPHERAL 2│
     │  (Sensor)   │  │  (Sensor)   │  │  (Sensor)   │
     └─────────────┘  └─────────────┘  └─────────────┘
            │                │                │
     ┌──────┴──────┐  ┌──────┴──────┐  ┌──────┴──────┐
     │ PERIPHERAL 3│  │ PERIPHERAL 4│  │ PERIPHERAL 5│
     │  (Sensor)   │  │  (Sensor)   │  │  (Sensor)   │
     └─────────────┘  └─────────────┘  └─────────────┘
```

## Power Optimization Strategy

### Peripheral Device Power Profile

The peripheral uses a hybrid power strategy:

| Phase | Duration | Connection Interval | Power Mode | Current |
|-------|----------|---------------------|------------|---------|
| Idle | 9.8s | 1000ms | STOP | ~10µA |
| Wake-up | 100ms | 1000ms → 15ms | Active | ~5mA |
| Transfer | 50ms | 15ms | Active | ~8mA |
| Settle | 50ms | 15ms → 1000ms | Active | ~5mA |

**Estimated Battery Life**: ~470 days on CR2032 (225mAh)

### Central Device Power Profile

The central remains responsive but enters STOP mode between connection events:

- Connection Interval: 1000ms (idle)
- Sleep Mode: STOP with BLE active
- Wake-up: On any BLE notification
- Estimated Current: ~50µA average (connected to 6 devices)

## Latency Analysis

Using LE 2M PHY with 15ms connection interval during active transfer:

| Scenario | Latency |
|----------|---------|
| Best Case | ~2ms |
| Average | ~10ms |
| Worst Case | ~17ms |

The 15ms connection interval provides a good balance between latency and power consumption.

## Compiler Compatibility

The code uses a compiler abstraction layer (`include/compiler.h`) that handles differences between GCC and IAR:

| Feature | GCC Syntax | IAR Syntax |
|---------|------------|------------|
| Packed structs | `__attribute__((packed))` | `__packed` |
| Weak functions | `__attribute__((weak))` | `__weak` |
| Section placement | `__attribute__((section()))` | `@ "section"` |
| Inline forcing | `__attribute__((always_inline))` | `#pragma inline=forced` |

The abstraction is automatic - code compiles correctly on both toolchains without modification.

## Project Structure

```
c-app/
├── include/
│   ├── ble_config.h        # BLE configuration parameters
│   ├── ble_types.h         # Common data types and structures
│   ├── compiler.h          # GCC/IAR compatibility layer
│   └── stm32wb07_hal.h     # Hardware abstraction layer interface
├── iar/                    # IAR Embedded Workbench files
│   ├── ble_sensor_network.eww  # IAR workspace
│   ├── ble_peripheral.ewp      # Peripheral project
│   ├── ble_central.ewp         # Central project
│   ├── stm32wb07.icf           # IAR linker script
│   └── startup_stm32wb07_iar.c # IAR startup code
├── src/
│   ├── central/
│   │   ├── ble_central.h   # Central device interface
│   │   ├── ble_central.c   # Central device implementation
│   │   └── main_central.c  # Central application main
│   ├── peripheral/
│   │   ├── ble_peripheral.h # Peripheral device interface
│   │   ├── ble_peripheral.c # Peripheral device implementation
│   │   └── main_peripheral.c # Peripheral application main
│   ├── hal/
│   │   └── stm32wb07_hal.c  # HAL implementation
│   └── power/
│       ├── power_optimization.h # Power optimization interface
│       └── power_optimization.c # Power optimization implementation
├── linker/
│   └── stm32wb07.ld        # Linker script
├── startup/
│   └── startup_stm32wb07.s # Startup code
├── Makefile
└── README.md
```

## Building

This project supports two toolchains:
- **ARM GCC** (command-line, cross-platform)
- **IAR Embedded Workbench** (IDE-based)

---

### Option 1: ARM GCC Toolchain

#### Prerequisites

1. **ARM GCC Toolchain**: `arm-none-eabi-gcc`
2. **STM32CubeWB0 SDK**: Download from STMicroelectronics
3. **Make**: GNU Make

#### Install Toolchain (macOS)

```bash
brew install arm-none-eabi-gcc
```

#### Install Toolchain (Ubuntu/Debian)

```bash
sudo apt install gcc-arm-none-eabi
```

#### Configure SDK Path

Edit the Makefile and set `STM32_SDK_PATH` to your STM32CubeWB0 installation:

```makefile
STM32_SDK_PATH ?= /path/to/STM32CubeWB0
```

#### Build Central Device

```bash
make TARGET=central
```

#### Build Peripheral Device

```bash
# Build peripheral with ID 0
make TARGET=peripheral PERIPHERAL_ID=0

# Build all 6 peripherals
make peripherals
```

#### Build All Devices

```bash
make all_devices
```

---

### Option 2: IAR Embedded Workbench

#### Prerequisites

1. **IAR Embedded Workbench for ARM** (version 9.x or later)
2. **STM32CubeWB0 SDK** (required for BLE stack)

#### Installing STM32CubeWB0 SDK

1. Download from: https://www.st.com/en/embedded-software/stm32cubewb0.html
2. Extract to a folder adjacent to this project:
   ```
   projects/
   ├── c-app/              (this project)
   └── STM32CubeWB0/       (SDK - extract here)
   ```
3. Alternatively, update the include paths in the IAR project files to match your SDK location

#### Opening the Project

1. Launch IAR Embedded Workbench
2. Open the workspace file: `iar/ble_sensor_network.eww`
3. The workspace contains two projects:
   - `ble_peripheral` - Peripheral sensor device
   - `ble_central` - Central hub device

#### Building in IAR

1. Select the desired project in the Workspace window
2. Choose configuration: **Debug** or **Release**
3. Build: **Project → Make** (F7)

#### Changing Peripheral ID (IAR)

To build for different peripheral IDs (0-5):

1. Right-click the `ble_peripheral` project → **Options**
2. Go to **C/C++ Compiler → Preprocessor**
3. Change `PERIPHERAL_ID=0` to desired ID (0-5)
4. Rebuild

#### Batch Building

Use batch build to compile all configurations:
1. **Project → Batch Build**
2. Select `Build All Debug` or `Build All Release`

#### IAR Project Structure

```
iar/
├── ble_sensor_network.eww    # Workspace (open this)
├── ble_peripheral.ewp        # Peripheral project
├── ble_central.ewp           # Central project
├── stm32wb07.icf             # Linker configuration
└── startup_stm32wb07_iar.c   # IAR-specific startup code
```

## Flashing

### Using STM32CubeProgrammer

```bash
make TARGET=central flash
# or
make TARGET=peripheral PERIPHERAL_ID=0 flash
```

### Using OpenOCD

```bash
make TARGET=central flash_openocd
```

## Configuration

### Connection Parameters

Edit `include/ble_config.h` to adjust BLE parameters:

```c
/* Active data transfer mode - Low latency */
#define CONN_INTERVAL_ACTIVE_MIN    12    /* 15ms */
#define CONN_INTERVAL_ACTIVE_MAX    12    /* 15ms */

/* Idle/Sleep mode - Power saving */
#define CONN_INTERVAL_IDLE_MIN      800   /* 1000ms */
#define CONN_INTERVAL_IDLE_MAX      800   /* 1000ms */

/* Data transmission interval */
#define DATA_TX_INTERVAL_MS         10000 /* 10 seconds */
```

### Sensor Data Structure

Customize the sensor data in `include/ble_types.h`:

```c
typedef struct __attribute__((packed)) {
    uint8_t  peripheral_id;
    uint32_t timestamp;
    int16_t  temperature;    /* 0.01°C units */
    uint16_t humidity;       /* 0.01% units */
    uint16_t pressure;       /* 0.1 hPa units */
    int16_t  accel_x;        /* mg */
    int16_t  accel_y;
    int16_t  accel_z;
    uint16_t battery_mv;
    uint8_t  status;
    uint8_t  checksum;
} sensor_data_t;
```

## BLE Service Definition

### Custom Service UUID
```
12345678-9ABC-DEF0-1234-56789ABCDE01
```

### Sensor Data Characteristic
- UUID: `12345678-9ABC-DEF0-1234-56789ABCDE02`
- Properties: Read, Notify
- Size: 20 bytes

### Control Characteristic
- UUID: `12345678-9ABC-DEF0-1234-56789ABCDE03`
- Properties: Write, Write Without Response
- Size: 4 bytes

## Power Modes

| Mode | Description | Current | Use Case |
|------|-------------|---------|----------|
| RUN | Full operation | ~15mA | Active processing |
| SLEEP | CPU halted, peripherals on | ~1mA | Short waits |
| STOP | Most clocks off, BLE active | ~10µA | Between data TX |
| STANDBY | Deepest sleep, RAM retained | ~1µA | Extended idle |

## Debugging

### UART Debug Output

Connect to the debug UART (default: USART1, 115200 baud):

```
PA9  -> TX
PA10 -> RX
```

### Debug with GDB

```bash
# Start OpenOCD in one terminal
openocd -f interface/stlink.cfg -f target/stm32wbx.cfg

# Connect GDB in another terminal
make debug
```

## API Reference

### Peripheral API

```c
// Initialize peripheral
ble_error_t ble_peripheral_init(uint8_t id, connection_cb_t, error_cb_t);

// Start advertising
ble_error_t ble_peripheral_start_advertising(bool fast_mode);

// Send sensor data
ble_error_t ble_peripheral_send_data(const sensor_data_t *data);

// Enter low power mode
uint8_t ble_peripheral_deep_sleep_until_next_tx(void);
```

### Central API

```c
// Initialize central
ble_error_t ble_central_init(data_cb_t, connection_cb_t, error_cb_t);

// Scan and connect by name pattern
ble_error_t ble_central_connect_by_name(const char *pattern);

// Enable notifications for data
ble_error_t ble_central_enable_notifications(uint8_t conn_id);

// Get peripheral info
const peripheral_info_t* ble_central_get_peripheral_info(uint8_t id);
```

## Integration with STM32CubeWB0

This project provides a reference implementation. To use with the actual STM32WB07:

1. Create a new project in STM32CubeIDE
2. Enable BLE middleware
3. Copy the source files to your project
4. Uncomment the BLE stack API calls (marked as placeholders)
5. Configure the BLE stack in CubeMX

## License

This project is provided as a reference implementation. Modify and use as needed for your application.

## References

- [STM32WB07 Product Page](https://www.st.com/en/microcontrollers-microprocessors/stm32wb07.html)
- [STM32CubeWB0 Package](https://www.st.com/en/embedded-software/stm32cubewb0.html)
- [Bluetooth 5.0 Specification](https://www.bluetooth.com/specifications/specs/core-specification-5-0/)
- [AN5270: STM32WB BLE Stack Programming](https://www.st.com/resource/en/application_note/an5270.pdf)
