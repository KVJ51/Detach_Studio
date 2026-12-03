// Waveshare ESP32-S3-Touch-LCD-1.69 touch, I2C bus, PWR button (SYS_OUT GPIO40), and battery ADC (GPIO1).
// Touch: Hynitron CST816T on I2C (0x15, SCL=10, SDA=11, RST=13, INT=14).
#include <sdkconfig.h>
#if defined(HALO_BOARD_LCD169)
#include "halo_lcd169.h"

#include <driver/gpio.h>
#include <driver/i2c_master.h>
#include <driver/usb_serial_jtag.h>

static i2c_master_bus_handle_t bus;
static i2c_master_dev_handle_t dev;
static SemaphoreHandle_t bus_mx;
static TaskHandle_t task;
static DRAM_ATTR volatile uint32_t irq_us;

void ht_bus_lock() {
  if (bus_mx) xSemaphoreTake(bus_mx, portMAX_DELAY);
}
void ht_bus_unlock() {
  if (bus_mx) xSemaphoreGive(bus_mx);
}

// ---------- PWR button (SYS_OUT GPIO40, pulled up, low when pressed) ----------
static volatile uint8_t pwr_ev;
static bool pwr_down, pwr_long_done;
static uint32_t pwr_down_ms;

static void pwr_poll() {
  const bool pressed = gpio_get_level((gpio_num_t)HALO_PIN_SYS_OUT) == 0;
  const uint32_t now = millis();
  if (pressed && !pwr_down) {
    pwr_down = true, pwr_down_ms = now, pwr_long_done = false;
  } else if (pressed && pwr_down && !pwr_long_done && now - pwr_down_ms >= 1200) {
    pwr_long_done = true;
    __atomic_fetch_or(&pwr_ev, HALO_PWR_LONG, __ATOMIC_RELAXED);
    LOG("pwr: long\n");
  } else if (!pressed && pwr_down) {
    pwr_down = false;
    if (!pwr_long_done && now - pwr_down_ms >= 20) {
      __atomic_fetch_or(&pwr_ev, HALO_PWR_CLICK, __ATOMIC_RELAXED);
      LOG("pwr: click\n");
    }
  }
}

uint8_t halo_pwr_event() {
  return __atomic_exchange_n(&pwr_ev, 0, __ATOMIC_RELAXED);
}

// ---------- Battery sampling (GPIO1 / BAT_ADC: R3=200K, R7=100K -> VBAT = VADC * 3) ----------
static uint32_t batt_at;
static HaloBattery batt;
static portMUX_TYPE batt_mux = portMUX_INITIALIZER_UNLOCKED;

static int8_t mv_to_pct(uint16_t mv) {
  static const uint16_t v[11] = {3300, 3550, 3680, 3740, 3790, 3840, 3900, 3970, 4050, 4120, 4180};
  if (mv <= v[0]) return 0;
  if (mv >= v[10]) return 100;
  for (int i = 0; i < 10; i++) {
    if (mv <= v[i + 1]) return (int8_t)(i * 10 + (mv - v[i]) * 10 / (v[i + 1] - v[i]));
  }
  return 100;
}

static void battery_poll() {
  if (batt.ok && millis() - batt_at < 2000) return;
  batt_at = millis();
  uint32_t sum = 0;
  for (int i = 0; i < 4; i++) sum += analogReadMilliVolts(HALO_PIN_BAT_ADC);
  const uint16_t mv = (uint16_t)((sum / 4) * 3);
  const bool usb = usb_serial_jtag_is_connected() || Serial;
  HaloBattery b = {};
  b.ok = true;
  b.present = mv > 2600;
  b.usb = usb;
  b.charging = usb && b.present && mv < 4180;
  b.mv = b.present ? mv : 0;
  b.percent = b.present ? mv_to_pct(mv) : -1;
  b.vbus_mv = usb ? 5000 : 0;
  b.vsys_mv = b.present ? mv : 3300;
  b.temp10 = (int16_t)(temperatureRead() * 10.0f);
  portENTER_CRITICAL(&batt_mux);
  batt = b;
  portEXIT_CRITICAL(&batt_mux);
}

HaloBattery halo_battery() {
  portENTER_CRITICAL(&batt_mux);
  const HaloBattery b = batt;
  portEXIT_CRITICAL(&batt_mux);
  return b;
}

