# R528/T113 HiFi4 DSP Baremetal HAL

A simple, minimal Hardware Abstraction Layer (HAL) for the Cadence Tensilica HiFi4 DSP
found in Allwinner R528/T113 SoCs.

**Uses Call0 ABI** (no register windows) for simpler code generation and debugging.

## Features

- **GPIO**: Input/output, pull resistors, external interrupts
- **UART**: 16550-compatible, blocking and interrupt-driven modes
- **GPADC**: General Purpose ADC with single-shot and continuous modes
- **Timer**: 32-bit down counters with one-shot and periodic modes
- **HSTimer**: 56-bit high-speed timers for precise timing
- **Watchdog**: System watchdog with reset or interrupt modes
- **I2C/TWI**: Master mode I2C with standard/fast mode support
- **SPI**: Master mode SPI with configurable modes 0-3
- **PWM**: Up to 8 channels with dead zone support
- **Call0 ABI**: Simpler calling convention, no register window overhead

## File Structure

```
r528_hifi4_hal/
├── hal.h           # Main header with all definitions and API declarations
├── hal_core.c      # Core HAL functions, interrupt dispatcher, delays
├── gpio.c          # GPIO driver implementation
├── uart.c          # UART driver implementation
├── gpadc.c         # ADC driver implementation
├── timer.c         # 32-bit timer driver
├── hstimer.c       # High-speed 56-bit timer driver
├── watchdog.c      # Watchdog timer driver
├── i2c.c           # I2C/TWI master driver
├── spi.c           # SPI master driver
├── pwm.c           # PWM driver
├── startup.S       # Reset vector and interrupt handlers (Call0 ABI)
├── link.ld         # Linker script
├── example.c       # Example application
├── Makefile        # Build system
└── README.md       # This file
```

## Register Addresses (R528/T113)

| Peripheral | Base Address |
|------------|-------------|
| PIO (GPIO) | 0x02000000  |
| PWM        | 0x02000C00  |
| CCU        | 0x02001000  |
| GPADC      | 0x02009000  |
| HSTimer    | 0x02040000  |
| Timer      | 0x02050000  |
| Watchdog   | 0x02050020  |
| UART0      | 0x02500000  |
| UART1      | 0x02500400  |
| UART2      | 0x02500800  |
| UART3      | 0x02500C00  |
| TWI0       | 0x02502000  |
| TWI1       | 0x02502400  |
| TWI2       | 0x02502800  |
| TWI3       | 0x02502C00  |
| SPI0       | 0x04025000  |
| SPI1       | 0x04026000  |

## Building

### Prerequisites

You need the Xtensa HiFi4 GCC toolchain. Get it from:
https://github.com/YuzukiHD/FreeRTOS-HIFI4-DSP/releases

### Compile

```bash
# Set toolchain path
export TOOLCHAIN_PATH=/path/to/xtensa-hifi4-dsp

# Build everything
make all

# Build only the HAL library
make lib

# Clean
make clean
```

## Usage Example

### Basic GPIO

```c
#include "hal.h"

int main(void) {
    hal_init();
    
    // Configure pin as output
    gpio_pin_t led = GPIO_PIN(GPIO_PORT_D, 22);
    gpio_set_mode(led, GPIO_MODE_OUTPUT);
    
    while (1) {
        gpio_toggle(led);
        delay_ms(500);
    }
}
```

### UART Communication

```c
#include "hal.h"

int main(void) {
    hal_init();
    
    uart_config_t cfg = {
        .baudrate = 115200,
        .data_bits = 8,
        .stop_bits = 1,
        .parity = UART_PARITY_NONE,
    };
    uart_init(UART_0, &cfg, 24000000);
    
    uart_puts(UART_0, "Hello from HiFi4 DSP!\r\n");
    
    while (1) {
        if (uart_rx_ready(UART_0)) {
            char c = uart_getc(UART_0);
            uart_putc(UART_0, c);  // Echo
        }
    }
}
```

