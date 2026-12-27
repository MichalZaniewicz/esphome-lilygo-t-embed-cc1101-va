#pragma once
// The "Cosmos" look. The knob is a star, categories and devices are planets that
// turn in its light. Everything except the text is painted into the background.

#include "esphome/core/application.h"
#include "skins.h"

namespace knob {

class CosmosUI : public SkinUI {
 protected:
  enum { COSMOS = 5 };
  enum { BANDS, ROCK, GAS, ICE, KINDS };
  static constexpr int TW = 128, TH = 64;                          // surface of a planet
  static constexpr int HX = 268, HW = 148, HH = 112, HL = W - HW;  // the black hole and its box
  static constexpr int STARS = 150;
  static constexpr float TILT = -0.38f;
  struct Star {
    float x, y, size, phase, speed;
    uint32_t color;
  };
  struct Shade {  // a colour that moves towards its target
    float r{0}, g{0}, b{0};
    void to(uint32_t c, float k) {
      auto go = [k](float &v, int t) { v = fabsf(t - v) < 1.5f ? t : v + (t - v) * k; };
      go(r, (c >> 16) & 255);
      go(g, (c >> 8) & 255);
      go(b, c & 255);
    }
    uint32_t hex() const { return (uint32_t) r << 16 | (uint32_t) g << 8 | (uint32_t) b; }
    bool operator==(const Shade &o) const { return r == o.r && g == o.g && b == o.b; }
  };

  // --- hooks ---------------------------------------------------------------------------
  bool alive_() const override {
    if (this->skin != COSMOS)
      return SkinUI::alive_();
    const uint32_t now = clock_ms(), idle = now - this->touched_;
    // On battery it comes to rest; on external power it drifts on at a lower rate.
    return idle < 15000 || (this->charging_ && now - this->painted_ > 70);
  }
  // The stars behind the text move too slowly to be sent with every frame.
  int live_x_() const override {
    if (this->skin != COSMOS)
      return SkinUI::live_x_();
    // While the sky changes colour it does so behind the text as well.
    return this->sky_moves_ || (this->voice_ > 0 && clock_ms() - this->voice_since_ < 1000) ? 0 : 150;
  }
  void paint_background_() override {
    if (this->skin == COSMOS && this->make_())
      this->paint_cosmos_();
    else
      SkinUI::paint_background_();
  }
  void draw_home_() override { this->skin == COSMOS ? this->cosmos_home_() : SkinUI::draw_home_(); }
  void draw_wheel_() override { this->skin == COSMOS ? this->cosmos_wheel_() : SkinUI::draw_wheel_(); }
  void draw_adjust_() override { this->skin == COSMOS ? this->cosmos_adjust_() : SkinUI::draw_adjust_(); }
  void draw_voice_() override { this->skin == COSMOS ? this->cosmos_voice_() : SkinUI::draw_voice_(); }

  // Only a strip of the star is on the screen, so the battery stands upright and
  // the number is small: most of the light stays free.
  void sun_battery_(int x, uint32_t ink) {
    if (this->battery_level_ < 0)
      return;
    const int cy = CY - (this->charging_ ? 7 : 0);  // the bolt goes underneath
    auto box = [&](int x1, int y1, int x2, int y2, int radius, bool outline) {
      lv_draw_rect_dsc_t d;
      lv_draw_rect_dsc_init(&d);
      d.radius = radius;
      d.bg_color = d.border_color = lv_color_hex(ink);
      d.bg_opa = outline ? LV_OPA_TRANSP : this->opa_(1);
      d.border_opa = this->opa_(0.9f);
      d.border_width = outline ? 1 : 0;
      lv_area_t area = {x + this->dx_ + x1, cy + y1, x + this->dx_ + x2, cy + y2};
      lv_draw_rect(this->layer_, &d, &area);
    };
    box(-2, -20, 1, -19, 0, false);
    box(-5, -18, 4, -1, 3, true);
    box(-3, -3 - std::max(1, 13 * std::min(100, this->battery_level_) / 100), 2, -3, 1, false);
    const std::string s = std::to_string(this->battery_level_);
    this->text_(s, x - width_(s, this->tiny) / 2, cy + 14, this->tiny, ink);
    if (this->charging_)
      this->icon_("\U000F0241", x + this->dx_, cy + 25, this->icon_small, ink, 1);
  }

  // --- made once -----------------------------------------------------------------------
  static float random_(int i) {
    static float table[512];
    if (table[1] == 0) {
      for (int n = 0; n < 512; n++) {
        const float x = sinf(n * 127.1f + 11.7f) * 43758.5453f;
        table[n] = x - floorf(x);
      }
    }
    return table[i & 511];
  }
  static uint32_t light_(uint32_t c, float f) { return mix_(c, f > 0 ? 0xFFFFFF : 0x000000, fabsf(f)); }
  static float text_shade_(float x) { return x < 205 ? 0.28f + 0.72f * x / 205 : 1; }

