// Waveshare ESP32-S3-Touch-LCD-1.69: ESP32-S3R8 (8 MB PSRAM, 16 MB Flash), 240 x 280 ST7789V2 (4-wire SPI),
// CST816T capacitive touch, QMI8658C 6-axis IMU, PCF85063ATL RTC, GPIO42 buzzer.
#pragma once

#define HALO_W 240
#define HALO_H 280
#define HALO_ROWS 16                                // rows in a band (7.68 KB per band at 240 px)
#define HALO_BANDS ((HALO_H + HALO_ROWS - 1) / HALO_ROWS)
#define HALO_HOT IRAM_ATTR __attribute__((noinline))  // hot drawing code — in internal memory
#define HALO_PX(c) __builtin_bswap16(c)             // ST7789V2 takes RGB565 big-endian over SPI
#define HALO_CPU_MHZ 240
#define HALO_TLS __thread
#define HALO_COMPACT 1     // small rectangular screen: compact layouts scaled from HALO_W and HALO_H
#define HALO_NO_SPEAKER 1  // no I2S audio codec (onboard buzzer is PWM on GPIO42)
#define HALO_BUZZER 1      // onboard passive piezo buzzer on GPIO42 (ledcWriteTone)
