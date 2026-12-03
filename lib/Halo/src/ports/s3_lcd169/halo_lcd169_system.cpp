// Waveshare ESP32-S3-Touch-LCD-1.69: QMI8658C IMU (0x6B), light sleep, buzzer (GPIO42), and audio stubs.
#include <sdkconfig.h>
#if defined(HALO_BOARD_LCD169)
#include "halo_lcd169.h"

#include <driver/gpio.h>
#include <esp_private/esp_clk.h>
#include <esp_sleep.h>
#include <soc/rtc.h>

// ---------- QMI8658C Motion Sensor (0x6B, wake-on-motion polled cleanly over I2C + GPIO38) ----------
static HaloI2c imu;
static bool imu_poll, imu_steps, imu_live;
static uint32_t steps_total, steps_chip, steps_read_ms;
static int imu_mg;
static int64_t imu_live_us;
static volatile uint32_t imu_edges;
#define SETTLE_US 1500000
#define MOTION_POLL_MS 250
static volatile int64_t imu_last_us = -SETTLE_US, imu_burst_us = -SETTLE_US;
static portMUX_TYPE imu_mux = portMUX_INITIALIZER_UNLOCKED;

static void imu_mark() {
  const int64_t t = esp_timer_get_time();
  portENTER_CRITICAL(&imu_mux);
  if (t - imu_last_us >= SETTLE_US) imu_burst_us = t;
  imu_last_us = t, imu_edges++;
  portEXIT_CRITICAL(&imu_mux);
}

void hp_motion_poll() {
  uint8_t st = 0;
  if (!imu_poll || imu_live || imu_steps || !halo_i2c_read(imu, 0x2F, &st, 1) || !(st & 0x04)) return;
  imu_mark();
}

static uint8_t imu_reg(uint8_t r) {
  uint8_t v = 0;
  halo_i2c_read(imu, r, &v, 1);
  return v;
}

static bool imu_wait(uint8_t r, uint8_t mask, uint8_t want, int tries = 100, int step_ms = 5) {
  for (int i = 0; i < tries; i++) {
    if ((imu_reg(r) & mask) == want) return true;
    delay(step_ms);
  }
  return false;
}

static bool imu_cmd(uint8_t cmd, int tries, int step_ms) {
  halo_i2c_write(imu, 0x0A, cmd);
  const bool done = imu_wait(0x2D, 0x80, 0x80, tries, step_ms);
  halo_i2c_write(imu, 0x0A, 0x00);
  imu_wait(0x2D, 0x80, 0x00, tries, step_ms);
  return done;
}

static bool imu_cal(const uint8_t (&cal)[8], uint8_t cmd, int tries, int step_ms) {
  for (int i = 0; i < 8; i++) halo_i2c_write(imu, 0x0B + i, cal[i]);
  return imu_cmd(cmd, tries, step_ms);
}

static bool imu_wom(int mg, int tries, int step_ms) {
  halo_i2c_write(imu, 0x02, 0x40);
  halo_i2c_write(imu, 0x08, 0x00);
  halo_i2c_write(imu, 0x06, 0x00);
  halo_i2c_write(imu, 0x03, 0x2C);
  halo_i2c_write(imu, 0x0B, (uint8_t)mg);
  halo_i2c_write(imu, 0x0C, 0xC0 | 0x20);  // INT2 starting high, skip 32 samples
  const bool done = imu_cmd(0x08, tries, step_ms);
  halo_i2c_write(imu, 0x08, 0x01);
  halo_i2c_write(imu, 0x02, 0x50);         // INT2 output enabled
  return done;
}

static bool imu_activity(int, int tries, int step_ms) {
  halo_i2c_write(imu, 0x02, 0x40);
  halo_i2c_write(imu, 0x08, 0x00);
  halo_i2c_write(imu, 0x09, 0x80);
  halo_i2c_write(imu, 0x0B, 0x00);
  bool done = imu_cmd(0x08, tries, step_ms);
  halo_i2c_write(imu, 0x06, 0x00);
  halo_i2c_write(imu, 0x03, 0x27);
  const uint8_t ped1[8] = {62, 0, 0xCC, 0x00, 0x66, 0x00, 0x02, 0x01};
  const uint8_t ped2[8] = {250, 0, 25, 10, 0, 1, 0x02, 0x02};
  done &= imu_cal(ped1, 0x0D, tries, step_ms) && imu_cal(ped2, 0x0D, tries, step_ms);
  halo_i2c_write(imu, 0x08, 0x01);
  halo_i2c_write(imu, 0x09, 0x90);
  steps_chip = 0, steps_read_ms = millis();
  return done;
}