  // On the first use: it takes a moment and memory that the other looks do not need.
  bool make_() {
    if (this->ready_ || this->failed_)
      return this->ready_;
    const uint32_t start = esphome::millis();
    auto take = [](size_t n) { return heap_caps_calloc(n, 1, MALLOC_CAP_SPIRAM); };
    this->sky_ = static_cast<uint16_t *>(take(W * H * 2));
    this->fog_ = static_cast<uint8_t *>(take(W * H * 2));
    this->turn_ = static_cast<uint16_t *>(take(PW * H * 2));
    this->hole_ = static_cast<uint8_t *>(take(HW * HH * 3));
    this->skin_of_ = static_cast<uint8_t *>(take(KINDS * TW * TH));
    this->ready_ = this->sky_ && this->fog_ && this->turn_ && this->hole_ && this->skin_of_;
    this->failed_ = !this->ready_;
    if (this->failed_) {
      ESP_LOGE(TAG, "No memory for Cosmos");
      return false;
    }
    this->prepare_();
    ESP_LOGD(TAG, "Cosmos made in %u ms", (unsigned) (esphome::millis() - start));
    return true;
  }
  void prepare_() {
    // Two nebulae: how much of each colour reaches a pixel.
    static const float CLOUD[4][5] = {{215, 20, 150, 0.30f, 0}, {300, 150, 170, 0.26f, 1}, {120, 175, 120, 0.10f, 0}, {60, -10, 120, 0.08f, 1}};
    for (int y = 0; y < H; y++) {
      if (y % 16 == 0)
        esphome::App.feed_wdt();
      for (int x = 0; x < W; x++) {
        float v[2] = {0, 0};
        for (const auto &c : CLOUD) {
          const float d = sqrtf((x - c[0]) * (x - c[0]) + (y - c[1]) * (y - c[1])) / c[2];
          if (d < 1)
            v[(int) c[4]] += c[3] * (d < 0.45f ? 1 - 1.22f * d : 0.45f * (1 - d) / 0.55f);
        }
        for (int i = 0; i < 2; i++)
          this->fog_[(y * W + x) * 2 + i] = (uint8_t) (255 * std::min(1.0f, v[i] * text_shade_(x)));
      }
      for (int x = PX; x < W; x++)
        this->turn_[y * PW + x - PX] = (uint16_t) (std::min(1.0f, std::max(0.0f, (angle_of_(x - CX, y - CY) - PI_F / 2) / PI_F)) * 65535);
    }
    // The disc of the black hole in polar coordinates, seen from a low angle.
    const float c = cosf(-0.22f), s = sinf(-0.22f);
    for (int y = 0; y < HH; y++) {
      for (int x = 0; x < HW; x++) {
        const float dx = HL + x - HX, dy = y - HH / 2, u = dx * c + dy * s, v = (dy * c - dx * s) / 0.27f;
        uint8_t *o = this->hole_ + (y * HW + x) * 3;
        o[0] = (uint8_t) std::min(255.0f, sqrtf(dx * dx + dy * dy) * 4);
        o[1] = (uint8_t) std::min(255.0f, sqrtf(u * u + v * v) * 2.5f);
        o[2] = (uint8_t) (angle_of_(u, v) * 255 / (2 * PI_F));
      }
    }
    float crater[22][4];
    for (int n = 0; n < 22; n++) {
      const float a = random_(n) * 2 * PI_F, h = random_(n + 40) * 1.7f - 0.85f, w = sqrtf(1 - h * h);
      crater[n][0] = w * cosf(a);
      crater[n][1] = h;
      crater[n][2] = w * sinf(a);
      crater[n][3] = 0.13f + 0.24f * random_(n + 80);
    }
    // Planets: 128 is the plain colour, less is darker, more is lighter.
    for (int j = 0; j < TH; j++) {
      esphome::App.feed_wdt();
      const float lat = (j + 0.5f - TH / 2) / TH * PI_F, up = sinf(lat), flat = cosf(lat);
      for (int i = 0; i < TW; i++) {
        const float lon = i * 2 * PI_F / TW, x = flat * cosf(lon), z = flat * sinf(lon);
        const float rough = sinf(5 * x + 3 * up) * sinf(4 * z - 2 * x) + 0.5f * sinf(11 * z + 7 * up) * sinf(9 * x + 1);
        float v[KINDS];
        v[BANDS] = 0.75f * sinf(up * 11 + 0.55f * sinf(2 * lon + up * 3) + 0.25f * sinf(5 * lon)) + 0.12f * rough;
        v[GAS] = 0.5f * sinf(up * 17 + 0.5f * sinf(3 * lon + up * 5)) + 0.3f * sinf(up * 6 + 1);
        const float spot = (up - 0.32f) * (up - 0.32f) * 14 + (lon - 2) * (lon - 2) * 2.4f;
        if (spot < 1)
          v[GAS] = 0.95f - 0.5f * spot;
        const float land = rough + 0.4f * sinf(6 * up + 5 * x);
        v[ICE] = fabsf(up) > 0.86f ? 1 : land > 0.42f ? 0.75f : land > 0.3f ? 0.1f : -0.3f + 0.2f * rough;
        v[ROCK] = 0.22f * rough;
        for (const auto &o : crater) {
          const float away = sqrtf(std::max(0.0f, 2 - 2 * (x * o[0] + up * o[1] + z * o[2]))) / o[3];
          if (away < 0.8f)
            v[ROCK] = -0.62f + 0.2f * away;
          else if (away < 1.08f)
            v[ROCK] = 0.5f;
        }
        for (int k = 0; k < KINDS; k++)
          this->skin_of_[(k * TH + j) * TW + i] = (uint8_t) (128 + 127 * std::min(1.0f, std::max(-1.0f, v[k])));
      }
    }
    for (int i = 0; i <= 256; i++) {
      const float v = (i - 128) / 128.0f;
      this->arc_[i] = (uint8_t) std::min(63.0f, (asinf(std::min(1.0f, std::max(-1.0f, v))) / PI_F + 0.5f) * 64);
      this->flat_[i] = 1 / std::max(0.05f, sqrtf(std::max(0.0f, 1 - v * v)));
    }
    static const int COUNT[3] = {90, 45, 15};
    static const float SIZE[3] = {0.45f, 0.75f, 1.15f}, SPEED[3] = {0.15f, 0.4f, 1};
    int n = 0;
    for (int l = 0; l < 3; l++) {
      for (int i = 0; i < COUNT[l]; i++, n++) {
        const float p = random_(i * 5 + l * 9);
        this->stars_[n] = {random_(i + l * 200) * 360, random_(i * 3 + l * 77) * 170, SIZE[l] * (0.7f + 0.6f * random_(i * 7 + l)), p, SPEED[l],
                           p > 0.8f ? 0xFFD9B0u : p < 0.2f ? 0xB9D0FFu : 0xFFFFFFu};
      }
    }
  }

