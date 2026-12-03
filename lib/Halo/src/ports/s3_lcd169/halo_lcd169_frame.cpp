// Halo frame engine for Waveshare ESP32-S3-Touch-LCD-1.69 (240x280 ST7789V2 over 4-wire SPI).
// Both cores render dirty 16-row bands into internal SRAM DMA buffers and stream them to the panel.
#include <sdkconfig.h>
#if defined(HALO_BOARD_LCD169)
#include "halo_lcd169.h"
#include "halo_spans.h"
#include <esp_timer.h>

#pragma GCC optimize("O3", "fast-math")

__thread HaloBand hb;
uint32_t hf_finger_t;

static HaloConfig cfg;
static HaloUpdate m_update;
static HaloDraw m_draw;

static HaloSpans dmg[HALO_BANDS];
static portMUX_TYPE dmg_mux = portMUX_INITIALIZER_UNLOCKED;
static int16_t chord_x0[HALO_BANDS], chord_x1[HALO_BANDS];

static void chords() {
  for (int b = 0; b < HALO_BANDS; b++) chord_x0[b] = 0, chord_x1[b] = HALO_W - 1, dmg[b].n = 0;
}

void halo_damage(int x0, int y0, int x1, int y1) {
  x0 = max(x0, 0), y0 = max(y0, 0), x1 = min(x1, HALO_W - 1), y1 = min(y1, HALO_H - 1);
  if (x0 > x1 || y0 > y1) return;
  portENTER_CRITICAL(&dmg_mux);
  for (int b = y0 / HALO_ROWS; b <= y1 / HALO_ROWS; b++) halo_spans_add(dmg[b], x0, x1);
  portEXIT_CRITICAL(&dmg_mux);
}

void halo_damage_f(float x0, float y0, float x1, float y1) {
  halo_damage(halo_floor(x0) - 1, halo_floor(y0) - 1, halo_floor(x1) + 2, halo_floor(y1) + 2);
}

void halo_damage_all() {
  halo_damage(0, 0, HALO_W - 1, HALO_H - 1);
}

static uint64_t m_clock;
static volatile bool vt_paused, vt_fixed;
static volatile int vt_steps;
static volatile float slowmo = 1;

uint32_t halo_us() { return (uint32_t)m_clock; }
uint32_t halo_ms() { return (uint32_t)(m_clock / 1000); }

// ---------- Helper on core 0 ----------
static SemaphoreHandle_t half_go, half_done;
static volatile int job_y, job_rows, job_x0, job_x1, job_bx, job_w;
static uint16_t *volatile job_buf;
static volatile uint32_t job_us;

static void clear_part() {
  const uint32_t c0 = hp_on ? esp_cpu_get_cycle_count() : 0;
  for (int r = 0; r < hb.rows; r++) memset(hb.buf + r * hb.w + (hb.x0 - hb.bx), 0, (hb.x1 - hb.x0 + 1) * 2);
  if (hp_on) hp_cyc[xPortGetCoreID()][HP_CLEAR] += esp_cpu_get_cycle_count() - c0;
}

static void helper_task(void *) {
  for (;;) {
    xSemaphoreTake(half_go, portMAX_DELAY);
    const uint32_t t0 = trace_now();
    hb = {job_buf, job_y, job_rows, job_x0, job_x1, job_bx, job_w};
    clear_part();
    m_draw();
    job_us = trace_now() - t0;
    trace_span(TR_BAND, t0, job_y / HALO_ROWS, t0 + job_us);
    xSemaphoreGive(half_done);
  }
}

// ---------- Screenshot ----------
static uint16_t *volatile shot_buf;
static volatile bool shot_req, shot_ready;

static void render_full(uint16_t *dst, bool swap) {
  static uint16_t *tmp = (uint16_t *)heap_caps_malloc(HALO_ROWS * HALO_W * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!tmp) return;
  const HaloBand saved = hb;
  for (int y = 0; y < HALO_H; y += HALO_ROWS) {
    hb = {tmp, y, min(HALO_ROWS, HALO_H - y), 0, HALO_W - 1, 0, HALO_W};
    clear_part();
    m_draw();
    if (!dst) continue;
    for (int i = 0; i < hb.rows * HALO_W; i++) dst[y * HALO_W + i] = swap ? __builtin_bswap16(tmp[i]) : tmp[i];
  }
  hb = saved;
}