### ADC Reading

```c
#include "hal.h"

int main(void) {
    hal_init();
    
    gpadc_init(1000);  // 1 kHz sample rate
    gpadc_channel_enable(GPADC_CHANNEL_0);
    
    while (1) {
        uint16_t raw = gpadc_read(GPADC_CHANNEL_0);
        uint32_t mv = gpadc_read_mv(GPADC_CHANNEL_0);
        
        // Do something with the values...
        delay_ms(100);
    }
}
```

### GPIO Interrupt

```c
#include "hal.h"

volatile bool button_pressed = false;

void button_handler(uint32_t irq, void *arg) {
    button_pressed = true;
}

int main(void) {
    hal_init();
    
    gpio_pin_t button = GPIO_PIN(GPIO_PORT_E, 10);
    gpio_set_pull(button, GPIO_PULL_UP);
    gpio_irq_configure(button, GPIO_IRQ_FALLING, button_handler, NULL);
    gpio_irq_enable(button);
    
    while (1) {
        if (button_pressed) {
            button_pressed = false;
            // Handle button press...
        }
    }
}
```

### Timer (Periodic Interrupt)

```c
#include "hal.h"

volatile uint32_t tick_count = 0;

void timer_callback(uint32_t irq, void *arg) {
    tick_count++;
}

int main(void) {
    hal_init();
    
    // Initialize timer with 24MHz clock, no prescaler
    timer_init(TIMER_0, TIMER_CLK_OSC24M, 0);
    
    // Start periodic timer at 1ms interval (1000 Hz)
    timer_start_periodic(TIMER_0, 1000, timer_callback, NULL);
    
    while (1) {
        // tick_count increments every 1ms
    }
}
```

### High-Speed Timer

```c
#include "hal.h"

int main(void) {
    hal_init();
    
    // Initialize high-speed timer, no prescaler (24 MHz)
    hstimer_init(HSTIMER_0, 0);
    
    // One-shot timer for 100 microseconds
    hstimer_start_oneshot(HSTIMER_0, 100000, my_callback, NULL);
    
    // Or use for measuring time:
    uint64_t start = hstimer_get_counter(HSTIMER_0);
    // ... do something ...
    uint64_t elapsed = start - hstimer_get_counter(HSTIMER_0);
}
```

### Watchdog

```c
#include "hal.h"

int main(void) {
    hal_init();
    
    // Initialize watchdog with 2 second timeout, system reset on expire
    watchdog_init(2000, true);
    watchdog_start();
    
    while (1) {
        // Must kick watchdog within 2 seconds
        watchdog_kick();
        
        // Do work...
        delay_ms(500);
    }
}
```

### I2C

```c
#include "hal.h"

int main(void) {
    hal_init();
    
    i2c_config_t cfg = {
        .speed_hz = 400000,  // 400 kHz (Fast mode)
    };
    i2c_init(I2C_0, &cfg, 24000000);
    
    // Write to device at address 0x50
    uint8_t data[] = {0x00, 0x01, 0x02};
    i2c_write(I2C_0, 0x50, data, sizeof(data));
    
    // Read from register 0x00
    uint8_t reg = 0x00;
    uint8_t buf[4];
    i2c_write_read(I2C_0, 0x50, &reg, 1, buf, 4);
    
    // Or use the convenience function
    i2c_read_reg(I2C_0, 0x50, 0x00, buf, 4);
}
```

### SPI

```c
#include "hal.h"

int main(void) {
    hal_init();
    
    spi_config_t cfg = {
        .speed_hz = 1000000,     // 1 MHz
        .mode = SPI_MODE_0,      // CPOL=0, CPHA=0
        .bits_per_word = 8,
        .lsb_first = false,
    };
    spi_init(SPI_0, &cfg, 24000000);
    
    // Assert CS, transfer data, deassert CS
    spi_cs_control(SPI_0, 0, true);
    
    uint8_t tx[] = {0x9F};  // Read JEDEC ID command
    uint8_t rx[4];
    spi_transfer(SPI_0, tx, rx, 1);     // Send command
    spi_transfer(SPI_0, NULL, rx, 3);   // Read 3 bytes
    
    spi_cs_control(SPI_0, 0, false);
}
```