  // --- painting ------------------------------------------------------------------------
  // Like blend_, but dithered, so that faint glows do not show steps.
  static inline __attribute__((always_inline)) void veil_(uint16_t &o, uint16_t color, float a, int x, int y) {
    const int k = ((int) (a * 512) + BAYER[(y & 3) * 4 + (x & 3)]) >> 4;
    if (k > 0)
      o = over_(o, color, k > 32 ? 32 : k);
  }
  // A small round spot; about ten times faster than disc_.
  void spot_(float x, float y, float r, uint16_t color, float a) {
    x -= 0.5f;
    y -= 0.5f;
    const float out = (r + 0.5f) * (r + 0.5f), k = a * 32 / (2 * r);
    const int x1 = std::min(W - 1, (int) (x + r + 0.5f)), y1 = std::min(H - 1, (int) (y + r + 0.5f)), most = (int) (a * 32);
    for (int py = std::max(0, (int) (y - r + 0.5f)); py <= y1; py++) {
      const float dy = (py - y) * (py - y);
      for (int px = std::max(0, (int) (x - r + 0.5f)); px <= x1; px++) {
        const int c = std::min(most, (int) ((out - dy - (px - x) * (px - x)) * k));
        if (c > 0)
          this->bg_[py * W + px] = over_(this->bg_[py * W + px], color, c);
      }
    }
  }
  static inline __attribute__((always_inline)) uint16_t over_(uint16_t under, uint16_t over, int k) {  // k of 32 parts
    const uint32_t a = (under | (under << 16)) & 0x07E0F81F, b = (over | (over << 16)) & 0x07E0F81F;
    const uint32_t m = ((a * (32 - k) + b * k) >> 5) & 0x07E0F81F;
    return (uint16_t) (m | (m >> 16));
  }
  // A point of light between pixels.
  void spark_(float x, float y, uint16_t color, float a) {
    x -= 0.5f;
    y -= 0.5f;
    const int x0 = (int) floorf(x), y0 = (int) floorf(y);
    const float fx = x - x0, fy = y - y0;
    for (int j = 0; j < 2; j++) {
      for (int i = 0; i < 2; i++) {
        const int px = x0 + i, py = y0 + j;
        if (px >= 0 && px < W && py >= 0 && py < H)
          this->bg_[py * W + px] = blend_(this->bg_[py * W + px], color, a * (i ? fx : 1 - fx) * (j ? fy : 1 - fy) * 1.5f);
      }
    }
  }
  // Part of an orbit: solid, or dotted when `gap` is the distance of the dots.
  template<typename F> void path_(float r, float from, float to, float size, float gap, float a, F color) {
    const int n = std::max(1, (int) (fabsf(to - from) * r / gap));
    for (int i = 0; i <= n; i++) {
      const float p = from + (to - from) * i / n, x = CX + r * cos_(p), y = CY + r * sin_(p);
      if (x < W + 3 && y > -3 && y < H + 3)
        this->spot_(x, y, size, rgb_(color(i / (float) n)), a);
    }
  }
  void orbit_(float r, float from, float to, float size, float gap, float a, uint32_t c) {
    this->path_(r, from, to, size, gap, a, [c](float) { return c; });
  }

