#pragma once
// The three extra looks: Machine, Flood and Lens. The model, the input and the
// "Dial" look live in knob_ui.h. Large shapes are painted straight into the
// background bitmap, text and thin lines go through LVGL.

#include "esphome/components/font/font.h"
#include "knob_ui.h"

namespace knob {

class SkinUI : public UI {
 public:
  void begin(lv_obj_t *obj) override {
    this->radius_ = static_cast<uint16_t *>(heap_caps_malloc(PW * H * 2, MALLOC_CAP_SPIRAM));
    this->angle_ = static_cast<uint8_t *>(heap_caps_malloc(PW * H, MALLOC_CAP_SPIRAM));
    this->knob_ = static_cast<uint16_t *>(heap_caps_malloc(PW * H * 2, MALLOC_CAP_SPIRAM));
    if (this->radius_ == nullptr || this->angle_ == nullptr || this->knob_ == nullptr) {
      ESP_LOGE(TAG, "No memory for the skins");
      return;
    }
    // Polar coordinates around the knob, and its metal body.
    for (int y = 0; y < H; y++) {
      for (int x = PX; x < W; x++) {
        const int i = y * PW + x - PX;
        const float dx = x - CX, dy = y - CY, r = sqrtf(dx * dx + dy * dy);
        this->radius_[i] = (uint16_t) (r * 64);
        this->angle_[i] = (uint8_t) (std::min(1.0f, std::max(0.0f, (angle_of_(dx, dy) - PI_F / 2) / PI_F)) * 255);
        const float ux = dx + 60, uy = dy + 50, f = std::min(1.0f, std::max(0.0f, (sqrtf(ux * ux + uy * uy) - 10) / 125));
        const uint32_t c = r > 94 ? 0x000000 : f < 0.75f ? mix_(0x4A5250, 0x1C211F, f / 0.75f) : mix_(0x1C211F, 0x0C0F0E, (f - 0.75f) * 4);
        this->knob_[i] = dithered_(c, x, y);
      }
    }
    UI::begin(obj);
  }

 protected:
  static constexpr int PX = 180, PW = W - PX;  // the part of the screen with polar maps
  static constexpr uint32_t INK = 0x14110D, NIGHT = 0x0A0806, RED = 0xFF4326;
  enum { DIAL, MACHINE, FLOOD, LENS };

  bool alive_() const override {
    if (this->skin != FLOOD || clock_ms() - this->touched_ > 45000)
      return false;
    return this->level_ == ADJUST || (this->level_ == HOME && this->falling_() != 0);
  }
  int live_x_() const override {
    if (this->skin == MACHINE)
      return PX;
    if (this->skin == FLOOD)
      return this->voice_ == 3 ? 226 : 96;
    return this->skin == LENS ? PX - 4 : UI::live_x_();
  }

  void paint_background_() override {
    if (this->skin == MACHINE) {
      if (this->paint_glow_(1.25f))
        this->paint_knob_();
      if (this->voice_ > 0)
        this->paint_ribbons_();
    } else if (this->skin == FLOOD) {
      if (this->voice_ > 0)
        this->flood_voice_();
      else if (this->level_ == HOME)
        this->flood_sky_();
      else if (this->level_ == ADJUST)
        this->flood_level_();
      else
        this->flood_wipe_();
    } else if (this->skin == LENS) {
      this->fill_(0x060606);
      if (this->voice_ == 2)
        this->paint_aperture_();
    } else {
      UI::paint_background_();
    }
  }
  void draw_home_() override {
    this->skin == MACHINE ? this->machine_home_() : this->skin == FLOOD ? this->flood_home_()
                                                : this->skin == LENS    ? this->lens_home_()
                                                                        : UI::draw_home_();
  }
  void draw_wheel_() override {
    this->skin == MACHINE ? this->machine_wheel_() : this->skin == FLOOD ? this->flood_wheel_()
                                                 : this->skin == LENS    ? this->lens_wheel_()
                                                                         : UI::draw_wheel_();
  }
  void draw_adjust_() override {
    if (this->skin == FLOOD)  // the painter did it all: its text changes colour along the wave
      this->mode_dots_(this->entity(), INK);
    else
      this->skin == MACHINE ? this->machine_adjust_() : this->skin == LENS ? this->lens_adjust_() : UI::draw_adjust_();
  }
  void draw_voice_() override {
    this->skin == MACHINE ? this->machine_voice_() : this->skin == FLOOD ? this->flood_words_()
                                                 : this->skin == LENS    ? this->lens_voice_()
                                                                         : UI::draw_voice_();
  }