// ---------- Frame task ----------
struct Stats {
  uint32_t ticks, drawn, bands, px, sum_us, max_us, missed, update_us, update_max;
};
static Stats stats, report;
static uint32_t hp_report[2][HP_PARTS];
static volatile bool report_ready;
static volatile int bright_req = -1, power_req = -1;
static volatile bool disp_on = true, boot_cmd, boot_long_cmd;
static int16_t split[HALO_BANDS];
static uint32_t split_seq[HALO_BANDS], frame_seq;

static void frame_task(void *) {
  chords();
  halo_damage_all();
  halo_subpixel = false;
  m_update(1.0f / 60);
  uint32_t report_at = millis() + cfg.report_ms;
  uint32_t plan_te = hd_te_count() + 1, show_t = trace_now(), last_show = 0, tick_te = 0;
  float lead_avg = 16000;

  for (;;) {
    hd_wait_te(plan_te, 50);
    const uint32_t te = hd_te_count();
    if (!stats.ticks && !report.ticks) hc_stage(6);
    stats.ticks += te != tick_te;
    tick_te = te;
    if (bright_req >= 0) hd_set_brightness(bright_req), bright_req = -1;
    if (power_req >= 0) hd_set_power(power_req), power_req = -1;

    HaloSpans fd[HALO_BANDS];
    portENTER_CRITICAL(&dmg_mux);
    memcpy(fd, dmg, sizeof(fd));
    for (int b = 0; b < HALO_BANDS; b++) dmg[b].n = 0;
    portEXIT_CRITICAL(&dmg_mux);
    for (auto &d : fd) halo_spans_sort(d);

    const uint32_t t0 = trace_now();
    int bands = 0, px = 0;
    frame_seq++;
    int carry = -1;

    for (int b = 0; b < HALO_BANDS; b++) {
      int xs0[HALO_SPANS], xs1[HALO_SPANS], m = 0;
      for (int sp = 0; sp < fd[b].n; sp++) {
        const int x0 = max(fd[b].x0[sp] & ~1, (int)chord_x0[b]), x1 = min(fd[b].x1[sp] | 1, (int)chord_x1[b]);
        if (x0 <= x1) xs0[m] = x0, xs1[m] = x1, m++;
      }
      if (!m) continue;
      const int y = b * HALO_ROWS, rows = min(HALO_ROWS, HALO_H - y);
      for (int sp = 0; sp < m; sp++) {
        const int x0 = xs0[sp], x1 = xs1[sp], w = x1 - x0 + 1;
        const uint32_t c0 = trace_now();
        const bool pair = cfg.two_cores && w < 120 && sp + 1 < m && xs1[sp + 1] - xs0[sp + 1] + 1 < 120 && hd_buffers() >= 2;
        if (pair) {
          const int x2 = xs0[sp + 1], w2 = xs1[sp + 1] - x2 + 1;
          uint16_t *buf, *buf2;
          hd_buffer2(&buf, &buf2);
          job_buf = buf2, job_y = y, job_rows = rows, job_x0 = x2, job_x1 = xs1[sp + 1], job_bx = x2, job_w = w2;
          xSemaphoreGive(half_go);
          hb = {buf, y, rows, x0, x1, x0, w};
          clear_part();
          m_draw();
          xSemaphoreTake(half_done, portMAX_DELAY);
          hd_send(x0, y, w, rows);
          hd_send(x2, y, w2, rows);
          bands += 2, px += (w + w2) * rows;
          sp++;
          continue;
        }
        uint16_t *buf = hd_buffer();
        if (cfg.two_cores && w >= 120) {
          const bool fresh = frame_seq - split_seq[b] <= 3;
          int sx = fresh && split[b] > x0 + 24 && split[b] < x1 - 24 ? split[b]
                   : carry >= 0                                       ? constrain(carry, x0 + 24, x1 - 24) & ~1
                                                                      : ((x0 + x1) / 2) & ~1;
          job_buf = buf, job_y = y, job_rows = rows, job_x0 = sx, job_x1 = x1, job_bx = x0, job_w = w;
          xSemaphoreGive(half_go);
          hb = {buf, y, rows, x0, sx - 1, x0, w};
          clear_part();
          m_draw();
          const uint32_t c1 = trace_now();
          xSemaphoreTake(half_done, portMAX_DELAY);
          const int left = c1 - c0, right = job_us, tot = left + right;
          const int step = tot > 0 ? constrain((int)((left - right) * (float)w / (2.0f * tot)), -48, 48) : 0;
          split[b] = constrain(sx - step, x0 + 24, x1 - 24) & ~1, split_seq[b] = frame_seq, carry = split[b];
        } else {
          hb = {buf, y, rows, x0, x1, x0, w};
          clear_part();
          m_draw();
        }
        hd_send(x0, y, w, rows);
        bands++, px += w * rows;
      }
    }

    if (bands) {
      hd_wait_idle();
      const uint32_t frame_us = trace_now() - t0;
      const uint32_t missed = (int32_t)(te - plan_te) > 0 ? te - plan_te : 0;
      stats.drawn++, stats.bands += bands, stats.px += px, stats.sum_us += frame_us, stats.missed += missed;
      stats.max_us = max(stats.max_us, frame_us);
      last_show = te;
    }
    hp_frame_end();

    const uint32_t p0 = trace_now();
    uint32_t te_now, te_now_t;
    hd_te_snapshot(&te_now, &te_now_t);
    plan_te = te_now != te ? te_now : te_now + 1;
    if ((int32_t)(plan_te - last_show) <= 0) plan_te = last_show + 1;
    const uint32_t te_per = hd_te_period(), show_prev = show_t;
    show_t = te_per ? te_now_t + (plan_te - te_now) * te_per + hd_te_blank() : p0;
    lead_avg += (constrain((int32_t)(show_t - p0), 0, 50000) - lead_avg) * 0.05f;
    hf_finger_t = show_t - (uint32_t)(lead_avg + 8000);

    float dt = constrain((int32_t)(show_t - show_prev) / 1e6f, 0.001f, 0.1f);
    const bool frame_new = !vt_paused || vt_steps > 0;
    if (vt_paused && frame_new) vt_steps--;
    if (vt_paused || vt_fixed) dt = 1.0f / 60;
    if (frame_new) {
      m_clock += (uint32_t)(dt * 1e6f + 0.5f);
      halo_subpixel = false;
      m_update(vt_paused || vt_fixed ? dt : dt * slowmo);
      const uint32_t u = trace_now() - p0;
      stats.update_us += u, stats.update_max = max(stats.update_max, u);
    }

    if (shot_req) {
      render_full(shot_buf, true);
      shot_req = false, shot_ready = true;
    }
    if (cfg.report_ms && (int32_t)(millis() - report_at) >= 0) {
      report_at = (int32_t)(millis() - report_at) >= cfg.report_ms ? millis() + cfg.report_ms : report_at + cfg.report_ms;
      if (!report_ready) {
        report = stats, report_ready = true;
        memcpy(hp_report, hp_cyc, sizeof(hp_report));
      }
      stats = {};
      memset(hp_cyc, 0, sizeof(hp_cyc));
    }
    halo_trace_pump();
  }
}

