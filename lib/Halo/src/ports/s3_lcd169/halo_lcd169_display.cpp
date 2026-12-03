// Waveshare ESP32-S3-Touch-LCD-1.69 display driver: ST7789V2 (240x280) over 4-wire SPI2 DMA.
// Uses esp_lcd_panel_io_spi so dirty 16-row bands stream asynchronously via DMA from internal SRAM.
// The ST7789V2 TE pin is not wired to the ESP32-S3 on this board, so a 60 Hz esp_timer paces frames.
#include <sdkconfig.h>
#if defined(HALO_BOARD_LCD169)
#include "halo_lcd169.h"

#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <esp_lcd_panel_io.h>

#define MAX_PX (HALO_ROWS * HALO_W)
#define MAX_BUFS 4

// MADCTL: MY 0x80, MX 0x40, MV 0x20, BGR 0x08
#ifndef HALO_LCD169_MADCTL
#define HALO_LCD169_MADCTL 0x00
#endif

static esp_lcd_panel_io_handle_t io;
static uint16_t *bufs[MAX_BUFS];
static int nbufs, next_buf;
static SemaphoreHandle_t free_sem;
static int last_x = -1, last_w, last_y;
static volatile int madctl_req = -1, invert_req = -1, yoff_req = -1;
static uint8_t madctl = HALO_LCD169_MADCTL;
static int y_off = HALO_PANEL_Y;

static bool IRAM_ATTR on_sent(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *) {
  BaseType_t woken = pdFALSE;
  xSemaphoreGiveFromISR(free_sem, &woken);
  return woken == pdTRUE;
}

static void take_free() {
  xSemaphoreTake(free_sem, portMAX_DELAY);
}

uint16_t *hd_buffer() {
  if (uxSemaphoreGetCount(free_sem) == 0) {
    const uint32_t t0 = trace_now();
    take_free();
    trace_span(TR_BLIT_WAIT, t0);
  } else {
    xSemaphoreTake(free_sem, 0);
  }
  return bufs[next_buf];
}

void hd_buffer2(uint16_t **a, uint16_t **b) {
  *a = hd_buffer();
  const uint32_t t0 = trace_now();
  take_free();
  if (trace_now() - t0 >= 5) trace_span(TR_BLIT_WAIT, t0);
  *b = bufs[(next_buf + 1) % nbufs];
}