static void steps_poll() {
  uint8_t b[3];
  if (!halo_i2c_read(imu, 0x5A, b, 3)) return;
  const uint32_t c = b[0] | b[1] << 8 | (uint32_t)b[2] << 16;
  steps_total += c >= steps_chip ? c - steps_chip : c;
  steps_chip = c, steps_read_ms = millis();
}

bool halo_steps_begin() {
  if (imu_steps) return true;
  if (!imu_mg) return LOG("steps: halo_motion_begin first\n"), false;
  imu_steps = true;
  if (imu_live) return true;
  const bool done = imu_activity(imu_mg, 100, 5);
  imu_last_us = esp_timer_get_time();
  LOG("steps: QMI8658 pedometer%s\n", done ? "" : " (not confirmed)");
  return done;
}

uint32_t halo_steps() {
  if (imu_steps && imu && !imu_live && millis() - steps_read_ms >= 500) steps_poll();
  return steps_total;
}

bool halo_motion_begin(int mg) {
  if (imu_live) halo_imu_end();
  if (!imu) imu = halo_i2c(0x6B);
  const uint8_t who = imu ? imu_reg(0x00) : 0;
  if (who != 0x05) return LOG("motion: QMI8658 not found (0x%02x)\n", who), false;
  halo_i2c_write(imu, 0x60, 0xB0);
  if (!imu_wait(0x4D, 0xFF, 0x80)) return LOG("motion: QMI8658 reset failed\n"), false;
  imu_mg = constrain(mg, 1, 255);
  const bool done = imu_steps ? imu_activity(imu_mg, 100, 5) : imu_wom(imu_mg, 100, 5);
  imu_reg(0x2F);
  imu_poll = true;
  LOG("motion: QMI8658 wake-on-motion %d mg%s\n", mg, done ? "" : " (not confirmed)");
  return done;
}

uint32_t halo_motion_count() {
  return imu_edges;
}

bool halo_imu_begin() {
  if (imu_live) return true;
  if (!imu) imu = halo_i2c(0x6B);
  const uint8_t who = imu ? imu_reg(0x00) : 0;
  if (who != 0x05) return false;
  if (imu_steps) steps_poll();
  halo_i2c_write(imu, 0x08, 0x00);
  halo_i2c_write(imu, 0x02, 0x40);
  halo_i2c_write(imu, 0x09, 0x00);
  halo_i2c_write(imu, 0x0B, 0x00);
  imu_cmd(0x08, 20, 1);
  halo_i2c_write(imu, 0x03, 0x25);
  halo_i2c_write(imu, 0x04, 0x55);
  halo_i2c_write(imu, 0x06, 0x70);
  halo_i2c_write(imu, 0x08, 0x03);
  imu_live = true, imu_live_us = esp_timer_get_time();
  return true;
}

bool halo_imu_read(HaloImu &out) {
  if (!imu_live || esp_timer_get_time() - imu_live_us < 170000) return false;
  uint8_t b[14];
  if (!halo_i2c_read(imu, 0x33, b, sizeof(b))) return false;
  out.temp = (int8_t)b[1] + b[0] * (1.0f / 256);
  int16_t v[6];
  for (int i = 0; i < 6; i++) v[i] = (int16_t)(b[2 + 2 * i] | b[3 + 2 * i] << 8);
  out.ax = v[0] * (1.0f / 4096), out.ay = v[1] * (1.0f / 4096), out.az = v[2] * (1.0f / 4096);
  out.gx = v[3] * (1.0f / 64), out.gy = v[4] * (1.0f / 64), out.gz = v[5] * (1.0f / 64);
  return true;
}

