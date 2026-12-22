#include <pebble.h>
#include "glyphs.h"

// Slashimi: a slanted, pastel digital watchface for Pebble Time 2 and Pebble Round 2.
// Every minute six diagonal blades cut the screen and reveal the new time.

#define COS_Q16 59839    // cos(-0.42)
#define SIN_Q16 (-26724) // sin(-0.42)
#define CX (PBL_DISPLAY_WIDTH / 2)
#define CY (PBL_DISPLAY_HEIGHT / 2)
#define BANDS 6
#define BAND_H 56

typedef struct { int hour, minute, wday, mday, palette; } Face;

static Window *s_window;
static Layer *s_layer;
static Animation *s_anim;
static GBitmap *s_digit[4], *s_label[2], *s_slab, *s_glyph[2][GLYPH_COUNT];
static uint32_t s_digit_key[4], s_label_key[2];

// ---------- settings ----------

enum { SLAB_NONE, SLAB_DATE, SLAB_BATTERY, SLAB_STEPS, SLAB_HEART };
enum { ANIMATE_MINUTE, ANIMATE_HOUR, ANIMATE_NEVER };
#define SETTINGS_KEY 1

typedef struct {
  uint8_t palette;   // 0 = a new one every minute, 1-6 = fixed
  uint8_t dark, animation, speed;
  uint8_t slab[2];   // top, bottom
  uint8_t shake, bt_vibe;
  uint8_t soft;      // added in 1.0.1: keep new fields at the end
} Settings;

static Settings s_set = {.speed = 1, .slab = {SLAB_DATE, SLAB_NONE}};
static char s_value[2][16]; // text of each panel
static Face s_from, s_to;
static uint8_t *s_old;       // copy of the outgoing screen, only while animating
static bool s_capture;       // the outgoing screen still has to be copied
static bool s_animating;
static float s_p;

// The e-paper display washes colours out: the vivid set looks pastel on the wrist,
// the soft one is the paler original.
static const uint32_t PALETTES[2][6][4] = {{
  {0xFF5555, 0xFFFF00, 0x00FFFF, 0xAA55FF},
  {0x00FFFF, 0xFF55FF, 0xFFFF00, 0xFF5555},
  {0xAA55FF, 0x00FF00, 0xFF5555, 0xFFFF00},
  {0xFFFF00, 0x00FFFF, 0xFF55FF, 0x00FF00},
  {0xFF55FF, 0xAA55FF, 0x00FF00, 0xFFFF00},
  {0x00FF00, 0xFF5555, 0xAA55FF, 0xFF55FF},
}, {
  {0xFFAAAA, 0xFFFFAA, 0xAAFFFF, 0xAAAAFF},
  {0xAAFFFF, 0xFFAAFF, 0xFFFFAA, 0xFFAAAA},
  {0xAAAAFF, 0xAAFFAA, 0xFFAAAA, 0xFFFFAA},
  {0xFFFFAA, 0xAAFFFF, 0xFFAAFF, 0xAAFFAA},
  {0xFFAAFF, 0xAAAAFF, 0xAAFFAA, 0xFFFFAA},
  {0xAAFFAA, 0xFFAAAA, 0xAAAAFF, 0xFFAAFF},
}};

#define TEN(p) {RESOURCE_ID_##p##0, RESOURCE_ID_##p##1, RESOURCE_ID_##p##2, RESOURCE_ID_##p##3, RESOURCE_ID_##p##4, \
                RESOURCE_ID_##p##5, RESOURCE_ID_##p##6, RESOURCE_ID_##p##7, RESOURCE_ID_##p##8, RESOURCE_ID_##p##9}
// [small][minutes][digit]
static const uint32_t DIGITS[2][2][10] = {{TEN(H), TEN(M)}, {TEN(HS), TEN(MS)}};

// ---------- helpers ----------

