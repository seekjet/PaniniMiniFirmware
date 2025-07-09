#include "hal/nrf_timer.h"
#include "zephyr/irq.h"
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/gap.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/logging/log.h>
#include <nrfx_timer.h>
#include <hal/nrf_gpio.h>

//to ensure printk or logging actually sends data to uart, ensure uart peripheral has correct pinout in board definitions
//board definitions are in the zephyr folder in ncs
//if you intend to copy a board, make sure you not only copy all the board files, change the boards yml file,
//but ALSO add the board soc option under the socs folder in zephyr
//
//to fix the language server issue of not being able to find commands
//copy the compile_commands.json file from the app folder in build to just the build folder itself
//the cmake language server should then be able to find the file

LOG_MODULE_REGISTER(main, LOG_LEVEL_DBG);
#define LED0_NODE DT_ALIAS(led0)
static const struct gpio_dt_spec led_0 = GPIO_DT_SPEC_GET(LED0_NODE, gpios);
#define LED1_NODE DT_ALIAS(led1)
static const struct gpio_dt_spec led_1 = GPIO_DT_SPEC_GET(LED1_NODE, gpios);
#define LED2_NODE DT_ALIAS(led2)
static const struct gpio_dt_spec led_2 = GPIO_DT_SPEC_GET(LED2_NODE, gpios);
#define LED3_NODE DT_ALIAS(led3)
static const struct gpio_dt_spec led_3 = GPIO_DT_SPEC_GET(LED3_NODE, gpios);


//using timer 0 causes zephyr to hard fault, use instanct 1 instead
const nrfx_timer_t timer_1 = NRFX_TIMER_INSTANCE(1);

int count = 0;
uint8_t r0 = 0b00000001;
uint8_t r1 = 0b01010101;
uint8_t g0 = 0b01010101;
uint8_t g1 = 0b01010101;
uint8_t b0 = 0b01010101;
uint8_t b1 = 0b01010101;
bool r0_state = false;
bool r1_state = false;
bool g0_state = false;
bool g1_state = false;
bool b0_state = false;
bool b1_state = false;
uint8_t bitInd = 0;
//bcm (binary code modulated) led signals as no access to PWM hardware
//change r0,r1,g0,g1,b0,b1 to change desired rgb colors
void timer_1_isr(struct k_timer *timer_id) {
    
    nrf_gpio_pin_set(4);
    count++;
    if (count == 1<<bitInd) {
        bitInd++;
        if (bitInd >=8) bitInd = 0;
        if ((r0 >> bitInd) & 1) nrf_gpio_pin_set(20);
        else nrf_gpio_pin_clear(20);
        if ((g0 >> bitInd) & 1) nrf_gpio_pin_set(14);
        else nrf_gpio_pin_clear(14);
        if ((b0 >> bitInd) & 1) nrf_gpio_pin_set(5);
        else nrf_gpio_pin_clear(5);
        count = 0;
    }
    nrf_gpio_pin_clear(4);
}







#define DEVICE_NAME CONFIG_BT_DEVICE_NAME
#define DEVICE_NAME_LEN (sizeof(DEVICE_NAME) - 1)

static const struct bt_data advertisement[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, (
                BT_LE_AD_NO_BREDR |
                BT_LE_AD_GENERAL)),
    BT_DATA(BT_DATA_NAME_COMPLETE, DEVICE_NAME, DEVICE_NAME_LEN),
};
static unsigned char url_data[] = {0x17, '/', '/', 's', 't', 'a', 'r', '-', 't', 'e', 'k', '.', 'c', 'o', 'm', '.', 'a', 'u'};
static const struct bt_data scan_response[] = {
    BT_DATA(BT_DATA_URI, url_data, sizeof(url_data))
};
struct k_timer led_timer;
int main(void) {
    LOG_INF("entry");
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
    nrfx_timer_config_t timer_1_conf = NRFX_TIMER_DEFAULT_CONFIG(1000000);
    timer_1_conf.bit_width = NRF_TIMER_BIT_WIDTH_32;
    LOG_INF("about to use timer");
    k_msleep(1);
    ret = nrfx_timer_init(&timer_1, &timer_1_conf, timer_1_isr);
    if (ret) {
        LOG_ERR("error initialising timer 1: %d", ret);
    }
    IRQ_DIRECT_CONNECT(TIMER1_IRQn, 0, nrfx_timer_1_irq_handler, 0);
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
    int err = bt_enable(NULL);
    if (err) {
        LOG_ERR("Bluetooth init failed (err %d)", err);
    }
    LOG_INF("Bluetooth initialized");
    err = bt_le_adv_start(
            BT_LE_ADV_NCONN, 
            advertisement, 
            ARRAY_SIZE(advertisement), 
            scan_response, 
            ARRAY_SIZE(scan_response)
            );
    while (1) {
        LOG_INF("count: %d", count);
        k_msleep(1000);
    }
    return 0;

}
