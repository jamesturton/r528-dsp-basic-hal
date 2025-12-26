/**
 * @file hstimer.c
 * @brief High-Speed Timer driver for Allwinner R528/T113 HiFi4 DSP
 * 
 * Implements the 56-bit down counter high-speed timers.
 * These run at 24 MHz with optional prescaler.
 */

#include "hal.h"

/*============================================================================
 * Private Variables
 *============================================================================*/

static struct {
    irq_handler_t handler;
    void *arg;
} hstimer_handlers[2];

static uint32_t hstimer_clock_hz[2] = {24000000, 24000000};

/*============================================================================
 * Private Functions
 *============================================================================*/

static inline void hstimer_write_reg(uint32_t offset, uint32_t value)
{
    REG32(HSTIMER_BASE + offset) = value;
}

static inline uint32_t hstimer_read_reg(uint32_t offset)
{
    return REG32(HSTIMER_BASE + offset);
}

static void hstimer_get_offsets(hstimer_id_t id, uint32_t *ctrl, uint32_t *intv_lo,
                                 uint32_t *intv_hi, uint32_t *cur_lo, uint32_t *cur_hi)
{
    if (id == HSTIMER_0) {
        *ctrl = HSTMR0_CTRL;
        *intv_lo = HSTMR0_INTV_LO;
        *intv_hi = HSTMR0_INTV_HI;
        *cur_lo = HSTMR0_CUR_LO;
        *cur_hi = HSTMR0_CUR_HI;
    } else {
        *ctrl = HSTMR1_CTRL;
        *intv_lo = HSTMR1_INTV_LO;
        *intv_hi = HSTMR1_INTV_HI;
        *cur_lo = HSTMR1_CUR_LO;
        *cur_hi = HSTMR1_CUR_HI;
    }
}

static uint32_t hstimer_get_irq_bit(hstimer_id_t id)
{
    return (id == HSTIMER_0) ? HSTMR_IRQ_TMR0 : HSTMR_IRQ_TMR1;
}

/*============================================================================
 * Interrupt Handlers
 *============================================================================*/

static void hstimer0_irq_handler(uint32_t irq, void *arg)
{
    (void)irq;
    (void)arg;
    
    /* Clear interrupt */
    hstimer_write_reg(HSTMR_IRQ_STA, HSTMR_IRQ_TMR0);
    
    if (hstimer_handlers[0].handler) {
        hstimer_handlers[0].handler(HSTIMER_0, hstimer_handlers[0].arg);
    }
}

static void hstimer1_irq_handler(uint32_t irq, void *arg)
{
    (void)irq;
    (void)arg;
    
    /* Clear interrupt */
    hstimer_write_reg(HSTMR_IRQ_STA, HSTMR_IRQ_TMR1);
    
    if (hstimer_handlers[1].handler) {
        hstimer_handlers[1].handler(HSTIMER_1, hstimer_handlers[1].arg);
    }
}

/*============================================================================
 * Public Functions
 *============================================================================*/

void hstimer_init(hstimer_id_t hstimer_id, uint8_t prescaler)
{
    uint32_t ctrl_off, intv_lo_off, intv_hi_off, cur_lo_off, cur_hi_off;
    hstimer_get_offsets(hstimer_id, &ctrl_off, &intv_lo_off, &intv_hi_off, 
                        &cur_lo_off, &cur_hi_off);
    
    /* Stop timer */
    hstimer_write_reg(ctrl_off, 0);
    
    /* Set prescaler (0-7, divides by 2^n) */
    prescaler &= 0x07;
    hstimer_write_reg(ctrl_off, HSTMR_CTRL_CLK_PRE(prescaler));
    
    hstimer_clock_hz[hstimer_id] = 24000000 >> prescaler;
    
    /* Disable interrupt */
    uint32_t irq_en = hstimer_read_reg(HSTMR_IRQ_EN);
    irq_en &= ~hstimer_get_irq_bit(hstimer_id);
    hstimer_write_reg(HSTMR_IRQ_EN, irq_en);
    
    /* Clear pending */
    hstimer_write_reg(HSTMR_IRQ_STA, hstimer_get_irq_bit(hstimer_id));
}

void hstimer_start_oneshot(hstimer_id_t hstimer_id, uint64_t interval_ns,
                           irq_handler_t handler, void *arg)
{
    uint32_t ctrl_off, intv_lo_off, intv_hi_off, cur_lo_off, cur_hi_off;
    hstimer_get_offsets(hstimer_id, &ctrl_off, &intv_lo_off, &intv_hi_off,
                        &cur_lo_off, &cur_hi_off);
    
    /* Calculate ticks: ticks = (clock_hz * interval_ns) / 1e9 */
    uint64_t ticks = ((uint64_t)hstimer_clock_hz[hstimer_id] * interval_ns) / 1000000000ULL;
    
    /* Clamp to 56-bit max */
    if (ticks > 0x00FFFFFFFFFFFFFFULL) ticks = 0x00FFFFFFFFFFFFFFULL;
    if (ticks == 0) ticks = 1;
    
    /* Stop timer */
    uint32_t ctrl = hstimer_read_reg(ctrl_off);
    ctrl &= ~HSTMR_CTRL_EN;
    hstimer_write_reg(ctrl_off, ctrl);
    
    /* Set interval (56-bit split into low 32 and high 24 bits) */
    hstimer_write_reg(intv_lo_off, (uint32_t)(ticks & 0xFFFFFFFF));
    hstimer_write_reg(intv_hi_off, (uint32_t)((ticks >> 32) & 0x00FFFFFF));
    
    /* One-shot mode */
    ctrl &= ~HSTMR_CTRL_MODE_CONT;
    ctrl |= HSTMR_CTRL_RELOAD;
    
    /* Store handler */
    hstimer_handlers[hstimer_id].handler = handler;
    hstimer_handlers[hstimer_id].arg = arg;
    
    if (handler) {
        uint32_t irq_num = (hstimer_id == HSTIMER_0) ? IRQ_HSTIMER0 : IRQ_HSTIMER1;
        irq_handler_t sys_handler = (hstimer_id == HSTIMER_0) ? hstimer0_irq_handler : hstimer1_irq_handler;
        irq_register(irq_num, sys_handler, NULL);
        irq_enable(irq_num);
        
        uint32_t irq_en = hstimer_read_reg(HSTMR_IRQ_EN);
        irq_en |= hstimer_get_irq_bit(hstimer_id);
        hstimer_write_reg(HSTMR_IRQ_EN, irq_en);
    }
    
    /* Clear pending and start */
    hstimer_write_reg(HSTMR_IRQ_STA, hstimer_get_irq_bit(hstimer_id));
    ctrl |= HSTMR_CTRL_EN;
    hstimer_write_reg(ctrl_off, ctrl);
}