### PWM

```c
#include "hal.h"

int main(void) {
    hal_init();
    
    // Configure PWM channel 0 for 1 kHz, 50% duty cycle
    pwm_config_t cfg = {
        .frequency_hz = 1000,
        .duty_percent = 50,
        .active_high = true,
    };
    pwm_init(PWM_CH0, &cfg, 24000000);
    
    // Enable output
    pwm_enable(PWM_CH0);
    
    // Adjust duty cycle dynamically
    for (int duty = 0; duty <= 100; duty += 10) {
        pwm_set_duty(PWM_CH0, duty);
        delay_ms(100);
    }
}
```

## Interrupt Architecture

The HAL uses a two-level interrupt system:

1. **System-level IRQs**: Handled by the DSP interrupt controller
2. **Per-peripheral dispatchers**: Route interrupts to user callbacks

When you call `gpio_irq_configure()` or `uart_irq_enable()`, the HAL:
1. Registers a system-level handler for that peripheral's IRQ
2. Stores your callback for the specific pin/channel
3. The system handler reads peripheral status and dispatches to your callback

## Call0 ABI

This HAL uses the **Call0 ABI** instead of the windowed ABI:

- **No register windows** - simpler context switching
- **a0** is the return address
- **a1** is the stack pointer
- **a2-a7** are argument/return registers (caller-saved)
- **a8-a15** are callee-saved registers

The Makefile sets `-mabi=call0` automatically.

## Compiler Flags

Key flags used to avoid common Xtensa issues:

```makefile
ARCH_FLAGS = -mabi=call0 -mlongcalls -mauto-litpools -mtext-section-literals
```

- `-mabi=call0` - Use Call0 ABI
- `-mlongcalls` - Use indirect calls for functions that might be far
- `-mauto-litpools` - Automatically place literal pools (fixes l32r errors)
- `-mtext-section-literals` - Place literals in text section for accessibility

## Notes

### Clock Configuration

This HAL assumes clocks are already configured (typically by the ARM core or
bootloader). If you need to configure clocks from the DSP, you'll need to
add CCU register access.

### Memory Map

The DSP has its own view of the system memory map. Most peripherals are
accessible at the same addresses as from the ARM cores, but some DSP-specific
peripherals exist. The addresses in this HAL are for the shared peripherals.

### Linker Script

You'll need a linker script appropriate for your memory configuration.
The DSP typically runs from internal SRAM or a dedicated memory region.
Example layout:

```
MEMORY {
    IRAM : ORIGIN = 0x00400000, LENGTH = 64K
    DRAM : ORIGIN = 0x00420000, LENGTH = 64K
}
```

### Debugging

UART0 is commonly used for debug output. The `hal_debug_print()` and
`hal_debug_hex()` functions provide simple debug output via UART0.

## Differences from FreeRTOS-HIFI4-DSP

This HAL is designed to be simpler than the FreeRTOS port:

1. **No RTOS dependency** - Pure baremetal
2. **Minimal abstraction** - Direct register access where appropriate
3. **Focused scope** - Only GPIO, UART, and ADC
4. **Clear interrupt model** - Simple callback-based interrupts

## License

This code is provided as-is for educational and development purposes.
Adapt freely for your projects.

## References

- [YuzukiHD FreeRTOS-HIFI4-DSP](https://github.com/YuzukiHD/FreeRTOS-HIFI4-DSP)
- [Allwinner R528 User Manual](https://bbs.aw-ol.com/assets/uploads/files/1645007527374-r528_user_manual_v1.3.pdf)
- [linux-sunxi wiki](https://linux-sunxi.org/)
