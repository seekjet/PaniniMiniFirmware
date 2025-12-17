#include "hal/nrf_timer.h"
#include "nrf52805_bitfields.h"
#include <stdio.h>
#include <nrfx_timer.h>
#include <hal/nrf_gpio.h>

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
uint32_t debug_pin = 4;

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

/*
void timer_1_isr(struct k_timer *timer_id) {
    isr_data.plane_tick_count++;
    if (isr_data.plane_tick_count < isr_data.plane_tick_alarm)
        return;
    isr_data.plane_tick_count = 0;
    isr_data.plane_index++;
    if (isr_data.plane_index >= COLOR_DEPTH) {
        isr_data.plane_index = 0;
        //move to next frame if available
        if (isr_data.num_frame_ready) {
            isr_data.num_frame_ready--;
            isr_data.display_frame_index++;
            if (isr_data.display_frame_index >= FRAME_DATA_QUEUE_BUFFER_SIZE)
                isr_data.display_frame_index = 0;
        }
    }
    isr_data.plane_tick_alarm = 1<<((COLOR_DEPTH-1)-isr_data.plane_index); //most significant plane first

    gpio_plane_t *plane = &(isr_data.frame_data_queue_buffer[isr_data.display_frame_index].planes[isr_data.plane_index]);
    gpio0->OUTCLR = plane->bits_clear;
    gpio0->OUTSET = plane->bits_set;
}
*/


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




/*
int leds_init() {
    //printk("entry\n");
    //printk("r0 gpio: %p, pin %d\n", gpio0, r0_pin);
    //printk("g0 gpio: %p, pin %d\n", gpio0, g0_pin);
    //printk("b0 gpio: %p, pin %d\n", gpio0, b0_pin);
    int ret;
    if (!gpio_is_ready_dt(&led_0)) {
        return 0;
    }
    ret = gpio_pin_configure_dt(&led_0, GPIO_OUTPUT_ACTIVE);
    if (ret < 0) {
        return 0;
    }
    if (!gpio_is_ready_dt(&led_1)) {
        return 0;
    }
    ret = gpio_pin_configure_dt(&led_1, GPIO_OUTPUT_ACTIVE);
    if (ret < 0) {
        return 0;
    }
    if (!gpio_is_ready_dt(&led_2)) {
        return 0;
    }
    ret = gpio_pin_configure_dt(&led_2, GPIO_OUTPUT_ACTIVE);
    if (ret < 0) {
        return 0;
    }
    gpio0->DIRSET = 1<<r0_pin;
    gpio0->DIRSET = 1<<g0_pin;
    gpio0->DIRSET = 1<<b0_pin;
    init_isr_data();
    rgb_t initial_frame_rgb = {
        .r = 0b00000001,
        .g = 0b00000000,
        .b = 0b00000000,
    };
    gpio_frame_t initial_frame_gpio = {0};
    calc_gpio_frame_from_rgb(initial_frame_rgb, &initial_frame_gpio);
    enqueue_frame(&initial_frame_gpio);
    nrfx_timer_config_t timer_1_conf = NRFX_TIMER_DEFAULT_CONFIG(1000000);
    timer_1_conf.bit_width = NRF_TIMER_BIT_WIDTH_32;
    //printk("about to use timer\n");
    k_msleep(1);
    ret = nrfx_timer_init(&timer_1, &timer_1_conf, (void*)timer_1_isr);
    if (ret != NRFX_SUCCESS) {
        LOG_ERR("error initialising timer 1: %d", ret);
    }
    IRQ_DIRECT_CONNECT(TIMER1_IRQn, 4, nrfx_timer_1_irq_handler, 0);
    irq_enable(TIMER1_IRQn);
    uint32_t time_ticks = nrfx_timer_us_to_ticks(&timer_1, 32);
    nrfx_timer_extended_compare(
            &timer_1, 
            NRF_TIMER_CC_CHANNEL0, 
            time_ticks, 
            NRF_TIMER_SHORT_COMPARE0_CLEAR_MASK, 
            true
            );
    nrfx_timer_enable(&timer_1);
    return 0;

}
*/

#include <hal/nrf_gpio.h>
#include <hal/nrf_power.h>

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

