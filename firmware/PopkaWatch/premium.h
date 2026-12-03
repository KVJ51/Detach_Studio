// premium.h — Flagship compact & modular UI components (FL_STATUS, FL_BTN, FL_GAUGE).
// Included from face.h cleanly before face_layer_build / screen_layout / screen_draw / face_tick / face_update.
#pragma once

enum { PMX_ST_PILL, PMX_ST_BARE };
enum { PMX_ACT_LINK, PMX_ACT_CHIME, PMX_ACT_AOD, PMX_ACT_LOCK, PMX_ACT_SLEEP };
enum { PMX_G_BAT, PMX_G_STEPS, PMX_G_CPU, PMX_G_MEM, PMX_G_TEMP };
enum { PMX_SH_RECT, PMX_SH_PILL, PMX_SH_CIRCLE, PMX_SH_RING, PMX_SH_LINE, PMX_SH_STAR, PMX_SH_PATH };

static volatile int8_t pmx_power_req = -1;  // handled in power.h::power_tick
static HaloSpringK K_PMX_BTN, K_PMX_VAL;

// Shared live telemetry cache (sampled <= 2 Hz so multiple gauges share one read)
static uint32_t pmx_tel_ms;
static float pmx_cpu_pct = 24.0f, pmx_mem_pct = 62.0f, pmx_temp_c = 34.5f;
static uint8_t pmx_chime_step;
static uint32_t pmx_chime_at;

struct PrRun {
  HaloItem it[16];
  int used;
  Press press;
  HaloSpring val;
  char t0[40], t1[40];
  float m0, m1;
  bool mids_ok;
  float x, y, w, h;
  uint8_t sh_kind, sh_npts;
  bool sh_border;
  float sh_pts[24][2];
  float sh_vx, sh_vy, sh_vk, sh_va, sh_hw, sh_rad;
  uint32_t sh_col, sh_col2, sh_sig;
  float sh_prev[4];
};

struct CalRun {
  HaloItem it[42];
  int used;
  char month[16];
  char days[32][3];
  float m_hd, m_wk, m_d;
  bool mids_ok;
  float x, y, w, h;
};

static inline bool fl_premium(uint8_t k) {
  return k >= FL_STATUS && k <= FL_CALENDAR;
}

static void pmx_sample_telemetry() {
  const uint32_t now = halo_ms();
  if (pmx_tel_ms && now - pmx_tel_ms < 500) return;
  pmx_tel_ms = now | 1;
#ifdef __EMSCRIPTEN__
  const float t = now / 1000.0f;
  pmx_cpu_pct = 22.0f + 12.0f * sinf(t * 0.7f) + 5.0f * cosf(t * 1.9f);
  pmx_mem_pct = 64.0f + 4.0f * sinf(t * 0.25f);
  pmx_temp_c = 34.6f + 1.4f * sinf(t * 0.13f);
#else
  static uint32_t idle_prev[2], us_prev;
  const uint32_t us = (uint32_t)esp_timer_get_time();
  if (us_prev) {
    float c0 = 100.0f * halo_clamp01(1.0f - (float)(ulTaskGetIdleRunTimeCounterForCore(0) - idle_prev[0]) / (float)(us - us_prev));
    float c1 = 100.0f * halo_clamp01(1.0f - (float)(ulTaskGetIdleRunTimeCounterForCore(1) - idle_prev[1]) / (float)(us - us_prev));
    pmx_cpu_pct = (c0 + c1) * 0.5f;
  }
  idle_prev[0] = ulTaskGetIdleRunTimeCounterForCore(0);
  idle_prev[1] = ulTaskGetIdleRunTimeCounterForCore(1);
  us_prev = us;
  const size_t ft = heap_caps_get_total_size(MALLOC_CAP_INTERNAL);
  const size_t ff = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  if (ft > 0) pmx_mem_pct = 100.0f * (1.0f - (float)ff / (float)ft);
  pmx_temp_c = temperatureRead();
#endif
}

static uint32_t pmx_mix(uint32_t a, uint32_t b, float t) {
  t = halo_clamp01(t);
  uint32_t out = 0;
  for (int s = 0; s < 24; s += 8) {
    const float ca = (a >> s) & 255, cb = (b >> s) & 255;
    out |= (uint32_t)lroundf(ca + (cb - ca) * t) << s;
  }
  return out;
}

static void pmx_text(HaloItem &it, const HaloFont &f, const char *s, float mid, int align,
                     float x, float y, float sc, uint32_t c, float a, const HaloItem *on, const HaloView &v) {
  gl_text_mid(it, f, s, mid, x, y, sc, c, a, on);
  it.align = align, it.on_black = on == &halo_black;
  halo_view_commit(it, v);
}

static void pmx_layer_free(FaceRun &R) {
  free(R.pr);
  R.pr = nullptr;
  if (R.cal) {
#ifdef __EMSCRIPTEN__
    delete R.cal;
#else
    R.cal->~CalRun();
    free(R.cal);
#endif
    R.cal = nullptr;
  }
}

