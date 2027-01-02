#pragma once
// Knob UI: a rotary-first Home Assistant remote for a 320x170 screen.
//
// Everything lives on a dial whose centre sits just outside the right edge of
// the screen, where the physical knob is. The device list is not compiled in:
// Home Assistant renders it from a template and sends it over the native API.

#include <esp_wifi.h>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "esphome/components/api/api_pb2.h"
#include "esphome/components/api/api_server.h"
#include "esphome/components/lvgl/lvgl_esphome.h"
#include "esphome/core/color.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "i18n.h"
#include "remotes.h"

namespace knob {

static const char *const TAG = "knob";
static constexpr int W = 320, H = 170, CX = 346, CY = 85;
static constexpr float PI_F = 3.14159265f;

// Every animation reads this clock. dev/recorder.h swaps it for one that only
// moves between frames, so recordings are smooth whatever the Wi-Fi does.
inline uint32_t (*clock_ms)() = [] { return (uint32_t) esphome::millis(); };

// The order is the order of the menu.
enum Domain : uint8_t {
  LIGHT, CLIMATE, SENSOR, MEDIA, COVER, FAN, HUMIDIFIER, SWITCH, SCENE, LOCK, VALVE, VACUUM, MOWER, REMOTE, SYSTEM, DOMAIN_COUNT
};
enum Level : uint8_t { HOME, DOMAINS, ENTITIES, ADJUST };

struct DomainInfo {
  const char *icon;
  uint32_t color;
  const char *name;
};
static const DomainInfo INFO[DOMAIN_COUNT] = {
    {"\U000F0335", 0xFFC24B, "Lights"},       {"\U000F050F", 0xFF7A4D, "Climate"},
    {"\U000F029A", 0x8F9BFF, "Sensors"},       {"\U000F075A", 0xFF5F8F, "Music"},
    {"\U000F00AC", 0x5FC8F0, "Covers"},        {"\U000F0210", 0x62DCCB, "Fans"},
    {"\U000F1099", 0x58A6FF, "Humidity"},      {"\U000F0425", 0x9BD45F, "Switches"},
    {"\U000F0E0C", 0xB69CFF, "Scenes"},        {"\U000F033E", 0xF0D77B, "Security"},
    {"\U000F184D", 0x3FB8A9, "Valves"},        {"\U000F070D", 0x4FD6A5, "Vacuum"},
    {"\U000F11F7", 0x8CCB4A, "Mower"},         {"\U000F0454", 0xFF9A6B, "Remotes"},
    {"\U000F0493", 0xB9C6C0, "Settings"},
};

struct Entity {
  Domain domain;
  std::string id, name, area, state, title, artist;
  // SENSOR: the unit, or the device class of a binary sensor. LOCK: how an alarm is armed.
  std::string kind;
  bool code_off{false}, code_on{false};  // LOCK: needs a code to open or disarm, to arm
  bool dimmable{false}, colorful{false}, color_mode{false}, positional{true};
  float min{0}, max{100}, step{2};
  float value{0}, current{NAN}, hue{38};
  const char *icon{nullptr};   // REMOTE: kind is what a press does, see open_remote_()
  int key{NO_KEY}, key_down{NO_KEY}, key_press{NO_KEY}, slot{-1};
  uint32_t hold_until{0};  // ignore echoes from Home Assistant while the user is turning

  bool action() const { return domain == SCENE || domain == VACUUM || domain == MOWER; }
  bool room() const { return domain == SENSOR && id[0] == 'r'; }     // temperature and humidity together
  bool binary() const { return domain == SENSOR && id[0] == 'b'; }
  bool alarm() const { return domain == LOCK && id[0] == 'a'; }
  bool opening() const { return kind == "opening" || kind == "window" || kind == "door" || kind == "garage_door"; }
  bool watched() const {  // something is wrong, or at least open, when it is on
    if (!binary())
      return false;
    for (const char *k : {"moisture", "smoke", "gas", "carbon_monoxide", "safety", "problem", "tamper", "heat", "cold"}) {
      if (kind == k)
        return true;
    }
    return opening();
  }
  bool alert() const {
    return domain == LOCK ? state == "triggered" || state == "jammed" : watched() && state == "on";
  }
  bool adjustable() const {
    if (domain == LIGHT)
      return dimmable;
    if (domain == REMOTE)
      return kind == "pair" || kind == "pad";
    return domain == CLIMATE || domain == MEDIA || domain == SYSTEM || domain == HUMIDIFIER ||
           ((domain == COVER || domain == FAN || domain == VALVE) && positional);
  }
  bool available() const { return state != "unavailable"; }
  bool on() const {
    if (domain == SYSTEM || domain == SCENE || domain == REMOTE)
      return true;
    if (domain == CLIMATE)
      return state != "off" && available();
    if (domain == MEDIA)
      return state == "playing";
    if (domain == COVER || domain == VALVE)
      return state != "closed" && available();
    if (domain == VACUUM || domain == MOWER)
      return state == "cleaning" || state == "mowing" || state == "returning";
    if (domain == SENSOR && !binary())
      return available();
    if (domain == LOCK)  // on means secured
      return state == "locked" || state == "locking" || state == "pending" || state == "triggered" || state.rfind("arm", 0) == 0;
    return state == "on";
  }
  float target() const { return domain == LIGHT && color_mode ? hue : value; }
};

static constexpr int SKIN_COUNT = 6;
static const char *const SKINS[SKIN_COUNT] = {"Dial", "Vinyl", "Flood", "Lens", "Board", "Cosmos"};

// The device's own settings. `choices`: picked from a list, 0 for a percentage.
struct Setting {
  const char *id, *name, *icon;
  int choices;
  float value;
};
static constexpr int TIMEOUTS[] = {0, 10, 20, 45, 120, 300};  // seconds; 0: 20 on battery, 45 on USB
static constexpr int TIMEOUT_COUNT = 6, INFO_COUNT = 4;
static const Setting SETTINGS[] = {{"@volume", "Volume", "\U000F057E", 0, 60},
                                   {"@screen", "Brightness", "\U000F00DF", 0, 100},
                                   {"@skin", "Skin", "\U000F03D8", SKIN_COUNT, 0},
                                   {"@lang", "Language", "\U000F05CA", LANG_COUNT, 0},
                                   {"@timeout", "Screen off", "\U000F051B", TIMEOUT_COUNT, 0},
                                   {"@ring", "Light ring", "\U000F1978", 0, 60},
                                   {"@wake", "Wake word", "\U000F036C", 2, 1},
                                   {"@flip", "Knob side", "\U000F0475", 2, 0},
                                   {"@knob", "Knob direction", "\U000F1B96", 2, 0},
                                   {"@info", "About", "\U000F02FD", INFO_COUNT, 0}};

struct Fonts {
  const lv_font_t *clock{}, *huge{}, *title{}, *voice{}, *label{}, *body{};
};

// Model, input and the "Dial" look. skins.h and cosmos.h derive the other looks from it.
class UI {
 public:
  virtual ~UI() = default;
  // --- set by the YAML glue
  int lang{0};
  Fonts fonts[SKIN_COUNT];
  const lv_font_t *icon{}, *icon_small{}, *icon_huge{}, *icon_setup{}, *tiny{};
  int skin{0};
  std::string temperature, sky;  // "6°" and the raw weather condition
  float elevation{NAN};          // of the sun, for skins that draw the sky
  std::function<void(const std::string &, float)> local;
  // Recordings only: when set, nothing is read from or sent to Home Assistant.
  std::function<void(const std::string &action, Entity *e)> fake_home;
  std::string date, weather, notice;
  std::string about[INFO_COUNT];  // battery, network, address, version

  void set_about(int i, const std::string &text) {
    if (this->about[i] == text)
      return;
    this->about[i] = text;
    if (this->level_ >= ENTITIES && this->domain_() == SYSTEM)
      this->dirty();
  }
  const char *weather_icon{"\U000F0590"};
  int hour{-1}, minute{0}, second{0};
  bool connected{false};
  bool flipped{false};  // the knob is on the left
  Remotes remotes;

  // Percent (-1: unknown, not shown) and whether external power is there.
  void set_battery(int percent, bool charging) {
    if (percent == this->battery_level_ && charging == this->charging_)
      return;
    this->battery_level_ = percent;
    this->charging_ = charging;
    if (this->level_ == HOME)
      this->dirty();
  }

  // Covers everything, until it is called with an empty title.
  void show_message(const char *icon, const std::string &title, const std::string &text) {
    this->message_icon_ = icon;
    this->message_title_ = title;
    this->message_text_ = text;
    this->dirty();
  }

  // An update is being written: percent, or -1 when it is over. Nothing else runs
  // meanwhile, so the screen is drawn here and now.
  void show_install(int percent) {
    this->install_ = percent;
    this->intro_ = -1;
    this->dirty();
    if (this->root_ == nullptr || percent < 0)
      return;
    lv_obj_invalidate(this->root_);
    lv_refr_now(nullptr);
  }

  // The start animation. `speed` above 1 shortens it, for waking up.
  void play_intro(float speed) {
    this->intro_ = 0;
    this->intro_speed_ = speed;
    this->intro_at_ = this->last_tick_ = clock_ms();
    this->intro_frames_ = this->frames_;
    this->intro_gap_ = 0;
  }
  bool intro_running() const { return this->intro_ >= 0; }

  // First start: 1 no Wi-Fi yet, 2 joining it, 3 waiting for Home Assistant, 0 done.
  // Takes the place of the clock; the menu still works. `name`: the hotspot and the device.
  void set_setup(int step, const std::string &name) {
    if (step == this->setup_)
      return;
    this->setup_ = step;
    this->setup_name_ = name;
    this->dirty();
  }
  bool in_setup() const { return this->setup_ != 0; }

  void set_skin(int s) {
    this->skin = std::min(SKIN_COUNT - 1, std::max(0, s));
    const Fonts &f = this->fonts[this->skin];
    this->clock = f.clock;
    this->huge = f.huge;
    this->title = f.title;
    this->voice_font = f.voice;
    this->label = f.label;
    this->body = f.body;
    this->bg_alpha_ = -1;
    this->dirty();
  }

  void set_lang(int l) {
    this->lang = std::min(LANG_COUNT - 1, std::max(0, l));
    for (auto *e : this->all_) {
      if (e->domain == SYSTEM)
        e->name = this->t(setting_(e).name);
    }
    this->sync_remotes_();
    this->show_weather(this->sky, this->outside_);
    this->dirty();
  }

  virtual void begin(lv_obj_t *obj) {
    this->set_skin(this->skin);
    this->root_ = obj;
    this->mask_ = static_cast<uint8_t *>(heap_caps_malloc(W * H, MALLOC_CAP_SPIRAM));
    this->bg_ = static_cast<uint16_t *>(heap_caps_calloc(W * H, 2, MALLOC_CAP_SPIRAM));
    if (this->mask_ == nullptr || this->bg_ == nullptr) {
      ESP_LOGE(TAG, "No memory for the background");
      return;
    }
    for (int y = 0; y < H; y++) {
      for (int x = 0; x < W; x++) {
        float d = sqrtf((x - CX) * (x - CX) + (y - CY) * (y - CY));
        this->mask_[y * W + x] = (uint8_t) (255 * std::min(1.0f, std::max(0.0f, 1.0f - (d - 30) / 205.0f)));
      }
    }
    this->bg_img_ = {};
    this->bg_img_.header.magic = LV_IMAGE_HEADER_MAGIC;
    this->bg_img_.header.cf = LV_COLOR_FORMAT_RGB565;
    this->bg_img_.header.w = W;
    this->bg_img_.header.h = H;
    this->bg_img_.header.stride = W * 2;
    this->bg_img_.data_size = W * H * 2;
    this->bg_img_.data = reinterpret_cast<const uint8_t *>(this->bg_);
    lv_obj_add_event_cb(
        obj, [](lv_event_t *e) { static_cast<UI *>(lv_event_get_user_data(e))->draw_(lv_event_get_layer(e)); },
        LV_EVENT_DRAW_MAIN, this);
    for (const auto &s : SETTINGS)
      this->add_local(s.id, s.value, s.choices ? s.choices - 1 : 100);
    this->find_("@skin")->value = this->skin;
    this->find_("@lang")->value = this->lang;
    this->set_lang(this->lang);
    this->rebuild_();
    this->dirty();
  }

  void dirty() { this->dirty_ = true; }
  void draw(lv_layer_t *layer) { this->draw_(layer); }
  Level level() const { return this->level_; }
  bool voice_visible() const { return this->voice_ > 0; }