static void disable_all_ram_retention(void)
{
    /* This uses the generic HAL interface. Exact block count and mask depend
     * on the specific SoC (nRF52805 has fewer blocks than 52840, etc.).
     * Conceptually:
     *  - block index: which RAM block
     *  - section_mask: which sections in that block to power off/disable retention
     */

    for (uint8_t block = 0; block < 8; block++) {
        uint32_t section_mask = 0xFFFFFFFFu;  // "all sections in this block"
        nrf_power_rampower_mask_off(NRF_POWER, block, section_mask);
    }
}


const struct device *uart = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));

static void disable_unused_ram(void)
{
    // For a 3-block RAM system (modify based on map file):
    // Turn off RAM blocks 1 and 2 (example only!)
    //printk("disabling unused ram\n");
    /*
    //the blocks 0 and 1 are used to some extent, weird behaviour happens with turning off num 1
    NRF_POWER->RAM[1].POWERCLR = (POWER_RAM_POWER_S0POWER_Msk |
                                  POWER_RAM_POWER_S1POWER_Msk);
                                  */
    NRF_POWER->RAM[2].POWERCLR = (POWER_RAM_POWER_S0POWER_Msk |
                                  POWER_RAM_POWER_S1POWER_Msk);
}

void turn_off_peripherals() {
    //pm_device_action_run(DEVICE_DT_GET(DT_NODELABEL(spi0)), PM_DEVICE_ACTION_SUSPEND);
    //pm_device_action_run(DEVICE_DT_GET(DT_NODELABEL(twi0)), PM_DEVICE_ACTION_SUSPEND);
    //pm_device_action_run(DEVICE_DT_GET(DT_NODELABEL(adc)), PM_DEVICE_ACTION_SUSPEND);
    //pm_device_action_run(DEVICE_DT_GET(DT_NODELABEL(gpiote)), PM_DEVICE_ACTION_SUSPEND);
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
    IRQ_CONNECT(RTC1_IRQn, 5, rtc1_isr, NULL, 0);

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
    //printk("counter: %d\n", RTC->COUNTER);
    for(int i = 0; i < 8; i++) {
        //printk(".");
    }
    //printk("counter: %d\n", RTC->COUNTER);
    //printk("rtc_fin\n");

}
#include <hal/nrf_clock.h>
int main(void) {
    //printk("hello!\n");

    gpio0->DIRSET = 1<<debug_pin;
    gpio0->OUTCLR = 1<<debug_pin;
    rtc_init();
    //printk("shutting down peripherals for sleep");
    //bt_enable(NULL);
    //bt_disable();
    //leds_init();
    //disable_unused_ram();
    //turn_off_peripherals();
    
    if (nrf_clock_hf_is_running(NRF_CLOCK, NRF_CLOCK_HFCLK_HIGH_ACCURACY))
    {
        //printk("hfclk high acc is running");
        // something is still requesting HFCLK
    }
    else {
        //printk("hfclk high acc was disabled");
    }
    if (nrf_clock_hf_is_running(NRF_CLOCK, NRF_CLOCK_HFCLK_LOW_ACCURACY))
    {
        //printk("hfclk low acc is running");
        // something is still requesting HFCLK
    }
    else {
        //printk("hfclk low acc was disabled");
    }
    //printk("sleeping now");
    nrfx_timer_disable(&timer_1);//required to go into low power
    //gpio_shutdown_all();//required to go into low power
    //disable_uart_peripheral();
    while(1) {
        __WFI();
    }
    //k_msleep(100);
    //hwinfo_clear_reset_cause();
    //disable_all_ram_retention();
    //nrf_power_system_off(NRF_POWER);
    //sys_poweroff();
    return 0;
}

void unused() {
    /*
    init_lfs();
    read_r0_from_file();
    bt_addr_le_t addr;
    int err = bt_id_create(&addr, NULL);
    if (err) {
        LOG_ERR("failed to create new bt id. err: %d", err);
    }
    err = bt_enable(NULL);
    if (err) {
        LOG_ERR("Bluetooth init failed (err %d)", err);
    }
    //printk("Bluetooth initialized");
    leds_init();
    while (1) {
        if (!isAdvertising) {
            isAdvertising = true;
            advertising_start();
        }
        k_msleep(100);
    }
    */

}
