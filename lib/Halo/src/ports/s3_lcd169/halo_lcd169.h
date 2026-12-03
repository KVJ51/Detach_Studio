// Waveshare ESP32-S3-Touch-LCD-1.69 pinout and port-internal declarations.
// Other boards never see this file.
#pragma once

#include "halo_internal.h"
#include "../esp32_common/halo_esp32.h"

// Display: ST7789V2 over 4-wire SPI (MISO unused), 240x280 active area inside 240x320 GRAM
#define HALO_PIN_LCD_DC 4
#define HALO_PIN_LCD_CS 5
#define HALO_PIN_LCD_CLK 6
#define HALO_PIN_LCD_DIN 7
#define HALO_PIN_LCD_RST 8
#define HALO_PIN_LCD_BL 15
#define HALO_PANEL_Y 20

#ifndef HALO_LCD169_SPI_HZ
#define HALO_LCD169_SPI_HZ 40000000
#endif

// Shared I2C bus: Touch (CST816T 0x15), IMU (QMI8658C 0x6B), RTC (PCF85063ATL 0x51)
#define HALO_PIN_SCL 10
#define HALO_PIN_SDA 11

// Touch: CST816T
#define HALO_PIN_TP_RST 13
#define HALO_PIN_TP_INT 14
#define HALO_TOUCH_ADDR 0x15

// IMU & RTC interrupts
#define HALO_PIN_IMU_INT 38
#define HALO_PIN_RTC_INT 39
#define HALO_RTC_PCF85063 1

// Power, buttons, battery ADC, buzzer
#define HALO_PIN_BOOT 0
#define HALO_PIN_BAT_ADC 1    // R3=200K, R7=100K divider -> VBAT = VADC * 3
#define HALO_PIN_SYS_OUT 40   // PWR / Key2: pulled up, low when pressed
#define HALO_PIN_SYS_EN 41    // High holds battery power latched
#define HALO_PIN_BUZZ 42      // Onboard buzzer (PWM / tone)

// ---------- Display (halo_lcd169_display.cpp) ----------
bool hd_begin(uint32_t hz, int buffers, uint8_t brightness);
uint16_t *hd_buffer();
void hd_buffer2(uint16_t **a, uint16_t **b);
void hd_send(int x0, int y, int w, int rows);
void hd_wait_idle();
bool hd_wait_te(uint32_t count, uint32_t timeout_ms);
void hd_te_snapshot(uint32_t *count, uint32_t *rise);
uint32_t hd_te_count();
uint32_t hd_te_period();
uint32_t hd_te_rise();
uint32_t hd_te_blank();
void hd_set_brightness(uint8_t level);
void hd_set_power(bool on);
int hd_buffers();
void hd_state(int *fly, int *queued, int *free_bufs);
void hd_regs(char *out, int n);

// ---------- Touch & I2C (halo_lcd169_touch.cpp) ----------
struct i2c_master_dev_t;
bool ht_begin();
void ht_kick();
void ht_bus_lock();
void ht_bus_unlock();
i2c_master_dev_t *ht_i2c_device(uint8_t addr);

// ---------- Sleep, IMU & Buzzer (halo_lcd169_system.cpp) ----------
void hp_frame_end();
void hp_motion_poll();
void hf_swallow_boot();
void hl_buzz_begin();

// ---------- RTC PCF85063 (halo_lcd169_rtc.cpp) ----------
void hr_begin();
void hr_tick();