void hd_send(int x0, int y, int w, int rows) {
  const bool cont = x0 == last_x && w == last_w && y == last_y;
  last_x = x0, last_w = w, last_y = y + rows;
  if (!cont) {
    const int x1 = x0 + w - 1;
    const int py0 = y + y_off;
    const int py1 = HALO_H - 1 + y_off;
    const uint8_t ca[4] = {(uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1};
    const uint8_t pa[4] = {(uint8_t)(py0 >> 8), (uint8_t)py0, (uint8_t)(py1 >> 8), (uint8_t)py1};
    esp_lcd_panel_io_tx_param(io, 0x2A, ca, 4);
    esp_lcd_panel_io_tx_param(io, 0x2B, pa, 4);
  }
  esp_lcd_panel_io_tx_color(io, cont ? 0x3C : 0x2C, bufs[next_buf], w * rows * 2);
  next_buf = (next_buf + 1) % nbufs;
}

void hd_wait_idle() {
  for (int i = 0; i < nbufs; i++) take_free();
  for (int i = 0; i < nbufs; i++) xSemaphoreGive(free_sem);
  last_x = -1;
  if (madctl_req >= 0) {
    madctl = madctl_req, madctl_req = -1;
    esp_lcd_panel_io_tx_param(io, 0x36, &madctl, 1);
  }
  if (invert_req >= 0) esp_lcd_panel_io_tx_param(io, invert_req ? 0x21 : 0x20, nullptr, 0), invert_req = -1;
  if (yoff_req >= 0) y_off = yoff_req, yoff_req = -1;
}

static uint8_t bl_level = 180;
void hd_set_brightness(uint8_t level) {
  bl_level = level;
  ledcWrite(HALO_PIN_LCD_BL, level ? max(1, (int)level * level * 1023 / 65025) : 0);
}

void hd_set_power(bool on) {
  if (io) esp_lcd_panel_io_tx_param(io, on ? 0x29 : 0x28, nullptr, 0);
  ledcWrite(HALO_PIN_LCD_BL, on ? max(1, (int)bl_level * bl_level * 1023 / 65025) : 0);
}

int hd_buffers() {
  return nbufs;
}

void hd_state(int *f, int *queued, int *free_bufs) {
  const int fr = free_sem ? (int)uxSemaphoreGetCount(free_sem) : -1;
  *f = fr >= 0 && fr < nbufs ? 0 : -1, *queued = fr >= 0 ? nbufs - fr : 0, *free_bufs = fr;
}

// ---------- Synthetic 60 Hz TE (panel TE line is not wired to the ESP32-S3) ----------
static DRAM_ATTR volatile uint32_t te_rise, te_period, te_count;
static DRAM_ATTR volatile TaskHandle_t te_waiter;
static portMUX_TYPE te_mux = portMUX_INITIALIZER_UNLOCKED;
static esp_timer_handle_t te_timer;

static void te_stand_in(void *) {
  const uint32_t now = (uint32_t)esp_timer_get_time();
  portENTER_CRITICAL(&te_mux);
  if (te_rise && now - te_rise < 25000) te_period = now - te_rise;
  te_rise = now;
  te_count = te_count + 1;
  portEXIT_CRITICAL(&te_mux);
  TaskHandle_t w = te_waiter;
  if (w) xTaskNotifyGive(w);
}

bool hd_wait_te(uint32_t count, uint32_t timeout_ms) {
  te_waiter = xTaskGetCurrentTaskHandle();
  ulTaskNotifyTake(pdTRUE, 0);
  bool ok = true;
  while (ok && (int32_t)(te_count - count) < 0) ok = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(timeout_ms)) > 0;
  te_waiter = nullptr;
  return ok;
}

void hd_te_snapshot(uint32_t *count, uint32_t *rise) {
  portENTER_CRITICAL(&te_mux);
  *count = te_count, *rise = te_rise;
  portEXIT_CRITICAL(&te_mux);
}

uint32_t hd_te_count() {
  return te_count;
}
uint32_t hd_te_period() {
  return (uint32_t)esp_timer_get_time() - te_rise < 100000 ? te_period : 0;
}
uint32_t hd_te_rise() {
  return te_rise;
}
uint32_t hd_te_blank() {
  return 500;
}

void hd_regs(char *out, int n) {
  snprintf(out, n, "spi %d MHz, madctl %02x, yoff %d, TE timer", HALO_LCD169_SPI_HZ / 1000000, madctl, y_off);
}

// ---------- Start ----------
static void cmd(uint8_t c, std::initializer_list<uint8_t> data = {}) {
  esp_lcd_panel_io_tx_param(io, c, data.size() ? data.begin() : nullptr, data.size());
}

