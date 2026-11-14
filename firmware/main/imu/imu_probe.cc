#include "imu/imu_probe.h"

#include <driver/gpio.h>
#include <driver/i2c_master.h>
#include <esp_log.h>

#include <cstdio>
#include <string>

#include "board/config.h"

#define TAG "ImuProbe"

namespace {
constexpr uint8_t kRegChipId = 0x00;
constexpr uint8_t kBmi270ChipId = 0x24;
constexpr int kTimeoutMs = 20;
}  // namespace

void ImuProbeAtBoot() {
    // Idle levels with the ESP pulls off: the module's own pull-ups hold both
    // lines high only when it is powered and wired to these pins.
    gpio_config_t in_cfg = {};
    in_cfg.pin_bit_mask = (1ULL << IMU_I2C_SDA) | (1ULL << IMU_I2C_SCL);
    in_cfg.mode = GPIO_MODE_INPUT;
    gpio_config(&in_cfg);
    ESP_LOGI(TAG, "idle without ESP pull-ups: SDA=%d SCL=%d", gpio_get_level(IMU_I2C_SDA),
             gpio_get_level(IMU_I2C_SCL));

    i2c_master_bus_config_t bus_cfg = {};
    bus_cfg.i2c_port = IMU_I2C_PORT;
    bus_cfg.sda_io_num = IMU_I2C_SDA;
    bus_cfg.scl_io_num = IMU_I2C_SCL;
    bus_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    bus_cfg.glitch_ignore_cnt = 7;
    bus_cfg.flags.enable_internal_pullup = true;
    i2c_master_bus_handle_t bus = nullptr;
    esp_err_t err = i2c_new_master_bus(&bus_cfg, &bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "bus init failed: %s", esp_err_to_name(err));
        return;
    }

    std::string found;
    for (uint16_t addr = 0x08; addr < 0x78; addr++) {
        if (i2c_master_probe(bus, addr, kTimeoutMs) == ESP_OK) {
            char buf[8];
            snprintf(buf, sizeof(buf), " 0x%02x", addr);
            found += buf;
        }
    }
    ESP_LOGI(TAG, "I2C SDA %d SCL %d answers:%s", IMU_I2C_SDA, IMU_I2C_SCL,
             found.empty() ? " none" : found.c_str());

    i2c_device_config_t dev_cfg = {};
    dev_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev_cfg.device_address = IMU_I2C_ADDR;
    dev_cfg.scl_speed_hz = IMU_I2C_HZ;
    i2c_master_dev_handle_t dev = nullptr;
    if (i2c_master_bus_add_device(bus, &dev_cfg, &dev) == ESP_OK) {
        uint8_t id = 0;
        err = i2c_master_transmit_receive(dev, &kRegChipId, 1, &id, 1, kTimeoutMs);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "chip id read at 0x%02x failed: %s", IMU_I2C_ADDR, esp_err_to_name(err));
        } else if (id == kBmi270ChipId) {
            ESP_LOGI(TAG, "BMI270 found at 0x%02x (chip id 0x%02x)", IMU_I2C_ADDR, id);
        } else {
            ESP_LOGW(TAG, "0x%02x answered with chip id 0x%02x, expected 0x%02x", IMU_I2C_ADDR, id,
                     kBmi270ChipId);
        }
        i2c_master_bus_rm_device(dev);
    }
    i2c_del_master_bus(bus);

    // Wiring check: if nothing answered, try again with SDA and SCL swapped.
    if (found.empty()) {
        bus_cfg.sda_io_num = IMU_I2C_SCL;
        bus_cfg.scl_io_num = IMU_I2C_SDA;
        if (i2c_new_master_bus(&bus_cfg, &bus) == ESP_OK) {
            std::string swapped;
            for (uint16_t addr = 0x08; addr < 0x78; addr++) {
                if (i2c_master_probe(bus, addr, kTimeoutMs) == ESP_OK) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), " 0x%02x", addr);
                    swapped += buf;
                }
            }
            ESP_LOGW(TAG, "with SDA/SCL swapped (SDA %d SCL %d) answers:%s", IMU_I2C_SCL, IMU_I2C_SDA,
                     swapped.empty() ? " none" : swapped.c_str());
            i2c_del_master_bus(bus);
        }
    }
}
