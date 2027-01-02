#pragma once
// Infrared remotes: the kinds of devices and their buttons, the learned codes and
// where they are kept. No drawing and no hardware here: base/core.yaml feeds
// receive() and hint(), and sends what transmit() is given.

#include <nvs.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace knob {

// Codes are stored under these numbers: only ever add at the end.
enum Key : int8_t {
  NO_KEY = -1,
  K_POWER, K_VOL_UP, K_VOL_DOWN, K_MUTE, K_CH_UP, K_CH_DOWN, K_SOURCE, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_OK, K_BACK,
  K_MENU, K_HOME, K_PLAY, K_FASTER, K_SLOWER, K_SWING, K_TIMER, K_MODE, K_BRIGHTER, K_DIMMER, K_WARMER, K_COOLER,
  K_AC_OFF, K_COOL_20, K_COOL_22, K_COOL_24, K_COOL_26, K_HEAT_20, K_HEAT_22, K_HEAT_24, K_AC_AUTO, K_AC_DRY, K_AC_FAN,
  K_CUSTOM_1, K_CUSTOM_12 = K_CUSTOM_1 + 11, KEY_COUNT
};
struct KeyInfo {
  const char *id, *name, *icon;  // the id is for Home Assistant
};
static const KeyInfo KEYS[K_CUSTOM_1] = {
    {"power", "Power", "\U000F0425"},           {"volume_up", "Volume up", "\U000F057E"},
    {"volume_down", "Volume down", "\U000F057E"}, {"mute", "Mute", "\U000F0581"},
    {"channel_up", "Channel up", "\U000F04E2"}, {"channel_down", "Channel down", "\U000F04E2"},
    {"source", "Source", "\U000F02FA"},         {"up", "Up", "\U000F0143"},
    {"down", "Down", "\U000F0140"},             {"left", "Arrow left", "\U000F0141"},
    {"right", "Arrow right", "\U000F0142"},     {"ok", "OK", "\U000F05E1"},
    {"back", "Back", "\U000F0311"},             {"menu", "Menu", "\U000F035C"},
    {"home", "Home", "\U000F02DC"},             {"play_pause", "Play, pause", "\U000F040E"},
    {"faster", "Faster", "\U000F04C5"},         {"slower", "Slower", "\U000F04C5"},
    {"swing", "Swing", "\U000F1C91"},           {"timer", "Timer", "\U000F051B"},
    {"mode", "Mode", "\U000F062E"},             {"brighter", "Brighter", "\U000F00E0"},
    {"dimmer", "Dimmer", "\U000F00DE"},         {"warmer", "Warmer", "\U000F05A6"},
    {"cooler", "Cooler", "\U000F05A6"},         {"off", "Switch off", "\U000F0425"},
    {"cool_20", "Cooling", "\U000F0717"},       {"cool_22", "Cooling", "\U000F0717"},
    {"cool_24", "Cooling", "\U000F0717"},       {"cool_26", "Cooling", "\U000F0717"},
    {"heat_20", "Heating", "\U000F0238"},       {"heat_22", "Heating", "\U000F0238"},
    {"heat_24", "Heating", "\U000F0238"},       {"auto", "Auto", "\U000F006A"},
    {"dry", "Drying", "\U000F058E"},            {"fan_only", "Fan only", "\U000F0210"}};

inline std::string key_id(int key) {
  return key < K_CUSTOM_1 ? KEYS[key].id : "button_" + std::to_string(key - K_CUSTOM_1 + 1);
}
inline int key_degrees(int key) {  // 0 for everything that is not a temperature
  return key >= K_COOL_20 && key <= K_COOL_26   ? 20 + 2 * (key - K_COOL_20)
         : key >= K_HEAT_20 && key <= K_HEAT_24 ? 20 + 2 * (key - K_HEAT_20)
                                                : 0;
}

