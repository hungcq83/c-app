#==============================================================================
# Makefile for STM32WB07 BLE 5.0 Application
# Central Hub and 6 Peripheral Sensors
#==============================================================================

#------------------------------------------------------------------------------
# Tool Definitions
#------------------------------------------------------------------------------
PREFIX = arm-none-eabi-
CC = $(PREFIX)gcc
AS = $(PREFIX)gcc -x assembler-with-cpp
CP = $(PREFIX)objcopy
SZ = $(PREFIX)size
HEX = $(CP) -O ihex
BIN = $(CP) -O binary -S

#------------------------------------------------------------------------------
# Target Selection (central or peripheral)
#------------------------------------------------------------------------------
# Set TARGET to 'central' or 'peripheral' when invoking make
# Example: make TARGET=peripheral PERIPHERAL_ID=0
TARGET ?= peripheral
PERIPHERAL_ID ?= 0

#------------------------------------------------------------------------------
# Project Structure
#------------------------------------------------------------------------------
PROJECT_NAME = ble_sensor

# Build output directory
BUILD_DIR = build/$(TARGET)

# Source directories
SRC_DIRS = src/hal src/power
ifeq ($(TARGET), central)
  SRC_DIRS += src/central
  MAIN_SRC = src/central/main_central.c
else
  SRC_DIRS += src/peripheral
  MAIN_SRC = src/peripheral/main_peripheral.c
endif

# Include directories
INC_DIRS = include src/hal src/power src/central src/peripheral

# STM32WB07 SDK paths (adjust these to your installation)
STM32_SDK_PATH ?= /opt/STM32CubeWB0
STM32_HAL_PATH = $(STM32_SDK_PATH)/Drivers/STM32WB0x_HAL_Driver
STM32_CMSIS_PATH = $(STM32_SDK_PATH)/Drivers/CMSIS
BLE_STACK_PATH = $(STM32_SDK_PATH)/Middlewares/ST/STM32_BLE

# Add SDK include paths
INC_DIRS += $(STM32_HAL_PATH)/Inc
INC_DIRS += $(STM32_CMSIS_PATH)/Device/ST/STM32WB0x/Include
INC_DIRS += $(STM32_CMSIS_PATH)/Include
INC_DIRS += $(BLE_STACK_PATH)/includes