void hstimer_start_periodic(hstimer_id_t hstimer_id, uint64_t interval_ns,
                            irq_handler_t handler, void *arg)
{
    uint32_t ctrl_off, intv_lo_off, intv_hi_off, cur_lo_off, cur_hi_off;
    hstimer_get_offsets(hstimer_id, &ctrl_off, &intv_lo_off, &intv_hi_off,
                        &cur_lo_off, &cur_hi_off);
    
    uint64_t ticks = ((uint64_t)hstimer_clock_hz[hstimer_id] * interval_ns) / 1000000000ULL;
    if (ticks > 0x00FFFFFFFFFFFFFFULL) ticks = 0x00FFFFFFFFFFFFFFULL;
    if (ticks == 0) ticks = 1;
    
    uint32_t ctrl = hstimer_read_reg(ctrl_off);
    ctrl &= ~HSTMR_CTRL_EN;
    hstimer_write_reg(ctrl_off, ctrl);
    
    hstimer_write_reg(intv_lo_off, (uint32_t)(ticks & 0xFFFFFFFF));
    hstimer_write_reg(intv_hi_off, (uint32_t)((ticks >> 32) & 0x00FFFFFF));
    
    /* Continuous mode */
    ctrl |= HSTMR_CTRL_MODE_CONT | HSTMR_CTRL_RELOAD;
    
    hstimer_handlers[hstimer_id].handler = handler;
    hstimer_handlers[hstimer_id].arg = arg;
    
    if (handler) {
        uint32_t irq_num = (hstimer_id == HSTIMER_0) ? IRQ_HSTIMER0 : IRQ_HSTIMER1;
        irq_handler_t sys_handler = (hstimer_id == HSTIMER_0) ? hstimer0_irq_handler : hstimer1_irq_handler;
        irq_register(irq_num, sys_handler, NULL);
        irq_enable(irq_num);
        
        uint32_t irq_en = hstimer_read_reg(HSTMR_IRQ_EN);
        irq_en |= hstimer_get_irq_bit(hstimer_id);
        hstimer_write_reg(HSTMR_IRQ_EN, irq_en);
    }
    
    hstimer_write_reg(HSTMR_IRQ_STA, hstimer_get_irq_bit(hstimer_id));
    ctrl |= HSTMR_CTRL_EN;
    hstimer_write_reg(ctrl_off, ctrl);
}

void hstimer_stop(hstimer_id_t hstimer_id)
{
    uint32_t ctrl_off, intv_lo_off, intv_hi_off, cur_lo_off, cur_hi_off;
    hstimer_get_offsets(hstimer_id, &ctrl_off, &intv_lo_off, &intv_hi_off,
                        &cur_lo_off, &cur_hi_off);
    
    uint32_t ctrl = hstimer_read_reg(ctrl_off);
    ctrl &= ~HSTMR_CTRL_EN;
    hstimer_write_reg(ctrl_off, ctrl);
    
    uint32_t irq_en = hstimer_read_reg(HSTMR_IRQ_EN);
    irq_en &= ~hstimer_get_irq_bit(hstimer_id);
    hstimer_write_reg(HSTMR_IRQ_EN, irq_en);
    
    hstimer_write_reg(HSTMR_IRQ_STA, hstimer_get_irq_bit(hstimer_id));
    hstimer_handlers[hstimer_id].handler = NULL;
}

uint64_t hstimer_get_counter(hstimer_id_t hstimer_id)
{
    uint32_t ctrl_off, intv_lo_off, intv_hi_off, cur_lo_off, cur_hi_off;
    hstimer_get_offsets(hstimer_id, &ctrl_off, &intv_lo_off, &intv_hi_off,
                        &cur_lo_off, &cur_hi_off);
    
    /* Read high first, then low, then high again to detect wrap */
    uint32_t hi1 = hstimer_read_reg(cur_hi_off);
    uint32_t lo = hstimer_read_reg(cur_lo_off);
    uint32_t hi2 = hstimer_read_reg(cur_hi_off);
    
    /* If high changed, re-read low */
    if (hi1 != hi2) {
        lo = hstimer_read_reg(cur_lo_off);
    }
    
    return ((uint64_t)(hi2 & 0x00FFFFFF) << 32) | lo;
}