static void pmx_layer_build(const FaceScreen &S, int i) {
  const FaceLayer &L = S.layers[i];
  FaceRun &R = S.run[i];
  if (L.kind == FL_CALENDAR) {
    if (!R.cal) {
#ifdef __EMSCRIPTEN__
      R.cal = new CalRun();
#else
      R.cal = (CalRun *)heap_caps_calloc(1, sizeof(CalRun), MALLOC_CAP_SPIRAM);
      if (!R.cal) R.cal = (CalRun *)calloc(1, sizeof(CalRun));
      if (R.cal) new (R.cal) CalRun();
#endif
    }
    if (R.cal) R.cal->mids_ok = false, R.cal->used = 0;
    return;
  }
  if (!R.pr) {
#ifdef __EMSCRIPTEN__
    R.pr = new PrRun();
#else
    R.pr = (PrRun *)heap_caps_calloc(1, sizeof(PrRun), MALLOC_CAP_SPIRAM);
    if (!R.pr) R.pr = (PrRun *)calloc(1, sizeof(PrRun));
    if (R.pr) new (R.pr) PrRun();
#endif
  }
  if (!R.pr) return;
  PrRun &P = *R.pr;
  P.mids_ok = false, P.used = 0;
  halo_spring_set(P.val, L.kind == FL_GAUGE ? 0.65f : 0.0f);
  (void)L;
}

static void pmx_build() {
  K_PMX_BTN = halo_spring(HALO_M3X_FAST);
  K_PMX_VAL = halo_spring(0.55f, 0.85f);
}

static void pmx_tick(float dt) {
  pmx_sample_telemetry();
  if (pmx_chime_step && (int32_t)(halo_ms() - pmx_chime_at) >= 0) {
    halo_buzz(pmx_chime_step == 1 ? 1760 : 2093, 55);
    pmx_chime_step = pmx_chime_step == 1 ? 2 : 0;
    pmx_chime_at = halo_ms() + 65;
  }
  (void)dt;
}

static void pmx_trigger_btn(const FaceScreen &S, int i) {
  const FaceLayer &L = S.layers[i];
  const PrRun *P = S.run[i].pr;
  const int act = constrain((int)lroundf(L.p2), 0, PMX_ACT_SLEEP);
  if (act == PMX_ACT_CHIME) {
    halo_buzz(1319, 50);
    pmx_chime_step = 1, pmx_chime_at = halo_ms() + 70;
    return;
  }
  if (act == PMX_ACT_AOD || act == PMX_ACT_LOCK || act == PMX_ACT_SLEEP) {
    halo_buzz(act == PMX_ACT_AOD ? 1950 : 1500, 22);
    pmx_power_req = act;
    return;
  }
  if (L.tap > 0 && L.tap < face_scr_n && P) {
    halo_buzz(2400, 16);
    if (halo_nav_on_face() && !halo_nav_over() && S.layers == face_scr[0].layers) {
      pmx_open_face(L.tap, L.fx, P->x, P->y, P->w, P->h);
    } else {
      gl_req = &L, gl_req_depth = halo_nav_depth();
    }
  }
}

static bool pmx_tap(const FaceScreen &S, float dt, bool allow_tap) {
  const HaloFinger &f = halo_finger;
  bool consumed = false;
  for (int i = S.n - 1; i >= 0; i--) {
    const FaceLayer &L = S.layers[i];
    if (L.hidden) continue;
    if (L.kind == FL_CALENDAR) {
      const CalRun *C = S.run[i].cal;
      if (C && allow_tap && f.tap && !f.owner && !consumed && L.tap > 0 && L.tap < face_scr_n &&
          fabsf(f.x0 - C->x) <= C->w / 2 + 8 && fabsf(f.y0 - C->y) <= C->h / 2 + 8) {
        if (halo_nav_on_face() && !halo_nav_over() && S.layers == face_scr[0].layers) {
          pmx_open_face(L.tap, L.fx, C->x, C->y, C->w, C->h);
        } else {
          gl_req = &L, gl_req_depth = halo_nav_depth();
        }
        consumed = true;
      }
      continue;
    }
    PrRun *P = S.run[i].pr;
    if (!P) continue;
    if (L.kind == FL_BTN) {
      const bool hit = f.pressed && !f.owner && fabsf(f.x0 - P->x) <= P->w / 2 + 8 && fabsf(f.y0 - P->y) <= P->h / 2 + 8;
      const bool still_on = f.down && !f.dragging && fabsf(f.x - P->x) <= P->w / 2 + 12 && fabsf(f.y - P->y) <= P->h / 2 + 12;
      if (hit) P->press.going_down = true;
      press_update(P->press, still_on && P->press.going_down, dt);
      if (allow_tap && f.tap && !f.owner && !consumed &&
          fabsf(f.x0 - P->x) <= P->w / 2 + 8 && fabsf(f.y0 - P->y) <= P->h / 2 + 8) {
        pmx_trigger_btn(S, i);
        consumed = true;
      }
    } else if (L.kind == FL_GAUGE || L.kind == FL_STATUS || L.kind == FL_TEXT || L.kind == FL_SHAPE) {
      if (allow_tap && f.tap && !f.owner && !consumed && L.tap > 0 && L.tap < face_scr_n &&
          fabsf(f.x0 - P->x) <= P->w / 2 + 8 && fabsf(f.y0 - P->y) <= P->h / 2 + 8) {
        if (halo_nav_on_face() && !halo_nav_over() && S.layers == face_scr[0].layers) {
          pmx_open_face(L.tap, L.fx, P->x, P->y, P->w, P->h);
        } else {
          gl_req = &L, gl_req_depth = halo_nav_depth();
        }
        consumed = true;
      }
    }
  }
  return consumed;
}