static void cmd_shot(const char *) {
  if (!shot_buf) shot_buf = (uint16_t *)heap_caps_malloc(HALO_W * HALO_H * 2, MALLOC_CAP_SPIRAM);
  if (!shot_buf) return;
  shot_ready = false, shot_req = true;
  const uint32_t t0 = millis();
  while (!shot_ready && millis() - t0 < 1000) delay(2);
  if (shot_ready) hc_send_image(shot_buf, HALO_W, HALO_H);
}

void halo_heavy() {}
void halo_brightness(uint8_t level) { bright_req = level; }
void halo_display_on(bool on) { disp_on = on, power_req = on; }
bool halo_display_is_on() { return disp_on; }

// BOOT button (GPIO0, active low)
static bool boot_swallow, boot_down, boot_long_done = true;
static uint32_t boot_down_ms;

void hf_swallow_boot() { boot_swallow = true; }

bool halo_boot_click() {
  static uint8_t hist = 0xFF;
  hist = hist << 1 | (gpio_get_level(GPIO_NUM_0) ? 1 : 0);
  if (boot_cmd) return boot_cmd = false, true;
  if (boot_swallow) boot_swallow = false, boot_down = true, boot_down_ms = millis(), boot_long_done = false;
  if (!boot_down && (hist & 3) == 0) return boot_down_ms = millis(), boot_long_done = false, boot_down = true;
  if (boot_down && (hist & 3) == 3) boot_down = false, boot_long_done = true;
  return false;
}