struct RemoteType {
  const char *id, *name, *icon;
  std::vector<int8_t> keys;
};
static constexpr int AC_TYPE = 1;  // its remote sends all settings at once, so whole states are learned
// Stored by number too: only ever add at the end.
inline const std::vector<RemoteType> &remote_types() {
  static const std::vector<RemoteType> TYPES = {
      {"tv", "TV", "\U000F0502", {K_POWER, K_VOL_UP, K_VOL_DOWN, K_MUTE, K_CH_UP, K_CH_DOWN, K_SOURCE, K_UP, K_DOWN,
                                  K_LEFT, K_RIGHT, K_OK, K_BACK, K_MENU, K_HOME}},
      {"air_conditioner", "Air conditioner", "\U000F001B", {K_AC_OFF, K_COOL_20, K_COOL_22, K_COOL_24, K_COOL_26,
                                  K_HEAT_20, K_HEAT_22, K_HEAT_24, K_AC_AUTO, K_AC_DRY, K_AC_FAN}},
      {"fan", "Fan", "\U000F0210", {K_POWER, K_FASTER, K_SLOWER, K_SWING, K_TIMER, K_MODE}},
      {"soundbar", "Soundbar", "\U000F17DB", {K_POWER, K_VOL_UP, K_VOL_DOWN, K_MUTE, K_SOURCE, K_MODE, K_PLAY}},
      {"set_top_box", "Set-top box", "\U000F099F", {K_POWER, K_VOL_UP, K_VOL_DOWN, K_MUTE, K_CH_UP, K_CH_DOWN, K_UP,
                                  K_DOWN, K_LEFT, K_RIGHT, K_OK, K_BACK, K_MENU, K_PLAY}},
      {"projector", "Projector", "\U000F042E", {K_POWER, K_SOURCE, K_VOL_UP, K_VOL_DOWN, K_MUTE, K_UP, K_DOWN, K_LEFT,
                                  K_RIGHT, K_OK, K_BACK, K_MENU}},
      {"light", "Light", "\U000F0335", {K_POWER, K_BRIGHTER, K_DIMMER, K_WARMER, K_COOLER, K_MODE, K_TIMER}},
      {"other", "Other", "\U000F0454", {K_CUSTOM_1, K_CUSTOM_1 + 1, K_CUSTOM_1 + 2, K_CUSTOM_1 + 3, K_CUSTOM_1 + 4,
                                  K_CUSTOM_1 + 5, K_CUSTOM_1 + 6, K_CUSTOM_1 + 7, K_CUSTOM_1 + 8, K_CUSTOM_1 + 9,
                                  K_CUSTOM_1 + 10, K_CUSTOM_12}}};
  return TYPES;
}

// RC5 and RC6 flip a bit with every press, so a recording played twice would look
// like one long press. Those two are kept as address and command.
struct Code {
  uint8_t proto{0};  // 0 as recorded, 5 RC5, 6 RC6
  uint8_t times{1};
  uint16_t address{0}, command{0};
  uint32_t gap{0}, carrier{38000};  // microseconds between repeats, Hz
  std::vector<int32_t> pulses;      // microseconds, on positive and off negative
};

class Remotes {
 public:
  struct Device {
    uint8_t slot, type, number;
    uint64_t keys;  // one bit for each learned one
    bool has(int key) const { return key >= 0 && (this->keys >> key & 1); }
  };
  static constexpr int MAX_DEVICES = 16;
  std::vector<Device> devices;
  std::function<void(const Code &)> transmit;
  bool in_memory{false};  // recordings: nothing is stored

