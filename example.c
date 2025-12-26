/**
 * @file example.c
 * @brief Example application demonstrating R528/T113 HiFi4 DSP HAL usage
 * 
 * This example shows how to use GPIO, UART, and ADC with interrupts.
 */

#include "hal.h"

/*============================================================================
 * Configuration
 *============================================================================*/

/* Example pin definitions - adjust for your board */
#define LED_PIN         GPIO_PIN(GPIO_PORT_D, 22)   /* Example LED on PD22 */
#define BUTTON_PIN      GPIO_PIN(GPIO_PORT_E, 10)   /* Example button on PE10 */

/* UART configuration */
#define DEBUG_UART      UART_0
#define UART_BAUDRATE   115200
#define UART_CLOCK      24000000    /* 24 MHz UART clock */

/* ADC configuration */
#define ADC_CHANNEL     GPADC_CHANNEL_0
#define ADC_SAMPLE_RATE 1000        /* 1 kHz sample rate */

/*============================================================================
 * Global Variables
 *============================================================================*/

static volatile bool button_pressed = false;
static volatile bool adc_data_ready = false;
static volatile uint16_t adc_value = 0;

/* UART RX buffer (simple circular buffer) */
#define RX_BUFFER_SIZE  64
static volatile uint8_t rx_buffer[RX_BUFFER_SIZE];
static volatile uint32_t rx_head = 0;
static volatile uint32_t rx_tail = 0;

/*============================================================================
 * External declarations for non-blocking UART
 *============================================================================*/

extern bool uart_getc_nb(uart_id_t uart_id, uint8_t *data);

/*============================================================================
 * Interrupt Handlers
 *============================================================================*/

/**
 * @brief GPIO button interrupt handler
 */
static void button_irq_handler(uint32_t irq, void *arg)
{
    (void)irq;
    (void)arg;
    
    button_pressed = true;
    
    /* Toggle LED on button press */
    gpio_toggle(LED_PIN);
    
    /* Clear the interrupt (already done by HAL, but explicit for clarity) */
    gpio_irq_clear(BUTTON_PIN);
}

/**
 * @brief ADC data ready interrupt handler
 */
static void adc_irq_handler(uint32_t irq, void *arg)
{
    (void)irq;
    (void)arg;
    
    /* Read ADC data */
    adc_value = gpadc_read_data(ADC_CHANNEL);
    adc_data_ready = true;
}

/**
 * @brief UART RX interrupt handler
 */
static void uart_rx_handler(uint32_t irq, void *arg)
{
    (void)irq;
    (void)arg;
    
    uint8_t data;
    
    /* Read all available data from UART */
    while (uart_getc_nb(DEBUG_UART, &data)) {
        /* Store in circular buffer if space available */
        uint32_t next_head = (rx_head + 1) % RX_BUFFER_SIZE;
        if (next_head != rx_tail) {
            rx_buffer[rx_head] = data;
            rx_head = next_head;
        }
    }
}

/*============================================================================
 * Helper Functions
 *============================================================================*/

/**
 * @brief Check if RX buffer has data
 */
static bool rx_buffer_has_data(void)
{
    return rx_head != rx_tail;
}

/**
 * @brief Get a byte from RX buffer
 */
static uint8_t rx_buffer_get(void)
{
    if (rx_head == rx_tail) {
        return 0;
    }
    
    uint8_t data = rx_buffer[rx_tail];
    rx_tail = (rx_tail + 1) % RX_BUFFER_SIZE;
    return data;
}

/**
 * @brief Print an integer via UART
 */
static void print_int(uint32_t value)
{
    char buf[12];
    int i = 10;
    
    buf[11] = '\0';
    
    if (value == 0) {
        buf[10] = '0';
        i = 9;
    } else {
        while (value > 0 && i >= 0) {
            buf[i--] = '0' + (value % 10);
            value /= 10;
        }
    }
    
    uart_puts(DEBUG_UART, &buf[i + 1]);
}

