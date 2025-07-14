#include "hal/nrf_timer.h"
#include "zephyr/irq.h"
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/gap.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/logging/log.h>
#include <nrfx_timer.h>
#include <hal/nrf_gpio.h>
#include <zephyr/fs/fs.h>
#include <zephyr/fs/littlefs.h>
#include <zephyr/storage/flash_map.h>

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


//using timer 0 causes zephyr to hard fault, use instance 1 instead
const nrfx_timer_t timer_1 = NRFX_TIMER_INSTANCE(1);

static int count = 0;
uint8_t r0 = 0b11111110;
uint8_t r1 = 0b01010101;
uint8_t g0 = 0b01010101;
uint8_t g1 = 0b01010101;
uint8_t b0 = 0b01010101;
uint8_t b1 = 0b01010101;
uint8_t bitInd = 0;
uint32_t gpio_val = 0;
NRF_GPIO_Type *gpio0 = (NRF_GPIO_Type *)(0x50000000); //register address of gpio port
uint32_t r0_pin = 20;
uint32_t g0_pin = 14;
uint32_t b0_pin = 5;
uint32_t bitClearMask = 0b11111111111011111011111111011111;
uint32_t debug_pin = 4;
//uint32_t bitClearMask = ~((1<<r0_pin) | (1<<g0_pin) | (1<<b0_pin));
     
//bcm (binary code modulated) led signals as we have no access to PWM hardware
//change r0,r1,g0,g1,b0,b1 to change desired rgb colors
//optimised for SPEED to not bog down cpu or bother BLE
//sitting at a quick 1.26us for execution time when gpio state changes
void timer_1_isr(struct k_timer *timer_id) {
    gpio0->OUT |= (1<<debug_pin); //debug
    count++; //count every tick
    if (count >= 1<<bitInd) { //only do anything if we have waited enough for this bit index (ie 1 tick for bit 0, 2 for 1, 4 for 2, 8 for 3, etc..)
        bitInd++; //move to next bit index
        if (bitInd >=8) bitInd = 0;
        gpio0->OUT = (gpio0->OUT & bitClearMask) //read current vals and clear off leds
            | (((r0>>bitInd)&1)<<r0_pin) //or in bit for red led for this bit index
            | (((g0>>bitInd)&1)<<g0_pin) //or in bit for green led for this bit index
            | (((b0>>bitInd)&1)<<b0_pin);//or in bit for blue led for this bit index
        count = 0; //reset our count
    }
    gpio0->OUT &= ~(1<<debug_pin);
}