  // --- device list -----------------------------------------------------------
  // One entity per line: id|name|area|flags|min|max|step, and @weather|entity
  void load(const std::string &list) {
    if (list == this->last_list_)
      return;  // asked for often, seldom different
    this->last_list_ = list;
    std::vector<Entity *> fresh;
    size_t start = 0;
    bool added = false;
    while (start < list.size()) {
      size_t end = list.find('\n', start);
      if (end == std::string::npos)
        end = list.size();
      std::string f[7];
      size_t p = start;
      for (auto &field : f) {
        size_t q = std::min(list.find('|', p), end);
        field = list.substr(p, q - p);
        p = std::min(q + 1, end);
      }
      start = end + 1;
      if (f[0] == "@weather") {
        added |= this->watch_weather_(f[1]);
        continue;
      }
      Domain dom;
      if (!parse_domain_(f[0], dom))
        continue;
      Entity *e = this->find_(f[0]);
      if (e == nullptr) {
        e = new Entity();  // NOLINT: entities live as long as their subscriptions, i.e. forever
        e->domain = dom;
        e->id = f[0];
        this->all_.push_back(e);
        this->subscribe_(e);
        added = true;
      }
      e->name = f[1];
      e->area = f[2];
      e->dimmable = f[3].find('d') != std::string::npos;
      e->colorful = f[3].find('c') != std::string::npos;
      e->positional = f[3].find('p') != std::string::npos;
      if (dom == SENSOR) {
        e->kind = f[3];
        const size_t mu = e->kind.find("\u03bc");  // the fonts only have the micro sign
        if (mu != std::string::npos)
          e->kind.replace(mu, 2, "\u00b5");
      } else if (dom == LOCK) {
        e->kind = f[4];
        e->code_off = f[3].find('k') != std::string::npos;
        e->code_on = f[3].find('a') != std::string::npos;
      } else if (dom == HUMIDIFIER) {
        e->min = number_(f[4], 0);
        e->max = number_(f[5], 100);
      } else if (dom == CLIMATE) {
        e->min = number_(f[4], 5);
        e->max = number_(f[5], 30);
        e->step = number_(f[6], 0.5f);
      }
      fresh.push_back(e);
    }
    ESP_LOGI(TAG, "%u devices from Home Assistant", (unsigned) fresh.size());
    const bool first = this->listed_.empty();
    this->listed_ = fresh;
    this->rebuild_();
    if (first && this->level_ == HOME)
      this->dom_ = 0;  // until now only the device's own settings were there
    if (added) {
      // Subscriptions made after the client connected are only sent when asked for.
      for (auto &client : esphome::api::global_api_server->active_clients())
        client->on_subscribe_home_assistant_states_request();
    }
  }

  void show_weather(const std::string &condition, float degrees) {
    struct Sky {
      const char *id, *icon, *name;
    };
    static const Sky SKY[] = {
        {"clear-night", "\U000F0594", "clear"},      {"cloudy", "\U000F0590", "cloudy"},
        {"exceptional", "\U000F0026", "severe weather"}, {"fog", "\U000F0591", "fog"},
        {"hail", "\U000F0592", "hail"},              {"lightning", "\U000F0593", "storm"},
        {"lightning-rainy", "\U000F067E", "storm"},  {"partlycloudy", "\U000F0595", "partly cloudy"},
        {"pouring", "\U000F0596", "heavy rain"},     {"rainy", "\U000F0597", "rain"},
        {"snowy", "\U000F0598", "snow"},             {"snowy-rainy", "\U000F067F", "sleet"},
        {"sunny", "\U000F0599", "sunny"},            {"windy", "\U000F059D", "windy"},
        {"windy-variant", "\U000F059E", "windy"}};
    this->sky = condition;
    this->outside_ = degrees;
    this->weather.clear();
    this->temperature.clear();
    for (const auto &w : SKY) {
      if (condition == w.id) {
        this->weather_icon = w.icon;
        this->weather = this->t(w.name);
      }
    }
    if (!std::isnan(degrees)) {
      this->temperature = fmt_("%.0f°", degrees);
      this->weather = this->weather.empty() ? this->temperature : this->temperature + ", " + this->weather;
    }
    this->dirty();
  }

  void set_local(const char *id, float value) {
    Entity *e = this->find_(id);
    if (e != nullptr && !held_(e) && e->value != value) {
      e->value = value;
      this->dirty();
    }
  }

  // --- input -----------------------------------------------------------------
  void home() { this->go_(HOME); }
  void rewind() {  // the next turn opens the menu at its beginning
    this->dom_ = this->ent_ = 0;
    this->home();
  }

  void turn(int dir) {
    uint32_t now = this->touched_ = clock_ms();
    if (this->learn_.on) {
      this->learn_step_(dir);
      return;
    }
    this->ring_steps_ += dir;
    int fast = now - this->last_turn_ < 45 ? 4 : (now - this->last_turn_ < 90 ? 2 : 1);
    this->last_turn_ = now;
    this->flash_until_ = 0;
    this->hold_ = nullptr;
    if (this->level_ == HOME) {
      this->go_(DOMAINS);
    } else if (this->level_ == DOMAINS) {
      this->step_(this->dom_, dir);
    } else if (this->level_ == ENTITIES) {
      this->step_(this->ent_, dir);
    } else {
      Entity *e = this->entity();
      if (e->domain == REMOTE) {
        const bool across = e->color_mode;
        this->remotes.send(e->slot, across ? (dir > 0 ? K_RIGHT : K_LEFT) : dir > 0 ? e->key : e->key_down);
        e->value = 50 + 32 * dir;  // the pointer jumps and swings back
        this->dirty();
        return;
      }
      if (e->domain == LIGHT && e->color_mode) {
        e->hue = fmodf(e->hue + dir * 6 * fast + 360, 360);
        e->state = "on";
      } else {
        float step = e->domain == CLIMATE ? e->step : (float) fast * (e->domain == SYSTEM ? 1 : 2);
        if (choices_(e))
          e->value = wrap_((int) e->value + dir, choices_(e));
        else {
          const float before = e->value;
          e->value = std::min(e->max, std::max(e->min, e->value + dir * step));
          if (e->value == before)
            this->wave_(LAP, 0xFFFFFF);  // the end of the scale
        }
        if (e->domain == LIGHT || e->domain == FAN)
          e->state = e->value > 0 ? "on" : "off";
        if (e->domain == COVER || e->domain == VALVE)
          e->state = e->value > 0 ? "open" : "closed";
      }
      e->hold_until = now + 3000;
      this->pending_ = e;
      this->pending_at_ = now + (e->domain == SYSTEM ? 0 : e->domain == CLIMATE || e->domain == HUMIDIFIER ? 900 : 180);
    }
    this->dirty();
  }

  // Returns true when the click means "talk to me".
  bool click() {
    this->touched_ = clock_ms();
    if (this->learn_.on) {
      this->learn_click_();
      return false;
    }
    if (this->level_ == HOME)
      return true;
    if (this->level_ == DOMAINS) {
      this->ent_ = 0;
      this->wave_(SPREAD, INFO[this->domain_()].color);
      this->go_(ENTITIES);
      return false;
    }
    Entity *e = this->entity();
    if (this->level_ == ENTITIES) {
      if (!e->available()) {
        this->refuse_();
        return false;
      }
      if (e->domain == REMOTE && this->open_remote_(e))
        return false;
      if (e->adjustable()) {
        e->color_mode = false;
        this->go_(ADJUST);
      } else {
        this->activate_(e);
      }
      return false;
    }
    if (e->domain == CLIMATE || e->domain == SYSTEM || (e->kind == "pair" && e->key_press == NO_KEY)) {
      this->back();
    } else if (e->colorful && this->click_at_ != 0) {  // second click: brightness <-> colour
      this->click_at_ = 0;
      e->color_mode = !e->color_mode;
      this->value_ = e->target();
      this->dirty();
    } else if (e->colorful) {
      this->click_at_ = clock_ms() + 320;
    } else {
      this->activate_(e);
    }
    return false;
  }

  bool back() {
    if (this->learn_.on) {
      this->learn_end_();
      return true;
    }
    if (this->level_ == HOME)
      return false;
    if (this->level_ == ENTITIES && this->folder_ != NO_FOLDER) {
      this->folder_ == EDIT ? this->open_folder_(BUTTONS, this->folder_slot_, 1000) : this->close_folder_();
      return true;
    }
    this->flush_();
    this->go_((Level) (this->level_ - 1));
    return true;
  }

  // Unlocking, arming and disarming need the knob held down. True: a hold belongs
  // to the lock on the screen and not to the voice assistant.
  bool hold_start() {
    if (this->learn_.on || this->level_ != ENTITIES || this->voice_ > 0 || this->guarded_(this->entity()) == nullptr)
      return false;
    this->hold_ = this->entity();
    this->say_("Keep holding", 5000);
    return true;
  }
  void hold_done() {
    Entity *e = this->hold_;
    this->hold_end();
    const char *action = e == nullptr || this->level_ != ENTITIES || e != this->entity() ? nullptr : this->guarded_(e);
    if (action == nullptr)
      return;
    if (e->domain == REMOTE) {
      this->remotes.remove(e->slot);
      this->sync_remotes_();
      this->close_folder_();
      this->say_("Deleted");
      this->wave_(GATHER, INFO[REMOTE].color);
      return;
    }
    this->answer_(e);
    this->call_((action + (e->alarm() && !e->on() ? e->kind : "")).c_str(), e->id);
  }
  void hold_end() {
    if (this->hold_ == nullptr)
      return;
    this->hold_ = nullptr;
    this->flash_until_ = 0;
    this->dirty();
  }

  // --- infrared ----------------------------------------------------------------
  bool learning() const { return this->learn_.on; }
  void begin_remotes() {
    this->remotes.begin();
    this->sync_remotes_();
    this->rebuild_();
  }
  // For Home Assistant: "TV 2" as on the screen, or "tv 2", and a button like "volume_up".
  bool send_remote(const std::string &device, const std::string &button) {
    auto plain = [](std::string s) {
      std::string out;
      for (char c : s) {
        if (c != ' ' && c != '_' && c != '-')
          out += (char) tolower((unsigned char) c);
      }
      return out;
    };
    for (const auto &d : this->remotes.devices) {
      const std::string number = d.number > 1 ? std::to_string(d.number) : "";
      if (plain(device) != plain(this->remote_name_(d)) && plain(device) != plain(remote_types()[d.type].id + number))
        continue;
      for (int key = 0; key < KEY_COUNT; key++) {
        if (plain(key_id(key)) == plain(button))
          return this->remotes.send(d.slot, key);
      }
    }
    return false;
  }

  Entity *find(const std::string &id) { return this->find_(id); }
  Entity *entity() { return this->items_()[this->ent_]; }

  // --- voice: 1 listening, 2 thinking, 3 replying, 4 error, 0 hidden -----------
  void voice(int phase) {
    this->touched_ = clock_ms();
    this->bg_alpha_ = -1;
    if (phase == 1) {
      this->question.clear();
      this->answer.clear();
    }
    if (phase != this->voice_) {
      this->voice_since_ = clock_ms();
      this->voice_before_ = this->voice_;
    }
    if (phase == 0)
      this->shown_ = 0;
    this->voice_ = phase;
    this->dirty();
  }
  std::string question, answer;

  // --- LED ring: same colour and value as the screen ---------------------------
  esphome::Color led(int i, int count) {
    if (this->install_ >= 0) {
      const float b = std::min(1.0f, std::max(0.0f, this->install_ / 100.0f * count - i));
      return esphome::Color((uint8_t) (0x7F * b * 0.6f), (uint8_t) (0xE3 * b * 0.6f), (uint8_t) (0xC2 * b * 0.6f));
    }
    if (this->intro_ >= 0) {  // lights up around the knob with the dial on the screen, then fades
      const float b = std::min(1.0f, std::max(0.0f, (this->intro_ - 0.9f * i / count) * 6)) *
                      std::min(1.0f, std::max(0.0f, (INTRO - this->intro_) * 2.5f));
      const uint32_t c = aurora_((float) i / count - this->intro_ * 0.5f);
      return esphome::Color((uint8_t) ((c >> 16) * b), (uint8_t) (((c >> 8) & 255) * b), (uint8_t) ((c & 255) * b));
    }
    float t = clock_ms() / 1000.0f, b = 0;
    uint32_t c = 0;
    if (this->learn_.on && this->voice_ == 0) {  // breathes while it waits, full once it has a button
      b = this->learn_.done_at || this->learn_.have ? 1 : 0.12f + 0.1f * sinf(t * 3);
      return esphome::Color((uint8_t) (0x7F * b), (uint8_t) (0xE3 * b), (uint8_t) (0xC2 * b));
    }
    if (this->voice_ > 0) {
      c = voice_color_(this->voice_);
      if (this->voice_ == 2) {
        // Two comets chasing each other over a faint glow, in the screen's colours.
        float d = fmodf(t * 0.75f * count - i + count * 1000, count / 2.0f);
        b = 0.06f + 0.94f * powf(std::max(0.0f, 1 - d / (count * 0.4f)), 2);
        c = aurora_((float) i / count - t * 0.35f);
      } else {
        b = 0.3f + 0.7f * (0.5f + 0.5f * sinf(t * 5 + i * 0.785f));
      }
    } else if (this->level_ == DOMAINS || this->level_ == ENTITIES) {
      c = this->ring_menu_(i, count);
      b = 1;
    } else if (this->level_ == ADJUST) {
      Entity *e = this->entity();
      c = this->color_(e);
      b = 0.36f;  // the whole scale glows, the level is bright on it
      if (e->domain == REMOTE)
        c = this->ring_menu_(i, count), b = 1;
      else if (e->domain == LIGHT && e->color_mode)
        b = 1;
      else if (e->on() || e->domain == MEDIA)
        b += 0.64f * std::min(1.0f, std::max(0.0f, this->fraction_(e, this->value_) * count - i));
    }
    if (this->voice_ == 0 && this->level_ != HOME) {
      c = this->ring_wave_(mix_(0, c, b), i, count);
      b = 1;
    }
    return esphome::Color(((c >> 16) & 255) * b, ((c >> 8) & 255) * b, (c & 255) * b);
  }