// ---------- Touch history ----------
#define HIST 8
static HaloTouchSample hist[HIST];
static int hist_n, hist_head;
static portMUX_TYPE hist_mux = portMUX_INITIALIZER_UNLOCKED;

int halo_touch_samples(HaloTouchSample *out, int max) {
  portENTER_CRITICAL(&hist_mux);
  const int n = min(max, hist_n);
  for (int i = 0; i < n; i++) out[i] = hist[(hist_head - i + HIST) % HIST];
  portEXIT_CRITICAL(&hist_mux);
  return n;
}

static void IRAM_ATTR tp_isr(void *) {
  irq_us = (uint32_t)esp_timer_get_time();
  if (halo_trace_on) halo_trace_put(TR_TOUCH, irq_us, 0, 0);
  BaseType_t woken = pdFALSE;
  if (task) vTaskNotifyGiveFromISR(task, &woken);
  if (woken) portYIELD_FROM_ISR();
}

static int16_t down_x, down_y, last_x, last_y;
static uint16_t reports;

static void release(const char *why) {
  portENTER_CRITICAL(&hist_mux);
  hist_n = 0;
  portEXIT_CRITICAL(&hist_mux);
  if (reports) LOG("touch up %d,%d: moved %+d,%+d, %u reports (%s)\n", last_x, last_y, last_x - down_x, last_y - down_y,
                   reports, why);
  reports = 0;
}

static void touch_task(void *) {
  uint32_t motion_at = 0;
  for (;;) {
    pwr_poll();
    battery_poll();
    if (millis() - motion_at >= 100) motion_at = millis(), hp_motion_poll();
    const bool pulse = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(hist_n ? 15 : 50)) > 0;
    if (!pulse && !hist_n) continue;
    const uint32_t t = pulse ? irq_us : (uint32_t)esp_timer_get_time();
    static const uint8_t reg = 0x02;
    uint8_t b[5] = {};
    ht_bus_lock();
    const bool ok = i2c_master_transmit_receive(dev, &reg, 1, b, sizeof(b), 20) == ESP_OK;
    ht_bus_unlock();
    if (!ok) {
      if (hist_n) release("i2c");
      continue;
    }
    const int n = b[0] & 0x0F;
    const int ev = b[1] >> 6;
    if (!n || ev == 1) {
      if (hist_n) release(pulse ? "lift" : "lift, read");
      continue;
    }
    const int x = ((b[1] & 0x0F) << 8) | b[2];
    const int y = ((b[3] & 0x0F) << 8) | b[4];
    if (!pulse && hist_n && x == last_x && y == last_y) continue;
    const HaloTouchSample s = {(int16_t)constrain(x, 0, HALO_W - 1), (int16_t)constrain(y, 0, HALO_H - 1), t};
    portENTER_CRITICAL(&hist_mux);
    hist_head = (hist_head + 1) % HIST;
    hist[hist_head] = s;
    if (hist_n < HIST) hist_n++;
    portEXIT_CRITICAL(&hist_mux);
    trace_mark(TR_TOUCH_READ, s.x, s.y);
    if (!reports++) down_x = s.x, down_y = s.y, LOG("touch down %d,%d\n", s.x, s.y);
    last_x = s.x, last_y = s.y;
  }
}

void ht_kick() {
  if (task) xTaskNotifyGive(task);
}

i2c_master_dev_t *ht_i2c_device(uint8_t addr) {
  if (!bus) return nullptr;
  ht_bus_lock();
  const bool ok = i2c_master_probe(bus, addr, 50) == ESP_OK;
  i2c_master_dev_handle_t h = nullptr;
  if (ok) {
    i2c_device_config_t dc = {};
    dc.dev_addr_length = I2C_ADDR_BIT_LEN_7, dc.device_address = addr, dc.scl_speed_hz = 400000;
    if (i2c_master_bus_add_device(bus, &dc, &h) != ESP_OK) h = nullptr;
  }
  ht_bus_unlock();
  return h;
}

HaloI2c halo_i2c(uint8_t addr) {
  return ht_i2c_device(addr);
}

bool halo_i2c_write(HaloI2c d, uint8_t reg, uint8_t val) {
  if (!d) return false;
  const uint8_t w[2] = {reg, val};
  ht_bus_lock();
  const bool ok = i2c_master_transmit(d, w, 2, 20) == ESP_OK;
  ht_bus_unlock();
  return ok;
}