static float prv_seg(float p, float a, float b) {
  float t = (p - a) / (b - a);
  return t < 0 ? 0 : t > 1 ? 1 : t;
}
static float prv_in_out(float t) {
  if (t < 0.5f) { return 4 * t * t * t; }
  float u = 2 - 2 * t;
  return 1 - u * u * u / 2;
}
static float prv_back(float t) {
  if (t <= 0) { return 0; }
  if (t >= 1) { return 1; }
  float u = t - 1;
  return 1 + 2.7f * u * u * u + 1.7f * u * u;
}

// Bitmaps are drawn in navy and white: the red channel says how far each colour is
// from navy (0) to white (3), so any other pair can be put in their place.
static void prv_recolor(GBitmap *bmp, GColor lo, GColor hi) {
  if (!bmp) { return; }
  int count;
  switch (gbitmap_get_format(bmp)) {
    case GBitmapFormat1BitPalette: count = 2; break;
    case GBitmapFormat2BitPalette: count = 4; break;
    case GBitmapFormat4BitPalette: count = 16; break;
    default: return;
  }
  GColor *pal = gbitmap_get_palette(bmp);
  for (int i = 0; i < count; i++) {
    const int k = pal[i].r;
    pal[i].r = (lo.r * (3 - k) + hi.r * k + 1) / 3;
    pal[i].g = (lo.g * (3 - k) + hi.g * k + 1) / 3;
    pal[i].b = (lo.b * (3 - k) + hi.b * k + 1) / 3;
  }
}

static GColor prv_panel_color(void) { return s_set.dark ? GColorWhite : GColorOxfordBlue; }
static GColor prv_text_color(void) { return s_set.dark ? GColorOxfordBlue : GColorWhite; }

// Keeps a bitmap loaded until another resource or colour is wanted
static void prv_use(GBitmap **slot, uint32_t *current, uint32_t id, GColor lo, GColor hi) {
  const uint32_t key = id << 16 | lo.argb << 8 | hi.argb;
  if (*slot && *current == key) { return; }
  if (*slot) { gbitmap_destroy(*slot); }
  *slot = gbitmap_create_with_resource(id);
  prv_recolor(*slot, lo, hi);
  *current = key;
}

static void prv_free(GBitmap **slot) {
  if (*slot) { gbitmap_destroy(*slot); }
  *slot = NULL;
}

// The panel and its glyphs change colour only with the theme
static void prv_load_panel_art(void) {
  prv_free(&s_slab);
  s_slab = gbitmap_create_with_resource(RESOURCE_ID_SLAB);
  prv_recolor(s_slab, prv_panel_color(), prv_panel_color());
  for (int size = 0; size < 2; size++) {
    for (int i = 0; i < GLYPH_COUNT; i++) {
      prv_free(&s_glyph[size][i]);
      s_glyph[size][i] = gbitmap_create_with_resource((size ? RESOURCE_ID_GB00 : RESOURCE_ID_GA00) + i);
      prv_recolor(s_glyph[size][i], prv_text_color(), prv_text_color());
    }
  }
}

static void prv_blit(GContext *ctx, const GBitmap *bmp, int cx, int cy) {
  if (!bmp) { return; }
  GSize size = gbitmap_get_bounds(bmp).size;
  graphics_context_set_compositing_mode(ctx, GCompOpSet);
  graphics_draw_bitmap_in_rect(ctx, bmp, GRect(cx - size.w / 2, cy - size.h / 2, size.w, size.h));
}

// ---------- scene ----------

static void prv_stripe(GContext *ctx, uint32_t hex, int v, int h) {
  GPoint pts[4];
  const int us[4] = {-190, 190, 190, -190};
  const int vs[4] = {v, v, v + h, v + h};
  for (int i = 0; i < 4; i++) {
    pts[i].x = CX + (us[i] * COS_Q16 - vs[i] * SIN_Q16) / 65536;
    pts[i].y = CY + (us[i] * SIN_Q16 + vs[i] * COS_Q16) / 65536;
  }
  GPath path = {.num_points = 4, .points = pts};
  graphics_context_set_fill_color(ctx, GColorFromHEX(hex));
  gpath_draw_filled(ctx, &path);
}

