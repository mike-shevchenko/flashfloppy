/*
 * floppy_data.c
 *
 * Floppy data timer and DMA models. External signals supply WDATA edges;
 * RDATA consumes the flux intervals produced by the firmware.
 *
 * This is free and unencumbered software released into the public domain.
 * See the file COPYING for more details, or visit <http://unlicense.org>.
 */

#define WDATA_CH 2
#define RDATA_CH 3
#define WDATA_CAPTURE_IRQ 27
#if MCU == MCU_at32f435
#define WDATA_IRQ 57
#define RDATA_IRQ 58
#define DEFAULT_RING 1024
#else
#define WDATA_IRQ 12
#define RDATA_IRQ 13
#define DEFAULT_RING 256
#endif

static struct {
    unsigned int wdata_prev;
    bool_t wdata_timer;
    uint64_t wdata_epoch_ns;
    unsigned int wdata_ring;
    unsigned long wdata_inputs;
    unsigned long wdata_starts;
    unsigned long wdata_polarity;
    unsigned long wdata_edges;
    unsigned long wdata_missed;
    unsigned long input_late;
    bool_t rdata_timer;
    bool_t rdata_sample;
    unsigned int rdata_ring;
    uint64_t rdata_next_ns;
    uint64_t rdata_sample_end_ns;
    uint64_t rdata_pulse_end_ns;
    unsigned long rdata_pulses;
    uint64_t rdata_last_ns;
} data = { .wdata_prev = 1, .wdata_ring = DEFAULT_RING,
           .rdata_ring = DEFAULT_RING };

#define INPUT_Q_SIZE 1024
static struct input_event {
    uint64_t time_ns;
    unsigned int mask;
    unsigned int level;
} input_q[INPUT_Q_SIZE];
static volatile unsigned int input_head, input_tail;
static uint64_t input_last_ns;

int emu_fdd_queue_event(uint64_t time_ns, unsigned int mask, unsigned int level)
{
    unsigned int head = input_head;
    struct input_event *event;

    if ((head - input_tail) == INPUT_Q_SIZE)
        return 1;
    if (((head != input_tail) && (time_ns <= input_last_ns))
        || (time_ns < emu_time_ns()))
        return 2;
    event = &input_q[head % INPUT_Q_SIZE];
    event->time_ns = time_ns;
    event->mask = mask;
    event->level = level;
    input_last_ns = time_ns;
    __sync_synchronize();
    input_head = head + 1;
    return 0;
}

static uint64_t input_due_ns(void)
{
    return (input_head == input_tail)
        ? 0 : input_q[input_tail % INPUT_Q_SIZE].time_ns;
}

void emu_floppy_input_sync(uint64_t now)
{
    struct input_event *event;

    if (input_head == input_tail)
        return;
    event = &input_q[input_tail % INPUT_Q_SIZE];
    if (event->time_ns > now)
        return;
    if (event->time_ns < now)
        data.input_late++;
    emu_in_fdd = event->mask;
    emu_in_fdd_wdata = event->level;
    __sync_synchronize();
    input_tail++;
}

unsigned int emu_fdd_queue_pending(void)
{
    return input_head - input_tail;
}

void emu_fdd_clear_events(void)
{
    input_head = input_tail = 0;
    input_last_ns = 0;
}

static uint32_t sample_ticks(uint64_t ns)
{
    return (uint32_t)(ns * SAMPLECLK_MHZ / 1000);
}

static uint64_t ticks_ns(uint32_t ticks)
{
    return ((uint64_t)ticks * 1000 + SAMPLECLK_MHZ - 1) / SAMPLECLK_MHZ;
}

static void dma_event(unsigned int ch, unsigned int irq, uint32_t flag)
{
    emu_dma[0].isr |= flag | DMA_ISR_GIF(ch);
    emu_irqx_set_pending(irq);
}

static void dma_acknowledge(void)
{
    uint32_t clear = emu_dma[0].ifcr;

    if (clear == 0)
        return;
    emu_reg_update(&emu_dma[0].isr, clear, 0);
    emu_dma[0].ifcr = 0;
}