  // Space, the nebulae and the star itself. Kept until one of them changes.
  void sky_and_star_() {
    if (this->neb_[0] == this->sky_neb_[0] && this->neb_[1] == this->sky_neb_[1] && this->sun_ == this->sky_sun_ && this->sun_r_ == this->sky_r_ &&
        this->sun_glow_ == this->sky_glow_ && this->stale_ == 0) {
      this->sky_moves_ = false;
      memcpy(this->bg_, this->sky_, W * H * 2);
      return;
    }
    const uint32_t c = this->sun_.hex(), deep = mix_(0x0A0818, c, 0.25f);
    const float r = this->sun_r_, glow = this->sun_glow_;
    // While only colours change, each frame repaints a quarter of the rows.
    const bool whole = r != this->sky_r_;
    const bool same = this->neb_[0] == this->sky_neb_[0] && this->neb_[1] == this->sky_neb_[1] && this->sun_ == this->sky_sun_ && glow == this->sky_glow_;
    this->stale_ = whole ? 0 : same ? this->stale_ - 1 : 7;
    this->sky_moves_ = true;
    this->quarter_ = (this->quarter_ + 1) & 3;
    static int shine[340][3];  // by half pixels of the radius, 8.8 fixed point
    static uint8_t cover[340];
    const int sun[3] = {(int) this->sun_.r, (int) this->sun_.g, (int) this->sun_.b};
    for (int i = 0; i < 340 && (whole || this->quarter_ == 0); i++) {
      const float d = i / 2.0f, u = d / std::max(1.0f, r);
      cover[i] = (uint8_t) (32 * std::min(1.0f, std::max(0.0f, r - d + 0.5f)));
      float g = 0;
      static const float HALO[3][2] = {{2.7f, 0.28f}, {1.75f, 0.42f}, {1.25f, 0.6f}};
      for (const auto &h : HALO) {
        const float end = std::min(h[0] * r, 163.0f), f = (end - d) / std::max(1.0f, end - 0.8f * r);
        if (f > 0 && r > 2)
          g += h[1] * std::min(1.0f, f) * std::min(1.0f, f + 0.15f);
      }
      uint32_t body = u < 0.62f ? mix_(light_(c, 0.9f), light_(c, 0.45f), u / 0.62f) : u < 0.93f ? mix_(light_(c, 0.45f), c, (u - 0.62f) / 0.31f)
                                                                                          : mix_(c, light_(c, 0.55f), std::min(1.0f, (u - 0.93f) / 0.07f));
      body = mix_(deep, body, std::min(1.0f, 0.3f + 0.7f * glow));
      for (int k = 0; k < 3; k++) {
        const int halo = (int) (sun[k] * g * glow * 256), solid = ((body >> (16 - 8 * k)) & 255) * 256;
        shine[i][k] = cover[i] == 0 ? halo : solid;
      }
    }
    const int one[3] = {(int) this->neb_[0].r, (int) this->neb_[0].g, (int) this->neb_[0].b};
    const int two[3] = {(int) this->neb_[1].r, (int) this->neb_[1].g, (int) this->neb_[1].b};
    // The colour of a pixel in 8.8 fixed point.
    auto color = [&](int x, int y, int *v) {
      const uint8_t *fog = this->fog_ + (y * W + x) * 2;
      const int m = fog[0], n = fog[1];
      v[0] = 5 * 256 + one[0] * m + two[0] * n;
      v[1] = 6 * 256 + one[1] * m + two[1] * n;
      v[2] = 16 * 256 + one[2] * m + two[2] * n;
      if (x >= PX) {
        const int at = std::min(339, this->radius_[y * PW + x - PX] >> 5), k = cover[at];
        for (int i = 0; i < 3; i++)
          v[i] = std::min(65280, k == 0 ? v[i] + shine[at][i] : (v[i] * (32 - k) + shine[at][i] * k) >> 5);
      }
    };
    // To 5 or 6 bits, with ordered dithering of one step.
    auto put = [&](int x, int y, const int *v) {
      const int d = BAYER[(y & 3) * 4 + (x & 3)] * 2 + 1;
      this->sky_[y * W + x] = std::min(31, (v[0] + d * 64) >> 11) << 11 | std::min(63, (v[1] + d * 32) >> 10) << 5 | std::min(31, (v[2] + d * 64) >> 11);
    };
    // Four pixels share a colour, except at the edge of the star.
    const int rim0 = (int) ((r - 4) * 64), rim1 = (int) ((r + 4) * 64);
    for (int y = whole ? 0 : this->quarter_ * 2; y < H; y += whole ? 2 : 8) {
      for (int x = 0; x < W; x += 2) {
        int v[3];
        color(x, y, v);
        const int raw = x < PX ? 0xFFFF : this->radius_[y * PW + x - PX];
        const bool rim = raw > rim0 && raw < rim1;
        for (int i = 0; i < 4; i++) {
          if (rim && i > 0)
            color(x + (i & 1), y + (i >> 1), v);
          put(x + (i & 1), y + (i >> 1), v);
        }
      }
    }
    this->sky_neb_[0] = this->neb_[0];
    this->sky_neb_[1] = this->neb_[1];
    this->sky_sun_ = this->sun_;
    if (whole)
      this->sky_r_ = r;
    this->sky_glow_ = this->sun_glow_;
    memcpy(this->bg_, this->sky_, W * H * 2);
  }
  void field_(float t) {
    const float keep = this->sun_r_ + 1;
    for (const auto &s : this->stars_) {
      float x = fmodf(s.x - this->cam_ * 46 * s.speed - t * 1.2f * s.speed, 360);
      x += (x < 0 ? 360 : 0) - 20;
      if (x < -3 || x > W + 3 || (x - CX) * (x - CX) + (s.y - CY) * (s.y - CY) < keep * keep)
        continue;
      const float a = (0.35f + 0.55f * fabsf(sin_(t * (0.5f + s.phase) + s.phase * 20))) * text_shade_(std::max(0.0f, x));
      if (s.size > 1) {
        this->disc_(x, s.y, s.size * 2.6f, 0xCFE0FF, a * 0.13f);
        this->disc_(x, s.y, s.size, s.color, a);
      } else {
        this->spark_(x, s.y, rgb_(s.color), a * std::min(1.0f, s.size * 1.35f));
      }
    }
    // Now and then a shooting star.
    const int turn = (int) (t / 8.5f);
    const float p = (t - turn * 8.5f) / 0.8f;
    if (turn % 2 == 0 || p > 1 || this->voice_ > 0)
      return;
    const float x0 = 60 + 150 * random_(turn), y0 = 4 + 46 * random_(turn + 9), go = 105 * p, fade = sin_(p * PI_F);
    for (int i = 0; i < 34; i++)
      this->spark_(x0 + go - i * 0.92f, y0 + (go - i * 0.92f) * 0.42f, 0xFFFF, fade * (1 - i / 34.0f) * 0.9f);
  }
  // Slow flames around the star and a few grains on it.
  void corona_(float t) {
    const float r = this->sun_r_, k = this->sun_glow_;
    if (r < 8 || k < 0.03f)
      return;
    static float high[258];
    std::fill_n(high, 258, 0.0f);
    float most = 0;
    for (int i = 0; i < 44; i++) {
      const float w = sin_(i * 1.9f + t * 0.8f) * sin_(i * 0.53f - t * 0.55f), h = r * (0.2f + 0.62f * (0.5f + 0.5f * w) * (0.5f + 0.5f * w));
      const float at = i * 256 / 43.0f;
      for (int a = std::max(0, (int) at - 6); a <= std::min(256, (int) at + 7); a++) {
        const float f = 1 - fabsf(a - at) / 6.2f;
        if (f > 0)
          high[a] = std::max(high[a], h * f * f);
      }
      most = std::max(most, h);
    }
    const uint32_t c = this->sun_.hex();
    const uint16_t hot = rgb_(light_(c, 0.45f));
    const int from = (int) ((r - 0.5f) * 64), to = (int) ((r + most) * 64);
    for (int y = 0; y < H; y++) {
      uint16_t *o = this->bg_ + y * W;
      for (int x = std::max(PX, (int) (CX - r - most)); x < W; x++) {
        const int i = y * PW + x - PX, raw = this->radius_[i];
        if (raw < from || raw > to)
          continue;
        const float a = this->turn_[i] / 256.0f, d = raw / 64.0f - r;
        const int n = (int) a;
        const float h = high[n] + (high[n + 1] - high[n]) * (a - n);
        if (h > d + 0.2f)
          veil_(o[x], hot, 0.6f * k * (1 - std::max(0.0f, d) / h), x, y);
      }
    }
    for (int i = 0; i < 22; i++) {
      const float a = PI_F / 2 + random_(i) * PI_F + sin_(t * 0.2f + i) * 0.12f, q = r * (0.5f + 0.4f * random_(i + 50));
      this->disc_(CX + q * cos_(a), CY + q * sin_(a), r * (0.04f + 0.06f * random_(i + 9)), light_(c, i % 3 ? 0.8f : -0.35f), 0.16f * k);
    }
  }
  // A planet, lit by the star and turning. `near` is the strength of its air glow.
  void planet_(float cx, float cy, float r, Domain dom, uint32_t c, float t, float near) {
    static const uint8_t KIND[DOMAIN_COUNT] = {BANDS, ROCK, ICE, GAS, ICE, GAS, GAS, ROCK, BANDS, ROCK, ICE, ROCK, GAS, ICE};
    const bool ring = dom == SCENE;
    const uint8_t *map = this->skin_of_ + KIND[dom] * TW * TH;
    int lut[64][3];
    const uint32_t dark = mix_(c, 0x0B0824, 0.68f), pale = mix_(c, 0xFFFFFF, 0.55f);
    for (int i = 0; i < 64; i++) {
      const uint32_t v = i < 32 ? mix_(dark, c, i / 32.0f) : mix_(c, pale, (i - 32) / 31.0f);
      lut[i][0] = (v >> 16) & 255;
      lut[i][1] = (v >> 8) & 255;
      lut[i][2] = v & 255;
    }
    float lx = CX - cx, ly = CY - cy;
    const float len = std::max(1.0f, sqrtf(lx * lx + ly * ly));
    lx = lx / len * 0.84f;
    ly = ly / len * 0.84f;
    const float lz = 0.54f, ct = cos_(TILT), st = sin_(TILT), air = 1.55f, edge = 1 + 0.5f / r;
    const float reach = r * (ring ? 2.2f : near > 0.04f ? air : edge) + 1;
    const int spin = (int) (t * 5 + dom * 31) & (TW - 1);
    // Square roots by table: height of the sphere and the fading air.
    static float high[257];
    if (high[0] == 0) {
      for (int i = 0; i <= 256; i++)
        high[i] = sqrtf(1 - i / 256.0f);
    }
    float fade[65];
    const bool airy = near > 0.04f;
    for (int i = 0; airy && i <= 64; i++) {
      const float f = (air - sqrtf(1 + i / 64.0f * (air * air - 1))) / (air - 1);
      fade[i] = 0.55f * near * f * f;
    }
    const float solid = (1 - 0.5f / r) * (1 - 0.5f / r), scale = 64 / (air * air - 1);
    const uint16_t haze = rgb_(c), dust = rgb_(light_(c, 0.4f));
    for (int y = std::max(0, (int) (cy - reach)); y <= std::min(H - 1, (int) (cy + reach)); y++) {
      uint16_t *o = this->bg_ + y * W;
      const float v = (y + 0.5f - cy) / r, half = sqrtf(std::max(0.0f, reach * reach - (y - cy) * (y - cy))) + 1;
      const int last = std::min(W - 1, (int) (cx + half));
      for (int x = std::max(0, (int) (cx - half)); x <= last; x++) {
        const float u = (x + 0.5f - cx) / r, q = u * u + v * v, a = u * ct + v * st, b = v * ct - u * st;
        const bool inside = q < edge * edge;
        if (!inside && airy && q < air * air)
          veil_(o[x], haze, fade[q > 1 ? (int) ((q - 1) * scale) : 0], x, y);
        if (inside) {
          const float z = high[q < 1 ? (int) (q * 256) : 256];
          int row = (int) (b * 128) + 128;
          row = row < 0 ? 0 : row > 256 ? 256 : row;
          int col = (int) (a * this->flat_[row] * 128) + 128;
          col = col < 0 ? 0 : col > 256 ? 256 : col;
          const int *p = lut[map[this->arc_[row] * TW + ((this->arc_[col] + spin) & (TW - 1))] >> 2];
          float lit = u * lx + v * ly + z * lz;
          lit = lit < 0 ? 0 : lit;
          const int rim = (int) ((1 - z) * (1 - z) * lit * 95), k = (int) (44 + 261 * lit);
          const uint16_t color = quick_((p[0] * k >> 8) + rim, (p[1] * k >> 8) + rim, (p[2] * k >> 8) + rim, x, y);
          o[x] = q < solid ? color : blend_(o[x], color, (1 - sqrtf(q)) * r + 0.5f);
        }
        if (ring && (!inside || b > 0) && q > 1.3f * b * b) {
          const float w = sqrtf(a * a + b * b * 11), in = std::min(w - 1.32f, 2.14f - w) * r, gap = fabsf(w - 1.76f) * r;
          if (in > 0)
            veil_(o[x], dust, std::min(1.0f, in) * std::min(1.0f, 0.15f + gap * 0.6f) * (w < 1.76f ? 0.85f : 0.5f), x, y);
        }
      }
    }
  }
  // Thinking: stars fall into a black hole with a glowing disc.
  void black_hole_(float t, float k) {
    for (int i = 0; i < 64; i++) {
      float u = random_(i) + t * (0.10f + 0.12f * random_(i + 40));
      u -= floorf(u);
      const float r = 150 * (1 - u) + 30, a = random_(i + 80) * 2 * PI_F + u * u * 5 + t * 0.2f;
      const uint16_t c = rgb_(aurora_(random_(i) + t * 0.05f));
      for (int j = 0; j < 6; j++) {
        const float rr = r + j * 3 * (0.3f + u), aa = a - j * 0.03f, x = HX + rr * cos_(aa);
        this->spark_(x, CY + rr * sin_(aa) * 0.72f, c, k * u * (1 - j / 6.0f) * text_shade_(std::max(0.0f, x)));
      }
    }
    // By distance: the ring of bent light around the shadow.
    static uint16_t halo[256];
    static float bright[256];
    for (int i = 0; i < 256; i++) {
      const float d = i / 4.0f;
      halo[i] = rgb_(d < 32 ? mix_(0xFFF1D8, 0xFF9A5A, std::max(0.0f, d - 28.5f) / 3.5f) : mix_(0xFF9A5A, 0xC45ADC, std::min(1.0f, (d - 32) / 7)));
      bright[i] = d < 28 ? 0 : d < 32 ? 1 : d < 54 ? 0.75f * (54 - d) / 22 * (54 - d) / 22 : 0;
      bright[i] *= k * (0.88f + 0.12f * sin_(t * 3));
    }
    static uint16_t tint[18][16];
    static float wave[256];
    for (int n = 0; n < 18; n++) {
      for (int a = 0; a < 16; a++) {
        tint[n][a] = rgb_(mix_(mix_(0xFFF6E4, 0xFF9A5A, std::min(1.0f, n / 7.0f)), aurora_(n * 0.045f + a / 16.0f - t * 0.08f),
                               std::min(1.0f, std::max(0.0f, (n - 3) / 9.0f))));
      }
    }
    for (int a = 0; a < 256; a++)
      wave[a] = sin_(a * 2 * PI_F / 256);
    static float beam[256];  // the side that moves towards us is brighter
    for (int a = 0; a < 256; a++)
      beam[a] = 0.3f + 0.75f * powf(0.5f - 0.5f * cos_(a * 2 * PI_F / 256), 1.4f);
    static float band[256];  // across the disc
    for (int i = 0; i < 256; i++) {
      const float n = (i / 2.5f - 38) / 2.6f;
      band[i] = n <= 0 || n >= 17.5f ? 0 : 2.1f * k * std::min(1.0f, n) * (1 - n / 17.5f) * (0.74f + 0.26f * wave[(uint8_t) (n * 97)]);
    }
    const uint32_t phase = (uint32_t) (t * 100);
    for (int y = 0; y < HH; y++) {
      const int sy = CY - HH / 2 + y;
      uint16_t *o = this->bg_ + sy * W + HL;
      const uint8_t *p = this->hole_ + y * HW * 3;
      for (int x = 0; x < HW; x++, p += 3) {
        if (p[0] >= 220 && band[p[1]] == 0)
          continue;
        const bool front = p[2] < 128;
        auto disc = [&]() {
          if (band[p[1]] == 0)
            return;
          const int ni = (p[1] * 2 - 190) / 13;
          const float flow = 0.62f + 0.38f * wave[(uint8_t) (p[2] * 3 + ni * 11 - phase * (190 - ni * 7) / 100)];
          veil_(o[x], tint[ni][p[2] >> 4], std::min(1.0f, band[p[1]] * beam[p[2]] * flow), x, sy);
        };
        if (!front)
          disc();
        if (bright[p[0]] > 0)
          veil_(o[x], halo[p[0]], bright[p[0]], x, sy);
        if (p[0] < 118)
          o[x] = blend_(o[x], 0x0000, std::min(1.0f, 29.5f - p[0] / 4.0f) * k);
        if (front)
          disc();
      }
    }
  }
  // The voice: three waves around the star.
  void waves_(float t, float k) {
    const bool heard = this->voice_ == 1;
    const uint32_t c = this->sun_.hex();
    static const float DIM[3] = {1, 0.62f, 0.34f};
    for (int n = 2; n >= 0; n--) {
      const uint16_t color = rgb_(light_(c, 0.35f - 0.12f * n));
      const float loud = (heard ? 13 : 7) * k * (0.6f + 0.4f * sin_(t * 2.3f + n));
      for (int i = 0; i <= 210; i++) {
        const float s = i / 3.0f, a = PI_F / 2 + i * PI_F / 210, env = 0.35f + 0.65f * sin_(i * PI_F / 210);
        const float r = 52 + (22 + n * 13) * k + loud * env * (0.6f * sin_(s * 0.42f + t * 4 + n * 1.7f) + 0.6f * sin_(s * 0.23f - t * 2.6f + n));
        const float x = CX + r * cos_(a), y = CY + r * sin_(a);
        if (x < W + 2 && y > -2 && y < H + 2)
          this->spot_(x, y, 1.5f - 0.2f * n, color, 0.85f * k * DIM[n]);
      }
    }
  }

