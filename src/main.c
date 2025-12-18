#include <nrf52805_bitfields.h>
#include <nrfx_timer.h>
#include <nrf_gpio.h>

//to ensure //printk or logging actually sends data to uart, ensure uart peripheral has correct pinout in board definitions
//board definitions are in the zephyr folder in ncs
//if you intend to copy a board, make sure you not only copy all the board files, change the boards yml file,
//but ALSO add the board soc option under the socs folder in zephyr
//
//to fix the language server issue of not being able to find commands
//copy the compile_commands.json file from the app folder in build to just the build folder itself
//the cmake language server should then be able to find the file

const nrfx_timer_t timer_1 = NRFX_TIMER_INSTANCE(1);

uint32_t r0_pin = 20;
uint32_t g0_pin = 14;
uint32_t b0_pin = 5;
#define DEBUG_PIN 20
uint32_t debug_pin = 20;

NRF_GPIO_Type *gpio0 = (NRF_GPIO_Type *)(0x50000000); //register address of gpio port
//goal-> do no work in isr
#define COLOR_DEPTH (8)
struct gpio_plane_s {
    uint32_t bits_set, bits_clear;
};
typedef struct gpio_plane_s gpio_plane_t;
struct gpio_frame_s {
    gpio_plane_t planes[COLOR_DEPTH];
};
typedef struct gpio_frame_s gpio_frame_t;
#define FRAME_DATA_QUEUE_BUFFER_SIZE (20)
struct isr_data_s {
    gpio_frame_t frame_data_queue_buffer[FRAME_DATA_QUEUE_BUFFER_SIZE];
    int display_frame_index;
    int write_frame_index;
    int plane_tick_count;
    int plane_index;
    int plane_tick_alarm;
    volatile int num_frame_ready; //read and written do by task and isr. disable interrupts before modifying
} isr_data;

void init_isr_data() {
    memset(&isr_data.frame_data_queue_buffer, 0, sizeof(isr_data.frame_data_queue_buffer));
    isr_data.display_frame_index = FRAME_DATA_QUEUE_BUFFER_SIZE-1;
    isr_data.write_frame_index = 0;
    isr_data.plane_tick_count = 0;
    isr_data.plane_index = 0;
    isr_data.plane_tick_alarm = 1<<((COLOR_DEPTH-1)-isr_data.plane_index);
    isr_data.num_frame_ready = 0;

}
void debug_isr_output_byte(uint8_t byte) {
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTSET = (1<<debug_pin); //debug
    gpio0->OUTSET = (1<<debug_pin); //debug
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTCLR = (1<<debug_pin);
    for (int i = 7; i >= 0; i--) {
        if ((byte>>i)&1) {
            gpio0->OUTSET = (1<<debug_pin); //debug
            gpio0->OUTSET = (1<<debug_pin); //debug
            gpio0->OUTSET = (1<<debug_pin); //debug
        }
        else {
            gpio0->OUTCLR = (1<<debug_pin);
            gpio0->OUTCLR = (1<<debug_pin);
            gpio0->OUTCLR = (1<<debug_pin);
        }
        gpio0->OUTCLR = (1<<debug_pin);
        gpio0->OUTCLR = (1<<debug_pin);
    }
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTSET = (1<<debug_pin); //debug
    gpio0->OUTSET = (1<<debug_pin); //debug
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTCLR = (1<<debug_pin);

}



//returns 0 on successful enqueue
//returns 1 if unable to enqueue
int enqueue_frame(gpio_frame_t *frame) {
    //check space free
    if (!((FRAME_DATA_QUEUE_BUFFER_SIZE-1)-isr_data.num_frame_ready)) 
        return 1;
    isr_data.frame_data_queue_buffer[isr_data.write_frame_index] = *frame;
    isr_data.write_frame_index++;
    __disable_irq();
    isr_data.num_frame_ready++;
    __enable_irq();
    return 0;
}

