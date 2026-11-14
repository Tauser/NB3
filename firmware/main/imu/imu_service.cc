#include "imu/imu_service.h"

#include <esp_log.h>
#include <esp_rom_sys.h>
#include <esp_timer.h>

#include <cstring>

#include "bmi270.h"
#include "board/config.h"

#define TAG "Imu"

namespace {
constexpr int kTimeoutMs = 50;
constexpr uint32_t kPeriodMs = 20;             // 50 Hz, the ODR set below
constexpr uint16_t kChunkBytes = 128;          // config upload burst size
constexpr float kAccRangeG = 4.0f;             // BMI2_ACC_RANGE_4G
constexpr float kGyroRangeDps = 2000.0f;       // BMI2_GYR_RANGE_2000
uint8_t g_tx[1 + kChunkBytes];

uint32_t NowMs() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }
}  // namespace

ImuService::ImuService() {
    nb_imu_config_t cfg = nb_imu_default_config();
    nb_imu_init(&imu_, &cfg);
}

ImuService::~ImuService() {
    if (task_ != nullptr) vTaskDelete(task_);
    if (dev_ != nullptr) i2c_master_bus_rm_device(dev_);
    if (bus_ != nullptr) i2c_del_master_bus(bus_);
}

BMI2_INTF_RETURN_TYPE ImuService::Read(uint8_t reg, uint8_t* data, uint32_t len, void* ctx) {
    auto* self = static_cast<ImuService*>(ctx);
    const esp_err_t err = i2c_master_transmit_receive(self->dev_, &reg, 1, data, len, kTimeoutMs);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "read reg 0x%02x len %u: %s", reg, (unsigned)len, esp_err_to_name(err));
        return BMI2_E_COM_FAIL;
    }
    return BMI2_OK;
}

BMI2_INTF_RETURN_TYPE ImuService::Write(uint8_t reg, const uint8_t* data, uint32_t len, void* ctx) {
    auto* self = static_cast<ImuService*>(ctx);
    if (len > kChunkBytes) {
        ESP_LOGW(TAG, "write reg 0x%02x len %u: longer than the burst buffer", reg, (unsigned)len);
        return BMI2_E_COM_FAIL;
    }
    g_tx[0] = reg;
    memcpy(g_tx + 1, data, len);
    const esp_err_t err = i2c_master_transmit(self->dev_, g_tx, len + 1, kTimeoutMs);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "write reg 0x%02x len %u: %s", reg, (unsigned)len, esp_err_to_name(err));
        return BMI2_E_COM_FAIL;
    }
    return BMI2_OK;
}

// The driver's waits are minimums (2 ms after a soft reset, for one). A
// tick is longer than most of them and pdMS_TO_TICKS rounds down to zero, so
// short waits spin and long ones sleep one tick more than rounded up.
void ImuService::DelayUs(uint32_t period, void*) {
    const uint32_t tick_us = portTICK_PERIOD_MS * 1000;
    if (period < tick_us) {
        esp_rom_delay_us(period);
    } else {
        vTaskDelay((period + tick_us - 1) / tick_us + 1);
    }
}