void halo_imu_end() {
  if (!imu_live) return;
  imu_live = false;
  if (!imu_mg) {
    halo_i2c_write(imu, 0x08, 0x00);
    return;
  }
  if (imu_steps) imu_activity(imu_mg, 20, 1);
  else imu_wom(imu_mg, 20, 1);
  imu_last_us = esp_timer_get_time();
}

// ---------- Sleep ----------
static volatile bool req, wake_req;
static volatile uint32_t req_ms;
static volatile int holds;
static volatile bool on_usb_ok;
static bool asleep, boot_armed, touch_armed, told_usb;
static uint32_t sleep_ms;
static int64_t asleep_at_us;
static uint8_t woke;
static bool clock_ready;
static uint32_t cal_at_ms;

void halo_sleep(uint32_t ms) { req_ms = ms, req = true; }
uint8_t halo_woke() { return woke; }
void halo_wake() { wake_req = true; }
bool halo_asleep() { return asleep; }
void halo_sleep_on_usb(bool on) { on_usb_ok = on; }
void halo_stay_awake(bool hold) { __atomic_add_fetch(&holds, hold ? 1 : -1, __ATOMIC_RELAXED); }

static bool finger_down() {
  HaloTouchSample s;
  return halo_touch_samples(&s, 1) > 0;
}

static bool motion_new() {
  return imu_poll && !imu_steps && !imu_live && imu_burst_us > asleep_at_us;
}

static void clock_prepare() {
  if (!clock_ready) {
    rtc_clk_8m_enable(true, true);
    rtc_clk_slow_src_set(SOC_RTC_SLOW_CLK_SRC_RC_FAST_D256);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RC_FAST, ESP_PD_OPTION_ON);
    clock_ready = true, cal_at_ms = 0;
  }
  if (!cal_at_ms || millis() - cal_at_ms > 300000) {
    esp_clk_slowclk_cal_set(rtc_clk_cal(RTC_CAL_RTC_MUX, 1024));
    cal_at_ms = millis() | 1;
  }
}

static uint8_t sleep_now(uint32_t ms, bool poll_motion) {
  if (poll_motion && (!ms || ms > MOTION_POLL_MS)) ms = MOTION_POLL_MS;
  clock_prepare();
  ht_bus_lock();
  const gpio_num_t tp = (gpio_num_t)HALO_PIN_TP_INT, boot = (gpio_num_t)HALO_PIN_BOOT;
  gpio_intr_disable(tp);
  gpio_wakeup_enable(tp, GPIO_INTR_LOW_LEVEL);
  gpio_wakeup_enable(boot, GPIO_INTR_LOW_LEVEL);
  esp_sleep_enable_gpio_wakeup();
  if (ms) esp_sleep_enable_timer_wakeup(ms * 1000ull);
  esp_light_sleep_start();
  const int lb = gpio_get_level(boot);
  const esp_sleep_wakeup_cause_t c = esp_sleep_get_wakeup_cause();
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  gpio_wakeup_disable(tp), gpio_set_intr_type(tp, GPIO_INTR_NEGEDGE), gpio_intr_enable(tp);
  gpio_wakeup_disable(boot);
  ht_bus_unlock();
  uint8_t w = c == ESP_SLEEP_WAKEUP_TIMER ? HALO_WAKE_TIMER : !lb ? HALO_WAKE_BOOT : HALO_WAKE_TOUCH;
  if (w == HALO_WAKE_TIMER && poll_motion) {
    const uint32_t e1 = imu_edges;
    hp_motion_poll();
    if (imu_edges == e1) return 0;
    w = HALO_WAKE_MOTION;
  }
  if (w != HALO_WAKE_TIMER) ht_kick();
  if (w == HALO_WAKE_MOTION) {
    vTaskDelay(pdMS_TO_TICKS(4));
    if (finger_down()) w = HALO_WAKE_TOUCH;
  }
  return w;
}

