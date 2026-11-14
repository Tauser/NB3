#ifndef NB3_IMU_PROBE_H
#define NB3_IMU_PROBE_H

// Boot check of the BMI270 wiring: lists every address that answers on the
// expansion I2C and reads the chip id at IMU_I2C_ADDR (0x24 for a BMI270).
// Only logs; the bus is released afterwards so the IMU service can own it.
void ImuProbeAtBoot();

#endif  // NB3_IMU_PROBE_H