struct rgb_s {
    uint8_t r, g, b;
};
typedef struct rgb_s rgb_t;
int calc_gpio_frame_from_rgb(rgb_t rgb, gpio_frame_t *frame_buffer) {
    int plane_idx = 0;
    //for highest bit to lowest bit
    int highest_bit_index = (sizeof(rgb.r)*8)-1;
    for (int bit = highest_bit_index; bit > highest_bit_index - COLOR_DEPTH; bit--) {
        uint32_t *bits_set = &frame_buffer->planes[plane_idx].bits_set;
        uint32_t *bits_clear = &frame_buffer->planes[plane_idx].bits_clear;
        *bits_set = 0;
        *bits_clear = 0;
        //remember that leds are active low, so clear is 1 and set is 0
        if ((rgb.r >> bit) & 1)
            *bits_clear |= 1<<r0_pin;
        else
            *bits_set |= 1<<r0_pin;
        if ((rgb.g >> bit) & 1)
            *bits_clear |= 1<<g0_pin;
        else
            *bits_set |= 1<<g0_pin;
        if ((rgb.b >> bit) & 1)
            *bits_clear |= 1<<b0_pin;
        else
            *bits_set |= 1<<b0_pin;
        //printk("bit plane %d; %08x, %08x\n", plane_idx, *bits_set, *bits_clear);
        plane_idx++;
    }
}



static void gpio_shutdown_all(void)
{
    for (int pin = 0; pin < 32; pin++) {
        nrf_gpio_cfg(
            pin,
            NRF_GPIO_PIN_DIR_INPUT,
            NRF_GPIO_PIN_INPUT_DISCONNECT,
            NRF_GPIO_PIN_NOPULL,
            NRF_GPIO_PIN_S0S1,
            NRF_GPIO_PIN_NOSENSE
        );
    }
}

#define RTC NRF_RTC1
#define NVIC_RTC RTC1_IRQn
#define RTC_IRQ_event_compare_num 3
//void RTC1_IRQHandler(void) {
void rtc1_isr(void) {
    //acknowledge interrupt
    if (RTC->EVENTS_COMPARE[RTC_IRQ_event_compare_num])
        RTC->EVENTS_COMPARE[RTC_IRQ_event_compare_num] = 0;
    RTC->TASKS_CLEAR = 1;
    RTC->CC[3] = 128;
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTSET = (1<<debug_pin); //debug
    gpio0->OUTSET = (1<<debug_pin); //debug
    gpio0->OUTSET = (1<<debug_pin); //debug
    gpio0->OUTSET = (1<<debug_pin); //debug
    gpio0->OUTSET = (1<<debug_pin); //debug
    gpio0->OUTSET = (1<<debug_pin); //debug
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTCLR = (1<<debug_pin);
    gpio0->OUTCLR = (1<<debug_pin);

}
uint32_t cycle_a[4] = {128, 129, 131, 135};
uint32_t cycle_b[4] = {64, 72, 88, 120};
void rtc_init() {
    NRF_CLOCK->LFCLKSRC = CLOCK_LFCLKSRC_SRC_RC;
    NRF_CLOCK->EVENTS_LFCLKSTARTED = 0;
    NRF_CLOCK->TASKS_LFCLKSTART = 1;
        while (!NRF_CLOCK->EVENTS_LFCLKSTARTED);

    //printk("starting RTC\n");
    RTC->PRESCALER = 0; //32khz
    //set interrupt on compare 3
    RTC->EVTENSET = RTC_EVTENSET_COMPARE3_Msk;
    RTC->INTENSET = RTC_INTENSET_COMPARE3_Msk;

    //enable interrupt
    NVIC_SetPriority(NVIC_RTC, 6);
    NVIC_ClearPendingIRQ(NVIC_RTC);
    NVIC_EnableIRQ(NVIC_RTC);

    //set initial state
    //set clearing of rtc timer on rtc compare 3
    //NRF_PPI->CH[0].EEP = (uint32_t)&RTC->EVENTS_COMPARE[RTC_IRQ_event_compare_num];
    //NRF_PPI->CH[0].TEP = (uint32_t)&RTC->TASKS_CLEAR;
    for(int i = 0; i < 4; i++)
        RTC->CC[i] = cycle_a[i];

    //start the counter
    RTC->TASKS_CLEAR = 1;
    gpio0->OUTCLR = 1<<debug_pin;
    gpio0->OUTCLR = 1<<debug_pin;
    gpio0->OUTCLR = 1<<debug_pin;
    gpio0->OUTCLR = 1<<debug_pin;
    gpio0->OUTCLR = 1<<debug_pin;
    gpio0->OUTCLR = 1<<debug_pin;
    gpio0->OUTSET = 1<<debug_pin;
    gpio0->OUTSET = 1<<debug_pin;
    gpio0->OUTSET = 1<<debug_pin;
    gpio0->OUTSET = 1<<debug_pin;
    gpio0->OUTSET = 1<<debug_pin;
    gpio0->OUTSET = 1<<debug_pin;
    gpio0->OUTCLR = 1<<debug_pin;
    gpio0->OUTCLR = 1<<debug_pin;
    gpio0->OUTCLR = 1<<debug_pin;
    gpio0->OUTCLR = 1<<debug_pin;
    gpio0->OUTCLR = 1<<debug_pin;
    gpio0->OUTCLR = 1<<debug_pin;
    RTC->TASKS_START = 1;
}
void SystemInit(void) {

}
void debug_pulse(int n) {
    for(int i = 0; i < n; i++) {
        gpio0->OUTSET = 1<<debug_pin;
        gpio0->OUTSET = 1<<debug_pin;
        gpio0->OUTSET = 1<<debug_pin;
        gpio0->OUTSET = 1<<debug_pin;
        gpio0->OUTSET = 1<<debug_pin;
        gpio0->OUTSET = 1<<debug_pin;
        gpio0->OUTCLR = 1<<debug_pin;
        gpio0->OUTCLR = 1<<debug_pin;
        gpio0->OUTCLR = 1<<debug_pin;
        gpio0->OUTCLR = 1<<debug_pin;
        gpio0->OUTCLR = 1<<debug_pin;
        gpio0->OUTCLR = 1<<debug_pin;
    }
}