static bool prv_italian(void) { return strncmp(i18n_get_system_locale(), "it", 2) == 0; }

static uint32_t prv_label_id(int kind, int wday) {
  switch (kind) {
    case SLAB_DATE: return (prv_italian() ? RESOURCE_ID_WIT0 : RESOURCE_ID_WEN0) + wday;
    case SLAB_BATTERY: return RESOURCE_ID_LBAT;
    case SLAB_STEPS: return prv_italian() ? RESOURCE_ID_LSTIT : RESOURCE_ID_LSTEN;
    default: return RESOURCE_ID_LBPM;
  }
}

static int prv_text_width(const char *text, int size) {
  int total = 0;
  for (const char *c = text; *c; c++) { total += GLYPH_W[size][strchr(GLYPHS, *c) - GLYPHS]; }
  return total;
}

static void prv_panel(GContext *ctx, int which, int wday, int x, int y) {
  if (s_set.slab[which] == SLAB_NONE) { return; }
  prv_blit(ctx, s_slab, x, y);
  prv_use(&s_label[which], &s_label_key[which], prv_label_id(s_set.slab[which], wday), prv_text_color(), prv_text_color());
  prv_blit(ctx, s_label[which], x, y - 12);
  const char *text = s_value[which];
  int size = 0, total = prv_text_width(text, 0);
  if (total > 420) { size = 1; total = prv_text_width(text, 1); } // too wide for the panel
  int along = -total / 2; // tenths of a pixel from the centre, the baseline climbs 1 in 10
  for (const char *c = text; *c; c++) {
    const int g = strchr(GLYPHS, *c) - GLYPHS;
    const int mid = along + GLYPH_W[size][g] / 2;
    prv_blit(ctx, s_glyph[size][g], x + 2 + (mid + 1000) / 10 - 100, y + 11 - ((mid + 1005) / 100 - 10));
    along += GLYPH_W[size][g];
  }
}

static void prv_scene(GContext *ctx, const Face *f, bool small, int slide) {
  const uint32_t *c = PALETTES[s_set.soft][f->palette];
  const bool dark = s_set.dark;
  const int flip = f->palette % 2 ? 1 : -1;
  graphics_context_set_fill_color(ctx, dark ? GColorOxfordBlue : GColorFromHEX(c[0]));
  graphics_fill_rect(ctx, layer_get_bounds(s_layer), 0, GCornerNone);
  prv_stripe(ctx, dark ? 0x000000 : c[1], -34 + flip * 16, 86); // overlaps its neighbours, so no seam shows
  prv_stripe(ctx, c[2], 48 + flip * 16, 26);
  prv_stripe(ctx, c[3], -42 + flip * 16, 12);
  prv_stripe(ctx, dark ? c[0] : 0xFFFFFF, -88 + flip * 10, 14);

  int hour = f->hour;
  if (!clock_is_24h_style()) { hour = hour % 12 ? hour % 12 : 12; }
  const int value[4] = {hour / 10, hour % 10, f->minute / 10, f->minute % 10};
  // Digit centres: full screen, and with Timeline Quick View open
#if defined(PBL_ROUND)
  static const uint8_t X[2][4] = {{92, 158, 102, 168}, {102, 150, 110, 158}};
  static const uint8_t Y[2][4] = {{82, 75, 185, 178}, {55, 50, 124, 119}};
  static const uint8_t PANEL[2][2] = {{218, 91}, {205, 86}};
  static const uint8_t LOWER[2] = {38, 167};
#else
  static const uint8_t X[2][4] = {{46, 112, 88, 155}, {36, 86, 72, 122}};
  static const uint8_t Y[2][4] = {{66, 59, 167, 160}, {50, 45, 127, 122}};
  static const uint8_t PANEL[2][2] = {{178, 35}, {178, 35}};
  static const uint8_t LOWER[2] = {24, 180};
#endif
  const int dx = slide * COS_Q16 / 65536, dy = slide * SIN_Q16 / 65536;
  for (int i = 0; i < 4; i++) {
    // Dark theme: white hours, minutes in the main colour of the palette
    const GColor fill = dark && i > 1 ? GColorFromHEX(c[0]) : GColorWhite;
    prv_use(&s_digit[i], &s_digit_key[i], DIGITS[small][dark ? 1 : i / 2][value[i]], GColorOxfordBlue, fill);
    prv_blit(ctx, s_digit[i], X[small][i] + (i < 2 ? dx : -dx), Y[small][i] + (i < 2 ? dy : -dy));
  }
  prv_panel(ctx, 0, f->wday, PANEL[small][0], PANEL[small][1]);
  if (!small) { prv_panel(ctx, 1, f->wday, LOWER[0], LOWER[1]); }
}