static void pmx_seg(float x0, float y0, float x1, float y1, float r, uint32_t rgb, float a) {
  if (a <= 0.01f || r <= 0.05f) return;
  const float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
  const float step = fmaxf(0.75f, r * 0.45f);
  const int n = max(1, (int)ceilf(len / step));
  for (int k = 0; k <= n; k++) {
    const float t = (float)k / (float)n;
    halo_circle(x0 + dx * t, y0 + dy * t, r, rgb, a);
  }
}

static int pmx_parse_pts(const char *s, float out[][2], int max_n) {
  if (!s || !*s) return 0;
  int n = 0;
  const char *p = s;
  while (*p && n < max_n) {
    char *e1 = nullptr, *e2 = nullptr;
    float vx = strtof(p, &e1);
    if (e1 == p || *e1 != ',') break;
    float vy = strtof(e1 + 1, &e2);
    if (e2 == e1 + 1) break;
    out[n][0] = vx, out[n][1] = vy, n++;
    p = *e2 == ';' ? e2 + 1 : e2;
    if (*e2 != ';') break;
  }
  return n;
}

static void pmx_layout_cal(const FaceScreen &S, int i, float a, const HaloView &v) {
  const FaceLayer &L = S.layers[i];
  FaceRun &R = S.run[i];
  CalRun *C = R.cal;
  if (!C) return;
  const float bx = face_base_x(L) + L.dx, by = face_base_y(L) + L.dy;
  R.ax = bx, R.ay = by;
  R.box[0] = R.box[1] = 0, R.box[2] = R.box[3] = -1;
  struct tm t = {};
  if (halo_clock_valid()) {
    const time_t now = time(nullptr) + fc_offset;
    localtime_r(&now, &t);
  } else {
    t.tm_year = 116, t.tm_mon = 9, t.tm_mday = 16, t.tm_wday = 1;
  }
  const int year = t.tm_year + 1900, mon = constrain(t.tm_mon, 0, 11);
  static const int MDAYS[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
  const int dim = MDAYS[mon] + (mon == 1 && leap ? 1 : 0);
  const int mday = constrain(t.tm_mday, 1, dim);
  const int mon0 = (t.tm_wday + 6) % 7;
  const int start_col = (mon0 - ((mday - 1) % 7) + 7) % 7;
  static const char *const CAL_MON[12] = {"JANUARY", "FEBRUARY", "MARCH", "APRIL", "MAY", "JUNE",
                                          "JULY", "AUGUST", "SEPTEMBER", "OCTOBER", "NOVEMBER", "DECEMBER"};
  static const char *const CAL_WK[7] = {"M", "T", "W", "T", "F", "S", "S"};
  strlcpy(C->month, CAL_MON[mon], sizeof(C->month));
  if (!C->mids_ok) {
    C->mids_ok = true;
    C->m_hd = L.font ? halo_text_mid(*L.font, "OCTOBER") : 0;
    C->m_wk = L.font2 ? halo_text_mid(*L.font2, "MTWFS") : 0;
    C->m_d = L.font2 ? halo_text_mid(*L.font2, "0123456789") : 0;
  }
  const float s = fminf(HALO_W / 240.0f, HALO_H / 280.0f) * L.k;
  const float cw = 212.0f * s, ch = 244.0f * s, cx0 = bx - cw * 0.5f, top = by - ch * 0.5f;
  const float colW = cw / 7.0f, rowH = 32.5f * s;
  C->x = bx, C->y = by, C->w = cw, C->h = ch;
  int n = 0;
  if (L.font) pmx_text(C->it[n++], *L.font, C->month, C->m_hd, 0, cx0 + colW * 0.20f, top + 12.0f * s, s, L.color, a, &halo_black, v);
  const float y_wk = top + 44.0f * s;
  if (L.font2) {
    for (int c = 0; c < 7; c++) {
      pmx_text(C->it[n++], *L.font2, CAL_WK[c], C->m_wk, 1, cx0 + (c + 0.5f) * colW, y_wk, s,
               c < 5 ? L.color2 : L.color3, a, &halo_black, v);
    }
  }
  const int tslot = start_col + mday - 1, tr = tslot / 7, tc = tslot % 7;
  const float y0 = top + 76.0f * s, hcx = cx0 + (tc + 0.5f) * colW, hcy = y0 + tr * rowH;
  HaloItem &hi = C->it[n++];
  hi.kind = HI_CIRCLE, hi.x = hcx, hi.y = hcy, hi.r = 14.0f * s, hi.scale = 1;
  hi.color = L.color, hi.alpha = a, hi.on_black = true, hi.on = nullptr;
  halo_view_commit(hi, v);
  if (L.font2) {
    for (int d = 1; d <= dim; d++) {
      const int slot = start_col + d - 1, r = slot / 7, c = slot % 7;
      snprintf(C->days[d], sizeof(C->days[d]), "%d", d);
      const bool today = d == mday;
      pmx_text(C->it[n++], *L.font2, C->days[d], C->m_d, 1, cx0 + (c + 0.5f) * colW, y0 + r * rowH, s,
               today ? 0xFFFFFFu : (c < 5 ? L.color2 : L.color3), a, today ? &hi : &halo_black, v);
    }
  }
  C->used = n;
  R.box[0] = bx - cw * 0.5f - 4.0f * s, R.box[1] = by - ch * 0.5f - 2.0f * s;
  R.box[2] = bx + cw * 0.5f + 4.0f * s, R.box[3] = by + ch * 0.5f + 4.0f * s;
}

static void pmx_layout(FaceScreen &S, int i, float a, const HaloView &v) {
  const FaceLayer &L = S.layers[i];
  if (L.kind == FL_CALENDAR) return pmx_layout_cal(S, i, a, v);
  FaceRun &R = S.run[i];
  PrRun *P = R.pr;
  if (!P) return;
  const float bx = face_base_x(L) + L.dx, by = face_base_y(L) + L.dy;
  R.ax = bx, R.ay = by;
  R.box[0] = R.box[1] = 0, R.box[2] = R.box[3] = -1;
  P->sh_kind = 0;
  int n = 0;

  if (L.kind == FL_STATUS) {
    const HaloBattery b = halo_battery();
    const bool bare = L.p2 >= 0.5f;
    const bool wifi_on =
#ifdef __EMSCRIPTEN__
        true;
#else
        (bool)FN_WIFI;
#endif
    const int pct = (b.ok && b.present && b.percent >= 0) ? b.percent : 89;
    snprintf(P->t0, sizeof P->t0, "%d%%", pct);
    if (!P->mids_ok) {
      P->mids_ok = true;
      P->m0 = L.font ? halo_text_mid(*L.font, "0123456789%") : 0;
      P->m1 = L.font2 ? halo_text_mid(*L.font2, "\xEF\x87\xAB\xEF\x83\xA7") : 0;
    }
    const float k = L.k, h = 24.0f * k, auto_w = fminf(HALO_W - 14.0f, 206.0f * k), w = L.p >= 20 ? fminf(HALO_W - 8.0f, L.p * k) : auto_w;
    P->x = bx, P->y = by, P->w = w, P->h = h;
    HaloItem &bg = P->it[n++];
    bg.kind = HI_RRECT, bg.x = bx, bg.y = by, bg.w = w, bg.h = h, bg.r = h / 2, bg.scale = 1;
    bg.color = L.color, bg.alpha = bare ? 0 : a * 0.92f, bg.on_black = true, bg.on = nullptr;
    halo_view_commit(bg, v);
    const HaloItem *on = bare ? nullptr : &bg;
    const float x0 = bx - w / 2 + 12 * k, x1 = bx + w / 2 - 12 * k;
    if (L.font2) {
      pmx_text(P->it[n++], *L.font2, "\xEF\x87\xAB", P->m1, 1, x0 + 6 * k, by, k,
               wifi_on ? L.color3 : pmx_mix(L.color2, L.color, 0.5f), a, on, v);
      pmx_text(P->it[n++], *L.font2, "\xEF\x83\xA7", P->m1, 1, x0 + 22 * k, by, 0.92f * k, 0xFFD54F,
               b.charging ? a : 0, on, v);
    }
    const float bw = 20.0f * k, bh = 9.0f * k, brx = x1 - bw / 2;
    HaloItem &b_trk = P->it[n++];
    b_trk.kind = HI_RRECT, b_trk.x = brx, b_trk.y = by, b_trk.w = bw, b_trk.h = bh, b_trk.r = bh / 2, b_trk.scale = 1;
    b_trk.color = pmx_mix(L.color2, L.color, 0.72f), b_trk.alpha = a, b_trk.on_black = bare, b_trk.on = on;
    halo_view_commit(b_trk, v);
    const float fw = fmaxf(bh, bw * pct / 100.0f);
    HaloItem &b_fill = P->it[n++];
    b_fill.kind = HI_RRECT, b_fill.x = brx - bw / 2 + fw / 2, b_fill.y = by, b_fill.w = fw, b_fill.h = bh, b_fill.r = bh / 2, b_fill.scale = 1;
    b_fill.color = pct <= 20 ? 0xFF6B6B : L.color3, b_fill.alpha = a, b_fill.on_black = false, b_fill.on = nullptr;
    halo_view_commit(b_fill, v);
    if (L.font) pmx_text(P->it[n++], *L.font, P->t0, P->m0, 2, x1 - bw - 6 * k, by, k, L.color2, a, on, v);
  } else if (L.kind == FL_BTN) {
    const float p = halo_clamp01(P->press.s.x), k = L.k, pr_sc = 1.0f - 0.06f * p, sc = pr_sc * k;
    const int style = constrain((int)lroundf(L.p3), 0, 4);  // 0 filled, 1 tonal, 2 bare icon, 3 circle icon, 4 square icon
    const char *icon = (L.icon && *L.icon) ? L.icon : nullptr;
    if (style >= 2 && icon) {
      const float icw0 = L.font2 ? halo_text_width(*L.font2, icon) : 20.0f;
      const float ich0 = L.font2 ? (float)L.font2->line : 22.0f;
      const float base_side = L.p >= 20 ? L.p : fmaxf(style == 2 ? 28.0f : 38.0f, fmaxf(icw0, ich0) + (style >= 3 ? 18.0f : 8.0f));
      const float side = fminf((float)HALO_W - 8.0f, base_side * k);
      P->x = bx, P->y = by, P->w = side, P->h = side;
      if (!P->mids_ok) {
        P->mids_ok = true;
        P->m1 = L.font2 ? halo_text_mid(*L.font2, icon) : 0;
      }
      const HaloItem *on = nullptr;
      if (style >= 3) {
        HaloItem &bg = P->it[n++];
        bg.kind = HI_RRECT, bg.x = bx, bg.y = by, bg.w = side * pr_sc, bg.h = side * pr_sc;
        bg.r = style == 3 ? side * 0.5f * pr_sc : side * 0.26f * pr_sc;
        bg.scale = 1, bg.color = L.color, bg.alpha = a, bg.on_black = true, bg.on = nullptr;
        halo_view_commit(bg, v);
        on = &bg;
      }
      if (L.font2) pmx_text(P->it[n++], *L.font2, icon, P->m1, 1, bx, by, sc, L.color2, a, on, v);
    } else {
      const char *label = (L.text && *L.text) ? L.text : "Action";
      if (!P->mids_ok) {
        P->mids_ok = true;
        P->m0 = L.font ? halo_text_mid(*L.font, label) : 0;
        P->m1 = L.font2 && icon ? halo_text_mid(*L.font2, icon) : 0;
      }
      const float tw = L.font ? halo_text_width(*L.font, label, L.spacing) : 48.0f;
      const float iw = (L.font2 && icon) ? (halo_text_width(*L.font2, icon) + 8.0f) : 0;
      const float h = fmaxf(34.0f, L.font ? L.font->line * 1.95f : 38.0f) * k;
      const float auto_w = fmaxf(92.0f, tw + iw + 32.0f) * k;
      const float w = L.p >= 20 ? fminf(HALO_W - 8.0f, L.p) : fminf(HALO_W - 12.0f, auto_w);
      const float r_full = h / 2, r_down = h * 0.26f, rad = r_full + (r_down - r_full) * p;
      P->x = bx, P->y = by, P->w = w, P->h = h;
      const bool tonal = style == 1;
      if (tonal) {
        HaloItem &rim = P->it[n++];
        rim.kind = HI_RRECT, rim.x = bx, rim.y = by, rim.w = w * pr_sc + 3, rim.h = h * pr_sc + 3, rim.r = rad + 1.5f;
        rim.scale = 1, rim.color = L.color3, rim.alpha = a * 0.85f, rim.on_black = true, rim.on = nullptr;
        halo_view_commit(rim, v);
      }
      HaloItem &bg = P->it[n++];
      bg.kind = HI_RRECT, bg.x = bx, bg.y = by, bg.w = w * pr_sc, bg.h = h * pr_sc, bg.r = rad;
      bg.scale = 1, bg.color = tonal ? pmx_mix(0x101216, L.color, 0.28f) : L.color, bg.alpha = a, bg.on_black = !tonal, bg.on = nullptr;
      halo_view_commit(bg, v);
      const float content_w = iw + tw;
      const float cx0 = bx - (content_w * sc) / 2;
      if (L.font2 && icon) {
        const float icw = halo_text_width(*L.font2, icon) * sc;
        pmx_text(P->it[n++], *L.font2, icon, P->m1, 1, cx0 + icw / 2, by, sc, L.color2, a, &bg, v);
        if (L.font) pmx_text(P->it[n++], *L.font, label, P->m0, 0, cx0 + iw * sc, by, sc, L.color2, a, &bg, v);
      } else if (L.font) {
        pmx_text(P->it[n++], *L.font, label, P->m0, 1, bx, by, sc, L.color2, a, &bg, v);
      }
    }
  } else if (L.kind == FL_GAUGE) {
    const int what = constrain((int)lroundf(L.p2), 0, PMX_G_TEMP);
    float frac = 0;
    const char *def_lbl = "BAT";
    if (what == PMX_G_BAT) {
      const HaloBattery b = halo_battery();
      const int pct = (b.ok && b.present && b.percent >= 0) ? b.percent : 89;
      frac = pct / 100.0f;
      snprintf(P->t0, sizeof P->t0, "%d%%", pct);
      def_lbl = "BAT";
    } else if (what == PMX_G_STEPS) {
      const uint32_t st =
#if HAS_STEPS
          fc_steps;
#else
          halo_steps();
#endif
      const float g = L.p > 0 ? L.p : 10000.0f;
      frac = halo_clamp01(st / g);
      if (st >= 1000) snprintf(P->t0, sizeof P->t0, "%.1fk", st / 1000.0f);
      else snprintf(P->t0, sizeof P->t0, "%lu", (unsigned long)st);
      def_lbl = "STEPS";
    } else if (what == PMX_G_CPU) {
      frac = halo_clamp01(pmx_cpu_pct / 100.0f);
      snprintf(P->t0, sizeof P->t0, "%d%%", (int)lroundf(pmx_cpu_pct));
      def_lbl = "CPU";
    } else if (what == PMX_G_MEM) {
      frac = halo_clamp01(pmx_mem_pct / 100.0f);
      snprintf(P->t0, sizeof P->t0, "%d%%", (int)lroundf(pmx_mem_pct));
      def_lbl = "RAM";
    } else {
      frac = halo_clamp01((pmx_temp_c - 20.0f) / 55.0f);
      snprintf(P->t0, sizeof P->t0, "%d\xC2\xB0", (int)lroundf(pmx_temp_c));
      def_lbl = "TEMP";
    }
    const char *lbl = (L.text && *L.text) ? L.text : def_lbl;
    strlcpy(P->t1, lbl, sizeof P->t1);
    P->val.target = halo_clamp01(frac);
    halo_spring_run(P->val, K_PMX_VAL, 1.0f / 60.0f);
    const float shown = halo_clamp01(P->val.x);
    if (!P->mids_ok) {
      P->mids_ok = true;
      P->m0 = L.font ? halo_text_mid(*L.font, "0123456789%°k") : 0;
      P->m1 = L.font2 ? halo_text_mid(*L.font2, "BATCPURAMTEMP") : 0;
    }
    const float k = L.k, r = 36.0f * k, w = 6.5f * k;
    const float a0 = -2.35619f, span = 4.71239f, a1 = a0 + span;
    P->x = bx, P->y = by, P->w = (r + w) * 2, P->h = (r + w) * 2;
    HaloItem &trk = P->it[n++];
    trk.kind = HI_ARC, trk.x = bx, trk.y = by, trk.r = r, trk.w = w, trk.scale = 1;
    trk.a0 = a0, trk.a1 = a1, trk.color = L.color2, trk.alpha = a, trk.on_black = true, trk.on = nullptr;
    halo_view_commit(trk, v);
    const float cur = a0 + span * shown;
    HaloItem &arc = P->it[n++];
    arc.kind = HI_ARC, arc.x = bx, arc.y = by, arc.r = r, arc.w = w, arc.scale = 1;
    arc.a0 = a0, arc.a1 = shown > 0.008f ? cur : a0 + 0.02f;
    arc.color = L.color, arc.alpha = shown > 0.008f ? a : 0, arc.on_black = true, arc.on = nullptr;
    halo_view_commit(arc, v);
    HaloItem &dot = P->it[n++];
    dot.kind = HI_CIRCLE, dot.x = bx + sinf(cur) * r, dot.y = by - cosf(cur) * r, dot.r = w * 0.58f, dot.scale = 1;
    dot.color = pmx_mix(L.color, 0xFFFFFF, 0.45f), dot.alpha = shown > 0.008f ? a : 0, dot.on_black = true, dot.on = nullptr;
    halo_view_commit(dot, v);
    if (L.font) pmx_text(P->it[n++], *L.font, P->t0, P->m0, 1, bx, by - 3.0f * k, k, L.color3, a, &halo_black, v);
    if (L.font2) pmx_text(P->it[n++], *L.font2, P->t1, P->m1, 1, bx, by + r * 0.72f, k, pmx_mix(L.color3, 0x9E9E9E, 0.55f), a, &halo_black, v);
  } else if (L.kind == FL_TEXT) {
    const char *txt = (L.text && *L.text) ? L.text : "Text";
    const int align = constrain((int)lroundf(L.p3), 0, 2);
    const bool show_bg = L.p2 >= 0.5f;
    if (!P->mids_ok) {
      P->mids_ok = true;
      P->m0 = L.font ? halo_text_mid(*L.font, txt) : 0;
    }
    const float tw = L.font ? halo_text_width(*L.font, txt, L.spacing) : 40.0f;
    const float h = fmaxf(22.0f, L.font ? L.font->line * 1.45f : 28.0f);
    const float w = tw + 24.0f;
    const HaloItem *on = &halo_black;
    if (show_bg) {
      HaloItem &bg = P->it[n++];
      const float cx = align == 0 ? bx + tw / 2 : align == 2 ? bx - tw / 2 : bx;
      bg.kind = HI_RRECT, bg.x = cx, bg.y = by, bg.w = w, bg.h = h, bg.r = h / 2, bg.scale = 1;
      bg.color = L.color2, bg.alpha = a * 0.94f, bg.on_black = true, bg.on = nullptr;
      halo_view_commit(bg, v);
      on = &bg;
    } else if (face_over_others(S, i)) {
      on = nullptr;
    }
    if (L.font) {
      HaloItem &it = P->it[n++];
      gl_text_mid(it, *L.font, txt, P->m0, bx, by, 1.0f, L.color, a, on);
      it.align = align, it.spacing = L.spacing, it.on_black = (on == &halo_black);
      halo_view_commit(it, v);
    }
  } else if (L.kind == FL_SHAPE) {
    const int sh = constrain((int)lroundf(L.p2) & 15, 0, PMX_SH_PATH);
    const bool border = (((int)lroundf(L.p2) >> 4) & 1) != 0;
    const float k = L.k;
    const float sw = fmaxf(6.0f, (L.p > 0 ? L.p : 100.0f) * k);
    const float def_h = (sh == PMX_SH_LINE || sh == PMX_SH_PATH) ? 5.0f : (sh == PMX_SH_RING ? 8.0f : 56.0f);
    const float sh_h = fmaxf(2.0f, (L.p3 > 0 ? L.p3 : def_h) * k);
    const float rad = constrain((float)L.spacing * k, 0.0f, fminf(sw, sh_h) * 0.5f);
    P->sh_kind = 0;
    if (sh == PMX_SH_RECT || sh == PMX_SH_PILL) {
      const float cr = sh == PMX_SH_PILL ? fminf(sw, sh_h) * 0.5f : rad;
      const HaloItem *under = &halo_black;
      if (border) {
        HaloItem &bd = P->it[n++];
        bd.kind = HI_RRECT, bd.x = bx, bd.y = by, bd.w = sw, bd.h = sh_h, bd.r = cr, bd.scale = 1;
        bd.color = L.color2, bd.alpha = a, bd.on_black = !face_over_others(S, i), bd.on = nullptr;
        halo_view_commit(bd, v);
        under = &bd;
      }
      const float pad = border && sw > 12 && sh_h > 12 ? 4.0f * fmaxf(0.6f, k) : 0.0f;
      HaloItem &fill = P->it[n++];
      fill.kind = HI_RRECT, fill.x = bx, fill.y = by, fill.w = sw - pad, fill.h = sh_h - pad, fill.r = fmaxf(0.0f, cr - pad * 0.5f), fill.scale = 1;
      fill.color = L.color, fill.alpha = a, fill.on_black = (under == &halo_black) && !face_over_others(S, i), fill.on = nullptr;
      halo_view_commit(fill, v);
    } else if (sh == PMX_SH_CIRCLE) {
      const float rr = sw * 0.5f;
      if (border && rr > 5.0f) {
        HaloItem &bd = P->it[n++];
        bd.kind = HI_CIRCLE, bd.x = bx, bd.y = by, bd.r = rr, bd.scale = 1;
        bd.color = L.color2, bd.alpha = a, bd.on_black = !face_over_others(S, i), bd.on = nullptr;
        halo_view_commit(bd, v);
      }
      HaloItem &ci = P->it[n++];
      ci.kind = HI_CIRCLE, ci.x = bx, ci.y = by, ci.r = border && rr > 5.0f ? rr - 2.5f * fmaxf(0.6f, k) : rr, ci.scale = 1;
      ci.color = L.color, ci.alpha = a, ci.on_black = !border && !face_over_others(S, i), ci.on = nullptr;
      halo_view_commit(ci, v);
    } else if (sh == PMX_SH_RING) {
      const float th = constrain(sh_h, 2.0f, sw * 0.45f);
      HaloItem &rg = P->it[n++];
      rg.kind = HI_RING, rg.x = bx, rg.y = by, rg.r = fmaxf(4.0f, sw * 0.5f - th * 0.5f), rg.w = th, rg.v = 1.0f, rg.scale = 1;
      rg.color = L.color, rg.color2 = border ? L.color2 : 0, rg.alpha = a, rg.on_black = !face_over_others(S, i), rg.on = nullptr;
      halo_view_commit(rg, v);
    } else if (sh == PMX_SH_LINE) {
      const float thick = constrain(sh_h, 2.0f, 40.0f);
      HaloItem &ln = P->it[n++];
      ln.kind = HI_RRECT, ln.x = bx, ln.y = by, ln.w = sw, ln.h = thick, ln.r = thick * 0.5f, ln.scale = 1;
      ln.color = L.color, ln.alpha = a, ln.on_black = !face_over_others(S, i), ln.on = nullptr;
      halo_view_commit(ln, v);
    } else {
      P->sh_kind = (uint8_t)sh;
      P->sh_border = border;
      P->sh_col = L.color, P->sh_col2 = L.color2;
      P->sh_vx = halo_view_x(v, bx), P->sh_vy = halo_view_y(v, by), P->sh_vk = v.s, P->sh_va = a * v.a;
      float mnX = -20.0f, mxX = 20.0f, mnY = -20.0f, mxY = 20.0f;
      if (sh == PMX_SH_STAR) {
        const float ro = sw * 0.5f, ri = ro * 0.44f;
        P->sh_npts = 11;
        P->sh_hw = constrain(sh_h * 0.35f, 1.8f, 8.0f);
        P->sh_rad = ri * 0.85f;
        for (int p = 0; p < 11; p++) {
          const float ang = -1.570796f + (float)(p % 10) * 0.6283185f;
          const float rr = (p & 1) ? ri : ro;
          P->sh_pts[p][0] = cosf(ang) * rr, P->sh_pts[p][1] = sinf(ang) * rr;
        }
        mnX = -ro, mxX = ro, mnY = -ro, mxY = ro;
      } else {
        const int np = pmx_parse_pts(L.text, P->sh_pts, 24);
        P->sh_npts = (uint8_t)np;
        P->sh_hw = constrain(sh_h * 0.5f, 1.5f, 20.0f);
        P->sh_rad = 0;
        if (np > 0) {
          mnX = mxX = P->sh_pts[0][0] * k, mnY = mxY = P->sh_pts[0][1] * k;
          for (int p = 0; p < np; p++) {
            P->sh_pts[p][0] *= k, P->sh_pts[p][1] *= k;
            if (P->sh_pts[p][0] < mnX) mnX = P->sh_pts[p][0];
            if (P->sh_pts[p][0] > mxX) mxX = P->sh_pts[p][0];
            if (P->sh_pts[p][1] < mnY) mnY = P->sh_pts[p][1];
            if (P->sh_pts[p][1] > mxY) mxY = P->sh_pts[p][1];
          }
        }
      }
      const float pad = P->sh_hw + 2.0f;
      R.box[0] = bx + mnX - pad, R.box[1] = by + mnY - pad, R.box[2] = bx + mxX + pad, R.box[3] = by + mxY + pad;
      const float nb[4] = {P->sh_vx + (mnX - pad) * P->sh_vk, P->sh_vy + (mnY - pad) * P->sh_vk,
                           P->sh_vx + (mxX + pad) * P->sh_vk, P->sh_vy + (mxY + pad) * P->sh_vk};
      uint32_t sig = (uint32_t)sh * 131u + (border ? 17u : 0u) + L.color + (uint32_t)lroundf(P->sh_va * 100.0f) +
                     (uint32_t)lroundf(P->sh_hw * 10.0f) + P->sh_npts * 37u;
      if (L.text) for (const char *c = L.text; *c; c++) sig = sig * 31u + (uint8_t)*c;
      if (sig != P->sh_sig || fabsf(nb[0] - P->sh_prev[0]) > 0.2f || fabsf(nb[1] - P->sh_prev[1]) > 0.2f ||
          fabsf(nb[2] - P->sh_prev[2]) > 0.2f || fabsf(nb[3] - P->sh_prev[3]) > 0.2f) {
        if (P->sh_prev[2] > P->sh_prev[0]) halo_damage_f(P->sh_prev[0], P->sh_prev[1], P->sh_prev[2], P->sh_prev[3]);
        if (P->sh_va > 0.01f) halo_damage_f(nb[0], nb[1], nb[2], nb[3]);
        P->sh_sig = sig;
        for (int q = 0; q < 4; q++) P->sh_prev[q] = nb[q];
      }
    }
    if (!P->sh_kind && P->sh_prev[2] > P->sh_prev[0]) {
      halo_damage_f(P->sh_prev[0], P->sh_prev[1], P->sh_prev[2], P->sh_prev[3]);
      P->sh_prev[2] = -1.0f, P->sh_sig = 0;
    }
  }
  P->used = n;
  for (int j = 0; j < n; j++) box_add(R.box, P->it[j]);
  if (L.kind == FL_BTN && lroundf(L.p3) == 2 && P->w > 0 && a > 0.01f) {
    const float hw = fmaxf(12.0f, P->w * 0.42f), hh = fmaxf(12.0f, P->h * 0.42f);
    if (R.box[2] < R.box[0]) R.box[0] = bx - hw, R.box[1] = by - hh, R.box[2] = bx + hw, R.box[3] = by + hh;
    else R.box[0] = fminf(R.box[0], bx - hw), R.box[1] = fminf(R.box[1], by - hh), R.box[2] = fmaxf(R.box[2], bx + hw), R.box[3] = fmaxf(R.box[3], by + hh);
  }
  if (R.box[2] >= R.box[0]) P->x = (R.box[0] + R.box[2]) / 2, P->y = (R.box[1] + R.box[3]) / 2, P->w = R.box[2] - R.box[0], P->h = R.box[3] - R.box[1];
}

static void pmx_draw(const FaceScreen &S, int i) {
  if (S.layers[i].kind == FL_CALENDAR) {
    const CalRun *C = S.run[i].cal;
    if (C) for (int j = 0; j < C->used; j++) halo_item_draw(C->it[j]);
    return;
  }
  const PrRun *P = S.run[i].pr;
  if (!P) return;
  for (int j = 0; j < P->used; j++) halo_item_draw(P->it[j]);
  if ((P->sh_kind == PMX_SH_STAR || P->sh_kind == PMX_SH_PATH) && P->sh_va > 0.01f && P->sh_npts >= 2) {
    if (P->sh_kind == PMX_SH_STAR && !P->sh_border && P->sh_rad > 1.0f) {
      halo_circle(P->sh_vx, P->sh_vy, P->sh_rad * P->sh_vk, P->sh_col, P->sh_va);
    }
    const float hw = P->sh_hw * P->sh_vk;
    for (int k = 0; k < (int)P->sh_npts - 1; k++) {
      pmx_seg(P->sh_vx + P->sh_pts[k][0] * P->sh_vk, P->sh_vy + P->sh_pts[k][1] * P->sh_vk,
              P->sh_vx + P->sh_pts[k + 1][0] * P->sh_vk, P->sh_vy + P->sh_pts[k + 1][1] * P->sh_vk,
              hw, P->sh_col, P->sh_va);
    }
  }
}