  void begin() {
    const std::string raw = this->read_("index");
    this->devices.clear();
    for (size_t i = 0; i + 11 <= raw.size(); i += 11) {
      Device d{(uint8_t) raw[i], (uint8_t) raw[i + 1], (uint8_t) raw[i + 2], 0};
      for (int b = 0; b < 8; b++)
        d.keys |= (uint64_t) (uint8_t) raw[i + 3 + b] << (8 * b);
      if (d.type < remote_types().size() && d.slot < MAX_DEVICES)
        this->devices.push_back(d);
    }
  }
  Device *find(int slot) {
    for (auto &d : this->devices) {
      if (d.slot == slot)
        return &d;
    }
    return nullptr;
  }
  int add(int type) {  // the new slot, -1 when there is no more room
    if (this->devices.size() >= MAX_DEVICES)
      return -1;
    int slot = 0, number = 1;
    while (this->find(slot) != nullptr)
      slot++;
    for (bool taken = true; taken; number += taken) {
      taken = false;
      for (auto &d : this->devices)
        taken |= d.type == type && d.number == number;
    }
    this->devices.push_back({(uint8_t) slot, (uint8_t) type, (uint8_t) number, 0});
    return slot;
  }
  bool store(int slot, int key, const Code &code) {
    Device *d = this->find(slot);
    const std::string raw = encode(code);
    if (d == nullptr || raw.empty() || !this->write_(name_(slot, key), raw))
      return false;
    d->keys |= 1ULL << key;
    return this->save_();
  }
  void remove(int slot) {
    Device *d = this->find(slot);
    if (d == nullptr)
      return;
    for (int key = 0; key < KEY_COUNT; key++) {
      if (d->has(key))
        this->write_(name_(slot, key), "");
    }
    this->devices.erase(this->devices.begin() + (d - this->devices.data()));
    this->save_();
  }
  bool load(int slot, int key, Code &code) { return decode(this->read_(name_(slot, key)), code); }

  // --- sending -----------------------------------------------------------------------
  bool send(int slot, int key) {
    Device *d = this->find(slot);
    if (d == nullptr || !d->has(key))
      return false;
    if (this->queue_.size() < 6)  // a fast turn must not go on for seconds afterwards
      this->queue_.push_back({(uint8_t) slot, (uint8_t) key});
    return true;
  }
  void tick(uint32_t now) {
    if (this->queue_.empty() || (int32_t) (now - this->busy_until_) < 0)
      return;
    const auto next = this->queue_.front();
    this->queue_.pop_front();
    Code code;
    if (!this->load(next.first, next.second, code))
      return;
    uint32_t us = code.proto ? 25000 : 0;
    for (int32_t p : code.pulses)
      us += std::abs(p);
    this->busy_until_ = now + (us * code.times + code.gap * (code.times - 1)) / 1000 + 60;
    if (this->transmit)
      this->transmit(code);
  }

  // --- learning ----------------------------------------------------------------------
  void listen(bool on) {
    this->listening_ = on;
    this->parts_.clear();
    this->hint_ = 0;
    this->held_ = false;
  }
  void receive(const std::vector<int32_t> &pulses, uint32_t now) {
    if (!this->listening_)
      return;
    const bool still = this->held_ && now - this->last_ < 300;  // the same press goes on
    this->last_ = now;
    if (still)
      return;
    this->held_ = false;
    if (this->parts_.empty())
      this->first_ = now;
    if (this->parts_.size() < 8)
      this->parts_.push_back({now, pulses});
  }
  void hint(int proto, int address, int command) {
    if (!this->listening_ || this->held_)
      return;
    this->hint_ = proto;
    this->address_ = address;
    this->command_ = command;
  }
  // 1 a button was pressed, -1 something came that is no use, 0 nothing yet.
  // `state`: an air conditioner, whose message may consist of several parts.
  int captured(Code &code, bool state, uint32_t now) {
    if (this->parts_.empty() || (now - this->last_ < 250 && now - this->first_ < 900))
      return 0;
    auto pieces = this->pieces_();
    const int hint = this->hint_;
    this->parts_.clear();
    this->hint_ = 0;
    this->held_ = true;
    if (pieces.empty())
      return 0;  // sunlight or a lamp
    code = Code();
    code.pulses = pieces[0].pulses;
    if (pieces.size() > 1) {
      size_t n = 1;
      while (n < pieces.size() && same(pieces[n].pulses, pieces[0].pulses))
        n++;
      if (n > 1) {
        code.times = std::min<size_t>(3, n);
        code.gap = pieces[0].gap;
      } else if (state) {
        for (size_t i = 1; i < std::min<size_t>(4, pieces.size()) && !same(pieces[i].pulses, pieces[0].pulses); i++) {
          code.pulses.push_back(-(int32_t) pieces[i - 1].gap);
          code.pulses.insert(code.pulses.end(), pieces[i].pulses.begin(), pieces[i].pulses.end());
        }
      } else if (pieces[1].pulses.size() == pieces[0].pulses.size()) {
        return -1;  // twice the same button, but one of them is garbled
      }
    }
    const size_t n = code.pulses.size();
    const int32_t head = code.pulses[0];
    if ((hint == 5 && n <= 28) || (hint == 6 && n <= 44 && head > 2000)) {
      code.proto = hint;
      code.address = this->address_;
      code.command = this->command_;
      code.pulses.clear();
    } else if (head > 2100 && head < 2700 && -code.pulses[1] < 800) {
      code.carrier = 40000;  // Sony
    }
    return encode(code).empty() ? -1 : 1;
  }