// Copy of the framebuffer, taken before the blades start
static void prv_copy_screen(GContext *ctx, GRect b) {
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (!fb) { return; }
  for (int y = 0; y < b.size.h; y++) {
    // Round displays only store the visible part of each row
    const GBitmapDataRowInfo info = gbitmap_get_data_row_info(fb, y);
    memcpy(s_old + y * b.size.w + info.min_x, info.data + info.min_x, info.max_x - info.min_x + 1);
  }
  graphics_release_frame_buffer(ctx, fb);
}

// Behind each blade the new scene stays, ahead of it the old one is put back
static void prv_blades(GContext *ctx, GRect b, float p) {
  int front[BANDS];
  uint8_t tint[BANDS];
  for (int i = 0; i < BANDS; i++) {
    front[i] = (int)(-250 + 430 * prv_in_out(prv_seg(p, i * 0.07f, 0.5f + i * 0.07f)));
    tint[i] = GColorFromHEX(PALETTES[s_set.soft][s_to.palette][(i + 1) % 4]).argb;
  }
  const uint8_t edge = s_set.dark ? GColorBlack.argb : GColorOxfordBlue.argb, white = GColorWhite.argb;
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (!fb) { return; }
  for (int y = 0; y < b.size.h; y++) {
    const GBitmapDataRowInfo info = gbitmap_get_data_row_info(fb, y);
    uint8_t *row = info.data;
    const uint8_t *old = s_old + y * b.size.w;
    int32_t u = (info.min_x - CX) * COS_Q16 + (y - CY) * SIN_Q16;
    int32_t v = (CX - info.min_x) * SIN_Q16 + (y - CY) * COS_Q16 + ((BANDS * BAND_H / 2) << 16);
    for (int x = info.min_x; x <= info.max_x; x++, u += COS_Q16, v -= SIN_Q16) {
      int band = (v >> 16) / BAND_H;
      band = band < 0 ? 0 : band >= BANDS ? BANDS - 1 : band;
      const int along = u >> 16;
      const int d = (band % 2 ? -along : along) - front[band];
      if (d < 0) { continue; }
      row[x] = d < 16 ? edge : d < 50 ? tint[band] : d < 58 ? white : old[x];
    }
  }
  graphics_release_frame_buffer(ctx, fb);
}

static void prv_update(Layer *layer, GContext *ctx) {
  const GRect b = layer_get_bounds(layer);
  const bool small = layer_get_unobstructed_bounds(layer).size.h < b.size.h;
  if (!s_animating || !s_old || small) {
    prv_scene(ctx, &s_to, small, 0);
    return;
  }
  if (s_capture) {
    prv_scene(ctx, &s_from, false, 0);
    prv_copy_screen(ctx, b);
    s_capture = false;
  }
  prv_scene(ctx, &s_to, false, (int)((1 - prv_back(prv_seg(s_p, 0.35f, 1))) * 110));
  prv_blades(ctx, b, s_p);
}

// ---------- animation ----------

static void prv_anim_update(Animation *anim, const AnimationProgress progress) {
  s_p = (float)progress / ANIMATION_NORMALIZED_MAX;
  layer_mark_dirty(s_layer);
}
static void prv_anim_stopped(Animation *anim, bool finished, void *context) {
  s_animating = false;
  s_anim = NULL;
  free(s_old);
  s_old = NULL;
  layer_mark_dirty(s_layer);
}
static const AnimationImplementation ANIM = {.update = prv_anim_update};

