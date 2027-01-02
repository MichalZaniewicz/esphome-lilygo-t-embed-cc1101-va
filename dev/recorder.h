#pragma once
// Development only: plays the UI frame by frame on a clock of its own and serves
// every frame over HTTP, pixel for pixel. The home shown is made up: while the
// recorder is in the firmware, nothing is read from or sent to Home Assistant.
//
//   /frame?33        advance the clock by 33 ms and return the picture
//   /reset           the made-up home as it was, menu at its beginning; the next
//                    frame is sent whole
//   /extras          the same home with sensors, locks and the rarer kinds
//   /ir?3            button 3 pressed on an infrared remote
//   /hold?1         the knob held down: 1 down, 2 long enough, 0 let go
//   /turn?-1  /click  /back  /home  /skin?2  /lang?4
//   /voice?1         phase: 0 off, 1 listening, 2 thinking, 3 replying
//   /ask?text  /answer?text  /notice?text
//   /message?1       0 off, 1 going to sleep, 2 battery empty
//   /battery?80      percent; negative while charging
//   /online?0        1 connected to Home Assistant, 0 not
//   /rename?text     another name for the chosen device
//   /speed?30        microseconds for painting and for drawing one frame
//   /time?10:09  /weather?sunny:21:35    condition, degrees, height of the sun
#include <esp_http_server.h>
#include <freertos/semphr.h>