  static bool same(const std::vector<int32_t> &a, const std::vector<int32_t> &b) {
    if (a.size() != b.size())
      return false;
    for (size_t i = 0; i < a.size(); i++) {
      if (std::abs(a[i] - b[i]) > std::max<int32_t>(220, std::abs(a[i]) / 4))
        return false;
    }
    return true;
  }
  static bool same(const Code &a, const Code &b) {
    return a.proto == b.proto && a.address == b.address && a.command == b.command && same(a.pulses, b.pulses);
  }

  // A remote uses a handful of lengths. They are averaged and stored once, and each
  // pulse takes four bits. That is small, and tidies up what the receiver smeared.
  static std::string encode(const Code &c) {
    std::vector<int32_t> sorted, lengths;
    for (int32_t p : c.pulses)
      sorted.push_back(std::abs(p));
    std::sort(sorted.begin(), sorted.end());
    std::vector<int32_t> limits;  // the largest member of each group
    for (size_t i = 0; i < sorted.size();) {
      size_t j = i;
      int64_t sum = 0;
      do {
        sum += sorted[j++];
      } while (j < sorted.size() && sorted[j] - sorted[j - 1] <= std::max<int32_t>(70, sorted[j - 1] / 10));
      lengths.push_back(sum / (int64_t) (j - i));
      limits.push_back(sorted[j - 1]);
      i = j;
    }
    if (lengths.size() > 16 || c.pulses.size() > 1200)
      return "";
    std::string out;
    auto put = [&out](uint32_t v, int bytes) {
      for (int i = 0; i < bytes; i++)
        out += (char) (v >> (8 * i) & 255);
    };
    put(1, 1);  // the version of this format
    put(c.proto, 1);
    put(c.times, 1);
    put(lengths.size(), 1);
    put(c.address, 2);
    put(c.command, 2);
    put(c.gap, 4);
    put(c.carrier, 4);
    put(c.pulses.size(), 2);
    for (int32_t v : lengths)
      put(v, 4);
    for (size_t i = 0; i < c.pulses.size(); i += 2) {
      auto group = [&](size_t k) -> uint32_t {
        return k >= c.pulses.size() ? 0 : std::lower_bound(limits.begin(), limits.end(), std::abs(c.pulses[k])) - limits.begin();
      };
      put(group(i) | group(i + 1) << 4, 1);
    }
    return out;
  }
  static bool decode(const std::string &raw, Code &c) {
    auto get = [&raw](size_t at, int bytes) {
      uint32_t v = 0;
      for (int i = 0; i < bytes; i++)
        v |= (uint32_t) (uint8_t) raw[at + i] << (8 * i);
      return v;
    };
    if (raw.size() < 18 || raw[0] != 1)
      return false;
    c = Code();
    c.proto = get(1, 1);
    c.times = std::max<uint32_t>(1, get(2, 1));
    const size_t groups = get(3, 1), n = get(16, 2), pulses = 18 + groups * 4;
    c.address = get(4, 2);
    c.command = get(6, 2);
    c.gap = get(8, 4);
    c.carrier = get(12, 4);
    if (raw.size() < pulses + (n + 1) / 2 || (n > 0 && groups == 0))
      return false;
    for (size_t i = 0; i < n; i++) {
      const size_t group = get(pulses + i / 2, 1) >> (i % 2 * 4) & 15;
      const int32_t v = get(18 + std::min(group, groups - 1) * 4, 4);
      c.pulses.push_back(i % 2 ? -v : v);
    }
    return true;
  }