bool hd_begin(uint32_t, int buffers, uint8_t brightness) {
  // Latch battery power hold immediately on boot
  gpio_set_direction((gpio_num_t)HALO_PIN_SYS_EN, GPIO_MODE_OUTPUT);
  gpio_set_level((gpio_num_t)HALO_PIN_SYS_EN, 1);

  ledcAttach(HALO_PIN_LCD_BL, 5000, 10);
  ledcWrite(HALO_PIN_LCD_BL, 0);
  bl_level = brightness;

  hc_stage(1);
  spi_bus_config_t buscfg = {};
  buscfg.sclk_io_num = HALO_PIN_LCD_CLK;
  buscfg.mosi_io_num = HALO_PIN_LCD_DIN;
  buscfg.miso_io_num = -1;
  buscfg.quadwp_io_num = -1;
  buscfg.quadhd_io_num = -1;
  buscfg.max_transfer_sz = MAX_PX * 2;
  if (spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO) != ESP_OK) {
    LOG("display: SPI2 bus init failed\n");
    return false;
  }

  esp_lcd_panel_io_spi_config_t iocfg = {};
  iocfg.dc_gpio_num = HALO_PIN_LCD_DC;
  iocfg.cs_gpio_num = HALO_PIN_LCD_CS;
  iocfg.pclk_hz = HALO_LCD169_SPI_HZ;
  iocfg.lcd_cmd_bits = 8;
  iocfg.lcd_param_bits = 8;
  iocfg.spi_mode = 0;
  iocfg.trans_queue_depth = MAX_BUFS + 2;
  iocfg.on_color_trans_done = on_sent;
  if (esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &iocfg, &io) != ESP_OK) {
    LOG("display: SPI panel IO init failed\n");
    return false;
  }

  hc_stage(2);
  gpio_set_direction((gpio_num_t)HALO_PIN_LCD_RST, GPIO_MODE_OUTPUT);
  gpio_set_level((gpio_num_t)HALO_PIN_LCD_RST, 1);
  delay(10);
  gpio_set_level((gpio_num_t)HALO_PIN_LCD_RST, 0);
  delay(20);
  gpio_set_level((gpio_num_t)HALO_PIN_LCD_RST, 1);
  delay(120);

  cmd(0x11);  // Sleep Out
  delay(120);
  cmd(0x36, {madctl});
  cmd(0x3A, {0x05});  // 16-bit RGB565
  cmd(0xB2, {0x0C, 0x0C, 0x00, 0x33, 0x33});
  cmd(0xB7, {0x35});
  cmd(0xBB, {0x35});
  cmd(0xC0, {0x2C});
  cmd(0xC2, {0x01});
  cmd(0xC3, {0x13});
  cmd(0xC4, {0x20});
  cmd(0xC6, {0x0F});
  cmd(0xD0, {0xA4, 0xA1});
  cmd(0xE0, {0xF0, 0x00, 0x04, 0x04, 0x04, 0x05, 0x29, 0x33, 0x3E, 0x38, 0x12, 0x12, 0x28, 0x30});
  cmd(0xE1, {0xF0, 0x07, 0x0A, 0x0D, 0x0B, 0x07, 0x28, 0x33, 0x3E, 0x36, 0x14, 0x14, 0x29, 0x32});
  cmd(0x21);  // IPS panel color inversion on

  hc_stage(3);
  nbufs = constrain(buffers, 2, MAX_BUFS);
  for (int i = 0; i < nbufs; i++) {
    bufs[i] = (uint16_t *)heap_caps_aligned_alloc(64, MAX_PX * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!bufs[i]) {
      LOG("display: no DMA memory\n");
      return false;
    }
    memset(bufs[i], 0, MAX_PX * 2);
  }
  free_sem = xSemaphoreCreateCounting(nbufs, nbufs);
  for (int y = 0; y < HALO_H; y += HALO_ROWS) {
    uint16_t *b = hd_buffer();
    memset(b, 0, MAX_PX * 2);
    hd_send(0, y, HALO_W, min(HALO_ROWS, HALO_H - y));
  }
  hd_wait_idle();
  cmd(0x29);  // Display On — black already
  hd_set_brightness(brightness);

  const esp_timer_create_args_t ta = {te_stand_in, nullptr, ESP_TIMER_TASK, "halo_te", true};
  if (esp_timer_create(&ta, &te_timer) == ESP_OK) esp_timer_start_periodic(te_timer, 16667);

  halo_command("lcd", [](const char *a) {
    unsigned v = 0;
    int yv = 0;
    if (sscanf(a, "madctl %x", &v) == 1) madctl_req = v & 0xFF;
    else if (sscanf(a, "inv %u", &v) == 1) invert_req = v ? 1 : 0;
    else if (sscanf(a, "yoff %d", &yv) == 1) yoff_req = constrain(yv, 0, 80);
    else return (void)Serial.println("lcd madctl HEX | lcd inv 0|1 | lcd yoff N");
    halo_damage_all();
  });
  LOG("display: ST7789V2 ok, %d x %d (yoff %d), spi %d MHz, %d DMA buffers\n", HALO_W, HALO_H, y_off,
      HALO_LCD169_SPI_HZ / 1000000, nbufs);
  return true;
}

#endif  // HALO_BOARD_LCD169