  // --- animation ---------------------------------------------------------------
  void tick() {
    if (this->bg_ == nullptr)
      return;
    uint32_t now = clock_ms();
    float dt = std::min(0.08f, (now - this->last_tick_) / 1000.0f);
    this->intro_gap_ = std::max(this->intro_gap_, now - this->last_tick_);
    this->last_tick_ = now;
    this->remotes.tick(now);
    if (this->learn_.on)
      this->learn_tick_(now);
    if (this->level_ == ADJUST && this->entity()->domain == REMOTE && now - this->last_turn_ > 200)
      this->entity()->value = 50;
    if (this->pending_ != nullptr && (int32_t) (now - this->pending_at_) >= 0)
      this->flush_();
    if (this->resort_)  // an alert came or went
      this->rebuild_();
    if (this->intro_ >= 0) {
      this->intro_ += dt * this->intro_speed_;
      if (this->intro_ < INTRO && this->level_ == HOME && this->voice_ == 0) {
        this->frames_++;
        lv_obj_invalidate(this->root_);
        return;
      }
      ESP_LOGD(TAG, "Start animation: %u frames in %u ms, longest %u ms", (unsigned) (this->frames_ - this->intro_frames_),
               (unsigned) (now - this->intro_at_), (unsigned) this->intro_gap_);
      this->intro_ = -1;  // over, or somebody is already using the knob
      if (this->level_ == HOME)
        this->enter_ = 0;
      this->dirty();
    }
    if (this->click_at_ != 0 && (int32_t) (now - this->click_at_) >= 0) {
      this->click_at_ = 0;
      if (this->level_ == ADJUST)
        this->activate_(this->entity());
    }
    if (this->flash_until_ != 0 && (int32_t) (now - this->flash_until_) >= 0) {
      this->flash_until_ = 0;
      this->dirty();
    }
    bool acting = this->dirty_;  // something else than the picture changes too
    float k = 1 - expf(-dt * 15);
    if (this->level_ == DOMAINS || this->level_ == ENTITIES) {
      int n = this->level_ == DOMAINS ? this->doms_.size() : this->items_().size();
      float d = shortest_((this->level_ == DOMAINS ? this->dom_ : this->ent_) - this->pos_, n);
      if (fabsf(d) > 0.004f) {
        this->pos_ += d * k;
        acting = true;
      } else {
        this->pos_ = this->level_ == DOMAINS ? this->dom_ : this->ent_;
      }
    } else if (this->level_ == ADJUST) {
      Entity *e = this->entity();
      float d = e->target() - this->value_;
      if (e->domain == LIGHT && e->color_mode)
        this->value_ = e->target();
      else if (fabsf(d) > 0.04f) {
        this->value_ += d * k;
        acting = true;
      }
    }
    if (this->enter_ < 1) {
      this->enter_ = std::min(1.0f, this->enter_ + (1 - this->enter_) * (1 - expf(-dt * 13)) + 0.004f);
      acting = true;
    }
    if (this->voice_ == 3 || this->voice_ == 4)
      this->shown_ += dt * 38;
    const bool setup = this->setup_visible_() || (this->learn_.on && this->voice_ == 0);
    this->dirty_ |= this->learn_.on;
    if (!acting && this->voice_ == 0 && !setup && !this->alive_())
      return;
    // While talking, and while a picture moves on its own, most frames redraw just the part that moves.
    bool typing = this->voice_ >= 3 && this->shown_ < this->answer.size() + 2 && now - this->last_full_ > 70;
    const bool full = this->dirty_ || (this->voice_ == 0 && acting) || typing;
    this->dirty_ = false;
    this->frames_++;
    if (!setup)
      this->paint_background_();
    if (full) {
      this->last_full_ = now;
      lv_obj_invalidate(this->root_);
    } else {
      lv_area_t a;
      lv_obj_get_coords(this->root_, &a);
      const int x = a.x1, y = a.y1;
      a.x1 = x + (setup ? SETUP_X : this->live_x_());
      lv_obj_invalidate_area(this->root_, &a);
      if (this->voice_ == 2) {  // the bouncing dots next to the title
        lv_area_t dots = {x + this->dots_x_ - 3, y + this->dots_y_ - 7, x + this->dots_x_ + 20, y + this->dots_y_ + 3};
        lv_obj_invalidate_area(this->root_, &dots);
      }
    }
  }
  uint32_t take_frames() {
    uint32_t f = this->frames_;
    this->frames_ = 0;
    return f;
  }

  const char *t(const char *english) const { return translate(this->lang, english); }

 protected:
  Entity weather_{};
  float outside_{NAN};
  const char *message_icon_{""};
  std::string message_title_, message_text_;
  static constexpr int SETUP_X = 222;  // left edge of the moving part of the setup screen
  int install_{-1};
  int setup_{0};
  static constexpr float INTRO = 2.45f;  // seconds
  float intro_{-1}, intro_speed_{1};
  uint32_t intro_at_{0}, intro_frames_{0}, intro_gap_{0};  // how smooth it was, for the log
  std::string setup_name_;
  bool setup_visible_() const {
    return this->setup_ != 0 && this->level_ == HOME && this->voice_ == 0 && this->message_title_.empty();
  }
  int battery_level_{-1};
  bool charging_{false};
  const lv_font_t *clock{}, *huge{}, *title{}, *voice_font{}, *label{}, *body{};  // of the current skin

  // --- LED ring in the menu ------------------------------------------------------
  // The ring is the rim of the knob: always lit all around in the colour of the chosen
  // item, brighter when it is on. A bright spot moves one LED per click of the knob. It
  // has weight: it swings into place, and the faster it goes the longer its tail and
  // the hotter the whole rim, which then cools down.
  // The LEDs are gamma corrected: 0.3 is a faint glow, and below 0.2 they stay dark.
  int ring_size_() const {
    return this->level_ == DOMAINS ? this->doms_.size() : this->folder_ != NO_FOLDER ? this->folder_items_.size()
                                                                                    : this->lists_[this->domain_()].size();
  }
  float ring_head_() { return this->level_ == ADJUST && this->entity()->domain != REMOTE ? 0 : this->ring_at_; }
  void ring_rim_(uint32_t &color, float &level) {
    const auto plain = [](Domain d) { return d == SCENE || d == REMOTE || d == SYSTEM || d == SENSOR; };
    bool alert = false, on = false;
    if (this->level_ == DOMAINS || this->ring_size_() == 0) {
      const Domain dom = this->domain_();
      color = INFO[dom].color;
      for (Entity *e : this->lists_[dom]) {
        alert |= e->alert();
        on |= plain(dom) || e->on();
      }
      level = on ? 0.58f : 0.42f;
    } else {
      Entity *e = this->entity();
      color = this->color_(e);
      alert = e->alert();
      level = !e->available() ? 0.32f : plain(e->domain) || e->on() ? 0.58f : 0.42f;
    }
    if (alert) {
      color = 0xFF4B4B;
      level = 0.55f + 0.15f * sinf(clock_ms() * 0.004f);
    }
  }
  void ring_move_() {  // once per frame
    const uint32_t now = clock_ms();
    const float dt = std::min<uint32_t>(now - this->ring_moved_, 60) / 1000.0f;
    this->ring_moved_ = now;
    for (int k = 0; k < 8; k++) {  // a slightly loose spring
      this->ring_speed_ += ((this->ring_steps_ - this->ring_at_) * 784 - this->ring_speed_ * 32) * dt / 8;
      this->ring_at_ += this->ring_speed_ * dt / 8;
    }
    this->ring_heat_ = std::max(this->ring_heat_ * (1 - 2.5f * dt), std::min(1.0f, fabsf(this->ring_speed_) / 45));
    uint32_t color = 0;
    float level = 0;
    if (!this->doms_.empty())
      this->ring_rim_(color, level);
    const float k = std::min(1.0f, dt * 14);
    for (int ch = 0; ch < 3; ch++)
      this->ring_tint_[ch] += (((color >> (16 - 8 * ch)) & 255) - this->ring_tint_[ch]) * k;
    this->ring_level_ += (level - this->ring_level_) * k;
  }
  uint32_t ring_menu_(int i, int count) {
    if (i == 0)
      this->ring_move_();
    const uint32_t tint = (uint32_t) this->ring_tint_[0] << 16 | (uint32_t) this->ring_tint_[1] << 8 |
                          (uint32_t) this->ring_tint_[2];
    const float d = shortest_(i - this->ring_at_, count), speed = fabsf(this->ring_speed_);
    float spot = 1 - fabsf(d) / 1.5f;
    if (speed > 1) {  // the tail, behind the direction of travel
      float behind = this->ring_speed_ > 0 ? -d : d;
      if (behind < 0)
        behind += count;
      spot = std::max(spot, 1 - behind / std::min(count - 1.0f, 1.5f + speed * 0.15f));
    }
    spot = std::min(1.0f, std::max(0.0f, spot));
    const float rim = std::min(0.8f, this->ring_level_ + 0.25f * this->ring_heat_);
    return mix_(mix_(0, tint, rim), mix_(tint, 0xFFFFFF, 0.4f), spot);
  }
  // A press answers on the ring: on spreads from the light, off runs back into it.
  enum Wave : uint8_t { CALM, SPREAD, GATHER, BLINK, LAP };
  void wave_(Wave wave, uint32_t color) {
    this->ring_wave_kind_ = wave;
    this->ring_wave_color_ = color;
    this->ring_wave_at_ = clock_ms();
  }
  void refuse_() { this->wave_(BLINK, 0xFF2A1A); }
  uint32_t ring_wave_(uint32_t c, int i, int count) {
    if (this->ring_wave_kind_ == CALM)
      return c;
    const float t = (clock_ms() - this->ring_wave_at_) / 1000.0f;
    const float far = fabsf(shortest_(i - this->ring_head_(), count)), reach = count * 0.5f + 1;
    float f = 0;
    if (this->ring_wave_kind_ == SPREAD)
      f = std::min(t / 0.3f * reach - far, 1 - (t - 0.4f) / 0.3f);
    else if (this->ring_wave_kind_ == GATHER)
      f = (1 - t / 0.45f) * reach - far;
    else if (this->ring_wave_kind_ == BLINK)
      f = 1 - (t - 0.12f) / 0.3f;
    else
      f = 0.4f - t / 0.5f;  // once around the list, or the end of a scale
    return mix_(c, this->ring_wave_color_, std::min(1.0f, std::max(0.0f, f)));
  }
  int ring_steps_{0};  // clicks of the knob so far
  float ring_at_{0}, ring_speed_{0}, ring_heat_{0}, ring_level_{0}, ring_tint_[3]{};
  uint32_t ring_moved_{0};
  Wave ring_wave_kind_{CALM};
  uint32_t ring_wave_color_{0}, ring_wave_at_{0};

  // --- hooks for skins -----------------------------------------------------------
  virtual bool alive_() const { return false; }     // keeps moving without input
  virtual int live_x_() const { return 194; }       // left edge of what moves then
  // Settings picked from a list instead of a number; 0 for everything else.
  static int choices_(const Entity *e) { return e->domain == SYSTEM ? setting_(e).choices : 0; }
  static const Setting &setting_(const Entity *e) {
    for (const auto &s : SETTINGS) {
      if (e->id == s.id)
        return s;
    }
    return SETTINGS[0];
  }
  std::string choice_(const Entity *e) const {
    const int v = (int) e->value;
    if (e->id == "@skin")
      return this->t(SKINS[v]);
    if (e->id == "@lang")
      return LANG_NAMES[v];
    if (e->id == "@timeout")
      return v == 0 ? this->t("Automatic") : TIMEOUTS[v] < 60 ? std::to_string(TIMEOUTS[v]) + " s" : std::to_string(TIMEOUTS[v] / 60) + " min";
    if (e->id == "@info")
      return this->about[v].empty() ? this->t("no data") : this->about[v];
    static const char *const PAIRS[][2] = {{"Off", "On"}, {"Right", "Left"}, {"Normal", "Reversed"}};
    return this->t(PAIRS[e->id == "@wake" ? 0 : e->id == "@flip" ? 1 : 2][v]);
  }

  // --- model helpers -------------------------------------------------------------
  static bool parse_domain_(const std::string &id, Domain &out) {
    static const struct {
      const char *prefix;
      Domain domain;
    } MAP[] = {{"light.", LIGHT},         {"climate.", CLIMATE}, {"media_player.", MEDIA},
               {"cover.", COVER},         {"fan.", FAN},         {"switch.", SWITCH},
               {"input_boolean.", SWITCH}, {"scene.", SCENE},    {"script.", SCENE},
               {"vacuum.", VACUUM},       {"room.", SENSOR},     {"sensor.", SENSOR},
               {"binary_sensor.", SENSOR}, {"lock.", LOCK},      {"alarm_control_panel.", LOCK},
               {"humidifier.", HUMIDIFIER}, {"water_heater.", CLIMATE}, {"valve.", VALVE},
               {"lawn_mower.", MOWER}};
    for (const auto &m : MAP) {
      if (id.rfind(m.prefix, 0) == 0) {
        out = m.domain;
        return true;
      }
    }
    return false;
  }
  static float number_(const std::string &s, float fallback = NAN) {
    char *end;
    float v = strtof(s.c_str(), &end);
    return end == s.c_str() ? fallback : v;
  }
  static int wrap_(int i, int n) { return n == 0 ? 0 : (i % n + n) % n; }
  static float shortest_(float d, int n) {
    if (n < 2)
      return d;
    d = fmodf(d, n);
    if (d > n / 2.0f)
      d -= n;
    if (d < -n / 2.0f)
      d += n;
    return d;
  }
  static bool held_(const Entity *e) { return (int32_t) (e->hold_until - clock_ms()) > 0; }
  Entity *find_(const std::string &id) {
    for (auto *e : this->all_) {
      if (e->id == id)
        return e;
    }
    return nullptr;
  }
  void add_local(const char *id, float value, float max) {
    auto *e = new Entity();  // NOLINT
    e->domain = SYSTEM;
    e->id = id;
    e->value = value;
    e->max = max;
    this->all_.push_back(e);
  }
  std::vector<Entity *> &items_() { return this->folder_ != NO_FOLDER ? this->folder_items_ : this->lists_[this->domain_()]; }
  Domain domain_() const { return this->doms_[this->dom_]; }