static void wdata_sync(uint64_t now)
{
    volatile struct tim *tim = &emu_tim[0];
    volatile struct dma_chn *dma = &emu_dma[0].ch[WDATA_CH - 1];
    unsigned int level = (emu_gpio[0].idr >> 8) & 1;
    bool_t enabled = (tim->cr1 & TIM_CR1_CEN) != 0;
    bool_t capture = level != data.wdata_prev;
    uint16_t sample, *buf;
    unsigned int index;

    if (capture)
        data.wdata_inputs++;
    if (!enabled) {
        data.wdata_timer = FALSE;
        data.wdata_prev = level;
        return;
    }

    if (!data.wdata_timer || (tim->egr & TIM_EGR_UG)) {
        data.wdata_timer = TRUE;
        data.wdata_epoch_ns = now;
        data.wdata_starts++;
        tim->egr &= ~TIM_EGR_UG;
    }
    tim->cnt = sample_ticks(now - data.wdata_epoch_ns) & 0xffff;

    data.wdata_prev = level;
    if (!capture)
        return;
    if (((tim->ccer & TIM_CCER_CC1P) != 0) == (level != 0)) {
        data.wdata_polarity++;
        return;
    }

    data.wdata_edges++;
    if (!(tim->ccer & TIM_CCER_CC1E) || !(dma->ccr & DMA_CCR_EN)
        || (dma->cndtr == 0)) {
        data.wdata_missed++;
        return;
    }
    if ((data.wdata_ring == 0) || (dma->cndtr > data.wdata_ring))
        data.wdata_ring = dma->cndtr;

    sample = tim->cnt;
    tim->ccr1 = sample;
    tim->sr |= TIM_SR_CC1IF;
    buf = emu_ptr32(dma->cmar);
    index = data.wdata_ring - dma->cndtr;
    buf[index] = sample;
    dma->cndtr = (dma->cndtr == 1) ? data.wdata_ring : dma->cndtr - 1;

    if (tim->dier & TIM_DIER_CC1IE)
        emu_irqx_set_pending(WDATA_CAPTURE_IRQ);
    if ((dma->cndtr == data.wdata_ring / 2) && (dma->ccr & DMA_CCR_HTIE))
        dma_event(WDATA_CH, WDATA_IRQ, DMA_ISR_HTIF(WDATA_CH));
    if ((dma->cndtr == data.wdata_ring) && (dma->ccr & DMA_CCR_TCIE))
        dma_event(WDATA_CH, WDATA_IRQ, DMA_ISR_TCIF(WDATA_CH));
}

static void rdata_stop(void)
{
    data.rdata_timer = FALSE;
    data.rdata_sample = FALSE;
    data.rdata_next_ns = 0;
    data.rdata_sample_end_ns = 0;
    data.rdata_pulse_end_ns = 0;
}

static void rdata_pulse_sync(uint64_t now)
{
    if ((data.rdata_pulse_end_ns != 0) && (now >= data.rdata_pulse_end_ns)) {
        emu_fdd_output_event("rdata", data.rdata_pulse_end_ns, 1);
        data.rdata_pulse_end_ns = 0;
    }
}

static void rdata_sync(uint64_t now)
{
    volatile struct tim *tim = &emu_tim[2];
    volatile struct dma_chn *dma = &emu_dma[0].ch[RDATA_CH - 1];
    uint16_t *buf;
    unsigned int index;

    rdata_pulse_sync(now);
    if (!(tim->cr1 & TIM_CR1_CEN) || !(dma->ccr & DMA_CCR_EN)
        || (dma->cndtr == 0)) {
        if (data.rdata_pulse_end_ns != 0)
            emu_fdd_output_event("rdata", now, 1);
        rdata_stop();
        return;
    }
    if (!data.rdata_timer || (tim->egr & TIM_EGR_UG)) {
        data.rdata_timer = TRUE;
        data.rdata_sample = FALSE;
        data.rdata_next_ns = now;
        data.rdata_pulse_end_ns = 0;
        tim->egr &= ~TIM_EGR_UG;
    }
    if ((data.rdata_ring == 0) || (dma->cndtr > data.rdata_ring))
        data.rdata_ring = dma->cndtr;
    buf = emu_ptr32(dma->cmar);

    while (now >= data.rdata_next_ns) {
        rdata_pulse_sync(data.rdata_next_ns);
        if (!data.rdata_sample) {
            uint64_t start = data.rdata_next_ns;

            index = data.rdata_ring - dma->cndtr;
            tim->arr = buf[index];
            tim->cnt = 0;
            data.rdata_sample = TRUE;
            data.rdata_sample_end_ns = start + ticks_ns(tim->arr + 1);
            data.rdata_next_ns = data.rdata_sample_end_ns;
            data.rdata_pulse_end_ns = start + ticks_ns(tim->ccr2 + 1);
            data.rdata_pulses++;
            data.rdata_last_ns = start;
            emu_fdd_output_event("rdata", start, 0);
        }

        if (now < data.rdata_sample_end_ns)
            break;
        data.rdata_sample = FALSE;
        dma->cndtr = (dma->cndtr == 1) ? data.rdata_ring : dma->cndtr - 1;
        if ((dma->cndtr == data.rdata_ring / 2) && (dma->ccr & DMA_CCR_HTIE))
            dma_event(RDATA_CH, RDATA_IRQ, DMA_ISR_HTIF(RDATA_CH));
        if ((dma->cndtr == data.rdata_ring) && (dma->ccr & DMA_CCR_TCIE))
            dma_event(RDATA_CH, RDATA_IRQ, DMA_ISR_TCIF(RDATA_CH));
    }
    rdata_pulse_sync(now);

    if (data.rdata_sample) {
        uint32_t elapsed = sample_ticks(now - data.rdata_last_ns);
        tim->cnt = (elapsed > tim->arr) ? tim->arr : elapsed;
    }
}

