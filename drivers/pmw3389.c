// SPDX-License-Identifier: MIT
// Single PMW3389 on a dedicated SPIM bus. See PMW3389DM-Interrupt for timings.
#define DT_DRV_COMPAT pixart_pmw3389

#include <zephyr/drivers/spi.h>
#include <zephyr/input/input.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>

#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(pmw3389, LOG_LEVEL_INF);

#define NODE DT_DRV_INST(0)
#define CPI DT_PROP(NODE, cpi)
BUILD_ASSERT(CPI >= 50 && CPI <= 16000 && CPI % 50 == 0);

static const uint8_t srom[] = {
#include "srom.inc"
};
BUILD_ASSERT(sizeof(srom) == 4094);

static const struct device *const bus = DEVICE_DT_GET(DT_BUS(NODE));
static const struct gpio_dt_spec cs = SPI_CS_GPIOS_DT_SPEC_GET(NODE);
static const struct gpio_dt_spec motion = GPIO_DT_SPEC_GET(NODE, irq_gpios);
static struct gpio_callback callback;

// Drive NCS manually to keep it asserted across address/data and SROM delays.
static const struct spi_config spi = {
    .frequency = DT_PROP(NODE, spi_max_frequency),
    .operation = SPI_WORD_SET(8) | SPI_MODE_CPOL | SPI_MODE_CPHA,
};

static int transfer(uint8_t reg, uint8_t *data, size_t len, bool write) {
    uint8_t addr = write ? reg | BIT(7) : reg;
    struct spi_buf buf = {.buf = &addr, .len = 1};
    struct spi_buf_set set = {.buffers = &buf, .count = 1};
    int err = gpio_pin_set_dt(&cs, 1);
    if (err) {
        LOG_ERR("CS assertion failed (%d)", err);
        return err;
    }
    k_busy_wait(1);
    err = spi_write(bus, &spi, &set);
    if (write) {
        for (size_t i = 0; !err && i < len; i++) {
            k_busy_wait(15);
            buf.buf = &data[i];
            err = spi_write(bus, &spi, &set);
        }
    } else if (!err) {
        k_busy_wait(160);
        buf.buf = data;
        buf.len = len;
        err = spi_read(bus, &spi, &set);
    }
    k_busy_wait(20);
    int release = gpio_pin_set_dt(&cs, 0);
    k_busy_wait(write ? 180 : 120);
    if (err || release) {
        LOG_ERR("SPI register 0x%02x failed (%d)", reg, err ? err : release);
    }
    return err ? err : release;
}

static int write_reg(uint8_t reg, uint8_t value) {
    return transfer(reg, &value, 1, true);
}

static void read_motion(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(sample, read_motion);

static void read_motion(struct k_work *work) {
    uint8_t burst[6];
    if (!transfer(0x50, burst, sizeof(burst), false)) {
        int16_t x = sys_get_le16(burst + 2);
        int16_t y = sys_get_le16(burst + 4);
        // Reject invalid SPI data, missing MOT, and asserted Lift_stat.
        uint8_t mot = burst[0], obs = burst[1];
        if (mot != 0xff && obs != 0xff && (mot & BIT(7)) && !(mot & BIT(3)) && (x || y)) {
            const struct device *dev = DEVICE_DT_GET(NODE);
            input_report_rel(dev, INPUT_REL_X, -x, false, K_NO_WAIT);
            input_report_rel(dev, INPUT_REL_Y, y, true, K_NO_WAIT);
        }
    }
    // MOTION stays low while deltas remain. Another edge is not guaranteed.
    if (gpio_pin_get_dt(&motion) > 0) {
        k_work_schedule(&sample, K_MSEC(5));
    }
}

static void motion_irq(const struct device *port, struct gpio_callback *cb, uint32_t pins) {
    k_work_schedule(&sample, K_MSEC(5));
}

static int init(const struct device *dev) {
    if (!device_is_ready(bus) || !gpio_is_ready_dt(&cs) || !gpio_is_ready_dt(&motion)) {
        LOG_ERR("SPI or GPIO unavailable");
        return -ENODEV;
    }

    if (gpio_pin_configure_dt(&cs, GPIO_OUTPUT_INACTIVE) ||
        gpio_pin_configure_dt(&motion, GPIO_INPUT)) {
        LOG_ERR("GPIO setup failed");
        return -EIO;
    }

    // Establish mode 3 idle-high SCK before the sensor sees its first clock.
    uint8_t value = 0;
    struct spi_buf dummy = {.buf = &value, .len = 1};
    const struct spi_buf_set tx = {.buffers = &dummy, .count = 1};
    if (spi_write(bus, &spi, &tx) || write_reg(0x3a, 0x5a)) {
        LOG_ERR("SPI startup/reset failed");
        return -EIO;
    }
    k_msleep(50);
    for (uint8_t reg = 2; reg <= 6; reg++) {
        if (transfer(reg, &value, 1, false)) {
            return -EIO;
        }
    }
    if (transfer(0, &value, 1, false)) {
        return -EIO;
    }
    if (value != 0x47) {
        LOG_ERR("Product ID 0x%02x, expected 0x47", value);
        return -ENODEV;
    }

    if (write_reg(0x10, 0) || write_reg(0x13, 0x1d)) {
        return -EIO;
    }
    k_msleep(10);
    if (write_reg(0x13, 0x18) || transfer(0x62, (uint8_t *)srom, sizeof(srom), true)) {
        return -EIO;
    }
    k_msleep(1);
    if (transfer(0x2a, &value, 1, false)) {
        return -EIO;
    }
    if (value != 0xe8) {
        LOG_ERR("SROM ID 0x%02x, expected 0xe8", value);
        return -EIO;
    }

    const uint16_t resolution = CPI / 50 - 1;
    if (write_reg(0x10, 0x20) || write_reg(0x0e, resolution & 0xff) ||
        write_reg(0x0f, resolution >> 8) || write_reg(0x50, 0)) {
        return -EIO;
    }

    gpio_init_callback(&callback, motion_irq, BIT(motion.pin));
    if (gpio_add_callback(motion.port, &callback) ||
        gpio_pin_interrupt_configure_dt(&motion, GPIO_INT_EDGE_TO_ACTIVE)) {
        LOG_ERR("MOTION interrupt setup failed");
        return -EIO;
    }
    LOG_INF("PMW3389 ready (product 0x47, SROM 0xe8)");
    k_work_schedule(&sample, K_NO_WAIT);
    return 0;
}

// Run after ZMK enables external power (POST_KERNEL priority 81).
DEVICE_DT_INST_DEFINE(0, init, NULL, NULL, NULL, POST_KERNEL, 90, NULL);