/*============================================================================
 * Main Application
 *============================================================================*/

int main(void)
{
    /* Initialize the HAL */
    hal_init();
    
    /* Configure UART for debug output */
    uart_config_t uart_cfg = {
        .baudrate = UART_BAUDRATE,
        .data_bits = 8,
        .stop_bits = 1,
        .parity = UART_PARITY_NONE,
    };
    uart_init(DEBUG_UART, &uart_cfg, UART_CLOCK);
    
    /* Enable UART RX interrupt */
    uart_irq_enable(DEBUG_UART, uart_rx_handler, NULL, NULL);
    
    /* Print startup message */
    uart_puts(DEBUG_UART, "\r\n");
    uart_puts(DEBUG_UART, "=================================\r\n");
    uart_puts(DEBUG_UART, "R528/T113 HiFi4 DSP HAL Example\r\n");
    uart_puts(DEBUG_UART, "=================================\r\n");
    
    /* Configure LED as output */
    gpio_set_mode(LED_PIN, GPIO_MODE_OUTPUT);
    gpio_write(LED_PIN, false);
    uart_puts(DEBUG_UART, "LED configured on PD22\r\n");
    
    /* Configure button with interrupt */
    gpio_set_pull(BUTTON_PIN, GPIO_PULL_UP);
    gpio_irq_configure(BUTTON_PIN, GPIO_IRQ_FALLING, button_irq_handler, NULL);
    gpio_irq_enable(BUTTON_PIN);
    uart_puts(DEBUG_UART, "Button configured on PE10 (falling edge interrupt)\r\n");
    
    /* Initialize ADC */
    gpadc_init(ADC_SAMPLE_RATE);
    gpadc_channel_enable(ADC_CHANNEL);
    gpadc_irq_enable(ADC_CHANNEL, adc_irq_handler, NULL);
    uart_puts(DEBUG_UART, "ADC initialized on channel 0\r\n");
    
    /* Start continuous ADC conversion */
    gpadc_start_continuous(ADC_CHANNEL);
    uart_puts(DEBUG_UART, "ADC continuous mode started\r\n");
    
    uart_puts(DEBUG_UART, "\r\nReady! Commands:\r\n");
    uart_puts(DEBUG_UART, "  'l' - Toggle LED\r\n");
    uart_puts(DEBUG_UART, "  'a' - Read ADC\r\n");
    uart_puts(DEBUG_UART, "  's' - Read ADC single shot\r\n");
    uart_puts(DEBUG_UART, "  'h' - Print this help\r\n");
    uart_puts(DEBUG_UART, "\r\n");
    
    /* Main loop */
    uint32_t loop_count = 0;
    while (1) {
        /* Check for button press */
        if (button_pressed) {
            button_pressed = false;
            uart_puts(DEBUG_UART, "Button pressed! LED toggled.\r\n");
        }
        
        /* Check for ADC data (from interrupt) */
        if (adc_data_ready) {
            adc_data_ready = false;
            
            /* Print ADC value every 1000 samples (approximately every second) */
            if ((loop_count % 1000) == 0) {
                uart_puts(DEBUG_UART, "ADC (continuous): ");
                print_int(adc_value);
                uart_puts(DEBUG_UART, " (");
                print_int(adc_value * GPADC_VREF_MV / GPADC_MAX_VALUE);
                uart_puts(DEBUG_UART, " mV)\r\n");
            }
        }
        
        /* Process UART commands */
        while (rx_buffer_has_data()) {
            char cmd = (char)rx_buffer_get();
            
            switch (cmd) {
            case 'l':
            case 'L':
                /* Toggle LED */
                gpio_toggle(LED_PIN);
                uart_puts(DEBUG_UART, "LED toggled\r\n");
                break;
                
            case 'a':
            case 'A':
                /* Read ADC (last value from continuous mode) */
                uart_puts(DEBUG_UART, "ADC value: ");
                print_int(adc_value);
                uart_puts(DEBUG_UART, " (");
                print_int(adc_value * GPADC_VREF_MV / GPADC_MAX_VALUE);
                uart_puts(DEBUG_UART, " mV)\r\n");
                break;
                
            case 's':
            case 'S':
                /* Single-shot ADC read (blocking) */
                {
                    /* Stop continuous mode temporarily */
                    gpadc_stop_continuous();
                    
                    uint16_t single_val = gpadc_read(ADC_CHANNEL);
                    uart_puts(DEBUG_UART, "ADC (single): ");
                    print_int(single_val);
                    uart_puts(DEBUG_UART, " (");
                    print_int(single_val * GPADC_VREF_MV / GPADC_MAX_VALUE);
                    uart_puts(DEBUG_UART, " mV)\r\n");
                    
                    /* Restart continuous mode */
                    gpadc_start_continuous(ADC_CHANNEL);
                }
                break;
                
            case 'h':
            case 'H':
            case '?':
                uart_puts(DEBUG_UART, "\r\nCommands:\r\n");
                uart_puts(DEBUG_UART, "  'l' - Toggle LED\r\n");
                uart_puts(DEBUG_UART, "  'a' - Read ADC\r\n");
                uart_puts(DEBUG_UART, "  's' - Read ADC single shot\r\n");
                uart_puts(DEBUG_UART, "  'h' - Print this help\r\n");
                break;
                
            case '\r':
            case '\n':
                /* Ignore newlines */
                break;
                
            default:
                uart_puts(DEBUG_UART, "Unknown command. Press 'h' for help.\r\n");
                break;
            }
        }
        
        loop_count++;
        
        /* Small delay to prevent busy-waiting */
        delay_us(100);
    }
    
    return 0;
}