  void rebuild_() {
    Domain keep = this->doms_.empty() ? LIGHT : this->domain_();
    Entity *open = nullptr;
    if (this->level_ >= ENTITIES && !this->doms_.empty() && this->ent_ < (int) this->items_().size())
      open = this->items_()[this->ent_];
    for (auto &l : this->lists_)
      l.clear();
    for (auto *e : this->listed_)
      this->lists_[e->domain].push_back(e);
    auto &sensors = this->lists_[SENSOR];  // what needs attention comes first
    std::stable_partition(sensors.begin(), sensors.end(), [](const Entity *e) { return e->alert(); });
    this->resort_ = false;
    for (auto *e : this->all_) {
      if (e->domain == SYSTEM)
        this->lists_[SYSTEM].push_back(e);
    }
    for (auto &e : this->remote_items_)
      this->lists_[REMOTE].push_back(e.get());
    this->doms_.clear();
    this->dom_ = 0;
    for (int d = 0; d < DOMAIN_COUNT; d++) {
      if (this->lists_[d].empty())
        continue;
      if (d == keep)
        this->dom_ = this->doms_.size();
      this->doms_.push_back((Domain) d);
    }
    // The list may have changed under an open screen: stay on the same device.
    if (this->level_ >= ENTITIES && this->folder_ == NO_FOLDER) {
      const auto &now = this->lists_[keep];
      const auto at = std::find(now.begin(), now.end(), open);
      if (at == now.end()) {
        this->pending_ = nullptr;
        this->ent_ = 0;
        this->go_(DOMAINS);
      } else if (this->ent_ != at - now.begin()) {
        this->ent_ = at - now.begin();
        this->pos_ = this->ent_;
      }
    }
    this->dirty();
  }

  void watch_(Entity *e, const char *attribute, std::function<void(Entity *, const std::string &)> apply,
              const std::string &source = "") {
    esphome::optional<std::string> attr;
    if (attribute != nullptr)
      attr = std::string(attribute);
    std::function<void(esphome::StringRef)> cb = [this, e, apply](esphome::StringRef v) {
      apply(e, std::string(v.c_str(), v.size()));
      this->dirty();
    };
    esphome::api::global_api_server->subscribe_home_assistant_state(source.empty() ? e->id : source, attr, std::move(cb));
  }
  // The weather entity is chosen by Home Assistant too; the first one stays until a restart.
  bool watch_weather_(const std::string &id) {
    if (id.empty() || !this->weather_.id.empty() || this->fake_home)
      return false;
    this->weather_.id = id;
    this->watch_(&this->weather_, nullptr, [this](Entity *, const std::string &v) { this->show_weather(v, this->outside_); });
    this->watch_(&this->weather_, "temperature",
                 [this](Entity *, const std::string &v) { this->show_weather(this->sky, number_(v)); });
    return true;
  }
  void watch_number_(Entity *e, const char *attribute, float scale) {
    this->watch_(e, attribute, [scale](Entity *x, const std::string &v) {
      float n = number_(v);
      if (!held_(x))
        x->value = std::isnan(n) ? 0 : n * scale;
    });
  }
  void subscribe_(Entity *e) {
    if (this->fake_home)
      return;
    if (e->room()) {  // room.<temperature>+<humidity>, the second may be missing
      const size_t plus = e->id.find('+');
      this->watch_(e, nullptr, [](Entity *x, const std::string &v) {
        x->state = v;
        x->current = number_(v);
      }, e->id.substr(5, plus - 5));
      if (plus + 1 < e->id.size())
        this->watch_(e, nullptr, [](Entity *x, const std::string &v) { x->title = std::isnan(number_(v)) ? "" : v; }, e->id.substr(plus + 1));
      return;
    }
    this->watch_(e, nullptr, [this](Entity *x, const std::string &v) {
      const bool before = x->alert();
      if (!held_(x))
        x->state = v;
      this->resort_ |= x->domain == SENSOR && x->alert() != before;
    });
    switch (e->domain) {
      case LIGHT:
        this->watch_number_(e, "brightness", 100.0f / 255.0f);
        this->watch_(e, "hs_color", [](Entity *x, const std::string &v) {
          size_t i = v.find_first_of("0123456789");
          if (i != std::string::npos && !held_(x))
            x->hue = number_(v.substr(i), 38);
        });
        break;
      case CLIMATE:
        this->watch_(e, "temperature", [](Entity *x, const std::string &v) {
          float n = number_(v);
          if (!std::isnan(n) && !held_(x))
            x->value = n;
        });
        this->watch_(e, "current_temperature", [](Entity *x, const std::string &v) { x->current = number_(v); });
        break;
      case MEDIA:
        this->watch_number_(e, "volume_level", 100);
        this->watch_(e, "media_title", [](Entity *x, const std::string &v) { x->title = v == "None" ? "" : v; });
        this->watch_(e, "media_artist", [](Entity *x, const std::string &v) { x->artist = v == "None" ? "" : v; });
        break;
      case HUMIDIFIER:
        this->watch_number_(e, "humidity", 1);
        this->watch_(e, "current_humidity", [](Entity *x, const std::string &v) { x->current = number_(v); });
        break;
      case COVER:
      case VALVE:
        this->watch_number_(e, "current_position", 1);
        break;
      case FAN:
        this->watch_number_(e, "percentage", 1);
        break;
      default:
        break;
    }
  }

  // --- actions -------------------------------------------------------------------
  // The fields are StringRef in older ESPHome releases and ProgmemStringRef in newer ones.
  template<typename Field, typename Text> static void assign_(Field &field, const Text &text) {
    field = Field(esphome::StringRef(text));
  }
  void call_(const char *action, const std::string &id, const char *key = nullptr, const std::string &value = "") {
    if (this->fake_home) {
      this->fake_home(action, this->find_(id));
      return;
    }
    ESP_LOGI(TAG, "%s %s %s=%s", action, id.c_str(), key ? key : "", value.c_str());
    esphome::api::HomeassistantActionRequest req;
    assign_(req.service, action);
    req.data.init(1);
    auto &kv = req.data.emplace_back();
    assign_(kv.key, "entity_id");
    assign_(kv.value, id);
    if (key != nullptr) {
      // A template, so Home Assistant turns "[38,100]" or "21.5" into native types.
      req.data_template.init(1);
      auto &tv = req.data_template.emplace_back();
      assign_(tv.key, key);
      assign_(tv.value, value);
    }
    esphome::api::global_api_server->send_homeassistant_action(req);
  }
  static std::string fmt_(const char *f, float v) {
    char b[24];
    snprintf(b, sizeof(b), f, v);
    return b;
  }

  void flush_() {
    Entity *e = this->pending_;
    this->pending_ = nullptr;
    if (e == nullptr)
      return;
    switch (e->domain) {
      case SYSTEM:
        if (this->local)
          this->local(e->id, e->value);
        break;
      case LIGHT:
        if (e->color_mode)
          this->call_("light.turn_on", e->id, "hs_color", fmt_("[%.0f, 100]", e->hue));
        else if (e->value <= 0)
          this->call_("light.turn_off", e->id);
        else
          this->call_("light.turn_on", e->id, "brightness_pct", fmt_("%.0f", e->value));
        break;
      case CLIMATE:
        this->call_(e->id[0] == 'w' ? "water_heater.set_temperature" : "climate.set_temperature", e->id, "temperature", fmt_("%.1f", e->value));
        break;
      case MEDIA:
        this->call_("media_player.volume_set", e->id, "volume_level", fmt_("%.2f", e->value / 100));
        break;
      case COVER:
        this->call_("cover.set_cover_position", e->id, "position", fmt_("%.0f", e->value));
        break;
      case VALVE:
        this->call_("valve.set_valve_position", e->id, "position", fmt_("%.0f", e->value));
        break;
      case HUMIDIFIER:
        this->call_("humidifier.set_humidity", e->id, "humidity", fmt_("%.0f", e->value));
        break;
      case FAN:
        this->call_("fan.set_percentage", e->id, "percentage", fmt_("%.0f", e->value));
        break;
      default:
        break;
    }
  }

  // Shows a word in the place of the state for a moment.
  void say_(const char *english, uint32_t ms = 1600) {
    this->flash_text_ = english;
    this->flash_until_ = clock_ms() + ms;
    this->dirty();
  }
  bool needs_code_(const Entity *e) const { return e->alarm() && !e->on() ? e->code_on : e->code_off; }
  // The action a lock or an alarm only takes from a held knob, or nothing.
  const char *guarded_(const Entity *e) const {
    if (e->domain == REMOTE)
      return e->kind == "delete" ? "delete" : nullptr;
    if (e->domain != LOCK || this->needs_code_(e))
      return nullptr;
    if (!e->alarm())
      return e->state == "locked" ? "lock.unlock" : nullptr;
    if (e->state == "disarmed")
      return e->kind.empty() ? nullptr : "alarm_control_panel.alarm_arm_";
    return e->on() ? "alarm_control_panel.alarm_disarm" : nullptr;
  }

  void answer_(Entity *e) {  // what the ring shows for a press, before the state changes
    if (!this->connected && !this->fake_home)
      this->refuse_();
    else
      this->wave_(e->on() && e->domain != SCENE ? GATHER : SPREAD, this->color_(e));
  }
  void activate_(Entity *e) {
    this->flush_();
    if (e->domain != SENSOR && e->domain != REMOTE && e->domain != LOCK)
      this->answer_(e);
    switch (e->domain) {
      case SENSOR:
        return;  // nothing to switch
      case REMOTE:  // the press on a value screen: mute, or OK between the arrows
        this->remotes.send(e->slot, e->key_press) ? this->wave_(BLINK, INFO[REMOTE].color) : this->refuse_();
        return;
      case LOCK:
        if (this->guarded_(e) != nullptr)
          this->say_("Hold the knob", 2500);
        else if (e->alarm() ? this->needs_code_(e) : e->state == "locked")
          this->say_("Needs a code", 2500), this->refuse_();
        else if (e->state == "unlocked" || e->state == "open" || e->state == "jammed")
          this->answer_(e), this->call_("lock.lock", e->id);
        return;
      case VALVE:
        this->call_("valve.toggle", e->id);
        break;
      case MOWER:
        this->call_(e->on() ? "lawn_mower.dock" : "lawn_mower.start_mowing", e->id);
        break;
      case SCENE:
        this->call_(e->id[1] == 'c' && e->id[2] == 'r' ? "script.turn_on" : "scene.turn_on", e->id);
        break;
      case VACUUM:
        this->call_(e->on() ? "vacuum.return_to_base" : "vacuum.start", e->id);
        break;
      case MEDIA:
        this->call_("media_player.media_play_pause", e->id);
        break;
      case COVER:
        this->call_("cover.toggle", e->id);
        break;
      default:
        this->call_(e->on() ? "homeassistant.turn_off" : "homeassistant.turn_on", e->id);
        break;
    }
    if (e->action())
      this->say_("Started");
    this->dirty();
  }