int leds_init() {
    LOG_INF("entry");
    LOG_INF("r0 gpio: %p, pin %d", gpio0, r0_pin);
    LOG_INF("g0 gpio: %p, pin %d", gpio0, g0_pin);
    LOG_INF("b0 gpio: %p, pin %d", gpio0, b0_pin);
    LOG_INF("clearmask: %x", bitClearMask);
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


static const struct bt_le_adv_param adv_param[] = 
    BT_LE_ADV_PARAM(
        (BT_LE_ADV_OPT_CONN | BT_LE_ADV_OPT_USE_IDENTITY),
        800,
        801,
        NULL
        );

static void advertising_start(void) {
    LOG_INF("starting BT advertisement...");
    int err = bt_le_adv_start(
            adv_param, 
            advertisement, 
            ARRAY_SIZE(advertisement), 
            scan_response, 
            ARRAY_SIZE(scan_response)
            );
    if (err) {
        LOG_ERR("advertising failed to start. err: %d", err);
        return;
    }
    LOG_INF("advertising started");
    return;
}

struct bt_conn *active_connection = NULL;
static void connected_cb(struct bt_conn *conn, uint8_t err) {
    if (err) {
        LOG_ERR("bluetooth failed to connect. err: %d", err);
        return;
    }
    LOG_INF("bluetooth connected");
    active_connection = bt_conn_ref(conn);
}
static void le_param_updated_cb(struct bt_conn *conn, uint16_t interval, uint16_t latency, uint16_t timeout) {
    long connection_interval = interval*1.25;         // in ms
    uint16_t supervision_timeout = timeout*10;          // in ms
    LOG_INF("Connection parameters updated: interval %ld ms, latency %d intervals, timeout %d ms", connection_interval, latency, supervision_timeout);
}
static void disconnected_cb(struct bt_conn *conn, uint8_t reason) {
    LOG_INF("bluetooth disconnected. reason: %d", reason);
    bt_conn_unref(active_connection);
}
bool isAdvertising = false;
static void recycled_cb(void) {
    LOG_INF("connection object now available from previous conneciton. Disconnection is complete");
    isAdvertising = false;
}
BT_CONN_CB_DEFINE(conn_callbacks) = {
    .connected = connected_cb,
    .disconnected = disconnected_cb,
    .recycled = recycled_cb,
    .le_param_updated = le_param_updated_cb,
};

static ssize_t led_val_changed_cb(
        struct bt_conn *conn, 
        const struct bt_gatt_attr *attr, 
        const void *buf, uint16_t len, 
        uint16_t offset, 
        uint8_t flags) {
    if (len != 3) {
        LOG_ERR("attr write, incorrect len: %d", len);
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
    }
    if (offset != 0) {
        LOG_ERR("attr write, incorrect offset: %d", offset);
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
    }
    //set val
    uint8_t *ptr = (uint8_t *)buf;
    uint8_t new_r0 = ptr[0];
    uint8_t new_g0 = ptr[1];
    uint8_t new_b0 = ptr[2];
    LOG_INF("setting r0: %d, g0: %d, b0: %d", new_r0, new_g0, new_b0);
    r0 = new_r0;
    g0 = new_g0;
    b0 = new_b0;
    return len;
}

#define BT_UUID_MYSERVICE_VAL \
    BT_UUID_128_ENCODE(0x00001523, 0, 0, 0, 0)
#define BT_UUID_MYSERVICE BT_UUID_DECLARE_128(BT_UUID_MYSERVICE_VAL)

#define BT_UUID_MYSERVICE_LED_VAL \
    BT_UUID_128_ENCODE(0x00001524, 0, 0, 0, 0)
#define BT_UUID_MYSERVICE_LED BT_UUID_DECLARE_128(BT_UUID_MYSERVICE_LED_VAL)

BT_GATT_SERVICE_DEFINE(my_bt_service,
        BT_GATT_PRIMARY_SERVICE(BT_UUID_MYSERVICE),
        BT_GATT_CHARACTERISTIC(BT_UUID_MYSERVICE_LED, 
            BT_GATT_CHRC_WRITE, 
            BT_GATT_PERM_WRITE, 
            NULL, 
            led_val_changed_cb, 
            NULL
            ),
        );

static struct fs_littlefs littlefs_data;
static struct fs_mount_t lfs_mount_config = {
    .type = FS_LITTLEFS,
    .mnt_point = "/lfs",
    .fs_data = &littlefs_data,
    .storage_dev = (void *)FLASH_AREA_ID(littlefs_storage),
};

void format_littlefs_partition(void) {
    const struct flash_area *fa;
    int rc = flash_area_open(FLASH_AREA_ID(littlefs_storage), &fa);
    if (rc < 0) {
        printk("Failed to open partition for erase: %d\n", rc);
        return;
    }

    rc = flash_area_erase(fa, 0, fa->fa_size);
    if (rc < 0) {
        printk("Partition erase failed: %d\n", rc);
    } else {
        printk("Partition erased (formatted) successfully\n");
    }

    flash_area_close(fa);
}

int init_lfs(void)
{
    //uncomment this before deployment and test in place
    //to ensure that formatting will not cause a stack overflow
    //
    //format_littlefs_partition(); 

    int rc = fs_mount(&lfs_mount_config);
    if (rc < 0) {
        LOG_ERR("LittleFS mount failed: %d\n", rc);
        return rc;
    }

    LOG_INF("LittleFS mounted at /lfs\n");
    return 0;
}

int write_r0_to_file() {
    struct fs_file_t file;
    int ret = 0;
    fs_file_t_init(&file);
    char path[] = "/lfs/led.txt";

    ret = fs_open(&file, path, (FS_O_WRITE|FS_O_CREATE));
    if (ret < 0) {
        LOG_ERR("failed to write %s", path);
        return ret;
    }
    static const ssize_t bytes_len = 1;
    uint8_t bytes_to_write[bytes_len];
    bytes_to_write[0] = 0;
    fs_write(&file, bytes_to_write, bytes_len);
    fs_close(&file);
    LOG_INF("wrote %s", path);
    r0 = bytes_to_write[0];
    return 0;

}
int read_r0_from_file() {
    struct fs_file_t file;
    int ret = 0;
    fs_file_t_init(&file);
    char path[] = "/lfs/led.txt";

    ret = fs_open(&file, path, FS_O_READ);
    if (ret < 0) {
        LOG_ERR("failed to read led file, writing new led file...");
        ret = write_r0_to_file();
        return ret;
    }
    uint8_t buffer;
    ssize_t bytes_read = fs_read(&file, &buffer, 1);
    fs_close(&file);
    LOG_INF("read %d bytes from %s", bytes_read, path);
    r0 = buffer;
    LOG_INF("setting r0 to %d", r0);
    return 0;

}


int main(void) {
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
    LOG_INF("Bluetooth initialized");
    leds_init();
    while (1) {
        if (!isAdvertising) {
            isAdvertising = true;
            advertising_start();
        }
        k_msleep(100);
    }
    return 0;

}