static void prv_cut(void) {
  if (s_anim) { animation_unschedule(s_anim); }
  const GRect b = layer_get_bounds(s_layer);
  s_old = malloc(b.size.w * b.size.h);
  if (!s_old) { layer_mark_dirty(s_layer); return; }
  s_capture = true;
  s_animating = true;
  s_p = 0;
  s_anim = animation_create();
  animation_set_implementation(s_anim, &ANIM);
  static const uint16_t MS[] = {700, 1200, 2000};
  animation_set_duration(s_anim, MS[s_set.speed]);
  animation_set_curve(s_anim, AnimationCurveLinear);
  animation_set_handlers(s_anim, (AnimationHandlers) {.stopped = prv_anim_stopped}, NULL);
  animation_schedule(s_anim);
}

// ---------- app ----------

static Face prv_face(time_t t) {
  const struct tm *tm = localtime(&t);
  const int palette = s_set.palette ? s_set.palette - 1 : (tm->tm_hour * 60 + tm->tm_min) % 6;
  return (Face) {tm->tm_hour, tm->tm_min, tm->tm_wday, tm->tm_mday, palette};
}

static void prv_read_panels(void) {
  for (int i = 0; i < 2; i++) {
    char *out = s_value[i];
    const size_t n = sizeof(s_value[i]);
    int v;
    switch (s_set.slab[i]) {
      case SLAB_DATE:
        snprintf(out, n, "%d", s_to.mday);
        break;
      case SLAB_BATTERY:
        v = battery_state_service_peek().charge_percent;
        snprintf(out, n, v < 100 ? "%d%%" : "%d", v);
        break;
      case SLAB_STEPS:
        v = (int)health_service_sum_today(HealthMetricStepCount);
        if (v < 1000) { snprintf(out, n, "%d", v); }
        else if (v < 10000) { snprintf(out, n, "%d.%dk", v / 1000, v % 1000 / 100); }
        else { snprintf(out, n, "%dk", v / 1000); }
        break;
      case SLAB_HEART:
        v = (int)health_service_peek_current_value(HealthMetricHeartRateBPM);
        if (v > 0 && v < 1000) { snprintf(out, n, "%d", v); } else { strcpy(out, "--"); }
        break;
      default:
        out[0] = 0;
    }
  }
}

static void prv_tick(struct tm *tick_time, TimeUnits units) {
  s_from = s_to;
  s_to = prv_face(time(NULL));
  prv_read_panels();
  const bool cut = s_set.animation == ANIMATE_MINUTE || (s_set.animation == ANIMATE_HOUR && s_to.minute == 0);
  if (cut) { prv_cut(); } else { layer_mark_dirty(s_layer); }
}

static void prv_battery(BatteryChargeState state) {
  prv_read_panels();
  layer_mark_dirty(s_layer);
}

static void prv_health(HealthEventType event, void *context) {
  if (event == HealthEventSleepUpdate) { return; }
  char before[sizeof(s_value)];
  memcpy(before, s_value, sizeof(s_value));
  prv_read_panels();
  if (memcmp(before, s_value, sizeof(s_value))) { layer_mark_dirty(s_layer); }
}

static void prv_shake(AccelAxisType axis, int32_t direction) {
  if (s_animating) { return; }
  s_from = s_to;
  prv_cut();
}

static void prv_connection(bool connected) {
  if (!connected && !quiet_time_is_active()) { vibes_double_pulse(); }
}

static bool prv_shows(int kind) { return s_set.slab[0] == kind || s_set.slab[1] == kind; }