namespace recorder {

using knob::ui;

inline SemaphoreHandle_t done;
inline volatile bool pending = false;
inline bool whole = true;
inline std::string path, arg, answer;
inline uint32_t now = 100000;
inline lv_draw_buf_t *buf = nullptr;
inline uint16_t *before = nullptr, *packed = nullptr;
inline size_t packed_size = 0;
inline const int PIXELS = 320 * 170;

inline const char *const HOME_LIST =
    "light.a|Ceiling|Living room|dc|||\nlight.b|Floor lamp|Living room|dc|||\nlight.c|Pendant|Kitchen|d|||\n"
    "light.d|Bedside|Bedroom|dc|||\nlight.e|Hallway|Hallway||||\n"
    "climate.a|Living room|Living room||5|30|0.5\nclimate.b|Bedroom|Bedroom||5|30|0.5\n"
    "media_player.a|Speaker|Living room||||\ncover.a|Blinds|Living room|p|||\ncover.b|Blinds|Bedroom|p|||\n"
    "fan.a|Fan|Bedroom|p|||\nscene.a|Movie night|Living room||||\nscene.b|Good morning|||||\nvacuum.a|Robot|Hallway||||\n";

// Sensors, locks and the rarer kinds, for /extras: apart, so the clips keep their steps.
inline const char *const EXTRAS =
    "room.a+b|Living room|||||\nroom.c+d|Bedroom|||||\nbinary_sensor.a|Front door|Hallway|door|||\n"
    "binary_sensor.b|Kitchen window|Kitchen|window|||\nbinary_sensor.c|Washing machine leak|Bathroom|moisture|||\n"
    "binary_sensor.d|Smoke detector|Kitchen|smoke|||\nsensor.a|Solar power|Roof|W|||\n"
    "lock.a|Front door|Hallway||||\nlock.b|Garden gate|Garden|k|||\nalarm_control_panel.a|House alarm|Hallway||away||\n"
    "humidifier.a|Humidifier|Bedroom||30|70|\nvalve.a|Garden water|Garden|p|||\nlawn_mower.a|Mower|Garden||||\n"
    "water_heater.a|Hot water|Bathroom||30|65|1";

inline void state(const char *id, const char *s, float value = 0, float current = NAN, float hue = 38) {
  auto *e = ui.find(id);
  e->state = s;
  e->value = value;
  e->current = current;
  e->hue = hue;
}

// A press on a made-up remote. A name of up to 32 bits, as NEC remotes send it.
inline void infrared(uint32_t bits) {
  std::vector<int32_t> p = {9000, -4500};
  for (int i = 0; i < 32; i++) {
    p.push_back(600 + (i * 37 + now) % 50);
    p.push_back(bits >> i & 1 ? -1640 : -520);
  }
  p.push_back(610);
  ui.remotes.receive(p, now);
}

inline void reset() {
  while (!ui.remotes.devices.empty())
    ui.remotes.remove(ui.remotes.devices[0].slot);
  ui.home();
  ui.begin_remotes();
  ui.load(HOME_LIST);
  ui.rewind();
  state("light.a", "on", 70);
  state("light.b", "on", 45, NAN, 275);
  state("light.c", "off");
  state("light.d", "off");
  state("light.e", "on", 100);
  state("climate.a", "heat", 21, 20.4f);
  state("climate.b", "heat", 18.5f, 18.7f);
  state("media_player.a", "playing", 35);
  ui.find("media_player.a")->title = "Clair de Lune";
  ui.find("media_player.a")->artist = "Claude Debussy";
  state("cover.a", "open", 60);
  state("cover.b", "closed", 0);
  state("fan.a", "on", 40);
  state("scene.a", "unknown");
  state("scene.b", "unknown");
  state("vacuum.a", "docked");
}

inline void extras() {
  ui.load(std::string(HOME_LIST) + EXTRAS);
  state("room.a+b", "21.3", 0, 21.3f);
  ui.find("room.a+b")->title = "45.2";
  state("room.c+d", "18.6", 0, 18.6f);
  ui.find("room.c+d")->title = "51";
  state("binary_sensor.a", "off");
  state("binary_sensor.b", "on");
  state("binary_sensor.c", "unknown");
  state("binary_sensor.d", "off");
  state("sensor.a", "1284.5");
  state("lock.a", "locked");
  state("lock.b", "locked");
  state("alarm_control_panel.a", "disarmed");
  state("humidifier.a", "on", 50, 43);
  state("valve.a", "open", 60);
  state("lawn_mower.a", "docked");
  state("water_heater.a", "eco", 50, 47.5f);
  ui.load(std::string(HOME_LIST) + EXTRAS + "\n");  // sorted again, now with the states
}

inline void draw() {
  lv_layer_t layer;
  lv_layer_init(&layer);
  lv_area_t area = {0, 0, 319, 169};
  layer.draw_buf = buf;
  layer.color_format = LV_COLOR_FORMAT_RGB565;
  layer.buf_area = layer._clip_area = layer.phy_clip_area = area;
  ui.draw(&layer);
  layer.all_tasks_added = true;
  while (layer.draw_task_head != nullptr) {
    lv_draw_dispatch_wait_for_request();
    if (!lv_draw_dispatch_layer(lv_display_get_default(), &layer)) {
      lv_draw_wait_for_finish();
      lv_draw_dispatch_request();
    }
  }
}

// Only what changed since the last frame: skip, count, count pixels, ...
// Eight LED colours (RGB) come first.
inline void pack() {
  auto *out = reinterpret_cast<uint8_t *>(packed);
  for (int i = 0; i < 8; i++) {
    auto c = ui.led(i, 8);
    *out++ = c.r;
    *out++ = c.g;
    *out++ = c.b;
  }
  uint16_t *p = packed + 12;
  const auto *px = reinterpret_cast<const uint16_t *>(buf->data);
  if (whole) {  // a new client knows nothing yet
    for (int j = 0; j < PIXELS; j++)
      before[j] = ~px[j];
    whole = false;
  }
  int i = 0;
  while (i < PIXELS) {
    int from = i;
    while (i < PIXELS && px[i] == before[i])
      i++;
    int start = i;
    // Two equal pixels in a row are cheaper to send than a new run.
    while (i < PIXELS && (px[i] != before[i] || (i + 1 < PIXELS && px[i + 1] != before[i + 1])))
      i++;
    *p++ = start - from;
    *p++ = i - start;
    memcpy(p, px + start, (i - start) * 2);
    p += i - start;
  }
  memcpy(before, px, PIXELS * 2);
  packed_size = (p - packed) * 2;
}

inline void loop() {  // the main loop is the only place where LVGL may be touched
  if (!pending)
    return;
  const int n = atoi(arg.c_str());
  answer = "ok";
  if (path == "/frame") {
    // Small steps keep the easing the same as on a device running at full speed.
    for (int left = n; left > 0; left -= 17) {
      now += std::min(17, left);
      ui.tick();
    }
    draw();
    pack();
  } else if (path == "/turn") {
    ui.turn(n);
  } else if (path == "/click") {
    ui.click();
  } else if (path == "/back") {
    ui.back();
  } else if (path == "/reset") {
    reset();
    whole = true;
  } else if (path == "/extras") {
    extras();
    whole = true;
  } else if (path == "/ir") {  // a button pressed on a remote
    infrared(0x10EF0000u + n * 0x01010101u);
  } else if (path == "/hold") {  // 1 down, 2 held long enough, 0 let go
    n == 1 ? (void) ui.hold_start() : n == 2 ? ui.hold_done() : ui.hold_end();
  } else if (path == "/home") {
    ui.home();
  } else if (path == "/skin") {
    ui.set_skin(n);
  } else if (path == "/lang") {
    ui.set_lang(n);
    ui.date = knob::format_date(ui.lang, 7, 13, 6);
  } else if (path == "/voice") {
    ui.voice(n);
  } else if (path == "/ask") {
    ui.question = arg;
  } else if (path == "/answer") {
    ui.answer = arg;
  } else if (path == "/notice") {
    ui.notice = arg;
    ui.dirty();
  } else if (path == "/message") {
    const bool empty = n == 2;
    ui.show_message(empty ? "\U000F0083" : "\U000F0904", n == 0 ? "" : ui.t(empty ? "Battery empty" : "Going to sleep"),
                    ui.t(empty ? "Connect the charger" : "Press the knob to wake"));
  } else if (path == "/intro") {
    ui.play_intro(1);
  } else if (path == "/install") {
    ui.show_install(n);
  } else if (path == "/setup") {
    ui.set_setup(n, "t-embed-a1b2c3");
  } else if (path == "/online") {
    ui.connected = n != 0;
    ui.dirty();
  } else if (path == "/rename") {
    ui.entity()->name = arg;
    ui.dirty();
  } else if (path == "/speed") {
    uint32_t paint = 0, words = 0;
    for (int i = 0; i < n; i++) {
      now += 33;
      ui.dirty();
      const uint32_t a = esphome::micros();
      ui.tick();
      const uint32_t b = esphome::micros();
      draw();
      paint += b - a;
      words += esphome::micros() - b;
    }
    answer = std::to_string(paint / std::max(1, n)) + " " + std::to_string(words / std::max(1, n));
  } else if (path == "/battery") {
    ui.set_battery(abs(n), n < 0);
  } else if (path == "/time") {
    ui.second = 0;
    sscanf(arg.c_str(), "%d:%d", &ui.hour, &ui.minute);
    ui.dirty();
  } else if (path == "/weather") {
    char sky[24];
    float degrees = NAN;
    sscanf(arg.c_str(), "%23[^:]:%f:%f", sky, &degrees, &ui.elevation);
    ui.show_weather(sky, degrees);
  }
  pending = false;
  xSemaphoreGive(done);
}

inline std::string decode(const std::string &s) {
  std::string out;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '%' && i + 2 < s.size()) {
      out += (char) strtol(s.substr(i + 1, 2).c_str(), nullptr, 16);
      i += 2;
    } else {
      out += s[i];
    }
  }
  return out;
}