  // --- infrared remotes ------------------------------------------------------------
  // The buttons of a remote, the kinds to choose from and the editor are lists of
  // entities like any other, so every skin can show them.
  enum Folder : uint8_t { NO_FOLDER, TYPES, BUTTONS, EDIT };
  using Pool = std::vector<std::unique_ptr<Entity>>;
  Entity *item_(Pool &pool, const char *kind, const std::string &name, const char *icon) const {
    pool.push_back(std::make_unique<Entity>());
    Entity *e = pool.back().get();
    e->domain = REMOTE;
    e->id = "ir";
    e->kind = kind;
    e->name = name;
    e->icon = icon;
    e->value = 50;
    return e;
  }
  std::string remote_name_(const Remotes::Device &d) const {
    return this->t(remote_types()[d.type].name) + (d.number > 1 ? " " + std::to_string(d.number) : "");
  }
  std::string key_name_(int key) const {
    if (key >= K_CUSTOM_1)
      return this->t("Button ") + std::to_string(key - K_CUSTOM_1 + 1);
    const int degrees = key_degrees(key);
    return this->t(KEYS[key].name) + (degrees ? " " + std::to_string(degrees) + "°" : "");
  }
  void sync_remotes_() {
    Pool fresh;
    for (const auto &d : this->remotes.devices)
      this->item_(fresh, "device", this->remote_name_(d), remote_types()[d.type].icon)->slot = d.slot;
    this->item_(fresh, "add", this->t("Add a device"), "\U000F0415");
    this->remote_items_.swap(fresh);
    this->hold_ = nullptr;
    if (!this->doms_.empty())
      this->rebuild_();
  }
  void open_folder_(Folder folder, int slot, int at = 0) {
    this->folder_pool_.clear();
    this->folder_items_.clear();
    this->folder_ = folder;
    this->folder_slot_ = slot;
    Pool &pool = this->folder_pool_;
    const Remotes::Device *d = this->remotes.find(slot);
    if (folder == TYPES) {
      this->folder_name_ = this->t("Add a device");
      for (size_t i = 0; i < remote_types().size(); i++)
        this->item_(pool, "type", this->t(remote_types()[i].name), remote_types()[i].icon)->key = i;
    } else if (folder == BUTTONS) {
      this->folder_name_ = this->remote_name_(*d);
      auto pair = [&](int key, int up, int down, int press, const char *name) {
        if (key != up || !(d->has(up) || d->has(down)))
          return key == down && (d->has(up) || d->has(down));
        Entity *e = this->item_(pool, "pair", this->t(name), KEYS[up].icon);
        e->key = up;
        e->key_down = down;
        e->key_press = d->has(press) ? press : NO_KEY;
        return true;
      };
      const bool pad = d->has(K_UP) && d->has(K_DOWN) && d->has(K_OK);
      for (int key : remote_types()[d->type].keys) {
        if (pair(key, K_VOL_UP, K_VOL_DOWN, K_MUTE, "Volume") || pair(key, K_CH_UP, K_CH_DOWN, NO_KEY, "Channel") ||
            pair(key, K_FASTER, K_SLOWER, NO_KEY, "Speed") || pair(key, K_BRIGHTER, K_DIMMER, NO_KEY, "Brightness") ||
            pair(key, K_WARMER, K_COOLER, NO_KEY, "Warmth") || !d->has(key))
          continue;
        if (pad && key == K_UP) {
          Entity *e = this->item_(pool, "pad", this->t("Arrows"), "\U000F0E36");
          e->key = K_DOWN;  // to the right means down the list
          e->key_down = K_UP;
          e->key_press = K_OK;
          e->colorful = d->has(K_LEFT) && d->has(K_RIGHT);  // a double press changes the direction
        }
        if (pad && key >= K_UP && key <= K_OK)
          continue;
        this->item_(pool, "key", this->key_name_(key), key < K_CUSTOM_1 ? KEYS[key].icon : "\U000F12A8")->key = key;
      }
      this->item_(pool, "edit", this->t("Edit"), "\U000F03EB");
    } else {
      this->folder_name_ = this->remote_name_(*d);
      for (int key : remote_types()[d->type].keys)
        this->item_(pool, "learn", this->key_name_(key), key < K_CUSTOM_1 ? KEYS[key].icon : "\U000F12A8")->key = key;
      this->item_(pool, "delete", this->t("Delete"), "\U000F0A7A");
    }
    for (auto &e : pool) {
      e->slot = slot;
      this->folder_items_.push_back(e.get());
    }
    this->ent_ = std::min<int>(at, this->folder_items_.size() - 1);
    this->go_(ENTITIES);
  }
  void close_folder_() {  // back to the list of remotes, on the one that was open
    const auto &list = this->lists_[REMOTE];
    int at = list.size() - 1;
    for (size_t i = 0; i < list.size(); i++) {
      if (this->folder_slot_ >= 0 && list[i]->slot == this->folder_slot_)
        at = i;
    }
    this->folder_ = NO_FOLDER;
    this->ent_ = at;
    this->go_(ENTITIES);
  }
  // True when the press is dealt with; the rest have a value screen.
  bool open_remote_(Entity *e) {
    const std::string kind = e->kind;
    const int slot = e->slot, key = e->key;
    if (kind == "pair" || kind == "pad")
      return false;
    if (kind == "device")
      this->open_folder_(BUTTONS, slot);
    else if (kind == "add")
      this->remotes.devices.size() < Remotes::MAX_DEVICES ? this->open_folder_(TYPES, -1) : (this->say_("No more room"), this->refuse_());
    else if (kind == "type")
      this->learn_start_(key, -1, remote_types()[key].keys);
    else if (kind == "edit")
      this->open_folder_(EDIT, slot);
    else if (kind == "learn")
      this->learn_start_(this->remotes.find(slot)->type, slot, {(int8_t) key});
    else if (kind == "delete")
      this->say_("Hold the knob", 2500);
    else if (this->remotes.send(slot, key))
      this->say_("Sent", 900), this->wave_(BLINK, INFO[REMOTE].color);
    else
      this->refuse_();
    return true;
  }

  // Asks for one button after the other. The device exists from its first button on.
  struct Learn {
    bool on{false}, have{false}, known{false};
    int type{0}, slot{-1}, at{0};
    std::vector<int8_t> keys;
    Code code, before;
    const char *note{nullptr};
    uint32_t done_at{0}, note_until{0};
  } learn_;
  void learn_start_(int type, int slot, const std::vector<int8_t> &keys) {
    this->learn_ = Learn();
    this->learn_.on = true;
    this->learn_.type = type;
    this->learn_.slot = slot;
    this->learn_.keys = keys;
    this->remotes.listen(true);
    this->dirty();
  }
  void learn_end_() {
    const Learn done = this->learn_;
    this->learn_ = Learn();
    this->remotes.listen(false);
    if (done.slot < 0)
      this->open_folder_(TYPES, -1, done.type);
    else
      this->open_folder_(this->folder_ == EDIT ? EDIT : BUTTONS, done.slot, this->folder_ == EDIT ? this->ent_ : 0);
  }
  void learn_step_(int dir) {
    Learn &l = this->learn_;
    if (l.done_at)
      return;
    if (l.at + dir >= (int) l.keys.size() && dir > 0)
      return;  // only a press ends it
    l.at = std::max(0, l.at + dir);
    l.have = l.known = false;
    l.note = nullptr;
    this->remotes.listen(true);
  }
  void learn_next_() {
    Learn &l = this->learn_;
    l.done_at = 0;
    l.have = false;
    l.note = nullptr;
    if (++l.at >= (int) l.keys.size())
      this->learn_end_();
  }
  void learn_save_() {
    Learn &l = this->learn_;
    if (l.slot < 0) {
      l.slot = this->remotes.add(l.type);
      this->sync_remotes_();
    }
    if (!this->remotes.store(l.slot, l.keys[l.at], l.code)) {
      this->learn_note_("No more room");
      return;
    }
    ESP_LOGI(TAG, "Learned %s: %u pulses, protocol %d, %d times", key_id(l.keys[l.at]).c_str(),
             (unsigned) l.code.pulses.size(), l.code.proto, l.code.times);
    l.before = l.code;
    l.known = true;
    l.done_at = clock_ms() + 800;
  }
  void learn_note_(const char *note) {
    this->learn_.note = note;
    this->learn_.note_until = clock_ms() + 2500;
  }
  void learn_click_() {
    if (this->learn_.done_at)
      return;
    if (this->learn_.have)
      this->learn_save_();
    else
      this->learn_next_();
  }
  void learn_tick_(uint32_t now) {
    Learn &l = this->learn_;
    if (l.done_at) {
      if ((int32_t) (now - l.done_at) >= 0)
        this->learn_next_();
      return;
    }
    if (l.note != nullptr && (int32_t) (now - l.note_until) >= 0)
      l.note = nullptr;
    const bool state = l.type == AC_TYPE;
    Code code;
    const int got = this->remotes.captured(code, state, now);
    if (got == 0) {
      if ((int32_t) (now - this->touched_) > 120000)  // forgotten
        this->learn_end_();
      return;
    }
    this->touched_ = now;
    if (got < 0) {
      this->learn_note_("Not clear, once more");
    } else if (!state && l.known && Remotes::same(code, l.before)) {
      this->learn_note_("Same as the last one");
    } else {
      l.code = code;
      l.note = nullptr;
      if (state)
        l.have = true;  // every press sends, the last one before the click counts
      else
        this->learn_save_();
    }
  }
  void draw_learn_() {
    static constexpr uint32_t MINT = 0x7FE3C2;
    const Learn &l = this->learn_;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_black();
    lv_area_t full = {0, 0, W - 1, H - 1};
    lv_draw_rect(this->layer_, &d, &full);
    const bool good = l.done_at != 0 || l.have;
    // Waves run towards the end with the receiver, opposite the knob.
    const float t = clock_ms() / 1000.0f;
    for (int i = 0; i < 4; i++) {
      const float u = 1 - fmodf(t * 0.7f + i * 0.25f, 1.0f);
      lv_draw_arc_dsc_t arc;
      lv_draw_arc_dsc_init(&arc);
      arc.center.x = this->flipped ? W + 4 : -4;
      arc.center.y = CY;
      arc.radius = 8 + (int) (38 * (good ? i / 3.0f : u));
      arc.width = 3;
      arc.start_angle = this->flipped ? 140 : 320;
      arc.end_angle = this->flipped ? 220 : 40;
      arc.color = lv_color_hex(MINT);
      arc.opa = this->opa_(good ? 1 : smooth_(std::min(u, 1 - u) * 2.6f));
      lv_draw_arc(this->layer_, &arc);
    }
    const int n = l.keys.size(), x = this->flipped ? 17 : 58, room = this->flipped || n < 2 ? 238 : 178;
    if (!this->flipped && n > 1) {
      for (int i = 0; i < n; i++) {  // one ray for each button
        const bool past = i < l.at || (i == l.at && good);
        const float a = PI_F + 0.62f - (n == 1 ? 0.5f : i / (n - 1.0f)) * 1.24f;
        this->ray_(a, 119, i == l.at ? 95 : 108, 4, past || i == l.at ? MINT : 0x3A4642);
      }
    }
    std::string head = this->t(remote_types()[l.type].name);
    if (n > 1)
      head += "  " + std::to_string(l.at + 1) + " / " + std::to_string(n);
    this->text_(head, x + 2, 28, this->label, MINT, 1, room);
    this->name_(this->key_name_(l.keys[l.at]), x, 76, 0xFFFFFF, room);
    const bool state = l.type == AC_TYPE;
    this->text_(this->t(l.done_at ? "Learned" : l.note ? l.note : l.have ? "Received, press the knob"
                        : state ? "Set this on your remote" : "Press it on your remote"),
                x + 2, 106, l.done_at || l.have ? this->label : this->body, l.note ? 0xFFC24B : good ? MINT : 0xC4D0CB, 1, room);
    if (!good)
      this->text_(this->t("Knob: skip"), x + 2, 146, this->body, 0x7E8A85, 1, room);
  }

  void step_(int &at, int dir) {
    const int n = this->ring_size_(), next = at + dir;
    at = wrap_(next, n);
    if (at != next && n > 2)
      this->wave_(LAP, 0xFFFFFF);
  }
  void go_(Level level) {
    if (level < ENTITIES)
      this->folder_ = NO_FOLDER;
    this->hold_ = nullptr;
    this->level_ = level;
    this->enter_ = 0;
    this->click_at_ = 0;
    this->pos_ = level == DOMAINS ? this->dom_ : this->ent_;
    if (level == ADJUST)
      this->value_ = this->entity()->target();
    this->dirty();
  }

  // --- look ------------------------------------------------------------------------
  static uint32_t hue_(float h) {
    lv_color_t c = lv_color_hsv_to_rgb((uint16_t) h % 360, 72, 100);
    return (c.red << 16) | (c.green << 8) | c.blue;
  }
  static uint32_t voice_color_(int p) { return p == 1 ? 0x4CC9FF : p == 2 ? 0xB69CFF : p == 3 ? 0x5FF0B0 : 0xFF5A4D; }
  static uint32_t mix_(uint32_t a, uint32_t b, float f) {
    uint32_t out = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
      int x = (a >> shift) & 255, y = (b >> shift) & 255;
      out |= (uint32_t) (x + (y - x) * f) << shift;
    }
    return out;
  }
  // Endless gradient used while thinking; u wraps at 1.
  static uint32_t aurora_(float u) {
    static const uint32_t STOPS[4] = {0x4CC9FF, 0x7C7BFF, 0xC48CFF, 0xFF6FC4};
    u = (u - floorf(u)) * 4;
    int i = (int) u & 3;
    return mix_(STOPS[i], STOPS[(i + 1) & 3], u - (int) u);
  }
  static float smooth_(float f) {
    f = std::min(1.0f, std::max(0.0f, f));
    return f * f * (3 - 2 * f);
  }
  uint32_t color_(Entity *e) {
    if (e->domain == LIGHT && e->colorful && (e->color_mode || (e->on() && fabsf(e->hue - 38) > 14)))
      return hue_(e->hue);
    if (e->alert())
      return 0xFF4B4B;
    return INFO[e->domain].color;
  }
  float fraction_(const Entity *e, float v) const {
    if (e->domain == LIGHT && e->color_mode)
      return v / 360;
    return std::min(1.0f, std::max(0.0f, (v - e->min) / (e->max - e->min)));
  }