  uint32_t world_color_(Entity *e) { return e->on() ? this->color_(e) : 0x6F7480; }
  void paint_cosmos_() {
    const float t = now_();
    const float dt = std::min(0.1f, std::max(0.0f, t - this->at_)), k = 1 - expf(-dt * 7);
    this->at_ = t;
    this->painted_ = clock_ms();

    // Where the light, the colours and the camera are heading.
    uint32_t sun = 0xFFA63A, one = 0x5B2FD6, two = 0xD0563A;
    float r = 72, glow = 1, hole = 0;
    const bool top = this->level_ == DOMAINS, wheel = top || this->level_ == ENTITIES;
    Entity *e = this->level_ >= ENTITIES ? this->entity() : nullptr;
    const int n = top ? this->doms_.size() : wheel ? this->items_().size() : 0;
    if (this->voice_ > 0) {
      static const uint32_t FAR[5] = {0, 0x2A45C8, 0xE0508A, 0x1A6A5A, 0x6A1A3A};
      sun = voice_color_(this->voice_);
      one = this->voice_ == 2 ? 0x7A35E0 : sun;
      two = FAR[this->voice_];
      r = this->voice_ == 2 ? 4 : 52;  // the star collapses
      glow = this->voice_ == 2 ? 0 : 0.9f;
      hole = this->voice_ == 2;
    } else if (wheel) {
      const uint32_t c = top ? INFO[this->domain_()].color : this->world_color_(e);
      sun = mix_(0xFFA63A, c, 0.35f);
      one = c;
      two = mix_(c, 0x2A1060, 0.6f);
      r = 44;
      glow = 0.8f;
    } else if (e != nullptr) {
      const Reading now = this->reading_(e);
      const float f = now.live ? this->fraction_(e, this->value_) : 0;
      const bool hue = e->domain == LIGHT && e->color_mode;
      one = now.live ? this->accent_(e) : 0x6F7480;
      two = mix_(one, 0x3A1A80, 0.6f);
      sun = mix_(0x59303A, one, hue ? 1 : 0.25f + 0.75f * f);
      r = hue ? 60 : 38 + 28 * f;
      glow = hue ? 0.9f : 0.2f + 0.8f * f;
    }
    this->sun_.to(sun, k);
    this->neb_[0].to(one, k);
    this->neb_[1].to(two, k);
    auto ease = [k](float &v, float to, float near) { v = fabsf(to - v) < near ? to : v + (to - v) * k; };
    ease(this->sun_r_, r, 0.2f);
    ease(this->sun_glow_, glow, 0.01f);
    ease(this->hole_k_, hole, 0.01f);
    // The camera follows the wheel and flies a little deeper with every level.
    if (wheel && this->level_ == this->cam_level_)
      this->cam_goal_ += shortest_(this->pos_ - this->cam_pos_, n);
    else if (this->level_ == ADJUST && this->cam_level_ == ADJUST)
      this->cam_goal_ += (this->value_ - this->cam_pos_) / std::max(1.0f, e->max - e->min) * 1.5f;
    if (this->level_ != this->cam_level_)
      this->cam_goal_ += this->level_ > this->cam_level_ ? 0.9f : -0.9f;
    this->cam_level_ = this->level_;
    this->cam_pos_ = wheel ? this->pos_ : this->value_;
    this->cam_ += (this->cam_goal_ - this->cam_) * std::min(1.0f, k * 1.6f);

    this->sky_and_star_();
    this->field_(t);
    this->corona_(t);
    const float up = PI_F / 2, down = PI_F * 1.5f;
    if (this->voice_ > 0) {
      if (this->hole_k_ > 0.02f)
        this->black_hole_(t, this->hole_k_);
      if (this->voice_ != 2) {
        this->waves_(t, this->voice_blend_());
        const float a = PI_F + 0.55f * sin_(t * 0.5f);
        this->orbit_(134, up, down, 0.7f, 6.5f, 0.35f, 0xFFFFFF);
        this->planet_(CX + 134 * cos_(a), CY + 134 * sin_(a), 8, this->voice_ == 1 ? COVER : this->voice_ == 3 ? VACUUM : CLIMATE,
                      INFO[this->voice_ == 1 ? COVER : this->voice_ == 3 ? VACUUM : CLIMATE].color, t, 0.6f);
      }
      return;
    }
    if (this->level_ == HOME) {
      // One planet is the second hand, the other just passes by.
      if (this->second != this->last_second_) {
        this->last_second_ = this->second;
        this->second_at_ = clock_ms();
      }
      const float part = std::min(1.0f, (clock_ms() - this->second_at_) / 1000.0f);
      const float s = (this->second == 0 ? 60 * (1 - smooth_(part)) : std::max(0, this->second) - 1 + part) / 60;
      const float from = PI_F + 0.52f, a = from - s * 1.04f, b = PI_F - 0.45f + 0.35f * sin_(t * 0.13f);
      this->orbit_(96, up, down, 0.8f, 6.5f, 0.35f, 0xFFFFFF);
      this->orbit_(134, up, down, 0.8f, 6.5f, 0.35f, 0xFFFFFF);
      this->orbit_(134, a, from, 1.1f, 1.2f, 0.7f, 0x9FD4FF);
      this->planet_(CX + 96 * cos_(b), CY + 96 * sin_(b), 6.5f, CLIMATE, INFO[CLIMATE].color, t, 0.25f);
      this->planet_(CX + 134 * cos_(a), CY + 134 * sin_(a), 12, COVER, INFO[COVER].color, t, 0.7f);
      return;
    }
    if (wheel) {
      this->orbit_(116, up, down, 0.9f, 6.5f, 0.4f, 0xFFFFFF);
      for (int pass = 0; pass < 2; pass++) {  // the big one last
        for (int i = 0; i < n; i++) {
          const float d = this->offset_(i, n), far = fabsf(d);
          if (far > 1.8f || (far < 0.5f) != (pass == 1))
            continue;
          const Domain dom = top ? this->doms_[i] : this->items_()[i]->domain;
          const float s = smooth_(1 - far), a = PI_F - d * 0.62f, orbit = 116 + 4 * s, size = 10 + (dom == SCENE ? 13 : 22) * s;
          this->planet_(CX + orbit * cos_(a), CY + orbit * sin_(a), size, dom, top ? INFO[dom].color : this->world_color_(this->items_()[i]),
                        t + (top ? 0 : i * 3), 0.15f + 0.85f * s);
        }
      }
      return;
    }
    const Reading now = this->reading_(e);
    const bool hue = e->domain == LIGHT && e->color_mode;
    const float f = now.live ? this->fraction_(e, this->value_) : 0, from = PI_F - 0.6f, to = from + f * 1.2f;
    if (hue) {
      this->path_(128, from, from + 1.2f, 2.2f, 1.2f, 0.8f, [](float p) { return hue_(p * 359); });
    } else {
      this->orbit_(128, from, from + 1.2f, 0.9f, 6.5f, 0.6f, 0xFFFFFF);
      if (f > 0.004f)
        this->path_(128, from, to, 1.7f, 1.2f, 0.8f, [c = one](float p) { return mix_(c, 0xFFFFFF, p > 0.7f ? (p - 0.7f) * 2 : 0); });
    }
    if (e->domain == CLIMATE && !std::isnan(e->current)) {
      const float a = from + this->fraction_(e, e->current) * 1.2f;
      this->disc_(CX + 128 * cos_(a), CY + 128 * sin_(a), 4, 0x8FD0FF);
    }
    this->planet_(CX + 128 * cos_(to), CY + 128 * sin_(to), 13, e->domain, one, t, 1);
  }