  // --- painting into the background ----------------------------------------------
  static float now_() { return (clock_ms() % 3600000) / 1000.0f; }
  static float angle_of_(float dx, float dy) {
    const float a = atan2f(dy, dx);
    return a < 0 ? a + 2 * PI_F : a;
  }
  static uint16_t rgb_(uint32_t c) { return ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x1F); }
  static uint16_t dithered_(float r, float g, float b, int x, int y) {
    const float d = (BAYER[(y & 3) * 4 + (x & 3)] + 0.5f) / 16.0f;
    return (std::min(31, (int) (r * 31 / 255 + d)) << 11) | (std::min(63, (int) (g * 63 / 255 + d)) << 5) |
           std::min(31, (int) (b * 31 / 255 + d));
  }
  static uint16_t dithered_(uint32_t c, int x, int y) { return dithered_((c >> 16) & 255, (c >> 8) & 255, c & 255, x, y); }
  static uint16_t blend_(uint16_t under, uint16_t over, float f) {
    const int k = (int) (std::min(1.0f, std::max(0.0f, f)) * 32);
    const uint32_t a = (under | (under << 16)) & 0x07E0F81F, b = (over | (over << 16)) & 0x07E0F81F;
    const uint32_t m = ((a * (32 - k) + b * k) >> 5) & 0x07E0F81F;
    return (uint16_t) (m | (m >> 16));
  }
  void fill_(uint32_t c) { std::fill_n(this->bg_, W * H, rgb_(c)); }
  void disc_(float cx, float cy, float r, uint32_t c, float a = 1) {
    const uint16_t color = rgb_(c);
    for (int y = std::max(0, (int) (cy - r)); y <= std::min(H - 1, (int) (cy + r) + 1); y++) {
      const float dy = y - cy;
      if (fabsf(dy) >= r)
        continue;
      const float half = sqrtf(r * r - dy * dy), left = cx - half, right = cx + half;
      uint16_t *o = this->bg_ + y * W;
      for (int x = std::max(0, (int) floorf(left)); x <= std::min(W - 1, (int) ceilf(right)); x++) {
        const float cover = std::min(1.0f, std::min(x + 0.5f - left, right - x + 0.5f)) * a;
        o[x] = cover >= 1 ? color : blend_(o[x], color, cover);
      }
    }
  }
  // Text with a colour that may depend on the place: pick(x, y).
  template<typename F> void paint_text_(const std::string &s, int x, int baseline, const lv_font_t *font, F pick) {
    auto *f = static_cast<const esphome::font::Font *>(font->dsc);
    const int top = baseline - (font->line_height - font->base_line);
    for (size_t i = 0; i < s.size();) {
      uint32_t cp = (uint8_t) s[i++];
      int more = cp >= 0xF0 ? 3 : cp >= 0xE0 ? 2 : cp >= 0xC0 ? 1 : 0;
      if (more)
        cp &= 0x3F >> more;
      while (more-- > 0 && i < s.size())
        cp = (cp << 6) | (s[i++] & 0x3F);
      const auto *g = f->find_glyph(cp);
      if (g == nullptr)
        continue;
      for (int n = 0; n < g->width * g->height; n++) {  // 4 bits per pixel, rows are not padded
        const int a = n & 1 ? g->data[n >> 1] & 15 : g->data[n >> 1] >> 4;
        const int px = x + g->offset_x + n % g->width, py = top + g->offset_y + n / g->width;
        if (a == 0 || px < 0 || px >= W || py < 0 || py >= H)
          continue;
        uint16_t &o = this->bg_[py * W + px];
        o = a == 15 ? pick(px, py) : blend_(o, pick(px, py), a / 15.0f);
      }
      x += g->advance;
    }
  }