  static constexpr uint8_t BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  // The glow is rendered here, with ordered dithering, because RGB565 bands badly on dark gradients.
  virtual void paint_background_() { this->paint_glow_(1); }
  // Returns true when the picture was painted anew.
  bool paint_glow_(float boost) {
    uint32_t c = 0x1F6B57;
    float a = 0.55f;
    if (this->voice_ > 0) {
      c = voice_color_(this->voice_);
      a = 0.5f;
    } else if (this->level_ == DOMAINS) {
      c = INFO[this->domain_()].color;
      a = 0.36f;
    } else if (this->level_ == ENTITIES) {
      c = this->color_(this->entity());
      a = this->entity()->on() ? 0.36f : 0.12f;
    } else if (this->level_ == ADJUST) {
      Entity *e = this->entity();
      c = this->color_(e);
      a = e->on() || e->domain == MEDIA ? 0.12f + 0.5f * (e->color_mode ? 0.8f : this->fraction_(e, this->value_)) : 0.07f;
    }
    int qa = (int) (std::min(1.0f, a * boost) * 64);
    if (c == this->bg_color_ && qa == this->bg_alpha_)
      return false;
    this->bg_color_ = c;
    this->bg_alpha_ = qa;
    static uint16_t lut[16][256];
    const int base[3] = {7, 10, 9}, top[3] = {(int) (c >> 16) & 255, (int) (c >> 8) & 255, (int) c & 255};
    for (int m = 0; m < 256; m++) {
      float f = m / 255.0f * qa / 64.0f;
      float v[3];
      for (int i = 0; i < 3; i++)
        v[i] = base[i] + (top[i] - base[i]) * f;
      for (int b = 0; b < 16; b++) {
        float d = (BAYER[b] + 0.5f) / 16.0f;
        int r = std::min(31, (int) (v[0] * 31 / 255 + d)), g = std::min(63, (int) (v[1] * 63 / 255 + d)),
            bl = std::min(31, (int) (v[2] * 31 / 255 + d));
        lut[b][m] = (r << 11) | (g << 5) | bl;
      }
    }
    for (int y = 0; y < H; y++) {
      const uint8_t *m = this->mask_ + y * W;
      uint16_t *o = this->bg_ + y * W;
      const int row = (y & 3) * 4;
      for (int x = 0; x < W; x++)
        o[x] = lut[row + (x & 3)][m[x]];
    }
    return true;
  }

  lv_opa_t opa_(float a) const { return (lv_opa_t) (255 * std::min(1.0f, std::max(0.0f, a * this->alpha_))); }