#------------------------------------------------------------------------------
# Source Files
#------------------------------------------------------------------------------
# C sources
C_SOURCES = $(MAIN_SRC)
C_SOURCES += $(foreach dir, $(SRC_DIRS), $(wildcard $(dir)/*.c))

# ASM sources (startup file)
ASM_SOURCES = startup/startup_stm32wb07.s

# Linker script
LDSCRIPT = linker/stm32wb07.ld

#------------------------------------------------------------------------------
# Compiler Flags
#------------------------------------------------------------------------------
# MCU flags
CPU = -mcpu=cortex-m0plus
FPU =
FLOAT-ABI =
MCU = $(CPU) -mthumb $(FPU) $(FLOAT-ABI)

# C defines
C_DEFS = \
  -DSTM32WB07 \
  -DUSE_HAL_DRIVER \
  -DBLE_STACK_CONFIGURATION=BLE_STACK_FULL_CONF

# Target-specific defines
ifeq ($(TARGET), central)
  C_DEFS += -DBUILD_CENTRAL
else
  C_DEFS += -DBUILD_PERIPHERAL -DPERIPHERAL_ID=$(PERIPHERAL_ID)
endif

# Include paths
C_INCLUDES = $(addprefix -I, $(INC_DIRS))

# Optimization
# -O0: No optimization (debug)
# -Os: Optimize for size
# -O2: Optimize for speed
OPT = -Os

# Debug info
DEBUG = -g3 -gdwarf-2

# Warning flags
WARNINGS = -Wall -Wextra -Wno-unused-parameter

# C flags
CFLAGS = $(MCU) $(C_DEFS) $(C_INCLUDES) $(OPT) $(DEBUG) $(WARNINGS)
CFLAGS += -fdata-sections -ffunction-sections
CFLAGS += -std=c11

# Generate dependency files
CFLAGS += -MMD -MP -MF"$(@:%.o=%.d)"

#------------------------------------------------------------------------------
# Linker Flags
#------------------------------------------------------------------------------
# Libraries
LIBS = -lc -lm -lnosys
LIBDIR =

# Linker flags
LDFLAGS = $(MCU) -specs=nano.specs -T$(LDSCRIPT) $(LIBDIR) $(LIBS)
LDFLAGS += -Wl,-Map=$(BUILD_DIR)/$(PROJECT_NAME)_$(TARGET).map,--cref
LDFLAGS += -Wl,--gc-sections

#------------------------------------------------------------------------------
# Build Rules
#------------------------------------------------------------------------------
# Default target
all: $(BUILD_DIR)/$(PROJECT_NAME)_$(TARGET).elf \
     $(BUILD_DIR)/$(PROJECT_NAME)_$(TARGET).hex \
     $(BUILD_DIR)/$(PROJECT_NAME)_$(TARGET).bin

# Object files
OBJECTS = $(addprefix $(BUILD_DIR)/, $(notdir $(C_SOURCES:.c=.o)))
OBJECTS += $(addprefix $(BUILD_DIR)/, $(notdir $(ASM_SOURCES:.s=.o)))

vpath %.c $(sort $(dir $(C_SOURCES)))
vpath %.s $(sort $(dir $(ASM_SOURCES)))

# Create build directory
$(BUILD_DIR):
	mkdir -p $@

# C source compilation
$(BUILD_DIR)/%.o: %.c Makefile | $(BUILD_DIR)
	@echo "CC $<"
	@$(CC) -c $(CFLAGS) -o $@ $<

# ASM source compilation
$(BUILD_DIR)/%.o: %.s Makefile | $(BUILD_DIR)
	@echo "AS $<"
	@$(AS) -c $(CFLAGS) -o $@ $<

# Link
$(BUILD_DIR)/$(PROJECT_NAME)_$(TARGET).elf: $(OBJECTS) Makefile
	@echo "LD $@"
	@$(CC) $(OBJECTS) $(LDFLAGS) -o $@
	@$(SZ) $@

# Generate hex file
$(BUILD_DIR)/%.hex: $(BUILD_DIR)/%.elf
	@echo "HEX $@"
	@$(HEX) $< $@

# Generate binary file
$(BUILD_DIR)/%.bin: $(BUILD_DIR)/%.elf
	@echo "BIN $@"
	@$(BIN) $< $@

#------------------------------------------------------------------------------
# Convenience Targets
#------------------------------------------------------------------------------
# Build central
central:
	$(MAKE) TARGET=central

# Build all peripherals (0-5)
peripherals:
	$(MAKE) TARGET=peripheral PERIPHERAL_ID=0
	$(MAKE) TARGET=peripheral PERIPHERAL_ID=1
	$(MAKE) TARGET=peripheral PERIPHERAL_ID=2
	$(MAKE) TARGET=peripheral PERIPHERAL_ID=3
	$(MAKE) TARGET=peripheral PERIPHERAL_ID=4
	$(MAKE) TARGET=peripheral PERIPHERAL_ID=5

# Build specific peripheral
peripheral%:
	$(MAKE) TARGET=peripheral PERIPHERAL_ID=$*

# Build everything
all_devices: central peripherals

# Clean
clean:
	rm -rf build

# Flash using STM32 Programmer CLI
flash: $(BUILD_DIR)/$(PROJECT_NAME)_$(TARGET).bin
	STM32_Programmer_CLI -c port=SWD -w $< 0x08000000 -v -rst

# Flash using OpenOCD
flash_openocd: $(BUILD_DIR)/$(PROJECT_NAME)_$(TARGET).elf
	openocd -f interface/stlink.cfg -f target/stm32wbx.cfg \
	        -c "program $< verify reset exit"

# Debug using GDB
debug: $(BUILD_DIR)/$(PROJECT_NAME)_$(TARGET).elf
	$(PREFIX)gdb -x gdbinit $<

# Show size information
size: $(BUILD_DIR)/$(PROJECT_NAME)_$(TARGET).elf
	$(SZ) --format=berkeley $<
	$(SZ) --format=sysv $<

# Print configuration
info:
	@echo "Target: $(TARGET)"
	@echo "Peripheral ID: $(PERIPHERAL_ID)"
	@echo "Sources: $(C_SOURCES)"
	@echo "Objects: $(OBJECTS)"

#------------------------------------------------------------------------------
# Include dependency files
#------------------------------------------------------------------------------
-include $(wildcard $(BUILD_DIR)/*.d)

.PHONY: all clean flash flash_openocd debug size info central peripherals all_devices