  // --- shared drawing ---------------------------------------------------------------
  void ring_(float cx, float cy, float r, int width, uint32_t color, float a, float from, float to, bool round = false) {
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.center.x = (int) cx + this->dx_;
    d.center.y = (int) cy;
    d.radius = (int) (r + width / 2.0f);
    d.width = width;
    d.start_angle = (int) lroundf(from * 180 / PI_F);
    d.end_angle = (int) lroundf(to * 180 / PI_F);
    if (d.end_angle <= d.start_angle)
      return;
    d.color = lv_color_hex(color);
    d.opa = this->opa_(a);
    d.rounded = round;
    lv_draw_arc(this->layer_, &d);
  }
  void box_(int x, int y, int w, int h, int r, uint32_t color, float a) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = r;
    d.bg_color = lv_color_hex(color);
    d.bg_opa = this->opa_(a);
    lv_area_t area = {x + this->dx_, y, x + this->dx_ + w - 1, y + h - 1};
    lv_draw_rect(this->layer_, &d, &area);
  }
  void text_right_(const std::string &s, int right, int y, const lv_font_t *font, uint32_t color, float a = 1, int max = 0) {
    const std::string v = max > 0 ? fit_(s, font, max) : s;
    this->text_(v, right - width_(v, font), y, font, color, a);
  }
  // True when the bottom of the clock screen is taken by something more urgent.
  bool home_notice_(int x, int y) {
    if (!this->connected)
      this->text_(this->t("Connecting to Home Assistant"), x, y, this->body, 0xFFC24B, 1, 205);
    else if (!this->notice.empty())
      this->text_(this->notice, x, y, this->label, 0xFFB347, 1, 205);
    else
      return false;
    return true;
  }
  uint32_t accent_(Entity *e) {
    if (e->domain == CLIMATE) {  // cold blue, comfortable amber, hot orange
      const float f = std::min(2.0f, std::max(0.0f, (this->value_ - 14) / 4.5f));
      return f < 1 ? mix_(0x5FA8F0, 0xFFC24B, f) : mix_(0xFFC24B, 0xFF6A3D, f - 1);
    }
    return this->color_(e);
  }
  float voice_blend_() const { return smooth_((clock_ms() - this->voice_since_) / 450.0f); }

  // --- 2: Machine ---------------------------------------------------------------------
  void paint_knob_() {
    for (int y = 0; y < H; y++) {
      for (int x = PX; x < W; x++) {
        const int i = y * PW + x - PX, r = this->radius_[i];
        if (r < 99 * 64)
          this->bg_[y * W + x] = r <= 98 * 64 ? this->knob_[i] : blend_(this->bg_[y * W + x], this->knob_[i], (99 * 64 - r) / 64.0f);
      }
    }
  }
  static float ribbon_(int phase, int k, float a, float t) {
    const float e = sinf(a * PI_F), i = a * 60;
    if (phase == 1)
      return e * 26 * (0.4f + 0.6f * fabsf(sinf(t * 4 + k))) * (0.5f + 0.5f * sinf(i * (0.32f + k * 0.09f) + t * (5 + k)));
    if (phase == 2)
      return e * 34 * (0.5f + 0.5f * sinf(i * (0.16f + k * 0.05f) + t * (k % 2 ? -3.1f : 2.4f) + k * 2));
    if (phase == 3)
      return e * 18 * (0.5f + 0.5f * sinf(i * 0.4f + t * (4 + k) + k));
    return e * 3;
  }
  static uint32_t ribbon_color_(int phase, int k, float t) {
    return phase == 2 ? aurora_(k * 0.27f - t * 0.18f) : mix_(voice_color_(phase), 0xFFFFFF, k * 0.12f);
  }
  void paint_ribbons_() {
    const float t = now_(), blend = this->voice_blend_();
    const int before = this->voice_before_ > 0 ? this->voice_before_ : this->voice_;
    static float edge[3][256];
    float rgb[3][3];
    for (int k = 0; k < 3; k++) {
      const uint32_t c = mix_(ribbon_color_(before, k, t), ribbon_color_(this->voice_, k, t), blend);
      for (int j = 0; j < 3; j++)
        rgb[k][j] = ((c >> (16 - 8 * j)) & 255) * 0.36f;
      for (int a = 0; a < 256; a++)
        edge[k][a] = 107 + ribbon_(before, k, a / 255.0f, t) * (1 - blend) + ribbon_(this->voice_, k, a / 255.0f, t) * blend;
    }
    const float base[3] = {7, 10, 9}, strength = this->bg_alpha_ / 64.0f / 255.0f;
    float top[3];
    for (int j = 0; j < 3; j++)
      top[j] = (float) ((this->bg_color_ >> (16 - 8 * j)) & 255) - base[j];
    for (int y = 0; y < H; y++) {
      for (int x = PX; x < W; x++) {
        const int i = y * PW + x - PX;
        const int raw = this->radius_[i];
        if (raw < 98 * 64 || raw > 144 * 64)
          continue;
        const float r = raw / 64.0f, m = this->mask_[y * W + x] * strength;
        float v[3] = {base[0] + top[0] * m, base[1] + top[1] * m, base[2] + top[2] * m};
        for (int k = 0; k < 3; k++) {
          const float cover = std::min(1.0f, edge[k][this->angle_[i]] - r);
          if (cover > 0) {
            for (int j = 0; j < 3; j++)
              v[j] = std::min(255.0f, v[j] + rgb[k][j] * cover);
          }
        }
        this->bg_[y * W + x] = dithered_(v[0], v[1], v[2], x, y);
      }
    }
  }
  void knurls_(float turn, uint32_t rim, float strength = 1) {
    for (int i = 0; i < 90; i++) {
      const float a = fmodf(i / 90.0f * 2 * PI_F + turn + 200 * PI_F, 2 * PI_F);
      if (cosf(a) > -0.25f)
        continue;
      const float l = cosf(a - PI_F * 1.18f);
      this->ray_(a, 85, 93, 2, l > 0.2f ? mix_(0x5B6562, 0xDFE8E4, std::min(1.0f, l * l * l)) : 0x2A302E);
    }
    this->ring_(CX, CY, 98, 2, rim, 0.9f * strength, 1.95f, 4.33f);
    this->ring_(CX, CY, 101, 3, rim, 0.28f * strength, 1.95f, 4.33f);
    this->ring_(CX, CY, 105, 5, rim, 0.1f * strength, 1.95f, 4.33f);
  }
  void machine_home_() {
    const float s = std::max(0, this->second) / 60.0f, from = PI_F - 1.02f;
    this->knurls_(-s * 2 * PI_F, 0x7FE3C2);
    for (int i = 0; i < 13; i++)
      this->ray_(from + i * 0.17f, 114, i % 3 ? 117 : 121, 2, 0xFFFFFF, 0.35f);
    this->ring_(CX, CY, 114, 3, 0x7FE3C2, 1, from, from + s * 2.04f);
    this->dot_(CX + 114 * cosf(from + s * 2.04f) + this->dx_, CY + 114 * sinf(from + s * 2.04f), 4, 0xFFFFFF);
    this->battery_stack_(293, CY);
    this->text_(this->date, 17, 26, this->body, 0xA9B8B2);
    this->text_(this->clock_text_(), 13, 87, this->clock, 0xFFFFFF);
    if (this->home_notice_(17, 132))
      return;
    int x = 17;
    auto chip = [&](const char *glyph, uint32_t color, const std::string &s) {
      const int w = width_(s, this->label) + 36;
      this->box_(x, 110, w, 30, 9, 0xFFFFFF, 0.09f);
      this->icon_(glyph, x + 15 + this->dx_, 125, this->icon_small, color, 1);
      this->text_(s, x + 28, 131, this->label, 0xFFFFFF);
      x += w + 6;
    };
    if (!this->temperature.empty())
      chip(this->weather_icon, 0xFFC24B, this->temperature);
    if (!this->lists_[LIGHT].empty())
      chip(INFO[LIGHT].icon, INFO[LIGHT].color, std::to_string(this->lights_on_()));
    if (!std::isnan(this->inside_()))
      chip(INFO[CLIMATE].icon, INFO[CLIMATE].color, this->degrees_(this->inside_()));
  }
  void machine_wheel_() {
    const bool top = this->level_ == DOMAINS;
    const int n = top ? this->doms_.size() : this->items_().size();
    Entity *now = top ? nullptr : this->entity();
    this->knurls_(-this->pos_ * 0.46f, top ? INFO[this->domain_()].color : now->on() ? this->color_(now) : 0x5B6562);
    for (int i = 0; i < n; i++) {
      const float d = this->offset_(i, n), far = fabsf(d);
      if (far > 1.6f)
        continue;
      const float a = PI_F - d * 0.5f, x = CX + 126 * cosf(a) + this->dx_, y = CY + 126 * sinf(a), s = std::max(0.0f, 1 - far);
      Entity *e = top ? nullptr : this->items_()[i];
      const Domain dom = top ? this->doms_[i] : e->domain;
      const uint32_t c = top ? INFO[dom].color : e->on() ? this->color_(e) : 0x8B9691;
      this->dot_(x, y, 12 + 12 * s, mix_(0x1A201E, c, s));
      this->icon_(this->glyph_(dom, e), x, y, s > 0.5f ? this->icon : this->icon_small, s > 0.5f ? 0x10130F : c, 1);
      if (s < 0.6f && far < 1.3f)
        this->text_right_(top ? this->t(INFO[dom].name) : e->name, (int) x - this->dx_ - 20, (int) y + 5, this->body, 0xFFFFFF,
                          0.55f * (1 - s), 185);
    }
    if (top) {
      this->text_(this->t(INFO[this->domain_()].name), 15, 89, this->fitting_(this->t(INFO[this->domain_()].name), 176), 0xFFFFFF);
      this->text_(this->summary_(this->domain_()), 17, 110, this->body, 0xC6D1CC);
      return;
    }
    this->name_(now->name, 15, 85, 0xFFFFFF, 176);
    std::string s = this->describe_(now);
    if (now->domain == CLIMATE)
      s = this->degrees_(now->value) + ", " + s;
    if (this->flash_until_ != 0)
      this->text_(this->t("Started"), 17, 108, this->label, 0x5FF0B0);
    else
      this->text_(s, 17, 108, this->body, 0xC6D1CC, 1, 180);
  }
  void machine_adjust_() {
    Entity *e = this->entity();
    const bool hue = e->domain == LIGHT && e->color_mode;
    const Reading r = this->reading_(e);
    const uint32_t c = this->accent_(e);
    const float f = r.live ? this->fraction_(e, this->value_) : 0, from = PI_F - 0.68f, span = 1.36f, to = from + f * span;
    this->knurls_(f * 3, r.live ? c : 0x5B6562, 0.35f + f * 0.65f);
    this->ring_(CX, CY, 119, 17, 0x000000, 0.55f, from, from + span, true);
    const float end = hue ? from + span : to;
    const int parts = 12;
    for (int i = 0; i < parts; i++) {
      const float a = from + (end - from) * i / parts, b = from + (end - from) * (i + 1) / parts;
      this->ring_(CX, CY, 119, 12, hue ? hue_(i * 359.0f / parts) : mix_(mix_(c, 0x1A1210, 0.55f), c, (i + 1.0f) / parts), 1, i ? a - 0.03f : a, b);
    }
    for (int i = 0; i < 11; i++)
      this->ray_(from + i * span / 10, 133, i % 5 ? 136 : 140, 2, 0xFFFFFF, i / 10.0f <= f + 0.01f ? 0.9f : 0.25f);
    if (e->domain == CLIMATE && !std::isnan(e->current))
      this->ray_(from + this->fraction_(e, e->current) * span, 131, 141, 3, 0x8FD0FF);
    const float x = CX + 119 * cosf(to) + this->dx_, y = CY + 119 * sinf(to);
    this->dot_(x, y, 13, c, 0.35f);
    this->dot_(x, y, 8, 0xFFFFFF);
    this->text_(e->name, 17, 28, this->label, 0xE8EEEB, 1, 195);
    this->draw_reading_(r, 12, 107, hue ? c : r.live ? 0xFFFFFF : 0x8B9691, c);
    this->text_(r.sub, 17, 134, this->body, 0xC6D1CC, 1, 180);
    this->mode_dots_(e, 0xFFFFFF);
  }
  void machine_voice_() {
    const float t = now_();
    const uint32_t c = voice_color_(this->voice_);
    this->knurls_(this->voice_ == 2 ? t * 1.4f : t * 0.2f, c);
    if (this->voice_ == 2) {
      for (int i = 0; i < 14; i++)
        this->ring_(CX, CY, 99, 4, aurora_(i / 14.0f - t * 0.5f), 1, 1.95f + i * 0.17f, 1.95f + (i + 1) * 0.17f);
    }
    this->draw_words_(c);
  }

  // --- 3: Flood ------------------------------------------------------------------------
  uint32_t flood_color_(int i) {
    if (this->level_ == DOMAINS)
      return INFO[this->doms_[i]].color;
    Entity *e = this->items_()[i];
    return e->on() ? this->color_(e) : mix_(this->color_(e), NIGHT, 0.84f);
  }
  bool flood_dark_() { return this->level_ == ENTITIES && !this->entity()->on(); }

  // The next colour grows out of the knob while turning.
  void flood_wipe_() {
    const int n = this->level_ == DOMAINS ? this->doms_.size() : this->items_().size();
    const float low = floorf(this->pos_ + 0.002f), f = std::max(0.0f, this->pos_ - low);
    this->fill_(this->flood_color_(wrap_((int) low, n)));
    if (f > 0.002f)
      this->disc_(CX, CY, f * 370, this->flood_color_(wrap_((int) low + 1, n)));
  }
  void flood_wheel_() {
    const bool top = this->level_ == DOMAINS;
    const int n = top ? this->doms_.size() : this->items_().size();
    Entity *e = top ? nullptr : this->entity();
    const bool dark = this->flood_dark_();
    const uint32_t ink = dark ? this->color_(e) : INK;
    for (int i = 0; i < n; i++) {
      const float d = this->offset_(i, n);
      if (fabsf(d) > 0.98f)
        continue;
      const char *glyph = this->glyph_(top ? this->doms_[i] : this->items_()[i]->domain, top ? nullptr : this->items_()[i]);
      const float y = CY + d * 165;
      if (!dark)
        this->icon_(glyph, 261 + this->dx_, y + 3, this->icon_huge, 0xFFFFFF, 0.4f);
      this->icon_(glyph, 257 + this->dx_, y, this->icon_huge, ink, 0.94f);
    }
    if (top) {
      this->text_(this->t(INFO[this->domain_()].name), 15, 84, this->fitting_(this->t(INFO[this->domain_()].name), 184), ink);
      this->text_(this->summary_(this->domain_()), 17, 110, this->body, ink);
    } else {
      this->text_(this->t(INFO[e->domain].name), 17, 30, this->label, ink);
      this->name_(e->name, 15, 86, ink, 182);
      this->text_(this->flash_until_ ? this->t("Started") : this->describe_(e), 17, 112, this->body, ink, 1, 182);
      if (e->domain == CLIMATE)
        this->text_(this->degrees_(e->value), 16, 148, this->voice_font, ink);
    }
    if (n < 2 || n > 14 || (!top && e->domain == CLIMATE))
      return;
    for (int i = 0; i < n; i++) {
      const bool now = i == (top ? this->dom_ : this->ent_);
      this->dot_(20 + i * 12 + this->dx_, 150, now ? 4 : 2.5f, ink, now ? 1 : 0.45f);
    }
  }
  // The screen fills up like a vessel; text changes colour at the waterline.
  void flood_level_() {
    Entity *e = this->entity();
    const Reading r = this->reading_(e);
    const bool hue = e->domain == LIGHT && e->color_mode;
    const uint32_t c = this->accent_(e), dark = mix_(c, NIGHT, 0.86f), back = mix_(c, NIGHT, 0.6f), deep = e->domain == SYSTEM ? mix_(c, 0x000000, 0.15f) : mix_(c, 0xC2185B, 0.18f);
    const float t = now_(), f = hue ? 0.72f : r.live ? this->fraction_(e, this->value_) : 0, level = H - 4 - f * (H - 8);
    static float front[W], behind[W];
    float high = H, low = 0;
    for (int x = 0; x < W; x++) {
      front[x] = level + 5 * sinf(x * 0.028f + t * 2) + 2.5f * sinf(x * 0.051f - t * 2.7f);
      behind[x] = level - 7 + 5 * sinf(x * 0.028f + t * 2 + 2.6f) + 2.5f * sinf(x * 0.051f - t * 2.7f - 3.5f);
      high = std::min(high, std::min(front[x], behind[x]));
      low = std::max(low, front[x]);
    }
    const uint16_t dark16 = rgb_(dark), back16 = rgb_(back);
    for (int y = 0; y < H; y++) {
      uint16_t *o = this->bg_ + y * W, row[4];
      const uint32_t water = mix_(c, deep, std::min(1.0f, std::max(0.0f, (y - level) / (H - level + 1))));
      for (int x = 0; x < 4; x++)
        row[x] = dithered_(water, x, y);
      const bool above = y < high - 1, below = y > low + 1;
      for (int x = 0; x < W; x++) {
        if (above) {
          o[x] = dark16;
        } else if (below) {
          o[x] = row[x & 3];
        } else {
          uint16_t p = blend_(dark16, back16, y - behind[x] + 0.5f);
          o[x] = blend_(p, row[x & 3], y - front[x] + 0.5f);
        }
      }
    }
    for (int i = 1; i < 10; i++) {
      const int y = H - 4 - i * (H - 8) / 10, w = i % 5 ? 12 : 20;
      for (int x = W - w; x < W; x++)
        this->bg_[y * W + x] = this->bg_[(y + 1) * W + x] = blend_(this->bg_[y * W + x], rgb_(y > level ? INK : c), 0.55f);
    }
    const uint16_t ink = rgb_(INK), light = rgb_(r.live ? c : 0x9A948C);
    auto pick = [&](int x, int y) { return y >= front[x] ? ink : light; };
    this->paint_text_(fit_(e->name, this->label, 270), 17, 30, this->label, pick);
    if (r.word) {
      this->paint_text_(r.big, 15, 104, this->fitting_(r.big, 270), pick);
    } else {
      this->paint_text_(r.big, 11, 118, this->huge, pick);
      const bool degree = r.unit != "%";
      this->paint_text_(r.unit, 11 + width_(r.big, this->huge) + (degree ? 1 : 6), 118, degree ? this->huge : this->title, pick);
    }
    this->paint_text_(fit_(r.sub, this->body, 270), 17, 146, this->body, pick);
  }

  // 1 rain, 2 snow, 0 dry
  int falling_() const {
    if (this->sky.find("snow") != std::string::npos)
      return 2;
    return this->sky == "rainy" || this->sky == "pouring" || this->sky == "hail" || this->sky == "lightning-rainy" ? 1 : 0;
  }
  // A small landscape: the sky follows the sun, the weather fills it.
  void flood_sky_() {
    const float t = now_();
    int part;  // 0 night, 1 dusk or dawn, 2 day
    if (!std::isnan(this->elevation))
      part = this->elevation > 6 ? 2 : this->elevation > -7 ? 1 : 0;
    else
      part = this->hour >= 8 && this->hour < 17 ? 2 : (this->hour >= 6 && this->hour < 20) ? 1 : 0;
    static const uint32_t TOP[3] = {0x0D1B46, 0x5A4FA3, 0x2F8ADB}, LOW[3] = {0x4A4F9E, 0xFF9A6B, 0xA9D8F8};
    const bool clear = this->sky == "sunny" || this->sky == "clear-night" || this->sky.empty(), partly = this->sky == "partlycloudy" || this->sky.rfind("windy", 0) == 0;
    uint32_t up = TOP[part], down = LOW[part];
    if (!clear && !partly) {  // overcast
      up = mix_(up, 0x39424F, 0.55f);
      down = mix_(down, 0x7D8894, 0.5f);
    }
    for (int y = 0; y < H; y++) {
      const uint32_t c = mix_(up, down, y / (float) H);
      uint16_t row[4], *o = this->bg_ + y * W;
      for (int x = 0; x < 4; x++)
        row[x] = dithered_(c, x, y);
      for (int x = 0; x < W; x++)
        o[x] = row[x & 3];
    }
    if (clear || partly) {
      if (part == 0) {
        for (int i = 0; i < 16; i++)
          this->disc_(5 + (i * 83) % 310, 6 + (i * 37) % 84, i % 4 ? 1.0f : 1.5f, 0xFFFFFF, 0.45f + 0.35f * sinf(t + i));
        this->disc_(270, 62, 22, 0xF4F0DA);
        this->disc_(261, 56, 19, mix_(up, down, 0.24f));
      } else {
        this->disc_(270, part == 2 ? 62 : 92, 24, part == 2 ? 0xFFD95E : 0xFFE3A6);
      }
    }
    const uint32_t cloud = mix_(down, 0xFFFFFF, part == 2 ? 0.8f : 0.28f);
    const int clouds = clear ? 0 : partly ? 2 : 5;
    for (int i = 0; i < clouds; i++) {
      const float k = i % 2 ? 1.0f : 0.72f, x = fmodf(t * (0.6f + 0.25f * i) + 236 + i * 97, 420) - 60, y = (i > 1 ? 30 + i * 13 : 92 + i * 12);
      static const int8_t PUFF[4][3] = {{0, 0, 13}, {16, -7, 17}, {36, 0, 14}, {18, 4, 13}};
      if (i > 1 && x < 235 && x > -45)
        continue;  // keep the clock readable
      for (const auto &p : PUFF)
        this->disc_(x + p[0] * k, y + p[1] * k, p[2] * k, cloud);
    }
    static const struct {
      float y, a, f, p;
    } HILL[2] = {{118, 11, 0.017f, 1}, {134, 8, 0.024f, 3.4f}};
    for (int h = 0; h < 2; h++) {
      const uint16_t c = rgb_(h ? mix_(up, 0x0E2030, 0.7f) : mix_(down, 0x1C3A52, 0.55f));
      for (int x = 0; x < W; x++) {
        const float edge = HILL[h].y + HILL[h].a * sinf(x * HILL[h].f + HILL[h].p);
        const int y0 = (int) edge;
        this->bg_[y0 * W + x] = blend_(this->bg_[y0 * W + x], c, y0 + 1 - edge);
        for (int y = y0 + 1; y < H; y++)
          this->bg_[y * W + x] = c;
      }
    }
    const int fall = this->falling_();
    for (int i = 0; fall && i < 44; i++) {
      const float speed = fall == 1 ? 210 + (i % 5) * 22 : 24 + (i % 5) * 6;
      const float y = fmodf(t * speed + i * 61, H + 14) - 10;
      const float x = fmodf(i * 53.0f + (fall == 2 ? 8 * sinf(t + i) : -y * 0.18f) + 640, W);
      if (fall == 2) {
        this->disc_(x, y, 1.2f + i % 3 * 0.5f, 0xFFFFFF, 0.8f);
      } else {
        for (int j = 0; j < 9; j++) {
          const int px = (int) (x - j * 0.18f), py = (int) y + j;
          if (px >= 0 && px < W && py >= 0 && py < H)
            this->bg_[py * W + px] = blend_(this->bg_[py * W + px], 0xDF1F, 0.5f);
        }
      }
    }
  }
  void flood_home_() {
    if (this->battery_level_ >= 0) {  // the sky can be of any colour
      const int w = this->battery_width_() + 22 + width_(std::to_string(this->battery_level_) + "%", this->label);
      this->box_(W - 8 - w, 9, w, 22, 11, 0x07111C, 0.55f);
    }
    this->battery_line_(W - 16, 20);
    this->text_(this->date, 17, 25, this->label, 0xFFFFFF);
    this->text_(this->clock_text_(), 12, 83, this->clock, 0xFFFFFF);
    if (this->home_notice_(17, 157))
      return;
    const std::string lights = std::to_string(this->lights_on_());
    int right = W - 16;
    if (!this->lists_[LIGHT].empty()) {
      this->text_right_(lights, right, 157, this->label, 0xFFD95E);
      right -= width_(lights, this->label) + 14;
      this->icon_(INFO[LIGHT].icon, right + this->dx_, 151, this->icon_small, 0xFFD95E, 1);
      right -= 16;
    }
    this->text_(this->temperature, 16, 158, this->voice_font, 0xFFFFFF);
    const int x = 24 + width_(this->temperature, this->voice_font);
    const size_t comma = this->weather.find(", ");
    this->text_(comma == std::string::npos ? "" : this->weather.substr(comma + 2), x, 157, this->body, 0xFFFFFF, 1, right - x);
  }
  static uint32_t flood_ground_(int phase) {
    return phase == 1 ? 0x0B3148 : phase == 2 ? 0x2A1A5E : phase == 3 ? 0x22C98A : phase == 4 ? 0xE5484D : 0x070A09;
  }
  void flood_voice_() {
    const float t = now_(), k = this->voice_blend_();
    this->fill_(mix_(flood_ground_(this->voice_before_), flood_ground_(this->voice_), k));
    if (this->voice_ == 1) {
      for (int i = 4; i >= 0; i--) {
        const float r = 60 + i * 38 + (10 + i * 5) * fabsf(sinf(t * 4.2f - i * 0.8f) * sinf(t * 1.7f + i));
        this->disc_(CX, CY, r * k, i ? mix_(0x2AA8F5, 0x041018, i * 0.15f) : 0x74C6F8);
      }
    } else if (this->voice_ == 2) {
      static const struct {
        uint32_t color;
        float r, speed, phase;
      } DISC[5] = {{0xFF6FC4, 150, 1.1f, 0}, {0x7C7BFF, 130, -1.4f, 2}, {0x4CC9FF, 105, 1.7f, 4}, {0xFFB36B, 72, -2.1f, 1}, {0xFFF1D6, 36, 2.6f, 3}};
      for (int i = 0; i < 5; i++) {
        const auto &d = DISC[i];
        this->disc_(292 + 34 * cosf(t * d.speed + d.phase), CY + 44 * sinf(t * d.speed * 1.13f + d.phase),
                    d.r * (0.72f + 0.13f * sinf(t * 2.2f + i * 1.4f)) * k, d.color);
      }
    }
  }
  void flood_words_() {
    const float t = now_();
    if (this->voice_ == 3) {
      for (int i = 0; i < 9; i++) {
        const int h = 20 + (int) (100 * fabsf(sinf(t * 4 + i * 0.8f) * sinf(t * 1.9f + i * 0.5f)));
        this->box_(232 + i * 10, CY - h / 2, 6, h, 3, 0xFFFFFF, 0.35f);
      }
      this->text_(this->question, 17, 30, this->body, INK, 1, 290);
      this->draw_reply_(16, 42, 206, INK);
      return;
    }
    if (this->voice_ == 4) {
      this->text_(this->voice_name_(), 16, 40, this->voice_font, 0xFFFFFF, 1, 290);
      this->draw_reply_(16, 56, 288, 0xFFFFFF);
      return;
    }
    const lv_font_t *big = this->fitting_(this->voice_name_(), this->voice_ == 1 ? 190 : 126);
    this->text_(this->voice_name_(), 15, this->voice_ == 1 ? 98 : 72, big, 0xFFFFFF);
    if (this->voice_ == 2) {
      this->busy_dots_(23 + width_(this->voice_name_(), big), 69, 0xFFFFFF);
      this->paragraph_(this->question, 17, 84, 150, 80, this->body, 0xE9E2FF);
    }
  }

  // --- 4: Lens ------------------------------------------------------------------------
  // A focus ring: the scale slides under a fixed red index.
  template<typename F> void scale_(float v, float lo, float hi, float step, int every, F name, bool hue = false) {
    const float gap = 0.062f;
    this->ring_(CX, CY, 150, 1, 0xFFFFFF, 0.28f, 2.2f, 4.08f);
    const int reach = (int) (0.62f / gap);
    const int middle = (int) lroundf((v - lo) / step);
    for (int i = middle - reach; i <= middle + reach; i++) {
      const float value = lo + i * step;
      if (value < lo - 0.001f || value > hi + 0.001f)
        continue;
      const float a = PI_F - (value - v) / step * gap, o = std::min(1.0f, 1.15f - fabsf(a - PI_F) * 1.3f);
      const bool major = wrap_((int) lroundf(value / step), every) == 0;
      this->ray_(a, 149, major ? 131 : 140, major ? 2 : 1, hue ? hue_(fmodf(value + 360, 360)) : 0xFFFFFF, o);
      if (!major)
        continue;
      const std::string s = name(value);
      this->text_(s, (int) (CX + 114 * cosf(a)) - width_(s, this->label) / 2, (int) (CY + 114 * sinf(a)) + 6, this->label, 0xFFFFFF, o);
    }
    for (int i = 0; i < 6; i++)
      this->box_(CX - 164 + i * 2, CY - 5 + i, 2, 11 - 2 * i, 0, RED, 1);
    this->ray_(PI_F, 150, 130, 3, RED);
  }
  void lens_home_() {
    if (this->hour >= 0)
      this->scale_(this->hour + this->minute / 60.0f, -6, 30, 0.25f, 4,
                   [](float h) { return std::to_string(wrap_((int) lroundf(h), 24)); });
    this->text_(this->clock_text_(), 13, 84, this->clock, 0xFFFFFF);
    this->battery_stack_(284, CY);
    this->text_(this->date, 16, 109, this->body, 0xB5B5B5, 1, 172);
    this->box_(16, 121, 150, 1, 0, 0x3A3A3A, 1);
    if (this->home_notice_(16, 148))
      return;
    this->text_(this->temperature, 16, 148, this->voice_font, 0xFFFFFF);
    const int x = 25 + width_(this->temperature, this->voice_font);
    std::string s;
    if (!std::isnan(this->inside_()))
      s = this->t("inside ") + this->degrees_(this->inside_());
    this->text_(s, x, 147, this->body, 0xB5B5B5, 1, 190 - x);
  }
  void lens_wheel_() {
    const bool top = this->level_ == DOMAINS;
    const int n = top ? this->doms_.size() : this->items_().size();
    this->ring_(CX, CY, 150, 1, 0xFFFFFF, 0.28f, 2.2f, 4.08f);
    Entity *now = top ? nullptr : this->entity();
    for (int i = 0; i < n; i++) {
      const float d = this->offset_(i, n), far = fabsf(d);
      if (far > 2.4f)
        continue;
      const float a = PI_F - d * 0.35f, s = std::max(0.0f, 1 - far);
      this->ray_(a, 149, 140 - 8 * s, s > 0.5f ? 3 : 1, s > 0.5f ? RED : 0xFFFFFF, s > 0.5f ? 1 : 0.5f);
      Entity *e = top ? nullptr : this->items_()[i];
      const std::string name = top ? this->t(INFO[this->doms_[i]].name) : e->name;
      const lv_font_t *font = s > 0.5f && width_(name, this->title) <= 168 ? this->title : s > 0.5f ? this->voice_font : this->label;
      const int x = (int) (CX + 162 * cosf(a)) - 5, y = (int) (CY + 162 * sinf(a)) + (s > 0.5f ? (font == this->title ? 13 : 8) : 6);
      const bool off = e != nullptr && !e->on();
      this->text_right_(name, x, y, font, off ? 0xA0A0A0 : 0xFFFFFF, s > 0.5f ? 1 : std::max(0.2f, 0.95f - far * 0.36f), 168);
    }
    this->icon_(this->glyph_(this->domain_(), now), 272 + this->dx_, CY, this->icon, now != nullptr && !now->on() ? 0x7A7A7A : 0xFFFFFF, 1);
    std::string s = top ? this->summary_(this->domain_()) : this->flash_until_ ? this->t("Started") : this->describe_(now);
    if (now != nullptr && now->domain == CLIMATE)
      s = this->degrees_(now->value) + ", " + s;
    this->text_right_(s, 179, 121, this->body, this->flash_until_ ? RED : 0x9A9A9A, 1, 168);
  }
  void lens_adjust_() {
    Entity *e = this->entity();
    const Reading r = this->reading_(e);
    const bool hue = e->domain == LIGHT && e->color_mode;
    auto plain = [](float v) { return std::to_string((int) lroundf(v)); };
    if (hue)
      this->scale_(this->value_, this->value_ - 120, this->value_ + 120, 10, 1000, plain, true);
    else if (choices_(e))
      this->scale_(this->value_ + 1, 1, choices_(e), 0.2f, 5, plain);
    else if (e->domain == CLIMATE)
      this->scale_(this->value_, e->min, e->max, 0.5f, 4, plain);
    else
      this->scale_(r.live ? this->value_ : 0, 0, 100, 2, 5, plain);
    this->text_(e->name, 16, 30, this->label, 0xB5B5B5, 1, 172);
    this->draw_reading_(r, 12, 113, hue ? this->color_(e) : r.live ? 0xFFFFFF : 0x8C8C8C, 0x8C8C8C);
    this->text_(r.sub, 16, 142, this->body, 0xB5B5B5, 1, 172);
    this->mode_dots_(e, 0xFFFFFF);
  }
  // Eight blades around an octagonal opening.
  void paint_aperture_() {
    const float t = now_(), o = 6 + (20 + 20 * sinf(t * 2.4f)) * this->voice_blend_(), turn = t * 0.5f + o * 0.02f;
    const int cx = 262, r = 73;
    float nx[8], ny[8];
    uint16_t blade[8];
    for (int i = 0; i < 8; i++) {
      nx[i] = cosf(turn + i * PI_F / 4);
      ny[i] = sinf(turn + i * PI_F / 4);
      const int g = 0x4C + (int) (30 * (-nx[i] * 0.5f - ny[i] * 0.85f));
      blade[i] = rgb_(g << 16 | g << 8 | g);
    }
    const uint16_t line = rgb_(0x101010), red = rgb_(RED);
    for (int y = CY - r; y <= CY + r; y++) {
      for (int x = cx - r; x < W; x++) {
        const float dx = x - cx, dy = y - CY;
        if (dx * dx + dy * dy > r * r)
          continue;
        float d[8], most = -1000;
        for (int i = 0; i < 8; i++) {
          d[i] = dx * nx[i] + dy * ny[i] - o;
          most = std::max(most, d[i]);
        }
        uint16_t &p = this->bg_[y * W + x];
        if (most <= 0) {
          p = blend_(line, red, -most);
          continue;
        }
        for (int i = 0; i < 8; i++) {
          const float next = d[(i + 1) & 7];
          if (d[i] > 0 && next <= 0) {
            p = blend_(line, blade[i], std::min(d[i], -next) - 0.3f);
            break;
          }
        }
      }
    }
  }
  void lens_voice_() {
    const float t = now_(), k = this->voice_blend_();
    if (this->voice_ == 2) {
      this->ring_(262, CY, 75, 2, 0xFFFFFF, 1, 0, 2 * PI_F);
      const lv_font_t *big = this->fitting_(this->voice_name_(), 132);
      this->text_(this->voice_name_(), 14, 70, big, 0xFFFFFF);
      this->busy_dots_(23 + width_(this->voice_name_(), big), 67, RED);
      this->paragraph_(this->question, 16, 82, 158, 80, this->body, 0xB5B5B5);
      return;
    }
    for (int i = 0; i < 41; i++) {
      const float h = this->voice_ == 1   ? 4 + 32 * fabsf(sinf(t * 5 + i * 0.55f) * sinf(t * 2.1f + i * 0.23f))
                      : this->voice_ == 3 ? 5 + 18 * fabsf(sinf(t * 6 + i * 0.5f))
                                          : 5;
      this->ray_(PI_F - 0.62f + i * 0.031f, 131, 131 + h * k, 2, i == 20 ? RED : 0xFFFFFF, i == 20 ? 1 : 0.9f);
    }
    if (this->voice_ == 1) {
      this->text_(this->voice_name_(), 14, 98, this->title, 0xFFFFFF);
      return;
    }
    this->text_(this->voice_name_(), 16, 28, this->label, RED);
    this->draw_reply_(16, 38, 164, 0xFFFFFF);
  }

  uint16_t *radius_{}, *knob_{};
  uint8_t *angle_{};
};

inline SkinUI ui;  // NOLINT

}  // namespace knob