  static int width_(const std::string &s, const lv_font_t *font) {
    lv_point_t p;
    lv_text_get_size(&p, s.c_str(), font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return p.x;
  }
  static std::string fit_(std::string s, const lv_font_t *font, int max) {
    if (width_(s, font) <= max)
      return s;
    while (s.size() > 1) {
      while (s.size() > 1 && (s.back() & 0xC0) == 0x80)
        s.pop_back();
      s.pop_back();
      if (width_(s + "...", font) <= max)
        break;
    }
    return s + "...";
  }
  // y is the baseline, as in the design prototype.
  void text_(const std::string &s, int x, int y, const lv_font_t *font, uint32_t color, float a = 1, int max = 0) {
    std::string v = max > 0 ? fit_(s, font, max) : s;
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.text = v.c_str();
    d.text_local = 1;
    d.font = font;
    d.color = lv_color_hex(color);
    d.opa = this->opa_(a);
    int top = y - (font->line_height - font->base_line);
    lv_area_t area = {x + this->dx_, top, x + this->dx_ + 400, top + font->line_height};
    lv_draw_label(this->layer_, &d, &area);
  }
  // Big when it fits, otherwise smaller and on up to two lines.
  void name_(const std::string &s, int x = 15, int y = 85, uint32_t color = 0xFFFFFF, int max = 176) {
    if (width_(s, this->title) <= max) {
      this->text_(s, x, y, this->title, color);
      return;
    }
    size_t cut = std::string::npos;
    for (size_t i = s.find(' '); i != std::string::npos && width_(s.substr(0, i), this->voice_font) <= max; i = s.find(' ', i + 1))
      cut = i;
    if (width_(s, this->voice_font) <= max || cut == std::string::npos) {
      this->text_(s, x + 1, y - 1, this->voice_font, color, 1, max);
    } else {
      const int line = this->voice_font->line_height * 7 / 8;
      this->text_(s.substr(0, cut), x + 1, y + 3 - line, this->voice_font, color);
      this->text_(s.substr(cut + 1), x + 1, y + 3, this->voice_font, color, 1, max);
    }
  }
  void icon_(const char *glyph, float x, float y, const lv_font_t *font, uint32_t color, float a) {
    lv_point_t p;
    lv_text_get_size(&p, glyph, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.text = glyph;
    d.font = font;
    d.color = lv_color_hex(color);
    d.opa = this->opa_(a);
    int left = (int) lroundf(x - p.x / 2.0f), top = (int) lroundf(y - p.y / 2.0f);
    lv_area_t area = {left, top, left + p.x, top + p.y};
    lv_draw_label(this->layer_, &d, &area);
  }
  void dot_(float x, float y, float r, uint32_t color, float a = 1) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = LV_RADIUS_CIRCLE;
    d.bg_color = lv_color_hex(color);
    d.bg_opa = this->opa_(a);
    int l = (int) lroundf(x - r), t = (int) lroundf(y - r), s = (int) lroundf(2 * r);
    lv_area_t area = {l, t, l + s, t + s};
    lv_draw_rect(this->layer_, &d, &area);
  }
  void ray_(float angle, float r1, float r2, int width, uint32_t color, float a = 1) {
    float c = cosf(angle), s = sinf(angle);
    float y1 = CY + r1 * s, y2 = CY + r2 * s;
    if ((y1 < -6 && y2 < -6) || (y1 > H + 6 && y2 > H + 6))
      return;
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1.x = CX + r1 * c + this->dx_;
    d.p1.y = y1;
    d.p2.x = CX + r2 * c + this->dx_;
    d.p2.y = y2;
    d.width = width;
    d.color = lv_color_hex(color);
    d.opa = this->opa_(a);
    d.round_start = d.round_end = 1;
    lv_draw_line(this->layer_, &d);
  }

  std::string degrees_(float v) const {
    if (std::isnan(v))
      return "--";
    std::string s = fmt_("%.1f", v);
    if (this->lang != EN)
      std::replace(s.begin(), s.end(), '.', ',');
    return s + "°";
  }
  // A sensor's number with one decimal at most, in the notation of the language.
  std::string plain_(const std::string &s) const {
    const float v = number_(s);
    if (std::isnan(v) || s.find_first_not_of("0123456789.-") != std::string::npos)
      return s;
    std::string n = fmt_(s.find('.') == std::string::npos || fabsf(v) >= 1000 ? "%.0f" : "%.1f", v);
    if (this->lang != EN)
      std::replace(n.begin(), n.end(), '.', ',');
    return n;
  }
  // The number that belongs next to the name in the menu, if there is one.
  std::string figure_(const Entity *e) const {
    if (e->domain == CLIMATE)
      return this->degrees_(e->value);
    if (e->domain != SENSOR || e->binary() || !e->available())
      return "";
    if (e->room())
      return this->degrees_(e->current);
    return this->plain_(e->state) + (e->kind.empty() || e->kind == "%" ? "" : " ") + e->kind;
  }
  // The words under the name: a message for a moment, otherwise the state.
  std::string status_(Entity *e, bool figure) const {
    if (this->flash_until_ != 0)
      return this->t(this->flash_text_);
    const std::string a = figure ? this->figure_(e) : "";
    if (!a.empty() && e->room())  // 21.3°, 45%
      return e->title.empty() ? a : a + ", " + fmt_("%.0f%%", number_(e->title));
    const std::string b = this->describe_(e);
    return a.empty() || b.empty() ? a + b : a + ", " + b;
  }
  std::string describe_(Entity *e) const {
    if (!e->available())
      return this->t("Unavailable");
    std::string where = e->area.empty() ? "" : e->area + ", ";
    switch (e->domain) {
      case CLIMATE:
        return this->t("now ") + this->degrees_(e->current);
      case MEDIA:
        if (!e->title.empty() && (e->state == "playing" || e->state == "paused"))
          return e->artist.empty() ? e->title : e->title + ", " + e->artist;
        return this->t("Nothing playing");
      case REMOTE: {
        if (e->kind == "device") {
          const auto *d = const_cast<UI *>(this)->remotes.find(e->slot);
          return this->t("Buttons: ") + std::to_string(d == nullptr ? 0 : __builtin_popcountll(d->keys));
        }
        if (e->kind == "add")
          return this->t("From your remote");
        if (e->kind == "learn") {
          const auto *d = const_cast<UI *>(this)->remotes.find(e->slot);
          return this->t(d != nullptr && d->has(e->key) ? "Learned" : "Not learned");
        }
        return e->kind == "delete" ? this->t("Hold the knob") : e->adjustable() ? this->t("With the knob") : "";
      }
      case SYSTEM:
        if (e->id == "@info")
          return this->t("Version") + (" " + this->about[INFO_COUNT - 1]);
        if (e->id == "@ring" && e->value <= 0)
          return this->t("Off");
        return choices_(e) ? this->choice_(e) : fmt_("%.0f%%", e->value);
      case SCENE:
        return e->area;
      case SENSOR:
        if (e->room())
          return e->title.empty() ? "" : this->t("humidity ") + fmt_("%.0f%%", number_(e->title));
        if (!e->binary())
          return e->area;
        if (e->state != "on" && e->state != "off")
          return this->t("no data");
        if (e->opening())
          return this->t(e->state == "on" ? "open" : "closed");  // alone, so it is never cut off
        if (!e->watched())
          return where + this->t(e->state == "on" ? "on" : "off");
        return this->t(e->state == "off" ? "all clear"
                       : e->kind == "moisture" ? "water detected"
                       : e->kind == "smoke" ? "smoke detected"
                       : e->kind == "gas" || e->kind == "carbon_monoxide" ? "gas detected" : "needs attention");
      case LOCK: {
        static const char *const WORDS[][2] = {
            {"locked", "Locked"}, {"unlocked", "Unlocked"}, {"locking", "Locking"}, {"unlocking", "Unlocking"},
            {"jammed", "Jammed"}, {"open", "Open"}, {"opening", "Unlocking"}, {"disarmed", "Disarmed"},
            {"arming", "Arming"}, {"disarming", "Disarmed"}, {"pending", "Disarm now"}, {"triggered", "Alarm!"}};
        for (const auto &w : WORDS) {
          if (e->state == w[0])
            return this->t(w[1]);
        }
        return this->t(e->on() ? "Armed" : "no data");
      }
      case HUMIDIFIER: {
        const std::string now = std::isnan(e->current) ? "" : this->t("now ") + fmt_("%.0f%%", e->current);
        return e->on() ? fmt_("%.0f%%", e->value) + (now.empty() ? "" : ", " + now) : where + this->t("off");
      }
      case MOWER:
        if (e->state == "mowing")
          return this->t("Mowing");
        [[fallthrough]];
      case VACUUM:
        if (e->state == "cleaning")
          return this->t("Cleaning");
        if (e->state == "returning")
          return this->t("Returning to dock");
        return e->state == "docked" ? this->t("Docked") : e->state;
      case COVER:
      case VALVE:
        return where + (e->on() ? this->t("open") : this->t("closed"));
      default:
        if (e->on())
          return where + (e->adjustable() ? fmt_("%.0f%%", e->value) : this->t("on"));
        return where + this->t("off");
    }
  }

  const char *glyph_(Domain dom, const Entity *e) const {
    if (e != nullptr && e->icon != nullptr)
      return e->icon;
    if (e != nullptr && dom == SENSOR) {
      if (e->room())
        return "\U000F0F54";
      if (e->kind == "moisture")
        return "\U000F1502";
      if (e->kind == "smoke" || e->kind == "gas" || e->kind == "carbon_monoxide")
        return "\U000F180B";
      if (e->kind == "door" || e->kind == "garage_door")
        return e->alert() ? "\U000F081C" : "\U000F081B";
      if (e->opening())
        return e->alert() ? "\U000F11DC" : "\U000F11DB";
    }
    if (e != nullptr && dom == LOCK && e->alarm())
      return "\U000F068A";
    if (e != nullptr && dom == LOCK && !e->on())
      return "\U000F0FC6";
    if (e == nullptr || dom != SYSTEM)
      return INFO[dom].icon;
    return e->id == "@wake" && e->value < 1 ? "\U000F036D" : setting_(e).icon;
  }
  // The line above the name: the category, or the remote that is open.
  std::string heading_(const Entity *e) const { return this->folder_ != NO_FOLDER ? this->folder_name_ : this->t(INFO[e->domain].name); }
  // Distance of item i from the middle of the wheel.
  float offset_(int i, int n) const {
    float d = n > 4 ? shortest_(i - this->pos_, n) : i - this->pos_;
    return n <= 4 && (this->pos_ > n - 1 || this->pos_ < 0) ? shortest_(d, n) : d;
  }
  std::string clock_text_() const {
    if (this->hour < 0)
      return "--:--";
    char b[24];
    snprintf(b, sizeof(b), "%02d:%02d", this->hour, this->minute);
    return b;
  }
  int lights_on_() const {
    int n = 0;
    for (auto *e : this->lists_[LIGHT])
      n += e->on();
    return n;
  }
  float inside_() const {
    float sum = 0;
    int n = 0;
    for (auto *e : this->lists_[CLIMATE]) {
      if (!std::isnan(e->current) && e->id[0] == 'c') {  // not the water heater
        sum += e->current;
        n++;
      }
    }
    return n ? sum / n : NAN;
  }
  std::string summary_(Domain dom) const {
    auto &list = this->lists_[dom];
    int on = 0;
    for (auto *e : list)
      on += e->on();
    if (dom == SENSOR) {
      int alerts = 0, watched = 0;
      for (auto *e : list) {
        alerts += e->alert();
        watched += e->watched();
      }
      if (alerts)
        return this->t("Needs attention: ") + std::to_string(alerts);
      if (watched)
        return this->t("All clear");
    }
    if (dom == REMOTE)
      return list.size() < 2 ? this->t("From your remote") : this->t("Devices: ") + std::to_string(list.size() - 1);
    if (dom == LOCK)
      return std::to_string(on) + " / " + std::to_string(list.size()) + this->t(" secured");
    if (dom == SCENE || dom == SYSTEM || dom == SENSOR)
      return std::to_string(list.size()) + this->t(" to choose from");
    return std::to_string(on) + " / " + std::to_string(list.size()) + this->t(" active");
  }

  // What the value screen says. Words use the title font, numbers the huge one.
  struct Reading {
    std::string big, unit, sub;
    bool word{false}, live{true};
  };
  Reading reading_(Entity *e) const {
    Reading r;
    r.live = e->on() || e->domain == MEDIA;
    r.sub = e->domain == MEDIA ? this->describe_(e) : e->area;
    if (e->domain == LIGHT && e->color_mode) {
      r.big = this->t("Colour");
      r.word = r.live = true;
    } else if (e->domain == REMOTE) {
      const bool pad = e->kind == "pad";
      r.big = !pad ? "+ / -" : this->t(e->color_mode ? "Left, right" : "Up, down");
      r.sub = pad ? this->t("Press: OK") : e->key_press == K_MUTE ? this->t("Press: mute") : "";
      r.word = true;
    } else if (choices_(e)) {
      r.big = this->choice_(e);
      r.sub = std::to_string((int) e->value + 1) + " / " + std::to_string(choices_(e));
      r.word = true;
      if (e->id == "@info") {
        static const char *const PAGES[INFO_COUNT] = {"Battery", "Wi-Fi", "IP address", "Version"};
        r.sub = std::string(this->t(PAGES[(int) e->value])) + ", " + r.sub;
      }
    } else if (e->id == "@ring" && this->value_ < 0.5f) {
      r.big = this->t("Off");
      r.word = true;
    } else if (e->domain == CLIMATE) {
      r.big = this->degrees_(roundf(this->value_ / e->step) * e->step);
      r.big.resize(r.big.size() - 2);
      r.unit = "°";
      r.sub = std::isnan(e->current) ? "" : this->t("now ") + this->degrees_(e->current);
    } else if (!r.live) {
      r.big = this->t(e->domain == COVER || e->domain == VALVE ? "Closed" : "Off");
      r.word = true;
    } else {
      r.big = fmt_("%.0f", this->value_);
      r.unit = "%";
      if (e->domain == HUMIDIFIER && !std::isnan(e->current))
        r.sub = this->t("now ") + fmt_("%.0f%%", e->current);
    }
    return r;
  }
  // The title font, or a smaller one for words that are long in some language.
  const lv_font_t *fitting_(const std::string &s, int max) const {
    return width_(s, this->title) <= max ? this->title : this->voice_font;
  }
  void draw_reading_(const Reading &r, int x, int y, uint32_t color, uint32_t unit_color, int max = 188) {
    if (r.word) {
      this->text_(r.big, x + 2, y - 9, this->fitting_(r.big, max), color, 1, max);
      return;
    }
    this->text_(r.big, x, y, this->huge, color);
    const int w = width_(r.big, this->huge);
    const bool degree = r.unit != "%";
    this->text_(r.unit, x + w + (degree ? 1 : 5), y, degree ? this->huge : this->title, unit_color);
  }
  void mode_dots_(const Entity *e, uint32_t color) {
    if (!e->colorful)
      return;
    this->dot_(21 + this->dx_, 159, 3, color, e->color_mode ? 0.3f : 1);
    this->dot_(32 + this->dx_, 159, 3, color, e->color_mode ? 1 : 0.3f);
  }
  const char *voice_name_() const {
    switch (this->voice_) {
      case 1:
        return this->t("Listening");
      case 2:
        return this->t("Thinking");
      case 3:
        return this->t("Reply");
      default:
        return this->t("Something went wrong");
    }
  }
  // Three bouncing dots; color 0 uses the gradient.
  void busy_dots_(int x, int y, uint32_t color = 0) {
    const float t = clock_ms() / 1000.0f;
    this->dots_x_ = x;
    this->dots_y_ = y;
    for (int i = 0; i < 3; i++) {
      const float up = std::max(0.0f, sinf(t * 5.5f - i * 0.75f));
      this->dot_(x + i * 8, y - 4 * up, 2, color ? color : aurora_(i * 0.12f - t * 0.35f), 0.35f + 0.65f * up);
    }
  }

  // --- screens -----------------------------------------------------------------------
  void draw_(lv_layer_t *layer) {
    if (this->bg_ == nullptr)
      return;
    this->layer_ = layer;
    this->alpha_ = 1;
    this->dx_ = 0;
    if (this->install_ >= 0) {
      this->draw_install_();
      return;
    }
    if (this->intro_ >= 0) {
      this->draw_intro_();
      return;
    }
    if (!this->message_title_.empty()) {
      this->draw_message_();
      return;
    }
    if (this->setup_visible_()) {
      this->draw_setup_();
      return;
    }
    lv_draw_image_dsc_t d;
    lv_draw_image_dsc_init(&d);
    d.src = &this->bg_img_;
    lv_area_t full = {0, 0, W - 1, H - 1};
    lv_draw_image(layer, &d, &full);
    if (this->voice_ > 0) {
      this->draw_voice_();
      return;
    }
    if (this->learn_.on) {
      this->draw_learn_();
      return;
    }
    this->alpha_ = this->enter_;
    this->dx_ = (int) ((1 - this->enter_) * 26);
    if (this->level_ == HOME)
      this->draw_home_();
    else if (this->level_ == ADJUST)
      this->draw_adjust_();
    else
      this->draw_wheel_();
  }

  // --- battery: symbol and percent
  uint32_t battery_color_() const {
    return this->charging_ ? 0x7FE3C2 : this->battery_level_ <= 20 ? 0xFF6A4D : 0xFFFFFF;
  }
  int battery_width_() const { return this->charging_ ? 39 : 26; }
  void battery_symbol_(int x, int y, uint32_t ink = 0) {
    const uint32_t color = ink ? ink : this->battery_color_();
    if (this->charging_) {
      this->icon_("\U000F0241", x + 4 + this->dx_, y, this->icon_small, color, 1);
      x += 13;
    }
    auto box = [&](int from, int half, int to, int radius, uint32_t c, float a, bool outline) {
      lv_draw_rect_dsc_t d;
      lv_draw_rect_dsc_init(&d);
      d.radius = radius;
      d.bg_color = d.border_color = lv_color_hex(c);
      d.bg_opa = outline ? LV_OPA_TRANSP : this->opa_(a);
      d.border_opa = this->opa_(a);
      d.border_width = outline ? 1 : 0;
      lv_area_t area = {x + this->dx_ + from, y - half, x + this->dx_ + to, y + half};
      lv_draw_rect(this->layer_, &d, &area);
    };
    box(0, 6, 22, 4, ink ? ink : 0xFFFFFF, 0.75f, true);
    box(24, 2, 25, 1, ink ? ink : 0xFFFFFF, 0.75f, false);
    box(2, 4, 2 + std::max(1, 18 * std::min(100, this->battery_level_) / 100), 2, color, 1, false);
  }
  // On one line, ending at `right`.
  void battery_line_(int right, int y) {
    if (this->battery_level_ < 0)
      return;
    const std::string s = std::to_string(this->battery_level_) + "%";
    const int x = right - width_(s, this->label);
    this->text_(s, x, y + 5, this->label, this->battery_color_());
    this->battery_symbol_(x - 6 - this->battery_width_(), y);
  }
  // The percent under the symbol, both centred.
  void battery_stack_(int x, int y, uint32_t ink = 0) {
    if (this->battery_level_ < 0)
      return;
    const std::string s = std::to_string(this->battery_level_) + "%";
    this->battery_symbol_(x - this->battery_width_() / 2, y - 10, ink);
    this->text_(s, x - width_(s, this->label) / 2, y + 16, this->label, ink ? ink : this->battery_color_());
  }

  void draw_message_() {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_black();
    lv_area_t full = {0, 0, W - 1, H - 1};
    lv_draw_rect(this->layer_, &d, &full);
    const lv_font_t *font = this->fitting_(this->message_title_, W - 24);
    this->icon_(this->message_icon_, W / 2, 46, this->icon, 0x7FE3C2, 1);
    this->text_(this->message_title_, (W - width_(this->message_title_, font)) / 2, 98, font, 0xFFFFFF);
    this->text_(this->message_text_, (W - width_(this->message_text_, this->body)) / 2, 128, this->body, 0xA9B8B2);
  }

  void draw_install_() {
    static constexpr uint32_t MINT = 0x7FE3C2;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_black();
    lv_area_t full = {0, 0, W - 1, H - 1};
    lv_draw_rect(this->layer_, &d, &full);
    for (int i = 0; i <= 50; i++) {  // the dial fills from the bottom
      const bool on = i * 2 <= this->install_;
      this->ray_(PI_F * 0.5f + i / 50.0f * PI_F, 124, on ? 100 : 113, 3, on ? MINT : 0x3A4642);
    }
    const bool done = this->install_ >= 100;
    this->text_(this->t(done ? "Restarting" : "Installing"), 17, 31, this->label, MINT);
    const std::string number = std::to_string(this->install_);
    this->text_(number, 12, 107, this->huge, 0xFFFFFF);
    this->text_("%", 17 + width_(number, this->huge), 107, this->title, 0xB9C6C0);
    this->text_(this->t("Do not unplug me"), 17, 146, this->body, 0xC4D0CB, 1, 205);
  }

  void draw_intro_() {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_black();
    lv_area_t full = {0, 0, W - 1, H - 1};
    lv_draw_rect(this->layer_, &d, &full);
    const float t = this->intro_;
    auto ramp = [t](float from, float to) {
      const float x = std::min(1.0f, std::max(0.0f, (t - from) / (to - from)));
      return x * x * (3 - 2 * x);
    };
    // Two waves leave the knob when the dial is complete.
    for (int i = 0; i < 2; i++) {
      const float w = std::min(1.0f, std::max(0.0f, (t - 1.0f - 0.16f * i) / 0.8f));
      if (w <= 0 || w >= 1)
        continue;
      lv_draw_arc_dsc_t arc;
      lv_draw_arc_dsc_init(&arc);
      arc.center.x = CX;
      arc.center.y = CY;
      arc.radius = 150 + (int) (210 * w * (2 - w));
      arc.width = 3;
      arc.start_angle = 120;
      arc.end_angle = 240;
      arc.color = lv_color_hex(aurora_(0.1f + 0.35f * i));
      arc.opa = this->opa_(0.7f * (1 - w) * (1 - w));
      lv_draw_arc(this->layer_, &arc);
    }
    // The dial lights up from the bottom, a spark runs ahead of it. At the end
    // the rays fly off to the left like a shutter opening.
    const float head = ramp(0, 1.0f) * 1.15f, leave = ramp(2.05f, INTRO), beat = ramp(1.0f, 1.25f) - ramp(1.25f, 1.7f);
    for (int i = 0; i <= 44; i++) {
      const float u = i / 44.0f, on = std::min(1.0f, std::max(0.0f, (head - u) * 7));
      if (on <= 0)
        continue;
      const float wave = 0.5f + 0.5f * sinf(u * 19 - t * 7), inner = 124 - 4 * on + leave * 190;
      const float len = (10 + 16 * wave * on + 22 * beat) * (1 - 0.6f * leave);
      this->ray_(PI_F * 0.5f + u * PI_F, inner, inner + len, 3, mix_(aurora_(u * 0.8f - t * 0.35f), 0xFFFFFF, 0.6f * beat),
                 on * (1 - leave));
    }
    if (head < 1.1f) {
      const float a = PI_F * 0.5f + std::min(1.0f, head) * PI_F;
      for (int i = 4; i >= 0; i--)
        this->dot_(CX + 112 * cosf(a - i * 0.06f), CY + 112 * sinf(a - i * 0.06f), 4 - 0.6f * i, 0xFFFFFF, 1 - 0.2f * i);
    }
    const float in = ramp(0.75f, 1.25f) * (1 - ramp(2.0f, 2.35f));
    const std::string hello = this->t("Hello");
    if (in > 0)
      this->text_(hello, 17 + (int) ((1 - ramp(0.75f, 1.25f)) * 24), 95, this->title, 0xFFFFFF, in);
  }

  void draw_setup_() {
    static constexpr uint32_t MINT = 0x7FE3C2;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_black();
    lv_area_t full = {0, 0, W - 1, H - 1};
    lv_draw_rect(this->layer_, &d, &full);
    const bool wifi = this->setup_ < 3;
    // A light runs along the dial, faster while something is going on.
    const float at = fmodf(clock_ms() / (this->setup_ == 2 ? 900.0f : 2200.0f), 1.0f) * 1.5f - 0.25f;
    for (int i = 0; i <= 30; i++) {
      const float far = fabsf(i / 30.0f - at), glow = std::max(0.0f, 1 - far * 5);
      this->ray_(PI_F * 1.5f - i / 30.0f * PI_F, 124, 113 - 7 * glow, 2, mix_(0x3A4642, MINT, glow));
    }
    this->icon_(wifi ? "\U000F05A9" : "\U000F07D0", 278, CY, this->icon_setup, 0xFFFFFF, 1);
    this->text_(this->t(wifi ? "Step 1 of 2" : "Step 2 of 2"), 17, 28, this->label, MINT);
    const std::string title = wifi ? "Wi-Fi" : "Home Assistant";
    this->text_(title, 15, 64, this->fitting_(title, 200), 0xFFFFFF);
    if (this->setup_ == 2) {
      this->text_(this->t("Connecting"), 17, 92, this->body, 0xC4D0CB, 1, 200);
      return;
    }
    this->text_(this->t(wifi ? "Use the install page" : "Add me in Settings,"), 17, 92, this->body, 0xC4D0CB, 1, 200);
    this->text_(this->t(wifi ? "or join the hotspot" : "Devices & services"), 17, 114, this->body, 0xC4D0CB, 1, 200);
    this->text_(this->setup_name_, 17, 146, this->label, MINT, 1, 200);
  }

  // Shorter where the picture leaves less room.
  std::string connecting_(const lv_font_t *font, int max) const {
    const std::string s = this->t("Connecting to Home Assistant");
    return width_(s, font) <= max ? s : "Home Assistant...";
  }
  virtual void draw_home_() {
    for (int i = 0; i < 60; i++) {
      bool on = i <= this->second && this->hour >= 0;
      this->ray_(PI_F / 2 + i / 60.0f * 2 * PI_F, 124, on ? 105 : 113, 2, on ? 0x7FE3C2 : 0xFFFFFF, on ? 1 : 0.13f);
    }
    this->battery_stack_(284, CY);
    this->text_(this->date, 17, 25, this->body, 0xA9B8B2);
    this->text_(this->clock_text_(), 13, 87, this->clock, 0xFFFFFF);
    if (!this->connected) {
      this->text_(this->connecting_(this->body, 190), 17, 124, this->body, 0xFFC24B);
    } else if (!this->weather.empty()) {
      this->icon_(this->weather_icon, 28 + this->dx_, 118, this->icon, 0xFFC24B, 1);
      this->text_(this->weather, 48, 124, this->label, 0xFFFFFF, 1, 168);
    }
    if (!this->notice.empty()) {
      this->text_(this->notice, 17, 152, this->label, 0xFFB347, 1, 205);
      return;
    }
    this->text_(this->house_(205), 17, 152, this->body, 0xA9B8B2, 1, 205);
  }
  // One line about the home: lights and temperature.
  std::string house_(int max) const {
    std::string s, inside;
    if (!this->lists_[LIGHT].empty())
      s = this->t("Lights on: ") + std::to_string(this->lights_on_());
    if (std::isnan(this->inside_()))
      return s;
    s += s.empty() ? "" : ", ";
    inside = this->degrees_(this->inside_());
    const std::string full = s + this->t("inside ") + inside;
    return width_(full, this->body) <= max ? full : s + inside;
  }

  virtual void draw_wheel_() {
    bool top = this->level_ == DOMAINS;
    int n = top ? this->doms_.size() : this->items_().size();
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init(&arc);
    arc.center.x = CX + this->dx_;
    arc.center.y = CY;
    arc.radius = 119;
    arc.width = 2;
    arc.start_angle = 130;
    arc.end_angle = 230;
    arc.color = lv_color_white();
    arc.opa = this->opa_(0.12f);
    lv_draw_arc(this->layer_, &arc);
    for (int i = 0; i < n; i++) {
      float d = this->offset_(i, n);
      float far = fabsf(d);
      if (far > 2.4f)
        continue;
      float a = PI_F - d * 0.46f, x = CX + 118 * cosf(a) + this->dx_, y = CY + 118 * sinf(a), s = std::max(0.0f, 1 - far);
      Entity *e = top ? nullptr : this->items_()[i];
      Domain dom = top ? this->doms_[i] : e->domain;
      uint32_t c = top ? INFO[dom].color : (e->on() ? this->color_(e) : 0x8B9691);
      this->dot_(x, y, 13 + 13 * s, 0x161B19);
      if (s > 0.01f)
        this->dot_(x, y, 13 + 13 * s, c, s);
      bool big = s > 0.5f;
      this->icon_(this->glyph_(dom, e), x, y, big ? this->icon : this->icon_small, big ? 0x10130F : 0xC9D2CE,
                  std::max(0.25f, 1 - far * 0.32f));
    }
    if (top) {
      Domain dom = this->domain_();
      this->text_(this->t(INFO[dom].name), 15, 89, this->fitting_(this->t(INFO[dom].name), 184), 0xFFFFFF);
      this->text_(this->summary_(dom), 17, 114, this->body, 0xB9C6C0);
      return;
    }
    Entity *e = this->entity();
    this->text_(this->heading_(e), 17, 28, this->label, INFO[e->domain].color);
    this->name_(e->name);
    if (this->flash_until_ != 0)
      this->text_(this->t(this->flash_text_), 17, 110, this->label, 0x5FF0B0, 1, 174);
    else
      this->text_(this->describe_(e), 17, 110, this->body, 0xB9C6C0, 1, 174);
    const std::string figure = this->figure_(e);
    if (!figure.empty())
      this->text_(figure, 15, 146, this->fitting_(figure, 184), this->color_(e), 1, 184);
  }

  virtual void draw_adjust_() {
    Entity *e = this->entity();
    const bool hue = e->domain == LIGHT && e->color_mode, live = e->on() || e->domain == MEDIA;
    const float f = this->fraction_(e, this->value_), span = 0.6f, r = 132;
    const uint32_t c = this->color_(e);
    auto angle = [&](float v) { return PI_F - span + v * 2 * span; };
    for (int i = 0; i < 31; i++) {
      float v = i / 30.0f, near = std::max(0.0f, 1 - fabsf(v - f) * 9);
      bool on = v <= f + 0.001f && live;
      float len = (i % 5 == 0 ? 20 : 13) + near * 14;
      this->ray_(angle(v), r, r - len, on || hue ? 3 : 2, hue ? hue_(v * 359) : on ? c : 0xFFFFFF, on || hue ? 1 : 0.17f);
    }
    if (e->domain == CLIMATE && !std::isnan(e->current))
      this->ray_(angle(this->fraction_(e, e->current)), r + 4, r + 13, 3, 0x8FD0FF);
    float a = angle(f);
    this->dot_(CX + (r + 9) * cosf(a) + this->dx_, CY + (r + 9) * sinf(a), 4.5f, 0xFFFFFF);
    this->text_(e->name, 17, 28, this->label, 0xE8EEEB, 1, 186);
    const Reading r2 = this->reading_(e);
    this->draw_reading_(r2, 12, 107, hue ? c : r2.live ? 0xFFFFFF : 0x8B9691, 0xB9C6C0);
    this->text_(r2.sub, 17, 134, this->body, e->domain == CLIMATE ? 0x8FD0FF : 0xB9C6C0, 1, 188);
    this->mode_dots_(e, 0xFFFFFF);
  }

  static constexpr int RAYS = 26;
  static float voice_ray_(int phase, int i, float t) {
    if (phase == 1)
      return 8 + 30 * fabsf(sinf(t * 5 + i * 0.7f) * sinf(t * 2.3f + i * 0.31f));
    if (phase == 2) {
      // Three waves drifting at unrelated speeds never repeat, so it looks alive.
      float w = sinf(i * 0.52f - t * 3.4f) + 0.8f * sinf(i * 0.27f + t * 2.1f) + 0.5f * sinf(i * 1.05f - t * 5.3f);
      return 5 + 25 * smooth_(0.5f + w / 3.4f);
    }
    if (phase == 3)
      return 8 + 20 * fabsf(sinf(t * 7 + i * 0.45f));
    return 8;
  }
  static uint32_t voice_ray_color_(int phase, int i, float t) {
    return phase == 2 ? aurora_(i / 34.0f - t * 0.35f) : voice_color_(phase);
  }

  virtual void draw_voice_() {
    const float t = clock_ms() / 1000.0f;
    const uint32_t c = voice_color_(this->voice_);
    const float since = (clock_ms() - this->voice_since_) / 1000.0f;
    const int before = this->voice_before_ > 0 ? this->voice_before_ : this->voice_;
    const float k = smooth_(since / 0.45f);  // each phase grows out of the previous one
    for (int i = 0; i < RAYS; i++) {
      float a = PI_F / 2 + 0.75f + i / (RAYS - 1.0f) * (PI_F - 1.5f);
      float h = voice_ray_(before, i, t) * (1 - k) + voice_ray_(this->voice_, i, t) * k;
      this->ray_(a, 104, 104 + h, 4, mix_(voice_ray_color_(before, i, t), voice_ray_color_(this->voice_, i, t), k));
    }
    if (this->voice_ == 2) {
      // Sparks circle the knob on two orbits, in opposite directions.
      const float show = smooth_((since - 0.15f) / 0.5f);
      for (int n = 0; n < 7; n++) {
        const bool outer = n < 4;
        const float r = outer ? 145 : 93, dir = outer ? 1 : -1;
        const float head = outer ? t * 1.9f + n * PI_F / 2 : -t * 2.6f + n * 2 * PI_F / 3;
        const uint32_t color = aurora_(n * 0.19f + t * 0.12f);
        for (int j = 9; j >= 0; j--) {
          const float a = head - dir * j * 0.045f, x = CX + r * cosf(a), y = CY + r * sinf(a), f = 1 - j / 10.0f;
          if (x < 330 && y > -5 && y < H + 5)
            this->dot_(x, y, (outer ? 1.0f : 0.8f) + 2.2f * f, j == 0 ? 0xFFFFFF : color, show * f * f);
        }
      }
    }
    this->draw_words_(c);
  }

  void draw_words_(uint32_t c) {
    if (this->voice_ == 1) {
      this->text_(this->voice_name_(), 15, 95, this->fitting_(this->voice_name_(), 170), 0xFFFFFF);
      return;
    }
    this->text_(this->voice_name_(), 16, 28, this->label, c);
    if (this->voice_ == 2)
      this->busy_dots_(24 + width_(this->voice_name_(), this->label), 24);
    if (this->voice_ == 2) {
      this->paragraph_(this->question, 16, 42, 172, 118, this->voice_font, 0xD5DEDA);
      return;
    }
    this->text_(this->question, 16, 50, this->body, 0xA9B8B2, 1, 190);
    this->draw_reply_(16, 60, 192, 0xFFFFFF);
  }

  // Types the reply out; once it no longer fits, scrolls so the newest line stays visible.
  void draw_reply_(int x, int top, int width, uint32_t color) {
    if (this->voice_ < 3 || this->answer.empty())
      return;
    size_t n = std::min((size_t) this->shown_, this->answer.size());
    while (n < this->answer.size() && (this->answer[n] & 0xC0) == 0x80)
      n++;
    this->paragraph_(this->answer.substr(0, n), x, top, width, H - 6 - top, this->voice_font, color);
  }
  void paragraph_(const std::string &s, int x, int top, int width, int height, const lv_font_t *font, uint32_t color) {
    lv_point_t p;
    lv_text_get_size(&p, s.c_str(), font, 0, 1, width, LV_TEXT_FLAG_NONE);
    // Scrolls by whole lines, so that no line is cut in half.
    const int line = font->line_height + 1, over = std::max(0, (int) p.y - height);
    int y = top - (over + line - 1) / line * line;
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.text = s.c_str();
    d.text_local = 1;
    d.font = font;
    d.line_space = 1;
    d.color = lv_color_hex(color);
    lv_area_t area = {x, y, x + width - 1, y + p.y}, window = {0, top, W - 1, H - 1}, keep = this->layer_->_clip_area, cut;
    cut.x1 = std::max(keep.x1, window.x1);
    cut.y1 = std::max(keep.y1, window.y1);
    cut.x2 = std::min(keep.x2, window.x2);
    cut.y2 = std::min(keep.y2, window.y2);
    if (cut.x1 <= cut.x2 && cut.y1 <= cut.y2) {
      this->layer_->_clip_area = cut;
      lv_draw_label(this->layer_, &d, &area);
      this->layer_->_clip_area = keep;
    }
  }

  lv_obj_t *root_{};
  lv_layer_t *layer_{};
  uint8_t *mask_{};
  uint16_t *bg_{};
  lv_image_dsc_t bg_img_{};
  uint32_t bg_color_{0xFFFFFFFF};
  int bg_alpha_{-1};
  float alpha_{1};
  int dx_{0};

  std::vector<Entity *> all_, listed_, lists_[DOMAIN_COUNT];
  Pool remote_items_, folder_pool_;
  std::vector<Entity *> folder_items_;
  std::string folder_name_;
  Folder folder_{NO_FOLDER};
  int folder_slot_{-1};
  std::string last_list_;
  bool resort_{false};
  Entity *hold_{nullptr};  // the lock the knob is held down for
  const char *flash_text_{"Started"};
  std::vector<Domain> doms_;
  Level level_{HOME};
  int dom_{0}, ent_{0}, voice_{0};
  int voice_before_{0}, dots_x_{0}, dots_y_{0};
  float pos_{0}, value_{0}, enter_{0}, shown_{0};
  Entity *pending_{};
  uint32_t last_full_{0}, touched_{0}, pending_at_{0}, last_turn_{0}, last_tick_{0}, click_at_{0}, flash_until_{0}, voice_since_{0}, frames_{0};
  bool dirty_{true};
};

}  // namespace knob
