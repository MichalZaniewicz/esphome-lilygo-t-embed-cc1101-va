#pragma once
// The looks Vinyl, Flood, Lens and Board; Cosmos has its own file. The model, the input and the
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
    if (this->radius_ == nullptr || this->angle_ == nullptr) {
      ESP_LOGE(TAG, "No memory for the skins");
      return;
    }
    // Polar coordinates around the knob.
    for (int y = 0; y < H; y++) {
      for (int x = PX; x < W; x++) {
        const int i = y * PW + x - PX;
        const float dx = x - CX, dy = y - CY, r = sqrtf(dx * dx + dy * dy);
        this->radius_[i] = (uint16_t) (r * 64);
        this->angle_[i] = (uint8_t) (std::min(1.0f, std::max(0.0f, (angle_of_(dx, dy) - PI_F / 2) / PI_F)) * 255);
      }
    }
    UI::begin(obj);
  }

 protected:
  static constexpr int PX = 180, PW = W - PX;  // the part of the screen with polar maps
  static constexpr uint32_t INK = 0x14110D, NIGHT = 0x0A0806, RED = 0xFF4326;
  enum { DIAL, VINYL, FLOOD, LENS, BOARD };

  bool alive_() const override {
    if (this->skin == BOARD)
      return this->flapping_;
    if (this->skin == VINYL)
      return this->level_ == HOME && clock_ms() - this->touched_ < 15000;
    if (this->skin != FLOOD || clock_ms() - this->touched_ > 45000)
      return false;
    return this->level_ == ADJUST || (this->level_ == HOME && this->falling_() != 0);
  }
  int live_x_() const override {
    if (this->skin == BOARD)
      return 0;
    if (this->skin == VINYL)
      return PX;
    if (this->skin == FLOOD)
      return this->voice_ == 0 ? 0 : this->voice_ == 3 ? 226 : 96;
    return this->skin == LENS ? PX - 4 : UI::live_x_();
  }

  void paint_background_() override {
    if (this->skin == VINYL) {
      this->paint_vinyl_();
    } else if (this->skin == BOARD) {
      this->paint_board_();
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
    switch (this->skin) {
      case VINYL: return this->vinyl_home_();
      case FLOOD: return this->flood_home_();
      case LENS: return this->lens_home_();
      case BOARD: return this->board_home_words_();
      default: return UI::draw_home_();
    }
  }
  void draw_wheel_() override {
    switch (this->skin) {
      case VINYL: return this->vinyl_wheel_();
      case FLOOD: return this->flood_wheel_();
      case LENS: return this->lens_wheel_();
      case BOARD: return this->board_wheel_words_();
      default: return UI::draw_wheel_();
    }
  }
  void draw_adjust_() override {
    switch (this->skin) {
      case VINYL: return this->vinyl_adjust_();
      case FLOOD: return this->mode_dots_(this->entity(), this->dots_wet_ ? INK : 0xFFFFFF);  // the painter did the rest
      case LENS: return this->lens_adjust_();
      case BOARD: return this->board_adjust_words_();
      default: return UI::draw_adjust_();
    }
  }
  void draw_voice_() override {
    switch (this->skin) {
      case VINYL: return this->vinyl_voice_();
      case FLOOD: return this->flood_words_();
      case LENS: return this->lens_voice_();
      case BOARD: return this->board_voice_words_();
      default: return UI::draw_voice_();
    }
  }

  // --- painting into the background ----------------------------------------------
  static float now_() { return (clock_ms() % 3600000) / 1000.0f; }
  // Sine by table: sinf takes several microseconds on this chip.
  static float sin_(float a) {
    static float table[1025];
    if (table[256] == 0) {
      for (int i = 0; i <= 1024; i++)
        table[i] = sinf(i * 2 * PI_F / 1024);
    }
    a *= 1024 / (2 * PI_F);
    int i = (int) a;
    if (a < i)
      i--;
    return table[i & 1023] + (table[(i & 1023) + 1] - table[i & 1023]) * (a - i);
  }
  static float cos_(float a) { return sin_(a + PI_F / 2); }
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
  // The same with whole numbers, for the loops that visit most of the screen.
  static inline __attribute__((always_inline)) uint16_t quick_(int r, int g, int b, int x, int y) {
    const int d = (BAYER[(y & 3) * 4 + (x & 3)] * 2 + 1) * 32;
    r = ((r > 255 ? 255 : r) * 124 + d) >> 10;
    g = ((g > 255 ? 255 : g) * 252 + d) >> 10;
    b = ((b > 255 ? 255 : b) * 124 + d) >> 10;
    return r << 11 | g << 5 | b;
  }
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
      const int in = std::max(0, (int) (left + 1.5f)), out = std::min(W - 1, (int) (right - 0.5f));
      if (a >= 1 && in <= out)
        std::fill(o + in, o + out + 1, color);
      for (int x = std::max(0, (int) floorf(left)); x <= std::min(W - 1, (int) ceilf(right)); x++) {
        if (a >= 1 && x == in && in <= out) {
          x = out;
          continue;
        }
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
  bool home_notice_(int x, int y, uint32_t ink = 0, int max = 205) {
    if (!this->connected)
      this->text_(this->connecting_(this->body, max), x, y, this->body, ink ? ink : 0xFFC24B, 1, max);
    else if (!this->notice.empty())
      this->text_(this->notice, x, y, this->label, ink ? ink : 0xFFB347, 1, max);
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

  // --- 2: Vinyl ------------------------------------------------------------------------
  // The knob is a record on cream paper. Its label has the colour of the category.
  static constexpr uint32_t CREAM = 0xF3E7D0, COCOA = 0x2A1A12, SEPIA = 0x7A5F4C, ORANGE = 0xE2512A;
  uint32_t label_color_(Domain dom, const Entity *e) {
    static const uint32_t C[DOMAIN_COUNT] = {0xF0A81C, 0xE2512A, 0xD63A63, 0x2C86A8, 0x2A9D93, 0x5F9A2F, 0x6B55B8, 0x2F9A72, 0x8A6F5A};
    if (e == nullptr)
      return C[dom];
    if (!e->on())
      return 0xA39582;
    const uint32_t own = this->color_(const_cast<Entity *>(e));
    return own == INFO[dom].color ? C[dom] : mix_(own, 0x000000, 0.12f);
  }
  uint32_t vinyl_label_() {
    if (this->voice_ > 0) {
      static const uint32_t C[5] = {ORANGE, 0x2C86A8, 0xD63A63, 0x2F9A72, 0xB3261E};
      const uint32_t c = this->voice_ == 2 ? mix_(aurora_(now_() * 0.25f), 0xD63A63, 0.35f) : C[this->voice_];
      return mix_(C[this->voice_before_ == 2 ? 2 : this->voice_before_], c, this->voice_blend_());
    }
    if (this->level_ == HOME)
      return ORANGE;
    if (this->level_ == ADJUST) {
      Entity *e = this->entity();
      if (e->domain == CLIMATE && e->on())
        // Blue, amber, orange: a straight mix of blue and orange is mud.
        return this->value_ < 19 ? mix_(0x2C86A8, 0xE39A1C, std::min(1.0f, std::max(0.0f, (this->value_ - 15) / 4)))
                                 : mix_(0xE39A1C, ORANGE, std::min(1.0f, (this->value_ - 19) / 5));
      return this->label_color_(e->domain, e);
    }
    const bool top = this->level_ == DOMAINS;
    const int n = top ? this->doms_.size() : this->items_().size();
    const float low = floorf(this->pos_ + 0.002f), f = std::max(0.0f, this->pos_ - low);
    auto at = [&](int i) {
      Entity *e = top ? nullptr : this->items_()[wrap_(i, n)];
      return this->label_color_(top ? this->doms_[wrap_(i, n)] : e->domain, e);
    };
    return mix_(at((int) low), at((int) low + 1), smooth_(f));
  }
  void paint_vinyl_() {
    const float t = now_(), dt = std::min(0.1f, std::max(0.0f, t - this->spun_at_));
    this->spun_at_ = t;
    // At rest the record stands still, so an idle screen costs no power.
    this->spin_ = fmodf(this->spin_ + dt * (this->voice_ == 2 ? 5.0f : this->voice_ > 0 ? 1.2f : this->alive_() ? 0.9f : 0.0f), 2 * PI_F);
    float turn = this->spin_;
    if (this->voice_ == 0 && this->level_ == ADJUST)
      turn += this->fraction_(this->entity(), this->value_) * 5;
    else if (this->voice_ == 0 && this->level_ != HOME)
      turn += this->pos_ * 1.05f;

    // One entry for each quarter pixel of the radius and each step of the angle.
    static uint8_t groove[150 * 4];
    static float wave_sin[151], wave_cos[151];
    if (groove[90 * 4] == 0) {
      for (int i = 0; i < 150 * 4; i++) {
        const float r = i / 4.0f, line = fabsf(fmodf(r, 3.0f) - 1.5f) / 1.5f;
        const bool gap = ((int) (r / 3)) % 7 == 0;  // between two songs
        groove[i] = r < 84 ? 22 : (uint8_t) (gap ? 14 : 20 + 27 * std::max(0.0f, 1 - line * 1.6f));
      }
      for (int r = 0; r <= 150; r++) {
        wave_sin[r] = sin_(r * 0.12f);
        wave_cos[r] = cos_(r * 0.12f);
      }
    }
    uint8_t shine[256];
    float ws[256], wc[256];
    const float strength = this->voice_ == 2 ? 150 : 84;
    const float loud = this->voice_ == 1 ? 5.5f : this->voice_ >= 3 ? 3.0f : 0;
    for (int a = 0; a < 256; a++) {
      const float angle = PI_F / 2 + a * PI_F / 255;
      const float d = fmodf(angle - turn + 8 * PI_F, PI_F / 2), near = std::min(d, PI_F / 2 - d);
      shine[a] = (uint8_t) (strength * std::max(0.0f, 1 - near / 0.13f));
      const float env = loud * fabsf(sin_(t * 3.1f + a * 0.013f)) * sin_(a * PI_F / 255) * this->voice_blend_(), phase = angle * 14 + t * 9;
      ws[a] = env * sin_(phase);
      wc[a] = env * cos_(phase);
    }
    const uint32_t label = this->vinyl_label_();
    const uint16_t paper = rgb_(CREAM), shadow = rgb_(0xD9CBB1), center = rgb_(label), line = rgb_(mix_(label, 0xFFFFFF, 0.35f));
    // The paper on the left stays as it is.
    const bool fresh = this->bg_alpha_ != -2;
    this->bg_alpha_ = -2;
    for (int y = 0; y < H; y++)
      std::fill(this->bg_ + y * W + (fresh ? 0 : PX), this->bg_ + (y + 1) * W, paper);
    for (int y = 0; y < H; y++) {
      uint16_t *o = this->bg_ + y * W;
      for (int x = PX; x < W; x++) {
        const int i = y * PW + x - PX, raw = this->radius_[i];
        if (raw >= 154 * 64)
          continue;
        if (raw >= 79 * 64 && raw < 150 * 64) {
          const int a = this->angle_[i], ri = raw >> 6;
          int at = raw >> 4;
          if (loud > 0)
            at = std::min(150 * 4 - 1, std::max(84 * 4, at + (int) ((ws[a] * wave_cos[ri] + wc[a] * wave_sin[ri]) * 4)));
          const int g = groove[at], s = raw < 147 * 64 && raw > 82 * 64 ? shine[a] : 0;
          o[x] = quick_(g + s, (g * 210 + s * 230) >> 8, (g * 190 + s * 205) >> 8, x, y);
          continue;
        }
        const float r = raw / 64.0f;
        if (raw >= 150 * 64) {
          o[x] = blend_(raw < 151 * 64 ? rgb_(0x17110F) : shadow, raw < 151 * 64 ? shadow : paper, raw < 151 * 64 ? r - 150 : (r - 151) / 3);
          continue;
        }
        if (raw < 78 * 64) {
          const float edge = std::min(fabsf(r - 72), fabsf(r - 66));
          o[x] = edge < 1 ? blend_(center, line, 1 - edge) : center;
          continue;
        }
        o[x] = blend_(center, rgb_(0x16120F), r - 78);
      }
    }
    if (this->voice_ == 2) {  // coloured notes run along the grooves
      for (int n = 0; n < 4; n++) {
        for (int j = 14; j >= 0; j--) {
          const float a = -t * (2.2f + n * 0.35f) + n * 1.7f + j * 0.04f, f = 1 - j / 15.0f, r = 92 + n * 15;
          const float x = CX + r * cos_(a), y = CY + r * sin_(a);
          if (x < W + 4 && y > -4 && y < H + 4)
            this->disc_(x, y, 1 + 1.8f * f, aurora_(n * 0.22f + t * 0.1f), f);
        }
      }
    }
  }
  void vinyl_home_() {
    const float from = PI_F / 2 + 0.62f, s = std::max(0, this->second) / 60.0f;
    this->ring_(CX, CY, 157, 4, ORANGE, 1, from, from + s * (PI_F - 1.24f));
    this->battery_stack_(295, CY, 0xFFFFFF);
    this->text_(this->date, 17, 28, this->body, SEPIA, 1, 190);
    this->text_(this->clock_text_(), 14, 85, this->clock, COCOA);
    if (this->home_notice_(17, 125, mix_(ORANGE, COCOA, 0.25f), 172))
      return;
    if (!this->weather.empty()) {
      this->icon_(this->weather_icon, 28 + this->dx_, 118, this->icon, ORANGE, 1);
      this->text_(this->weather, 48, 124, this->label, COCOA, 1, 150);
    }
    this->text_(this->house_(172), 17, 151, this->body, SEPIA, 1, 172);
  }
  void vinyl_wheel_() {
    const bool top = this->level_ == DOMAINS;
    const int n = top ? this->doms_.size() : this->items_().size();
    Entity *now = top ? nullptr : this->entity();
    for (int i = 0; i < n; i++) {
      const float d = this->offset_(i, n), far = fabsf(d);
      if (far > 1.6f)
        continue;
      Entity *e = top ? nullptr : this->items_()[i];
      const std::string name = top ? this->t(INFO[this->doms_[i]].name) : e->name;
      const bool big = far < 0.5f;
      const int y = (int) (CY + d * 52) + (big ? 4 : 5);
      size_t cut = std::string::npos;
      if (big && width_(name, this->voice_font) > 168) {  // long names take two smaller lines
        for (size_t p = name.find(' '); p != std::string::npos && width_(name.substr(0, p), this->label) <= 168; p = name.find(' ', p + 1))
          cut = p;
      }
      if (cut != std::string::npos) {
        this->text_(name.substr(0, cut), 17, y - 14, this->label, COCOA);
        this->text_(name.substr(cut + 1), 17, y + 5, this->label, COCOA, 1, 168);
        continue;
      }
      this->text_(name, 17, y, big ? this->fitting_(name, 168) : this->label, big ? COCOA : SEPIA,
                  big ? 1 : std::max(0.15f, 1.12f - far * 0.42f), 168);
    }
    const uint32_t c = mix_(this->vinyl_label_(), COCOA, 0.55f);
    std::string s = top ? this->summary_(this->domain_()) : this->flash_until_ ? this->t("Started") : this->describe_(now);
    if (now != nullptr && now->domain == CLIMATE)
      s = this->degrees_(now->value) + ", " + s;
    this->text_(s, 18, 112, this->body, c, 1, 168);
    this->icon_(this->glyph_(this->domain_(), now), 298 + this->dx_, CY, this->icon, 0xFFFFFF, 1);
  }
  void vinyl_adjust_() {
    Entity *e = this->entity();
    const bool hue = e->domain == LIGHT && e->color_mode;
    const Reading r = this->reading_(e);
    const uint32_t c = this->vinyl_label_();
    const float f = r.live ? this->fraction_(e, this->value_) : 0, from = PI_F - 0.49f, span = 0.98f, to = from + f * span;
    if (hue) {
      for (int i = 0; i < 20; i++)
        this->ring_(CX, CY, 158, 7, hue_(i * 18), 1, from + i * span / 20 - (i ? 0.01f : 0), from + (i + 1) * span / 20);
    } else {
      this->ring_(CX, CY, 158, 3, COCOA, 0.2f, from, from + span);
      this->ring_(CX, CY, 158, 7, c, 1, from, to, true);
    }
    if (e->domain == CLIMATE && !std::isnan(e->current))
      this->ray_(from + this->fraction_(e, e->current) * span, 154, 163, 3, COCOA, 0.7f);
    const float x = CX + 158 * cos_(to) + this->dx_, y = CY + 158 * sin_(to);
    this->dot_(x, y, 7, COCOA);
    this->dot_(x, y, 3, CREAM);
    this->icon_(this->glyph_(e->domain, e), 298 + this->dx_, CY, this->icon, 0xFFFFFF, 1);
    this->text_(e->name, 17, 30, this->label, SEPIA, 1, 164);
    this->draw_reading_(r, 12, 107, r.live ? COCOA : 0x857564, mix_(c, COCOA, 0.12f), 172);
    this->text_(r.sub, 17, 136, this->body, SEPIA, 1, 164);
    this->mode_dots_(e, COCOA);
  }
  void vinyl_voice_() {
    static const char *const ICON[5] = {"", "\U000F036C", "\U000F09D1", "\U000F0366", "\U000F0159"};
    this->icon_(ICON[this->voice_], 298, CY, this->icon, 0xFFFFFF, 1);
    const std::string name = this->voice_name_();
    if (this->voice_ == 1) {
      this->text_(name, 15, 96, this->fitting_(name, 178), COCOA);
      return;
    }
    const uint32_t c = this->voice_ == 2 ? 0xC22F57 : this->voice_ == 3 ? 0x23795A : 0xB3261E;
    this->text_(name, 17, 30, width_(name, this->label) <= 172 ? this->label : this->body, c, 1, 176);
    if (this->voice_ == 2) {
      this->busy_dots_(25 + width_(name, this->label), 26, c);
      this->paragraph_(this->question, 17, 46, 172, 112, this->voice_font, COCOA);
    } else {
      this->draw_reply_(17, 43, 172, COCOA);
    }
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
      front[x] = level + 5 * sin_(x * 0.028f + t * 2) + 2.5f * sin_(x * 0.051f - t * 2.7f);
      behind[x] = level - 7 + 5 * sin_(x * 0.028f + t * 2 + 2.6f) + 2.5f * sin_(x * 0.051f - t * 2.7f - 3.5f);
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
    const uint16_t ink = rgb_(INK), light = rgb_(r.live ? mix_(c, 0xFFFFFF, 0.3f) : 0xB5AFA6);
    this->dots_wet_ = level < 152;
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
          this->disc_(5 + (i * 83) % 310, 6 + (i * 37) % 84, i % 4 ? 1.0f : 1.5f, 0xFFFFFF, 0.45f + 0.35f * sin_(t + i));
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
        const float edge = HILL[h].y + HILL[h].a * sin_(x * HILL[h].f + HILL[h].p);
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
      const float x = fmodf(i * 53.0f + (fall == 2 ? 8 * sin_(t + i) : -y * 0.18f) + 640, W);
      if (fall == 2) {
        this->disc_(x, y, 1.2f + i % 3 * 0.5f, 0xFFFFFF, 0.8f);
      } else {
        for (int j = 0; j < 10; j++) {  // smooth and slanted, down to the hills
          const float px = x - j * 0.18f;
          const int left = (int) px, py = (int) y + j;
          if (left < 0 || left + 1 >= W || py < 0 || py >= 126)
            continue;
          const float part = px - left;
          this->bg_[py * W + left] = blend_(this->bg_[py * W + left], 0xDF1F, 0.55f * (1 - part));
          this->bg_[py * W + left + 1] = blend_(this->bg_[py * W + left + 1], 0xDF1F, 0.55f * part);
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
    if (this->home_notice_(17, 157, 0, 286))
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
        const float r = 60 + i * 38 + (10 + i * 5) * fabsf(sin_(t * 4.2f - i * 0.8f) * sin_(t * 1.7f + i));
        this->disc_(CX, CY, r * k, i ? mix_(0x2AA8F5, 0x041018, i * 0.15f) : 0x74C6F8);
      }
    } else if (this->voice_ == 2) {
      static const struct {
        uint32_t color;
        float r, speed, phase;
      } DISC[5] = {{0xFF6FC4, 150, 1.1f, 0}, {0x7C7BFF, 130, -1.4f, 2}, {0x4CC9FF, 105, 1.7f, 4}, {0xFFB36B, 72, -2.1f, 1}, {0xFFF1D6, 36, 2.6f, 3}};
      for (int i = 0; i < 5; i++) {
        const auto &d = DISC[i];
        this->disc_(292 + 34 * cos_(t * d.speed + d.phase), CY + 44 * sin_(t * d.speed * 1.13f + d.phase),
                    d.r * (0.72f + 0.13f * sin_(t * 2.2f + i * 1.4f)) * k, d.color);
      }
    }
  }
  void flood_words_() {
    const float t = now_();
    if (this->voice_ == 3) {
      for (int i = 0; i < 9; i++) {
        const int h = 20 + (int) (100 * fabsf(sin_(t * 4 + i * 0.8f) * sin_(t * 1.9f + i * 0.5f)));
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
      this->ray_(a, 149, hue ? 128 : major ? 131 : 140, hue ? 5 : major ? 2 : 1, hue ? hue_(fmodf(value + 360, 360)) : 0xFFFFFF, o);
      if (!major)
        continue;
      const std::string s = name(value);
      this->text_(s, (int) (CX + 114 * cos_(a)) - width_(s, this->label) / 2, (int) (CY + 114 * sin_(a)) + 6, this->label, 0xFFFFFF, o);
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
    if (this->home_notice_(16, 148, 0, 184))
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
      const int x = (int) (CX + 162 * cos_(a)) - 5, y = (int) (CY + 162 * sin_(a)) + (s > 0.5f ? (font == this->title ? 13 : 8) : 6);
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
    const float t = now_(), o = 6 + (20 + 20 * sin_(t * 2.4f)) * this->voice_blend_(), turn = t * 0.5f + o * 0.02f;
    const int cx = 262, r = 73;
    float nx[8], ny[8];
    uint16_t blade[8];
    for (int i = 0; i < 8; i++) {
      nx[i] = cos_(turn + i * PI_F / 4);
      ny[i] = sin_(turn + i * PI_F / 4);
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
      const float h = this->voice_ == 1   ? 4 + 32 * fabsf(sin_(t * 5 + i * 0.55f) * sin_(t * 2.1f + i * 0.23f))
                      : this->voice_ == 3 ? 5 + 18 * fabsf(sin_(t * 6 + i * 0.5f))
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

  // --- 5: Board ------------------------------------------------------------------------
  // Split flaps, as on an old railway station. A cell remembers its letter and
  // turns over when it is asked for another one. All of it is painted.
  static constexpr uint32_t AMBER = 0xFFC629, PLATE = 0x262624, CHALK = 0xF6F3EA, DUSTY = 0xB9B5A8, SOOT = 0x141310;
  static constexpr int COLUMNS = 16, CLOCK_CELLS = 64, SMALL_CELLS = 68, VALUE_CELLS = 80;
  struct Flap {
    uint16_t before{' '}, now{' '};
    uint32_t since{0};
  };
  using Letters = std::vector<uint16_t>;

  // Capital letters, as code points.
  static Letters letters_(const std::string &s) {
    Letters out;
    for (size_t i = 0; i < s.size();) {
      uint32_t c = (uint8_t) s[i++];
      int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
      if (more)
        c &= 0x3F >> more;
      while (more-- > 0 && i < s.size())
        c = (c << 6) | (s[i++] & 0x3F);
      if ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7))
        c -= 32;
      else if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E))
        c -= c % 2 == 0;
      else if (c >= 0x100 && c <= 0x177)
        c &= ~1u;
      if (c == 0x2019)
        c = '\'';
      if (c < 0xFFFF)
        out.push_back(c);
    }
    return out;
  }
  static std::string upper_(const std::string &s) {
    std::string out;
    for (uint16_t c : letters_(s)) {
      if (c < 0x80) {
        out += (char) c;
      } else if (c < 0x800) {
        out += (char) (0xC0 | c >> 6);
        out += (char) (0x80 | (c & 63));
      } else {
        out += (char) (0xE0 | c >> 12);
        out += (char) (0x80 | ((c >> 6) & 63));
        out += (char) (0x80 | (c & 63));
      }
    }
    return out;
  }
  void rect_(int x, int y, int w, int h, uint32_t color) {
    const uint16_t c = rgb_(color);
    for (int j = std::max(0, y); j < std::min(H, y + h); j++) {
      for (int i = std::max(0, x); i < std::min(W, x + w); i++)
        this->bg_[j * W + i] = c;
    }
  }
  // Half a flap: `scale` below 1 while it falls. Rows are counted from the axis.
  void half_(uint16_t letter, bool upper, float scale, int x, int axis, int w, int half, const lv_font_t *font, uint32_t ink, uint32_t plate) {
    auto *f = static_cast<const esphome::font::Font *>(font->dsc);
    const auto *g = letter == ' ' ? nullptr : f->find_glyph(letter), *zero = f->find_glyph('0');
    const int cap = zero != nullptr ? zero->height : font->line_height / 2, corner = std::min(4, w / 5);
    const int top = axis + (cap + 1) / 2 - (font->line_height - font->base_line) + (g != nullptr ? g->offset_y : 0);
    const int left = g != nullptr ? (w - g->width) / 2 : 0;
    const uint16_t color = rgb_(ink);
    const int rows = (int) lroundf(half * scale);
    for (int k = 0; k < rows; k++) {
      const int y = upper ? axis - 1 - k : axis + 1 + k, away = std::min(half - 1, (int) (k / scale));
      if (y < 0 || y >= H)
        continue;
      const float u = away / (float) half, light = upper ? 0.10f * u : 0.05f + 0.23f * (1 - u);
      const uint16_t back = rgb_(upper ? mix_(plate, 0xFFFFFF, light) : mix_(plate, 0x000000, light));
      const int in = std::max(0, corner - (half - 1 - away)), cut = in * in / (2 * std::max(1, corner));
      uint16_t *o = this->bg_ + y * W + x;
      for (int i = cut; i < w - cut; i++)
        o[i] = back;
      const int row = (upper ? axis - 1 - away : axis + 1 + away) - top;
      if (g == nullptr || row < 0 || row >= g->height)
        continue;
      for (int i = std::max(cut, left); i < std::min(w - cut, left + g->width); i++) {
        const int n = row * g->width + i - left, a = n & 1 ? g->data[n >> 1] & 15 : g->data[n >> 1] >> 4;
        if (a > 0)
          o[i] = a == 15 ? color : blend_(back, color, a / 15.0f);
      }
    }
  }
  void flap_(int cell, uint16_t letter, int x, int y, int w, int h, const lv_font_t *font, uint32_t ink, uint32_t plate, bool spin = false) {
    static const char16_t ANY[] = u"ABCDEFGHIJKLMNOPRSTUWXYZ0123456789";
    const uint32_t now = clock_ms();
    Flap &s = this->flaps_[cell];
    if (spin)
      letter = ANY[(now / 110 + cell * 7 + cell / COLUMNS * 5) % 34];
    if (s.now != letter) {
      this->flapping_ = true;
      if (now - s.since > 90) {
        s.before = s.now;
        s.now = letter;
        s.since = now;
      }
    }
    const float p = (now - s.since) / 200.0f;
    const int half = h / 2, axis = y + half;
    this->half_(s.now, true, 1, x, axis, w, half, font, ink, plate);
    this->half_(p < 1 ? s.before : s.now, false, 1, x, axis, w, half, font, ink, plate);
    if (p < 1) {
      this->flapping_ = true;
      if (p < 0.5f)
        this->half_(s.before, true, 1 - p * 2, x, axis, w, half, font, ink, plate);
      else
        this->half_(s.now, false, p * 2 - 1, x, axis, w, half, font, ink, plate);
    }
    this->rect_(x, axis, w, 1, 0x000000);
  }
  void flap_row_(int cell, const Letters &s, int count, int x, int y, int w, int h, const lv_font_t *font, uint32_t ink, uint32_t plate) {
    for (int i = 0; i < count; i++)
      this->flap_(cell + i, i < (int) s.size() ? s[i] : ' ', x + i * (w + 2), y, w, h, font, ink, plate);
  }
  // The biggest letters the text has room for. A row has `width` pixels.
  void headline_(int cell, const std::string &text, int x, int y, int width, int h, uint32_t ink, uint32_t plate) {
    const Letters s = letters_(text);
    const int n = s.size();
    const int w = n * 24 <= width ? 22 : n * 18 <= width ? 16 : 13;
    this->flap_row_(cell, s, std::min(COLUMNS + 2, width / (w + 2)), x, y, w, h, w == 22 ? this->title : w == 16 ? this->voice_font : this->label, ink, plate);
  }

  void paint_board_() {
    this->flapping_ = false;
    this->fill_(0x0E0E0D);
    if (this->voice_ > 0)
      this->board_voice_();
    else if (this->level_ == HOME)
      this->board_home_();
    else if (this->level_ == ADJUST)
      this->board_adjust_();
    else
      this->board_wheel_();
  }
  void board_home_() {
    static const int X[4] = {12, 70, 140, 198};
    const std::string c = this->clock_text_();
    for (int i = 0; i < 4; i++)
      this->flap_(CLOCK_CELLS + i, c[i + i / 2], X[i], 36, 55, 88, this->huge, CHALK, PLATE);
    this->disc_(133, 67, 3.4f, AMBER);
    this->disc_(133, 94, 3.4f, AMBER);
    for (int i = 0; i < 30; i++)
      this->rect_(12 + i * 8, 129, 6, 3, i <= this->second / 2 ? AMBER : 0x2C2B28);
    if (!this->connected || !this->notice.empty())
      return;
    Letters out = letters_(this->temperature);
    if (!out.empty())
      this->flap_row_(SMALL_CELLS, out, 4, 12, 140, 16, 24, this->label, AMBER, PLATE);
    if (!std::isnan(this->inside_()))
      this->flap_row_(SMALL_CELLS + 4, letters_(this->degrees_(this->inside_())), 5, 219, 140, 16, 24, this->label, CHALK, PLATE);
  }
  void board_home_words_() {
    this->battery_line_(W - 12, 18);
    this->text_(upper_(this->date), 13, 24, this->label, DUSTY, 1, 200);
    if (!this->lists_[LIGHT].empty()) {
      const std::string n = std::to_string(this->lights_on_());
      this->icon_(INFO[LIGHT].icon, 286 + this->dx_, 62, this->icon, AMBER, 1);
      this->text_(n, 286 - width_(n, this->voice_font) / 2, 100, this->voice_font, CHALK);
    }
    if (this->home_notice_(13, 158, AMBER, 295))
      return;
    const size_t comma = this->weather.find(", ");
    if (comma != std::string::npos)
      this->text_(upper_(this->weather.substr(comma + 2)), 90, 158, this->label, DUSTY, 1, 124);
  }
  void board_wheel_() {
    const bool top = this->level_ == DOMAINS;
    const int n = top ? this->doms_.size() : this->items_().size(), at = top ? this->dom_ : this->ent_;
    auto name = [&](int i) { return top ? std::string(this->t(INFO[this->doms_[wrap_(i, n)]].name)) : this->items_()[wrap_(i, n)]->name; };
    const bool on = top || this->entity()->on();
    this->flap_row_(0, letters_(n > 2 ? name(at - 1) : ""), 15, 12, 14, 14, 28, this->label, 0xBDB8AA, 0x1F1E1C);
    this->headline_(COLUMNS, name(at), 12, 50, 240, 50, SOOT, on ? AMBER : 0xA8A498);
    this->flap_row_(COLUMNS * 3, letters_(n > 1 ? name(at + 1) : ""), 15, 12, 126, 14, 28, this->label, 0xBDB8AA, 0x1F1E1C);
  }
  void board_wheel_words_() {
    const bool top = this->level_ == DOMAINS;
    Entity *now = top ? nullptr : this->entity();
    const uint32_t c = top || now->on() ? AMBER : 0xA8A498;
    this->box_(258, 50, 50, 50, 7, c, 1);
    this->icon_(this->glyph_(this->domain_(), now), 283 + this->dx_, 75, this->icon, SOOT, 1);
    std::string s = top ? this->summary_(this->domain_()) : this->flash_until_ ? this->t("Started") : this->describe_(now);
    if (now != nullptr && now->domain == CLIMATE)
      s = this->degrees_(now->value) + ", " + s;
    this->text_(upper_(s), 13, 119, this->label, c, 1, 294);
  }
  void board_adjust_() {
    Entity *e = this->entity();
    const Reading r = this->reading_(e);
    const bool hue = e->domain == LIGHT && e->color_mode;
    if (r.word) {
      this->headline_(COLUMNS, r.big, 12, 57, 296, 50, SOOT, r.live ? AMBER : 0xA8A498);
    } else {
      Letters s = letters_(r.big);
      const int count = e->domain == CLIMATE ? 4 : 3, w = count == 4 ? 48 : 62;
      while ((int) s.size() < count)
        s.insert(s.begin(), ' ');
      for (int i = 0; i < count; i++)
        this->flap_(VALUE_CELLS + i, s[i], 12 + i * (w + 3), 38, w, 88, this->huge, CHALK, PLATE);
    }
    const float f = r.live ? this->fraction_(e, this->value_) : 0;
    const uint32_t c = this->accent_(e);
    for (int i = 0; i < 30; i++) {
      const bool here = i == (int) lroundf(f * 29), lit = r.live && i / 29.0f <= f + 0.001f;
      const uint32_t own = hue_(i * 12);
      this->rect_(12 + i * 10, hue && here ? 131 : 136, 8, hue && here ? 22 : 14, hue ? (here ? own : mix_(own, 0x0E0E0D, 0.45f)) : lit ? c : 0x2C2B28);
    }
    if (e->domain == CLIMATE && !std::isnan(e->current))
      this->rect_(12 + (int) (this->fraction_(e, e->current) * 29) * 10, 152, 8, 3, 0x8FD0FF);
  }
  void board_adjust_words_() {
    Entity *e = this->entity();
    const Reading r = this->reading_(e);
    const std::string sub = fit_(upper_(r.sub), this->body, 140);
    this->text_right_(sub, W - 13, 26, this->body, DUSTY);
    this->text_(upper_(e->name), 13, 27, this->label, CHALK, 1, 284 - width_(sub, this->body));
    if (!r.word) {
      const bool degree = r.unit != "%";
      this->text_(r.unit, degree ? 219 : 212, degree ? 114 : 112, degree ? this->huge : this->title, this->accent_(e));
    }
    this->mode_dots_(e, CHALK);
  }
  void board_voice_() {
    const float t = now_();
    if (this->voice_ == 1) {
      const Letters s = letters_(this->voice_name_());
      if (s.size() <= 9)
        this->flap_row_(0, s, 9, 14, 16, 30, 46, this->title, SOOT, AMBER);
      else
        this->headline_(0, this->voice_name_(), 12, 16, 296, 46, SOOT, AMBER);
      for (int i = 0; i < 18; i++) {
        const int n = 1 + (int) lroundf(6 * fabsf(sin_(t * 5 + i * 0.6f) * sin_(t * 2.1f + i * 0.27f)) * this->voice_blend_());
        for (int j = 0; j < 7; j++)
          this->rect_(12 + i * 33 / 2, 150 - j * 23 / 2, 14, 9, j < n ? mix_(AMBER, 0xFF5A3C, j / 7.0f) : 0x1F1E1C);
      }
      return;
    }
    const int w = 16;
    auto left = [](int i) { return 12 + i * 37 / 2; };
    if (this->voice_ == 2) {
      // What was heard stands on the board while waves of spinning letters pass.
      const Letters title = letters_(this->voice_name_());
      const auto lines = wrapped_(letters_(this->question));
      for (int r = 0; r < 4; r++) {
        for (int i = 0; i < COLUMNS; i++) {
          const bool head = r == 0 && i < (int) title.size();
          const float wave = sin_(i * 0.5f + r * 0.9f - t * 3);
          const uint16_t c = head ? title[i] : r > 0 && r <= (int) lines.size() && i < (int) lines[r - 1].size() ? lines[r - 1][i] : ' ';
          this->flap_(r * COLUMNS + i, c, left(i), 12 + r * 38, w, 34, this->voice_font, head ? SOOT : mix_(CHALK, AMBER, 0.5f + 0.5f * wave),
                      head ? AMBER : PLATE, !head && wave > 0.45f);
        }
      }
      return;
    }
    const auto lines = wrapped_(letters_(this->answer.empty() ? this->voice_name_() : this->answer));
    int shown = this->answer.empty() ? 999 : (int) this->shown_, last = 0;
    for (int seen = 0; last < (int) lines.size() - 1 && seen + (int) lines[last].size() + 1 <= shown; last++)
      seen += lines[last].size() + 1;
    const int first = std::max(0, last - 3);
    int left_over = shown;
    for (int r = 0; r < first; r++)
      left_over -= lines[r].size() + 1;
    for (int r = 0; r < 4; r++) {
      const Letters *s = first + r < (int) lines.size() ? &lines[first + r] : nullptr;
      for (int i = 0; i < COLUMNS; i++)
        this->flap_(r * COLUMNS + i, s != nullptr && i < (int) s->size() && i < left_over ? (*s)[i] : ' ', left(i), 33 + r * 34, w, 30, this->voice_font, CHALK, PLATE);
      if (s != nullptr)
        left_over -= s->size() + 1;
    }
  }
  static std::vector<Letters> wrapped_(const Letters &s) {
    std::vector<Letters> lines(1);
    Letters word;
    auto flush = [&]() {
      while (!word.empty()) {
        const int room = COLUMNS - (int) lines.back().size() - (lines.back().empty() ? 0 : 1);
        if ((int) word.size() > room && !lines.back().empty()) {
          lines.emplace_back();
          continue;
        }
        if (!lines.back().empty())
          lines.back().push_back(' ');
        const int n = std::min<int>(word.size(), COLUMNS);
        lines.back().insert(lines.back().end(), word.begin(), word.begin() + n);
        word.erase(word.begin(), word.begin() + n);
      }
    };
    for (uint16_t c : s) {
      if (c == ' ' || c == '\n')
        flush();
      else
        word.push_back(c);
    }
    flush();
    return lines;
  }
  void board_voice_words_() {
    if (this->voice_ >= 3)
      this->text_(upper_(this->voice_name_()), 13, 24, this->label, this->voice_ == 3 ? AMBER : 0xFF5A3C, 1, 294);
  }

  uint16_t *radius_{};
  uint8_t *angle_{};
  float spin_{0}, spun_at_{0};
  Flap flaps_[VALUE_CELLS + 4];
  bool flapping_{false}, dots_wet_{false};
};

}  // namespace knob
