#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

// Waveshare ESP32-S3-DEV-KIT N32R16V. GPIO47/48 are on the 1.8 V VDD_SPI
// domain on this module and must never be used for 3.3 V logic.

#include <driver/gpio.h>
#include <driver/uart.h>
#include "voice/audio_policy.h"

// Mic and amp share BCLK/WS in duplex mode, so both directions run at the
// output rate; the audio service resamples the mic down to 16 kHz.
#define AUDIO_INPUT_SAMPLE_RATE  24000
#define AUDIO_OUTPUT_SAMPLE_RATE 24000

// Mic gain in dB, applied digitally on top of the codec's fixed x16 (>> 12 of
// the 24-bit ICS-43434 word); the mic has no PGA to set it in hardware.
// Kept at 0: voice at 1 m peaks near -27 dBFS and the robot's own voice
// already reaches full scale, so there is no headroom to give away.
#define AUDIO_INPUT_GAIN_DB 0.0f

// High-pass cutoff for the mic. Recordings show most of the noise energy
// below 150 Hz while speech sits at 300-3400 Hz.
#define AUDIO_INPUT_HPF_HZ 150.0f

// Historical reference delay, in output-rate samples. Positive values read
// older speaker samples and DELAY the reference waveform; they do not advance
// it. 120 is an uncalibrated initial guess; compare 120 and 0 on the actual
// mic/ref path before promoting either value.
#if defined(CONFIG_NB3_AEC_DELAY_SAMPLES)
#define AUDIO_AEC_REFERENCE_DELAY CONFIG_NB3_AEC_DELAY_SAMPLES
#else
#define AUDIO_AEC_REFERENCE_DELAY 120
#endif

// I2S slot the ICS-43434 drives, set by its SEL pin (GND = left, VDD = right).
#define AUDIO_I2S_MIC_SLOT I2S_STD_SLOT_LEFT

#define AUDIO_I2S_GPIO_DIN  GPIO_NUM_39  // ICS-43434 DOUT
#define AUDIO_I2S_GPIO_BCLK GPIO_NUM_40
#define AUDIO_I2S_GPIO_WS   GPIO_NUM_41
#define AUDIO_I2S_GPIO_DOUT GPIO_NUM_42  // MAX98357 DIN

#define BUILTIN_LED_GPIO  GPIO_NUM_38    // onboard WS2812
#define BOOT_BUTTON_GPIO  GPIO_NUM_0
// Hold needed to enter Wi-Fi setup while starting; a short pulse is ignored.
#define BOOT_BUTTON_SETUP_HOLD_MS 3000

// Copper-tape body pad on GPIO2 = touch channel 2.
#define BODY_TOUCH_CHANNEL 2

// External WS2812 body LEDs. The brightness cap keeps them from glaring next
// to the face; the data line is driven at 3.3 V without a level shifter.
#define MOOD_LED_GPIO           GPIO_NUM_21
#define MOOD_LED_COUNT          4  // two per side, one chain
// Chain order, checked on the board: the chain starts on the left side of the
// head and ends on the right.
#define MOOD_LED_LEFT_FIRST     0  // indices 0, 1
#define MOOD_LED_RIGHT_FIRST    2  // indices 2, 3
#define MOOD_LED_MAX_BRIGHTNESS 6

// External microSD on SDMMC, 1-bit bus, internal pull-ups (the module may
// add its own). Holds the memory and the personality file.
#define SD_CLK_PIN GPIO_NUM_15
#define SD_CMD_PIN GPIO_NUM_16
#define SD_D0_PIN  GPIO_NUM_6

// Two Feetech SCS0009 (pan, tilt) on one half-duplex bus through an
// FE-TTLinker, on its own power rail. Ids carried over from NB2.
#define SERVO_UART_PORT UART_NUM_1
#define SERVO_UART_TX   GPIO_NUM_17
#define SERVO_UART_RX   GPIO_NUM_18
#define SERVO_UART_BAUD 1000000
#define SERVO_ID_PAN    1
#define SERVO_ID_TILT   2
// Straight ahead and which way each servo turns for the robot's left and
// up. Provisional until the head is mounted and calibrated.
#define SERVO_PAN_CENTER  512
#define SERVO_TILT_CENTER 512
#define SERVO_PAN_SIGN    1
#define SERVO_TILT_SIGN   1
// Safe range, in degrees from straight ahead, 5 degrees short of the joint
// stops in the CAD (pan +-90, tilt 70 up and 15 down) so a servo never drives
// into a stop. Converted with the conservative 0.3125 deg/count, a real
// 0.293 lands a little shorter still: pan 240..784, tilt 480..720.
#define SERVO_PAN_LIMIT_DEG     85.0f
#define SERVO_TILT_UP_LIMIT_DEG 65.0f
#define SERVO_TILT_DOWN_LIMIT_DEG 10.0f

// JD9853 2.01" 240x296 on SPI2. CS/MOSI/CLK are the SPI2 IOMUX pins, so the
// clock can go past the 40 MHz limit of the GPIO matrix. 80 MHz is clean on
// the bench wiring and saves CPU per frame; drop to 60 MHz if the pan-tilt
// cable shows wrong pixels at the extremes.
#define DISPLAY_SPI_HOST    SPI2_HOST
#define DISPLAY_CS_PIN      GPIO_NUM_10
#define DISPLAY_MOSI_PIN    GPIO_NUM_11
#define DISPLAY_CLK_PIN     GPIO_NUM_12
#define DISPLAY_DC_PIN      GPIO_NUM_14
#define DISPLAY_RST_PIN     GPIO_NUM_13
#define DISPLAY_PCLK_HZ     (80 * 1000 * 1000)
#define DISPLAY_SPI_MODE    0
#define DISPLAY_BACKLIGHT_PIN           GPIO_NUM_9
#define DISPLAY_BACKLIGHT_OUTPUT_INVERT false

// Landscape: the panel is 240x296 native, rotated by swap + mirror.
#define DISPLAY_WIDTH        296
#define DISPLAY_HEIGHT       240
// The glass has rounded corners over the 296x240 pixels: marks placed near a
// corner are pushed in until this curve, less the margin, no longer cuts them.
#define DISPLAY_CORNER_RADIUS 40.0f
#define DISPLAY_SAFE_MARGIN   4.0f
#define DISPLAY_SWAP_XY      true
#define DISPLAY_MIRROR_X     true
#define DISPLAY_MIRROR_Y     false
#define DISPLAY_INVERT_COLOR false
#define DISPLAY_RGB_ORDER    LCD_RGB_ELEMENT_ORDER_RGB
// The controller RAM is 240x320; with this rotation the 296 visible lines
// start at the first one, so there is no window shift.
#define DISPLAY_GAP_X        0
#define DISPLAY_GAP_Y        0
#define DISPLAY_OFFSET_X     0
#define DISPLAY_OFFSET_Y     0

// BMI270 on the expansion I2C, in the robot's base (away from the servo
// vibration in the head). ADD to GND gives 0x68; CS is tied to 3.3 V so the
// chip never latches into SPI. The module carries its own SDA/SCL pull-ups.
#define IMU_I2C_PORT     I2C_NUM_0
#define IMU_I2C_SDA      GPIO_NUM_4
#define IMU_I2C_SCL      GPIO_NUM_5
#define IMU_I2C_HZ       400000
#define IMU_I2C_ADDR     0x68
#define IMU_INT1_GPIO    GPIO_NUM_1

#endif // _BOARD_CONFIG_H_