inline esp_err_t handle(httpd_req_t *req) {
  std::string uri = req->uri;
  size_t q = uri.find('?');
  arg = q == std::string::npos ? "1" : decode(uri.substr(q + 1));
  path = uri.substr(0, q);
  pending = true;
  xSemaphoreTake(done, portMAX_DELAY);
  if (path == "/frame") {
    httpd_resp_set_type(req, "application/octet-stream");
    return httpd_resp_send(req, (const char *) packed, packed_size);
  }
  return httpd_resp_sendstr(req, answer.c_str());
}

inline void begin() {
  buf = lv_draw_buf_create(320, 170, LV_COLOR_FORMAT_RGB565, 640);
  before = static_cast<uint16_t *>(heap_caps_calloc(PIXELS, 2, MALLOC_CAP_SPIRAM));
  packed = static_cast<uint16_t *>(heap_caps_malloc(PIXELS * 4 + 64, MALLOC_CAP_SPIRAM));
  if (buf == nullptr || before == nullptr || packed == nullptr) {
    ESP_LOGE("recorder", "No memory");
    return;
  }
  knob::clock_ms = [] { return now; };
  ui.fake_home = [](const std::string &action, knob::Entity *e) {
    if (action == "homeassistant.turn_on")
      e->state = "on";
    else if (action == "homeassistant.turn_off" || action == "light.turn_off")
      e->state = "off";
    else if (action == "media_player.media_play_pause")
      e->state = e->state == "playing" ? "paused" : "playing";
    else if (action == "lock.unlock")
      e->state = "unlocked";
    else if (action == "lock.lock")
      e->state = "locked";
    else if (action == "alarm_control_panel.alarm_arm_away")
      e->state = "armed_away";
    else if (action == "alarm_control_panel.alarm_disarm")
      e->state = "disarmed";
    else if (action == "vacuum.start")
      e->state = "cleaning";
  };
  // Skin and language change on the screen, the stored settings stay as they were.
  ui.local = [](const std::string &what, float v) {
    if (what == "@skin")
      ui.set_skin((int) v);
    else if (what == "@lang")
      ui.set_lang((int) v);
  };
  ui.about[0] = "82%";
  ui.about[1] = "Home Network 5 GHz";
  ui.about[2] = "192.168.100.200";
  ui.about[3] = "1.2.0";
  ui.remotes.in_memory = true;
  ui.flipped = false;
  ui.remotes.transmit = nullptr;
  ui.begin_remotes();
  reset();
  ui.connected = true;
  ui.set_lang(0);
  ui.date = knob::format_date(0, 7, 13, 6);
  ui.hour = 10;
  ui.minute = 9;
  ui.elevation = 40;
  ui.show_weather("sunny", 21);
  // The clock stands still from here on, and so would the start animation, on black.
  ui.show_install(-1);
  ui.tick();

  done = xSemaphoreCreateBinary();
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 8088;
  config.ctrl_port = 32799;
  config.max_open_sockets = 2;
  config.stack_size = 6144;
  config.uri_match_fn = httpd_uri_match_wildcard;
  httpd_handle_t server = nullptr;
  if (httpd_start(&server, &config) != ESP_OK)
    return;
  static const httpd_uri_t ALL = {.uri = "/*", .method = HTTP_GET, .handler = handle, .user_ctx = nullptr};
  httpd_register_uri_handler(server, &ALL);
}

}  // namespace recorder