// Subscribes only to what the settings need, to spare the battery
static void prv_apply_settings(void) {
  s_set.palette = s_set.palette > 6 ? 0 : s_set.palette;
  s_set.soft = s_set.soft ? 1 : 0;
  s_set.speed = s_set.speed > 2 ? 1 : s_set.speed;
  for (int i = 0; i < 2; i++) {
    if (s_set.slab[i] > SLAB_HEART || PBL_IF_ROUND_ELSE(s_set.slab[i] == SLAB_HEART, false)) { s_set.slab[i] = SLAB_NONE; }
  }
  battery_state_service_unsubscribe();
  if (prv_shows(SLAB_BATTERY)) { battery_state_service_subscribe(prv_battery); }
  health_service_events_unsubscribe();
  if (prv_shows(SLAB_STEPS) || prv_shows(SLAB_HEART)) { health_service_events_subscribe(prv_health, NULL); }
  accel_tap_service_unsubscribe();
  if (s_set.shake) { accel_tap_service_subscribe(prv_shake); }
  connection_service_unsubscribe();
  if (s_set.bt_vibe) { connection_service_subscribe((ConnectionHandlers) {.pebble_app_connection_handler = prv_connection}); }
  prv_load_panel_art();
  s_to = prv_face(time(NULL));
  prv_read_panels();
}

static void prv_read_setting(DictionaryIterator *iter, uint32_t key, uint8_t *out) {
  const Tuple *t = dict_find(iter, key);
  if (t) { *out = (uint8_t)t->value->int32; }
}

static void prv_inbox(DictionaryIterator *iter, void *context) {
  if (s_anim) { animation_unschedule(s_anim); }
  prv_read_setting(iter, MESSAGE_KEY_Palette, &s_set.palette);
  prv_read_setting(iter, MESSAGE_KEY_Dark, &s_set.dark);
  prv_read_setting(iter, MESSAGE_KEY_Animation, &s_set.animation);
  prv_read_setting(iter, MESSAGE_KEY_Speed, &s_set.speed);
  prv_read_setting(iter, MESSAGE_KEY_TopSlab, &s_set.slab[0]);
  prv_read_setting(iter, MESSAGE_KEY_BottomSlab, &s_set.slab[1]);
  prv_read_setting(iter, MESSAGE_KEY_Shake, &s_set.shake);
  prv_read_setting(iter, MESSAGE_KEY_BtVibe, &s_set.bt_vibe);
  prv_read_setting(iter, MESSAGE_KEY_Soft, &s_set.soft);
  prv_apply_settings();
  persist_write_data(SETTINGS_KEY, &s_set, sizeof(s_set));
  s_from = s_to;
  if (s_set.animation != ANIMATE_NEVER) { prv_cut(); } else { layer_mark_dirty(s_layer); }
}

static void prv_unobstructed_change(AnimationProgress progress, void *context) {
  layer_mark_dirty(s_layer);
}

static void prv_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, prv_update);
  layer_add_child(root, s_layer);
  if (persist_exists(SETTINGS_KEY)) { persist_read_data(SETTINGS_KEY, &s_set, sizeof(s_set)); }
  prv_apply_settings();
  s_from = prv_face(time(NULL) - 60);
  if (s_set.animation != ANIMATE_NEVER) { prv_cut(); }
  app_message_register_inbox_received(prv_inbox);
  app_message_open(256, 64);
  tick_timer_service_subscribe(MINUTE_UNIT, prv_tick);
  unobstructed_area_service_subscribe((UnobstructedAreaHandlers) {.change = prv_unobstructed_change}, NULL);
}

static void prv_unload(Window *window) {
  tick_timer_service_unsubscribe();
  unobstructed_area_service_unsubscribe();
  if (s_anim) { animation_unschedule(s_anim); }
  battery_state_service_unsubscribe();
  health_service_events_unsubscribe();
  accel_tap_service_unsubscribe();
  connection_service_unsubscribe();
  for (int i = 0; i < 4; i++) { prv_free(&s_digit[i]); }
  for (int i = 0; i < 2; i++) {
    prv_free(&s_label[i]);
    for (int g = 0; g < GLYPH_COUNT; g++) { prv_free(&s_glyph[i][g]); }
  }
  prv_free(&s_slab);
  layer_destroy(s_layer);
}

int main(void) {
  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers) {.load = prv_load, .unload = prv_unload});
  window_stack_push(s_window, true);
  app_event_loop();
  window_destroy(s_window);
}