void emu_floppy_data_sync(uint64_t now)
{
    dma_acknowledge();
    wdata_sync(now);
    rdata_sync(now);
}

uint64_t emu_floppy_data_due_ns(void)
{
    uint64_t due = input_due_ns();
    uint64_t rdata = data.rdata_timer ? data.rdata_next_ns : 0;

    if ((rdata != 0) && ((due == 0) || (rdata < due)))
        due = rdata;
    if ((data.rdata_pulse_end_ns != 0)
        && ((due == 0) || (data.rdata_pulse_end_ns < due)))
        due = data.rdata_pulse_end_ns;
    return due;
}

void emu_floppy_data_describe(char *buf, unsigned int size)
{
    volatile struct tim *wt = &emu_tim[0];
    volatile struct dma_chn *wd = &emu_dma[0].ch[WDATA_CH - 1];
    volatile struct tim *rt = &emu_tim[2];
    volatile struct dma_chn *rd = &emu_dma[0].ch[RDATA_CH - 1];

    snprintf(buf, size,
             "WDATA cr1 %04x ccer %04x dier %04x irq %d/%d cndtr %u "
             "inputs %u starts %u polarity %u edges %u missed %u late %u; "
             "RDATA cr1 %04x cndtr %u pulses %u last_ms %u level %d",
             wt->cr1, wt->ccer, wt->dier, emu_irqx_is_enabled(WDATA_CAPTURE_IRQ),
             emu_irqx_is_pending(WDATA_CAPTURE_IRQ), wd->cndtr,
             (unsigned int)data.wdata_inputs, (unsigned int)data.wdata_starts,
             (unsigned int)data.wdata_polarity, (unsigned int)data.wdata_edges,
             (unsigned int)data.wdata_missed, (unsigned int)data.input_late,
             rt->cr1, rd->cndtr,
             (unsigned int)data.rdata_pulses,
             (unsigned int)(data.rdata_last_ns / 1000000),
             emu_fdd_rdata_level());
}

unsigned long emu_fdd_wdata_edges(void)
{
    return data.wdata_edges;
}

unsigned long emu_fdd_wdata_missed(void)
{
    return data.wdata_missed;
}

unsigned long emu_fdd_rdata_pulses(void)
{
    return data.rdata_pulses;
}

uint64_t emu_fdd_rdata_last_ns(void)
{
    return data.rdata_last_ns;
}

int emu_fdd_rdata_level(void)
{
    uint64_t now = emu_time_ns();

    return (data.rdata_pulse_end_ns != 0) && (now >= data.rdata_last_ns)
        && (now < data.rdata_pulse_end_ns) ? 0 : 1;
}

void emu_floppy_data_init(void)
{
    input_head = input_tail = 0;
    input_last_ns = 0;
    data.wdata_prev = 1;
    data.wdata_timer = FALSE;
    data.wdata_ring = DEFAULT_RING;
    data.wdata_inputs = 0;
    data.wdata_starts = 0;
    data.wdata_polarity = 0;
    data.wdata_edges = 0;
    data.wdata_missed = 0;
    data.input_late = 0;
    data.rdata_ring = DEFAULT_RING;
    data.rdata_pulses = 0;
    data.rdata_last_ns = 0;
    rdata_stop();
}