void debug_byte(uint32_t byte) {
    debug_pulse(1);
    for(int i = 31; i >= 0; i--) {
        uint32_t bit = (byte>>i)&1;
        if (bit) {
            gpio0->OUTSET = 1<<debug_pin;
            gpio0->OUTSET = 1<<debug_pin;
            gpio0->OUTSET = 1<<debug_pin;
            gpio0->OUTSET = 1<<debug_pin;
            gpio0->OUTSET = 1<<debug_pin;
            gpio0->OUTSET = 1<<debug_pin;
        }
        else {
            gpio0->OUTCLR = 1<<debug_pin;
            gpio0->OUTCLR = 1<<debug_pin;
            gpio0->OUTCLR = 1<<debug_pin;
            gpio0->OUTCLR = 1<<debug_pin;
            gpio0->OUTCLR = 1<<debug_pin;
            gpio0->OUTCLR = 1<<debug_pin;
        }

    }
    debug_pulse(1);
}
#define PSELRESET_MASK 21
int main(void) {
    nrf_gpio_cfg(
        debug_pin,
        NRF_GPIO_PIN_DIR_OUTPUT,
        NRF_GPIO_PIN_INPUT_DISCONNECT,
        NRF_GPIO_PIN_NOPULL,
        NRF_GPIO_PIN_S0S1,
        NRF_GPIO_PIN_NOSENSE
    );

    nrf_gpio_pin_clear(debug_pin);
    gpio0->PIN_CNF[debug_pin] = 
        (GPIO_PIN_CNF_DIR_Output << GPIO_PIN_CNF_DIR_Pos) |
        (GPIO_PIN_CNF_INPUT_Disconnect << GPIO_PIN_CNF_INPUT_Pos) |
        (GPIO_PIN_CNF_PULL_Disabled << GPIO_PIN_CNF_PULL_Pos) |
        (GPIO_PIN_CNF_DRIVE_S0S1 << GPIO_PIN_CNF_DRIVE_Pos) |
        (GPIO_PIN_CNF_SENSE_Disabled << GPIO_PIN_CNF_SENSE_Pos);

    gpio0->OUTCLR = 1<<debug_pin;
    uint32_t reset_reason = NRF_POWER->RESETREAS;
    debug_byte(reset_reason);
    debug_byte(0);
    debug_byte(PSELRESET_MASK);
    debug_byte(0);
    debug_byte(NRF_UICR->PSELRESET[0]);
    debug_byte(0);
    debug_byte(NRF_UICR->PSELRESET[1]);
    
    //rtc_init();
    //nrfx_timer_disable(&timer_1);//required to go into low power
    //gpio_shutdown_all();//required to go into low power
    //disable_uart_peripheral();
    while(1) {
        __WFE();
    }
    return 0;
}