bool halo_boot_long() {
  if (boot_long_cmd) return boot_long_cmd = false, true;
  if (boot_long_done || !boot_down || millis() - boot_down_ms < HALO_BOOT_LONG_MS) return false;
  return boot_long_done = true;
}

bool halo_begin(HaloUpdate update, HaloDraw draw, const HaloConfig &c) {
  cfg = c;
  m_update = update;
  m_draw = draw;
  hc_begin(cfg.name);
  if (hc_safe_mode()) return false;
  if (!hd_begin(cfg.bus_hz, cfg.buffers, cfg.brightness)) return hc_boot_done(), false;
  hc_stage(4);
  if (cfg.touch) ht_begin();
  hr_begin();
  hl_buzz_begin();
  pinMode(HALO_PIN_BOOT, INPUT_PULLUP);
  hc_stage(5);
  hc_boot_done();
  hu_begin();
  half_go = xSemaphoreCreateBinary();
  half_done = xSemaphoreCreateBinary();
  halo_command("shot", cmd_shot);
  halo_command("pause", [](const char *) { vt_steps = 0, vt_paused = true; });
  halo_command("resume", [](const char *) { vt_steps = 0, vt_paused = false; });
  halo_command("step", [](const char *a) { vt_steps += max(1, atoi(a)), vt_paused = true; });
  halo_command("clock", [](const char *a) { vt_fixed = !strcmp(a, "fixed"); });
  halo_command("slow", [](const char *a) { slowmo = 1 / constrain(atof(a), 1.0f, 100.0f); });
  halo_command("bright", [](const char *a) { halo_brightness(atoi(a)); });
  halo_command("boot", [](const char *a) { (strstr(a, "long") ? boot_long_cmd : boot_cmd) = true; });
  halo_command("redraw", [](const char *) { halo_damage_all(); });
  halo_command("prof", [](const char *) { hp_on = !hp_on; });
  if (cfg.two_cores) xTaskCreatePinnedToCore(helper_task, "halo_helper", 4096, nullptr, 10, nullptr, 0);
  xTaskCreatePinnedToCore(frame_task, "halo_frames", 6144, nullptr, 5, nullptr, 1);
  LOG("halo: lcd169 started, internal %u KB, psram %u KB\n",
      heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024,
      heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024);
  return true;
}

void halo_loop() {
  hc_loop();
  hr_tick();
  if (report_ready) {
    const Stats &s = report;
    const float sec = cfg.report_ms / 1000.0f;
    if (s.drawn)
      LOG("%s: %.0f fps drawn of %.0f, frame %.2f ms (max %.2f), %.1f bands %.0f%% of screen\n",
          cfg.name, s.drawn / sec, s.ticks / sec, s.sum_us / 1000.0f / s.drawn, s.max_us / 1000.0f,
          (float)s.bands / s.drawn, 100.0f * s.px / s.drawn / (HALO_W * HALO_H));
    else
      LOG("%s: idle (%.0f ticks/s)\n", cfg.name, s.ticks / sec);
    report_ready = false;
  }
  delay(5);
}

#endif  // HALO_BOARD_LCD169