bool halo_i2c_read(HaloI2c d, uint8_t reg, uint8_t *buf, int n) {
  if (!d) return false;
  ht_bus_lock();
  const bool ok = i2c_master_transmit_receive(d, &reg, 1, buf, n, 20) == ESP_OK;
  ht_bus_unlock();
  return ok;
}

bool ht_begin() {
  bus_mx = xSemaphoreCreateMutex();
  i2c_master_bus_config_t bc = {};
  bc.i2c_port = I2C_NUM_0;
  bc.sda_io_num = (gpio_num_t)HALO_PIN_SDA;
  bc.scl_io_num = (gpio_num_t)HALO_PIN_SCL;
  bc.clk_source = I2C_CLK_SRC_DEFAULT;
  bc.glitch_ignore_cnt = 7;
  bc.flags.enable_internal_pullup = 1;
  if (i2c_new_master_bus(&bc, &bus) != ESP_OK) {
    LOG("touch: I2C bus init failed\n");
    return false;
  }

  // Always attach CST816T device handle (chip may be in standby until first touch)
  i2c_device_config_t dc = {};
  dc.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  dc.device_address = HALO_TOUCH_ADDR;
  dc.scl_speed_hz = 400000;
  if (i2c_master_bus_add_device(bus, &dc, &dev) != ESP_OK) return false;

  gpio_set_direction((gpio_num_t)HALO_PIN_TP_RST, GPIO_MODE_OUTPUT);
  gpio_set_level((gpio_num_t)HALO_PIN_TP_RST, 0);
  delay(10);
  gpio_set_level((gpio_num_t)HALO_PIN_TP_RST, 1);
  delay(50);

  const bool found = i2c_master_probe(bus, HALO_TOUCH_ADDR, 50) == ESP_OK;
  uint8_t tp_id = 0, tp_mode = 0;
  if (found) {
    const uint8_t r_id = 0xA7, r_mode = 0xFA, w_mode[2] = {0xFA, 0x70};
    i2c_master_transmit_receive(dev, &r_id, 1, &tp_id, 1, 20);
    i2c_master_transmit(dev, w_mode, 2, 20);
    i2c_master_transmit_receive(dev, &r_mode, 1, &tp_mode, 1, 20);
  }

  // PWR button (SYS_OUT) & battery ADC
  gpio_config_t pwr_io = {};
  pwr_io.pin_bit_mask = 1ull << HALO_PIN_SYS_OUT;
  pwr_io.mode = GPIO_MODE_INPUT;
  pwr_io.pull_up_en = GPIO_PULLUP_ENABLE;
  gpio_config(&pwr_io);
  analogReadResolution(12);
  analogSetPinAttenuation(HALO_PIN_BAT_ADC, ADC_11db);
  battery_poll();

  halo_command("battery", [](const char *) {
    const HaloBattery b = halo_battery();
    LOG("battery: %s, %d%%, %u mV, usb %s\n", b.present ? "present" : "none", b.percent, b.mv, b.usb ? "yes" : "no");
  });
  halo_command("pwr", [](const char *a) {
    __atomic_fetch_or(&pwr_ev, strstr(a, "long") ? HALO_PWR_LONG : HALO_PWR_CLICK, __ATOMIC_RELAXED);
  });

  xTaskCreatePinnedToCore(touch_task, "halo_touch", 3072, nullptr, 12, &task, 0);
  gpio_config_t io = {};
  io.pin_bit_mask = 1ull << HALO_PIN_TP_INT;
  io.mode = GPIO_MODE_INPUT;
  io.pull_up_en = GPIO_PULLUP_ENABLE;
  io.intr_type = GPIO_INTR_NEGEDGE;
  gpio_config(&io);
  gpio_install_isr_service(ESP_INTR_FLAG_IRAM);
  gpio_isr_handler_add((gpio_num_t)HALO_PIN_TP_INT, tp_isr, nullptr);

  LOG("touch: CST816T %s (id 0x%02X, mode 0x%02X), PWR GPIO%d, BAT_ADC GPIO%d\n",
      found ? "ok" : "standby", tp_id, tp_mode, HALO_PIN_SYS_OUT, HALO_PIN_BAT_ADC);
  return true;
}

#endif  // HALO_BOARD_LCD169
