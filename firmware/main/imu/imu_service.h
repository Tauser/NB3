#ifndef NB3_IMU_SERVICE_H
#define NB3_IMU_SERVICE_H

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <driver/i2c_master.h>

#include <functional>

#include "bmi2.h"
#include "core/nb_imu.h"

// Owns the expansion I2C bus and the BMI270 on it: uploads the chip's
// configuration at start, then one task reads acceleration and rotation at
// 50 Hz into the nb_imu core and hands its events to the listener. Without a
// working chip the service logs why and stays idle; the robot runs without it.
class ImuService {
public:
    // lying: the posture after the event (nb_imu_is_lying).
    using Listener = std::function<void(nb_imu_event_t event, float tilt_deg, bool lying)>;

    ImuService();
    ~ImuService();

    ImuService(const ImuService&) = delete;
    ImuService& operator=(const ImuService&) = delete;

    // Called from the IMU task; set before Start().
    void SetListener(Listener listener) { listener_ = std::move(listener); }

    // Brings the chip up and starts the task. False if the chip did not.
    bool Start();

private:
    static void TaskEntry(void* arg);
    void Run();
    bool InitChip();

    static BMI2_INTF_RETURN_TYPE Read(uint8_t reg, uint8_t* data, uint32_t len, void* ctx);
    static BMI2_INTF_RETURN_TYPE Write(uint8_t reg, const uint8_t* data, uint32_t len, void* ctx);
    static void DelayUs(uint32_t period, void* ctx);

    i2c_master_bus_handle_t bus_ = nullptr;
    i2c_master_dev_handle_t dev_ = nullptr;
    bmi2_dev bmi_ = {};
    nb_imu_t imu_ = {};
    Listener listener_;
    TaskHandle_t task_ = nullptr;
};

#endif  // NB3_IMU_SERVICE_H