/*============================================================================
 * Alternative: Polled Example (no interrupts)
 *============================================================================*/

/**
 * @brief Simple polled example without interrupts
 * 
 * This shows how to use the HAL in polling mode if interrupts
 * are not desired or available.
 */
void polled_example(void)
{
    /* Initialize HAL */
    hal_init();
    
    /* Configure UART */
    uart_config_t uart_cfg = {
        .baudrate = 115200,
        .data_bits = 8,
        .stop_bits = 1,
        .parity = UART_PARITY_NONE,
    };
    uart_init(UART_0, &uart_cfg, 24000000);
    
    /* Configure GPIO */
    gpio_set_mode(LED_PIN, GPIO_MODE_OUTPUT);
    gpio_set_mode(BUTTON_PIN, GPIO_MODE_INPUT);
    gpio_set_pull(BUTTON_PIN, GPIO_PULL_UP);
    
    /* Initialize ADC */
    gpadc_init(1000);
    gpadc_channel_enable(GPADC_CHANNEL_0);
    
    uart_puts(UART_0, "Polled example running...\r\n");
    
    bool last_button_state = true;
    
    while (1) {
        /* Poll button */
        bool button_state = gpio_read(BUTTON_PIN);
        if (!button_state && last_button_state) {
            /* Button just pressed (falling edge) */
            gpio_toggle(LED_PIN);
            uart_puts(UART_0, "Button pressed!\r\n");
        }
        last_button_state = button_state;
        
        /* Poll UART RX */
        if (uart_rx_ready(UART_0)) {
            uint8_t c = uart_getc(UART_0);
            /* Echo back */
            uart_putc(UART_0, c);
        }
        
        /* Read ADC periodically */
        static uint32_t adc_counter = 0;
        if (++adc_counter >= 10000) {
            adc_counter = 0;
            
            uint16_t adc_val = gpadc_read(GPADC_CHANNEL_0);
            uart_puts(UART_0, "ADC: ");
            print_int(adc_val);
            uart_puts(UART_0, "\r\n");
        }
        
        delay_us(100);
    }
}
