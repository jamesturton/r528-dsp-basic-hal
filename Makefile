# Makefile for R528/T113 HiFi4 DSP HAL
#
# This Makefile is configured for the Xtensa HiFi4 GCC toolchain.
# Download from: https://github.com/YuzukiHD/FreeRTOS-HIFI4-DSP/releases
#
# Adjust CROSS_COMPILE to point to your toolchain installation.

#==============================================================================
# Toolchain Configuration
#==============================================================================

# Path to Xtensa HiFi4 toolchain
CROSS_COMPILE  ?= xtensa-nxp_rt700_hifi4_zephyr-elf-

CC      = $(CROSS_COMPILE)gcc
AS      = $(CROSS_COMPILE)as
LD      = $(CROSS_COMPILE)ld
OBJCOPY = $(CROSS_COMPILE)objcopy
OBJDUMP = $(CROSS_COMPILE)objdump
SIZE    = $(CROSS_COMPILE)size
AR      = $(CROSS_COMPILE)ar

#==============================================================================
# Project Configuration
#==============================================================================

PROJECT = r528_hifi4_hal
TARGET  = $(PROJECT).elf
BIN     = $(PROJECT).bin
MAP     = $(PROJECT).map

# Source files
HAL_SRCS = \
    hal_core.c \
    gpio.c \
    uart.c \
    gpadc.c \
    timer.c \
    hstimer.c \
    watchdog.c \
    i2c.c \
    spi.c \
    pwm.c

# Assembly sources
ASM_SRCS = startup.S

EXAMPLE_SRCS = example.c

# All sources (for building example)
SRCS = $(HAL_SRCS) $(EXAMPLE_SRCS)

# Assembly objects
ASM_OBJS = $(ASM_SRCS:.S=.o)

# Object files
OBJS = $(SRCS:.c=.o)
HAL_OBJS = $(HAL_SRCS:.c=.o)

# Include directories
INCLUDES = -I.

#==============================================================================
# Compiler Flags
#==============================================================================

# Warning flags
WFLAGS = -Wall -Wextra -Wno-unused-parameter -Wno-unused-function

# Optimization (adjust as needed)
OPT = -O2

# HiFi4 DSP specific flags
# -mabi=call0       : Use Call0 ABI (no register windows)
# -mlongcalls       : Use indirect calls for long distances
# -mauto-litpools   : Automatically place literal pools (fixes l32r errors)
# -mtext-section-literals : Place literals in text section
ARCH_FLAGS = -mabi=call0 -mlongcalls -mauto-litpools -mtext-section-literals

# Combined CFLAGS
CFLAGS = $(OPT) $(WFLAGS) $(ARCH_FLAGS) $(INCLUDES)
CFLAGS += -ffunction-sections -fdata-sections
CFLAGS += -D__XTENSA__ -DCALL0_ABI

# Assembler flags
ASFLAGS = $(ARCH_FLAGS) -DCALL0_ABI

#==============================================================================
# Linker Configuration
#==============================================================================

# Linker script (you'll need to create or obtain this for your specific setup)
LDSCRIPT ?= link.ld

# Linker flags
LDFLAGS = -nostartfiles -nostdlib
LDFLAGS += -Wl,--gc-sections
LDFLAGS += -Wl,-Map=$(MAP)
ifneq ($(wildcard $(LDSCRIPT)),)
LDFLAGS += -T$(LDSCRIPT)
endif

#==============================================================================
# Build Rules
#==============================================================================

.PHONY: all clean hal lib example size

all: $(TARGET) $(BIN) size

# Build the HAL library
lib: libhal.a

libhal.a: $(HAL_OBJS)
	$(AR) rcs $@ $^

# Build the complete example
$(TARGET): $(ASM_OBJS) $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

# Create binary file
$(BIN): $(TARGET)
	$(OBJCOPY) -O binary $< $@

# Compile C files
%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

# Compile assembly files
%.o: %.S
	$(CC) $(ASFLAGS) -c -o $@ $<

# Show size information
size: $(TARGET)
	$(SIZE) $(TARGET)

# Generate disassembly
disasm: $(TARGET)
	$(OBJDUMP) -d -S $(TARGET) > $(PROJECT).dis

# Clean build artifacts
clean:
	rm -f $(OBJS) $(ASM_OBJS) $(TARGET) $(BIN) $(MAP) libhal.a *.dis *.d

#==============================================================================
# Dependency Generation
#==============================================================================

DEPS = $(OBJS:.o=.d)

%.d: %.c
	@$(CC) $(CFLAGS) -MM -MT $(@:.d=.o) $< > $@

-include $(DEPS)

#==============================================================================
# Help
#==============================================================================

help:
	@echo "R528/T113 HiFi4 DSP HAL Build System"
	@echo ""
	@echo "Targets:"
	@echo "  all      - Build everything (default)"
	@echo "  lib      - Build HAL library only (libhal.a)"
	@echo "  clean    - Remove build artifacts"
	@echo "  size     - Show memory usage"
	@echo "  disasm   - Generate disassembly"
	@echo "  help     - Show this help"
	@echo ""
	@echo "Configuration:"
	@echo "  CROSS_COMPILE  - Path to Xtensa toolchain (default: xtensa-nxp_rt700_hifi4_zephyr-elf-)"
	@echo "  LDSCRIPT       - Linker script (default: link.ld)"
	@echo "  OPT            - Optimization level (default: -O2)"