  // --- words ---------------------------------------------------------------------------
  static constexpr uint32_t MIST = 0xB9BBE0;
  void cosmos_home_() {
    this->sun_battery_(300, !this->charging_ && this->battery_level_ <= 20 ? 0xA3001E : 0x4A1F00);
    this->text_(this->date, 17, 27, this->body, MIST, 1, 178);
    this->text_(this->clock_text_(), 13, 85, this->clock, 0xFFFFFF);
    if (this->home_notice_(17, 124, 0, 176))
      return;
    if (!this->weather.empty()) {
      this->icon_(this->weather_icon, 28 + this->dx_, 115, this->icon, 0xFFD27A, 1);
      this->text_(this->weather, 48, 121, this->label, 0xFFFFFF, 1, 150);
    }
    this->text_(this->house_(190), 17, 151, this->body, MIST, 1, 190);
  }
  void cosmos_wheel_() {
    const bool top = this->level_ == DOMAINS;
    Entity *e = top ? nullptr : this->entity();
    const uint32_t c = top ? INFO[this->domain_()].color : this->world_color_(e);
    std::string s = top ? this->summary_(this->domain_()) : this->status_(e, true);
    if (top) {
      const std::string name = this->t(INFO[this->domain_()].name);
      this->text_(name, 16, 82, this->fitting_(name, 168), 0xFFFFFF, 1, 172);
    } else {
      this->text_(this->t(INFO[e->domain].name), 17, 28, this->label, INFO[e->domain].color, 1, 172);
      this->name_(e->name, 15, 82, 0xFFFFFF, 168);
    }
    this->icon_(this->glyph_(this->domain_(), e), 26 + this->dx_, 107, this->icon_small, top || e->on() ? c : 0x9A9DB5, 1);
    this->text_(s, 41, 112, this->body, 0xD0D2F2, 1, 146);
  }
  void cosmos_adjust_() {
    Entity *e = this->entity();
    Reading r = this->reading_(e);
    const uint32_t c = r.live ? this->accent_(e) : 0x8B8FA6;
    this->text_(e->name, 17, 28, this->label, 0xE8E9FF, 1, 178);
    this->draw_reading_(r, 12, 105, r.live ? 0xFFFFFF : 0x9A9DB5, c, 172);
    this->text_(r.sub, 17, 134, this->body, 0xC9CBEE, 1, 172);
    this->mode_dots_(e, 0xFFFFFF);
  }
  void cosmos_voice_() {
    const std::string name = this->voice_name_();
    const uint32_t c = voice_color_(this->voice_);
    if (this->voice_ == 1) {
      this->text_(name, 15, 96, this->fitting_(name, 184), 0xFFFFFF);
      return;
    }
    this->text_(name, 16, 28, this->label, c, 1, 180);
    if (this->voice_ == 2) {
      this->busy_dots_(24 + width_(name, this->label), 24);
      this->paragraph_(this->question, 16, 42, 158, 118, this->voice_font, 0xFFFFFF);
    } else {
      this->draw_reply_(16, 38, 180, 0xFFFFFF);
    }
  }

  uint16_t *sky_{}, *turn_{};
  uint8_t *fog_{}, *hole_{}, *skin_of_{};
  bool ready_{false}, failed_{false};
  int stale_{0}, quarter_{0};
  bool sky_moves_{false};
  uint8_t arc_[257];
  float flat_[257];
  Star stars_[STARS];
  Shade sun_, neb_[2], sky_sun_, sky_neb_[2];
  float sun_r_{68}, sun_glow_{0}, hole_k_{0}, sky_r_{-1}, sky_glow_{-1};
  float at_{0}, cam_{0}, cam_goal_{0}, cam_pos_{0};
  int cam_level_{HOME}, last_second_{-1};
  uint32_t painted_{0}, second_at_{0};
};

inline CosmosUI ui;  // NOLINT

}  // namespace knob