 protected:
  struct Part {
    uint32_t at;
    std::vector<int32_t> pulses;
  };
  struct Piece {
    std::vector<int32_t> pulses;
    uint32_t gap;  // silence after it
  };
  // What was received, cut at long pauses; the crumbs are left out.
  std::vector<Piece> pieces_() const {
    std::vector<Piece> out;
    for (size_t i = 0; i < this->parts_.size(); i++) {
      Piece p{{}, 0};
      auto finish = [&](uint32_t gap) {
        if (p.pulses.size() % 2 == 0 && !p.pulses.empty())
          p.pulses.pop_back();  // ends with a pulse, not with silence
        p.gap = gap;
        if (p.pulses.size() >= 11)
          out.push_back(p);
        p.pulses.clear();
      };
      for (int32_t v : this->parts_[i].pulses) {
        if (p.pulses.empty() && v < 0)
          continue;
        if (v < -15000) {
          finish(-v);
        } else if (!p.pulses.empty() && (p.pulses.back() > 0) == (v > 0)) {
          p.pulses.back() += v;
        } else {
          p.pulses.push_back(v);
        }
      }
      uint32_t gap = 40000;
      if (i + 1 < this->parts_.size()) {
        uint32_t us = 0;
        for (int32_t v : this->parts_[i + 1].pulses)
          us += std::abs(v);
        const int32_t rest = (int32_t) ((this->parts_[i + 1].at - this->parts_[i].at) * 1000) - (int32_t) us;
        gap = std::min<int32_t>(120000, std::max<int32_t>(20000, rest));
      }
      finish(gap);
    }
    return out;
  }

  static std::string name_(int slot, int key) { return "c" + std::to_string(slot) + "_" + std::to_string(key); }
  bool save_() {
    std::string raw;
    for (const auto &d : this->devices) {
      raw += (char) d.slot;
      raw += (char) d.type;
      raw += (char) d.number;
      for (int b = 0; b < 8; b++)
        raw += (char) (d.keys >> (8 * b) & 255);
    }
    return this->write_("index", raw);
  }
  std::string read_(const std::string &name) {
    if (this->in_memory)
      return this->memory_[name];
    std::string out;
    nvs_handle_t h;
    if (nvs_open("remotes", NVS_READONLY, &h) != ESP_OK)
      return out;
    size_t size = 0;
    if (nvs_get_blob(h, name.c_str(), nullptr, &size) == ESP_OK && size > 0) {
      out.resize(size);
      if (nvs_get_blob(h, name.c_str(), &out[0], &size) != ESP_OK)
        out.clear();
    }
    nvs_close(h);
    return out;
  }
  bool write_(const std::string &name, const std::string &raw) {  // empty: removed
    if (this->in_memory) {
      this->memory_[name] = raw;
      return true;
    }
    nvs_handle_t h;
    if (nvs_open("remotes", NVS_READWRITE, &h) != ESP_OK)
      return false;
    esp_err_t err = raw.empty() ? nvs_erase_key(h, name.c_str()) : nvs_set_blob(h, name.c_str(), raw.data(), raw.size());
    if (raw.empty() && err == ESP_ERR_NVS_NOT_FOUND)
      err = ESP_OK;
    if (err == ESP_OK)
      err = nvs_commit(h);
    nvs_close(h);
    return err == ESP_OK;
  }

  std::map<std::string, std::string> memory_;
  std::deque<std::pair<uint8_t, uint8_t>> queue_;
  uint32_t busy_until_{0}, first_{0}, last_{0};
  bool listening_{false}, held_{false};
  int hint_{0}, address_{0}, command_{0};
  std::vector<Part> parts_;
};

}  // namespace knob