bool ImuService::InitChip() {
    i2c_master_bus_config_t bus_cfg = {};
    bus_cfg.i2c_port = IMU_I2C_PORT;
    bus_cfg.sda_io_num = IMU_I2C_SDA;
    bus_cfg.scl_io_num = IMU_I2C_SCL;
    bus_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    bus_cfg.glitch_ignore_cnt = 7;
    bus_cfg.flags.enable_internal_pullup = true;
    if (i2c_new_master_bus(&bus_cfg, &bus_) != ESP_OK) {
        ESP_LOGE(TAG, "I2C bus init failed");
        return false;
    }
    i2c_device_config_t dev_cfg = {};
    dev_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev_cfg.device_address = IMU_I2C_ADDR;
    dev_cfg.scl_speed_hz = IMU_I2C_HZ;
    if (i2c_master_bus_add_device(bus_, &dev_cfg, &dev_) != ESP_OK) {
        ESP_LOGE(TAG, "I2C device add failed");
        return false;
    }

    bmi_.intf = BMI2_I2C_INTF;
    bmi_.intf_ptr = this;
    bmi_.read = Read;
    bmi_.write = Write;
    bmi_.delay_us = DelayUs;
    bmi_.read_write_len = kChunkBytes;
    bmi_.config_file_ptr = nullptr;  // the driver's built-in BMI270 config

    const int64_t t0 = esp_timer_get_time();
    int8_t rslt = bmi270_init(&bmi_);
    if (rslt != BMI2_OK) {
        ESP_LOGE(TAG, "BMI270 init failed (%d)", rslt);
        return false;
    }
    ESP_LOGI(TAG, "BMI270 config uploaded in %lld ms", (esp_timer_get_time() - t0) / 1000);

    bmi2_sens_config cfg[2] = {};
    cfg[0].type = BMI2_ACCEL;
    cfg[1].type = BMI2_GYRO;
    rslt = bmi2_get_sensor_config(cfg, 2, &bmi_);
    if (rslt == BMI2_OK) {
        cfg[0].cfg.acc.odr = BMI2_ACC_ODR_50HZ;
        cfg[0].cfg.acc.range = BMI2_ACC_RANGE_4G;
        cfg[0].cfg.acc.bwp = BMI2_ACC_NORMAL_AVG4;
        cfg[0].cfg.acc.filter_perf = BMI2_PERF_OPT_MODE;
        cfg[1].cfg.gyr.odr = BMI2_GYR_ODR_50HZ;
        cfg[1].cfg.gyr.range = BMI2_GYR_RANGE_2000;
        cfg[1].cfg.gyr.bwp = BMI2_GYR_NORMAL_MODE;
        cfg[1].cfg.gyr.noise_perf = BMI2_POWER_OPT_MODE;
        cfg[1].cfg.gyr.filter_perf = BMI2_PERF_OPT_MODE;
        rslt = bmi2_set_sensor_config(cfg, 2, &bmi_);
    }
    const uint8_t sensors[2] = {BMI2_ACCEL, BMI2_GYRO};
    if (rslt == BMI2_OK) {
        rslt = bmi2_sensor_enable(sensors, 2, &bmi_);
    }
    if (rslt != BMI2_OK) {
        ESP_LOGE(TAG, "BMI270 sensor setup failed (%d)", rslt);
        return false;
    }
    return true;
}

bool ImuService::Start() {
    if (!InitChip()) {
        ESP_LOGW(TAG, "running without IMU");
        return false;
    }
    if (xTaskCreate(TaskEntry, "nb_imu", 4096, this, 4, &task_) != pdPASS) {
        ESP_LOGE(TAG, "task not created");
        return false;
    }
    return true;
}

void ImuService::TaskEntry(void* arg) { static_cast<ImuService*>(arg)->Run(); }

void ImuService::Run() {
    TickType_t wake = xTaskGetTickCount();
    bool had_reference = false;
    int errors = 0;
    while (true) {
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(kPeriodMs));
        bmi2_sens_data data = {};
        if (bmi2_get_sensor_data(&data, &bmi_) != BMI2_OK) {
            if (++errors % 250 == 1) ESP_LOGW(TAG, "read failed (%d so far)", errors);
            continue;
        }
        const float acc[3] = {data.acc.x * kAccRangeG / 32768.0f, data.acc.y * kAccRangeG / 32768.0f,
                              data.acc.z * kAccRangeG / 32768.0f};
        const float gyro[3] = {data.gyr.x * kGyroRangeDps / 32768.0f,
                               data.gyr.y * kGyroRangeDps / 32768.0f,
                               data.gyr.z * kGyroRangeDps / 32768.0f};
        const nb_imu_event_t event = nb_imu_update(&imu_, acc, gyro, NowMs());
        if (!had_reference && nb_imu_has_reference(&imu_)) {
            had_reference = true;
            ESP_LOGI(TAG, "upright learned: gravity %.2f %.2f %.2f g", imu_.upright[0],
                     imu_.upright[1], imu_.upright[2]);
        }
        if (event == NB_IMU_NONE) continue;
        const float tilt = nb_imu_tilt_deg(&imu_);
        ESP_LOGI(TAG, "%s (tilt %.0f deg)", nb_imu_event_name(event), tilt);
        if (listener_) listener_(event, tilt, nb_imu_is_lying(&imu_));
    }
}