static uint8_t sleep_real() {
  static int64_t deaf_until;
  for (;;) {
    const int64_t now = esp_timer_get_time(), gone_ms = (now - asleep_at_us) / 1000;
    if (sleep_ms && gone_ms >= sleep_ms) return HALO_WAKE_TIMER;
    uint32_t ms = sleep_ms ? (uint32_t)(sleep_ms - gone_ms) : 0;
    const bool deaf = now < deaf_until;
    if (deaf) {
      const uint32_t d = (uint32_t)((deaf_until - now) / 1000) + 1;
      ms = ms ? min(ms, d) : d;
    }
    const uint8_t w = sleep_now(ms, imu_poll && !imu_steps && !imu_live && !deaf);
    if (!w) continue;
    if (w == HALO_WAKE_TIMER && !(sleep_ms && (esp_timer_get_time() - asleep_at_us) / 1000 >= sleep_ms)) continue;
    if (w == HALO_WAKE_MOTION && !motion_new()) {
      deaf_until = esp_timer_get_time() + 300000;
      continue;
    }
    return w;
  }
}

void hp_frame_end() {
  woke = 0;
  if (wake_req) wake_req = req = asleep = false;
  if (req) {
    req = false;
    if (!asleep) asleep_at_us = esp_timer_get_time(), boot_armed = touch_armed = false;
    sleep_ms = req_ms, asleep = true;
  }
  if (!asleep) return;
  const int64_t gone_ms = (esp_timer_get_time() - asleep_at_us) / 1000;
  const bool boot_up = gpio_get_level((gpio_num_t)HALO_PIN_BOOT), finger = finger_down();
  if (boot_up) boot_armed = true;
  if (!finger) touch_armed = true;
  uint8_t w = 0;
  if (sleep_ms && gone_ms >= sleep_ms) w = HALO_WAKE_TIMER;
  else if (boot_armed && !boot_up) w = HALO_WAKE_BOOT;
  else if (touch_armed && finger) w = HALO_WAKE_TOUCH;
  else if (motion_new()) w = HALO_WAKE_MOTION;
  if (!w) {
    const HaloBattery b = halo_battery();
    const bool usb = !b.ok || b.usb;
    if (!holds && (!usb || on_usb_ok) && boot_up && !finger) w = sleep_real();
    else if (usb && !on_usb_ok && !told_usb) {
      told_usb = true;
      LOG("sleep: on USB power — staying up (halo_sleep_on_usb to force sleep)\n");
    }
  }
  if (!w) return;
  asleep = false, woke = w;
  if (w == HALO_WAKE_TOUCH) hu_swallow_touch();
  if (w == HALO_WAKE_BOOT) hf_swallow_boot();
}

// ---------- Buzzer (GPIO42) + Audio stubs (HALO_NO_SPEAKER) ----------
static int volume = 60;
static esp_timer_handle_t buzz_off_tmr;

void halo_buzz(uint16_t freq, uint16_t ms) {
  if (!freq || !ms) return;
  const int hz = constrain((int)freq, 200, 8000), dur = constrain((int)ms, 10, 2000);
  ledcWriteTone(HALO_PIN_BUZZ, hz);
  if (buzz_off_tmr) esp_timer_stop(buzz_off_tmr), esp_timer_start_once(buzz_off_tmr, (uint64_t)dur * 1000ull);
}

void hl_buzz_begin() {
  ledcAttach(HALO_PIN_BUZZ, 2000, 10);
  ledcWrite(HALO_PIN_BUZZ, 0);
  const esp_timer_create_args_t ba = {[](void *) { ledcWrite(HALO_PIN_BUZZ, 0); }, nullptr, ESP_TIMER_TASK, "buzz_off", false};
  esp_timer_create(&ba, &buzz_off_tmr);
  halo_command("buzz", [](const char *a) {
    int hz = 2400, ms = 80;
    sscanf(a, "%d %d", &hz, &ms);
    halo_buzz((uint16_t)constrain(hz, 200, 8000), (uint16_t)constrain(ms, 10, 2000));
  });
}

bool halo_audio_begin(HaloAudioFill, int) { return false; }
void halo_audio_volume(int v) { volume = constrain(v, 0, 100); }
int halo_audio_get_volume() { return volume; }
int halo_mic_begin(int) { return 0; }
int halo_mic_read(int16_t *, int) { return 0; }
float halo_mic_db() { return -90; }
void halo_mic_db2(float &mic1, float &mic2) { mic1 = mic2 = -90; }
void halo_mic_end() {}

#endif  // HALO_BOARD_LCD169
