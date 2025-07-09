#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/gap.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/logging/log.h>
#include <nrfx_timer.h>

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
int count = 0;
bool led_state = false;
uint8_t value = 0b00000001;
uint8_t bitInd = 0;
void led_timer_expiry_function(struct k_timer *timer_id) {
    gpio_pin_set_dt(&led_1, 1);
    count++;
    if (count == 1<<bitInd) {
        led_state = (value >> bitInd) & 1;
        gpio_pin_set_dt(&led_0, led_state);
        count = 0;
        bitInd++;
        if (bitInd >=6) bitInd = 0;
    }
    gpio_pin_set_dt(&led_1, 0);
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
    k_timer_init(&led_timer, led_timer_expiry_function, NULL);
    k_timer_start(&led_timer, K_USEC(80), K_USEC(80));
    /*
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
            */
    while (1) {
        LOG_INF("count: %d", count);
        k_msleep(1000);
    }
    return 0;

}
