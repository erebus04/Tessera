// Is the buffer tank warm, and is heat coming in? The tank itself, coloured by its sensors from top to foot, with the
// temperature at its top as large as it goes; on a large tile the pipes that feed it and leave it, each in the colour of
// its own sensor, with what flows in them beside it.
//
// From data to drawing: every sensor is an entity a person chooses in the tile's options. Its state is a number, and a
// temperature becomes a colour on one scale (scheme.h). Nothing moves: the tile is painted again when a sensor changes.
//
// Each size is its own design: a cell has the name, the top temperature and the tank; a block adds the tank's foot and
// the heat coming in; a wide block draws the scheme, the tank cut open with its two coils and its temperatures written in
// it, and a tile as wide as the page draws the house too: its circuits, their pumps and the tap water.
#include "heating_flow.h"
#include "scheme.h"

namespace esphome::heating_flow {
namespace {

enum Source : uint8_t {
  TOP, BOTTOM, SUPPLY, BACK, FLOOR_SUPPLY, FLOOR_BACK, RADIATORS, POWER, OUTSIDE,
  PUMP_RADIATORS, PUMP_FLOOR, PUMP_CIRCULATION, SOURCES
};
constexpr const char *OPTION[SOURCES] = {"store_top", "store_bottom", "supply", "back", "floor_supply",
                                         "floor_back", "radiator_supply", "power", "outside",
                                         "pump_radiators", "pump_floor", "pump_circulation"};

// The list at the right of the small scheme.
constexpr int LISTED = 4;
constexpr Source LIST[LISTED] = {FLOOR_SUPPLY, RADIATORS, FLOOR_BACK, OUTSIDE};
constexpr const char *LIST_WORD[LISTED] = {"floor", "radiators", "back", "outside"};

// The rows of a block without the scheme, in the order somebody would ask for them.
constexpr int ROWS = 7;
constexpr Source ROW[ROWS] = {BOTTOM, POWER, SUPPLY, BACK, FLOOR_SUPPLY, RADIATORS, OUTSIDE};
constexpr const char *ROW_WORD[ROWS] = {"bottom", "power", "supply", "back", "floor", "radiators", "outside"};

struct Reading {
  bool chosen = false, valid = false, on = false;  // on: a pump that runs
  float value = NAN;
  char unit[12] = "";
  // For the colour: the scale is in degrees Celsius.
  float celsius() const { return !valid ? NAN : strchr(unit, 'F') ? (value - 32) / 1.8f : value; }
};

struct Fact {  // a quiet word over a value
  lv_obj_t *word{}, *value{};
  bool there = false;
};

class HeatTile : public tessera::Tile {
 public:
  explicit HeatTile(const tessera::Plugin *plugin) : plugin_(plugin) {}

  void create(const tessera::TileContext &c) override {
    w_ = c.width;
    h_ = c.height;
    parent_ = c.parent;
    shape_ = shape_of(w_, h_, c.full);
    flat_ = shape_ == Shape::CELL || shape_ == Shape::WIDE;
    // The compact look gives a low card less room at its top and foot than at its sides; the words keep the sides' margin.
    air_ = std::max(0, int(lv_obj_get_style_space_left(parent_, LV_PART_MAIN) - lv_obj_get_style_space_top(parent_, LV_PART_MAIN)));
    gap_ = ui::mm(h_ < ui::mm(26) ? 3 : 5);
    if (flat_) {
      tank_ = std::clamp(h_ * 42 / 100, ui::px(12), std::max(ui::px(12), w_ / 4));
      words_ = w_ - tank_ - ui::mm(2);
    } else {
      words_ = std::clamp(w_ * 28 / 100, ui::mm(30), ui::mm(60));
      scheme_ = w_ - words_ - gap_ >= ui::mm(70) && h_ >= ui::mm(34);
      if (!scheme_) {
        tank_ = std::clamp(h_ * 40 / 100, ui::mm(8), std::max(ui::mm(8), w_ * 30 / 100));
        words_ = w_ - tank_ - gap_;
      }
    }
    // As wide as the page, the scheme has room for the house: its two circuits, their pumps and the tap water.
    whole_ = scheme_ && w_ >= ui::mm(165) && h_ >= ui::mm(62);
    title_ = flat_ ? Font::BODY : Font::TITLE;
    quiet_ = Font::BODY;
    fact_ = h_ < (scheme_ ? ui::mm(45) : ui::mm(30)) ? Font::TITLE : Font::HEADLINE;
    block_ = ui::cap_height(quiet_) + ui::mm(1) + ui::px(3) + ui::cap_height(fact_);
    row_word_ = h_ >= ui::mm(48) ? Font::BODY_LARGE : Font::BODY;
    row_value_ = h_ >= ui::mm(48) ? Font::TITLE : Font::BODY;

    drawing_.make(parent_);
    drawing_.place(0, 0, w_, h_);
    name_ = ui::label(parent_, title_, flat_ ? theme::MUTED : theme::INK);
    ui::set_text(name_, c.name && *c.name ? c.name : text("name"));
    wait_ = flat_ ? ui::label(parent_, Font::BODY, theme::INK) : ui::text(parent_, Font::TITLE, theme::INK);
    ui::set_text(wait_, text("choose"));
    if (scheme_) {
      make(supply_, "supply");
      make(back_, "back");
      make(heat_, "heat");
      if (!whole_) {
        for (int i = 0; i < LISTED; ++i) {
          list_[i].word = ui::label(parent_, row_word_, theme::MUTED);
          ui::set_text(list_[i].word, text(LIST_WORD[i]));
          list_[i].value = ui::value(parent_, fact_);
        }
        return;
      }
      make(floor_, "floor");
      make(radiators_, "radiators");
      make(floor_back_, "back");
      make(second_, "outside");
      for (lv_obj_t *&label : runs_) label = ui::label(parent_, Font::BODY, theme::MUTED);
      warm_ = ui::label(parent_, Font::BODY, theme::MUTED);
      cold_ = ui::label(parent_, Font::BODY, theme::MUTED);
      round_ = ui::label(parent_, Font::BODY, theme::MUTED);
      ui::set_text(warm_, text("warm_water"));
      ui::set_text(cold_, text("cold_water"));
      ui::set_text(round_, text("circulation"));
      return;
    }
    hero_ = ui::value(parent_, Font::VALUE);
    if (!flat_) {
      top_ = ui::label(parent_, quiet_, theme::MUTED);
      ui::set_text(top_, text("top"));
    }
    if (shape_ == Shape::WIDE) make(foot_, "bottom");
    // Without the scheme the words' column is a list: every sensor somebody chose, as many as stand whole.
    for (int i = 0; !flat_ && i < ROWS; ++i) {
      row_[i].word = ui::label(parent_, row_word_, theme::MUTED);
      ui::set_text(row_[i].word, text(ROW_WORD[i]));
      row_[i].value = ui::value(parent_, row_value_);
    }
  }

  void on_state(JsonObjectConst data) override {
    JsonObjectConst all = data["entities"];
    for (int i = 0; i < SOURCES; ++i) {
      JsonObjectConst e = all[OPTION[i]];
      Reading &r = r_[i];
      r = Reading();
      r.chosen = !e.isNull();
      if (!r.chosen) continue;
      const char *state = e["state"] | "", *end = state;
      r.on = !strcmp(state, "on");
      const float v = strtof(state, const_cast<char **>(&end));
      r.valid = end != state && std::isfinite(v);
      r.value = r.valid ? v : NAN;
      snprintf(r.unit, sizeof(r.unit), "%s", e["attributes"]["unit_of_measurement"] | (i == POWER ? "kW" : "\u00b0C"));
    }
    drawing_.temperatures(r_[TOP].celsius(), r_[BOTTOM].celsius(), r_[SUPPLY].celsius(), r_[BACK].celsius(),
                          r_[TOP].celsius(), r_[FLOOR_BACK].celsius(), r_[RADIATORS].celsius(), r_[FLOOR_SUPPLY].celsius());
    drawing_.pump(Scheme::RADIATORS, r_[PUMP_RADIATORS].chosen, r_[PUMP_RADIATORS].on);
    drawing_.pump(Scheme::FLOOR, r_[PUMP_FLOOR].chosen, r_[PUMP_FLOOR].on);
    drawing_.pump(Scheme::CIRCULATION, r_[PUMP_CIRCULATION].chosen, r_[PUMP_CIRCULATION].on);
    if (flat_) flat();
    else if (scheme_) scheme();
    else beside();
  }
  void on_theme() override { drawing_.again(); }

 private:
  const char *text(const char *key) const { return plugin_->text(key); }
  void make(Fact &f, const char *word) {
    f.word = ui::label(parent_, quiet_, theme::MUTED);
    ui::set_text(f.word, text(word));
    f.value = ui::value(parent_, fact_);
  }

  // 41.25 as the screen's language writes it, with this many decimals.
  std::string number(float value, int decimals) const {
    char raw[24];
    snprintf(raw, sizeof(raw), "%.*f", decimals, double(value));
    std::string s = raw;
    if (const size_t dot = s.find('.'); dot != std::string::npos) s = s.substr(0, dot) + text("decimal") + s.substr(dot + 1);
    return s == "-0" ? "0" : s;
  }
  // What a reading says, and its unit: a temperature to a tenth where there is room, a power in kW from 1000 W on.
  std::string says(Source s, std::string *unit) const {
    const Reading &r = r_[s];
    *unit = r.unit;
    if (!r.valid) return "";
    if (s != POWER) return number(r.value, flat_ ? 0 : 1);
    if (!strcmp(r.unit, "W") && std::fabs(r.value) >= 1000) return *unit = "kW", number(r.value / 1000, 1);
    return number(r.value, strcmp(r.unit, "W") ? 1 : 0);
  }
  int wide(Source s, Font font) const {
    std::string unit;
    const std::string n = says(s, &unit);
    return n.empty() ? 0 : ui::value_width(n, unit, font);
  }
  void set(lv_obj_t *value, Source s) {
    std::string unit;
    const std::string n = says(s, &unit);
    ui::set_value(value, n, n.empty() ? "" : unit);
    ui::show(value, !n.empty());
  }
  void hide(Fact &f) {
    if (!f.word) return;
    f.there = false;
    ui::show(f.word, false);
    ui::show(f.value, false);
  }
  // A fact at x, y: the word, and the value under it. Not there while nobody chose its sensor.
  void put(Fact &f, Source s, int x, int y, int width) {
    if (!f.word) return;
    f.there = r_[s].chosen;
    ui::show(f.word, f.there);
    if (!f.there) return ui::show(f.value, false);
    set(f.value, s);
    ui::put(f.word, x, y, width);
    ui::put(f.value, x, y + block_ - ui::cap_height(fact_));
  }
  bool fits(Source s, int width) const { return r_[s].chosen && wide(s, fact_) <= width; }
  // The same, its right edge at `right`.
  void put_right(Fact &f, Source s, int right, int y) {
    if (!f.word) return;
    f.there = r_[s].chosen;
    ui::show(f.word, f.there);
    if (!f.there) return ui::show(f.value, false);
    set(f.value, s);
    ui::put(f.word, right - ui::text_width(lv_label_get_text(f.word), quiet_), y);
    ui::put(f.value, right - wide(s, fact_), y + block_ - ui::cap_height(fact_));
  }

  // The scheme. The tank stands cut open with its own two temperatures written in it; the source's supply and return
  // come in from the left with their temperatures and the heat beside them. On a tile of a block's width the house is
  // a list at the right. As wide as the page it is drawn: the two headers, a circuit for the radiators and one for the
  // floor with their pumps, and the tap water with its circulation.
  void scheme() {
    ui::put(name_, 0, 0, w_ / 3);
    ui::show(wait_, !r_[TOP].chosen);
    ui::put(wait_, 0, ui::cap_height(title_) + ui::mm(3), w_ / 4);
    const Font digits = h_ >= ui::mm(60) ? Font::VALUE : Font::HEADLINE, small = h_ >= ui::mm(60) ? Font::BODY_LARGE : Font::BODY;
    const int pad = ui::mm(h_ >= ui::mm(60) ? 5 : 3), cap = ui::cap_height(digits);
    std::string unit, unit_foot;
    const std::string top = says(TOP, &unit), foot = says(BOTTOM, &unit_foot);
    // A font without one of the number's characters would leave a hole in it.
    const Font face = ui::covers(top + foot, digits) ? digits : Font::HEADLINE;
    drawing_.written(top, foot, unit.empty() ? unit_foot : unit, face, small, pad);

    const int tank = whole_ ? std::clamp(h_ * 42 / 100, ui::mm(18), ui::mm(40)) : std::clamp(h_ * 52 / 100, ui::mm(18), std::max(ui::mm(18), w_ * 30 / 100));
    const int stub = ui::mm(whole_ ? 11 : 9), x = whole_ ? ui::mm(34) : w_ * 42 / 100 - tank / 2;
    const int thick = std::clamp(tank / 11, ui::px(5), ui::mm(3));
    const int supply = std::max(h_ * 30 / 100, pad + cap + ui::mm(6)), back = h_ - supply, middle = h_ / 2;
    const bool house = r_[FLOOR_SUPPLY].chosen || r_[FLOOR_BACK].chosen || r_[RADIATORS].chosen;
    drawing_.tank(x, 0, tank, h_);
    drawing_.pipes(x - stub, supply, back, thick);
    // The source, at the pipes' ends: each temperature beside its pipe, the heat between the two.
    const int left = x - stub - ui::mm(3);
    put_right(supply_, SUPPLY, left, supply - block_ / 2);
    put_right(back_, BACK, left, back - block_ / 2);
    if (back - supply >= 2 * block_ + ui::mm(4)) put_right(heat_, POWER, left, middle - block_ / 2);
    else hide(heat_);

    House at;
    const int right = x + tank;
    if (!whole_) {
      at.end = house ? right + stub : 0;
      drawing_.house(at);
      drawing_.water(0);
      // The house as a list: a word, and its value on the tile's right edge.
      const int from = right + stub + ui::mm(5), high = ui::cap_height(fact_);
      int chosen = 0;
      for (const Source s : LIST) chosen += r_[s].chosen;
      const int pitch = chosen > 1 ? std::min((back - supply) / (chosen - 1), ui::mm(14)) : 0;
      int y = middle - (chosen - 1) * pitch / 2 - high / 2;
      for (int i = 0; i < LISTED; ++i) {
        const bool there = r_[LIST[i]].chosen;
        ui::show(list_[i].word, there);
        if (!there) {
          ui::show(list_[i].value, false);
          continue;
        }
        const int across = wide(LIST[i], fact_);
        set(list_[i].value, LIST[i]);
        ui::put(list_[i].value, w_ - across, y);
        ui::put(list_[i].word, from, y + high - ui::cap_height(row_word_), w_ - across - ui::mm(2) - from);
        y += pitch;
      }
      return;
    }

    // The whole scheme. The tap water's pipes leave the tank above and below the headers; the circulation stands
    // between the tank and the first circuit.
    const int room = w_ - right;
    at.radiators = right + room * 40 / 100;
    at.floor = right + room * 72 / 100;
    at.end = at.floor + thick / 2;
    at.pump = ui::mm(3);
    at.pump_y = supply + ui::mm(9);
    at.load_y = middle + ui::mm(6);
    at.water = right + std::max(room * 13 / 100, ui::mm(14));
    at.water_end = at.water + ui::mm(14);
    at.warm_y = ui::mm(9);
    at.cold_y = h_ - ui::mm(9);
    if (at.warm_y > supply - ui::mm(6)) at.warm_y = supply / 2, at.cold_y = h_ - supply / 2;
    drawing_.house(at);
    drawing_.water(0);
    const int body = ui::cap_height(Font::BODY);
    ui::put(warm_, at.water_end + ui::mm(2), at.warm_y - body / 2);
    ui::put(cold_, at.water_end + ui::mm(2), at.cold_y - body / 2);
    const bool round = r_[PUMP_CIRCULATION].chosen;
    ui::show(round_, round);
    if (round) ui::put(round_, at.water + ui::mm(5), middle - body - ui::px(3));
    runs(runs_[Scheme::CIRCULATION], PUMP_CIRCULATION, at.water + ui::mm(5), middle + ui::px(3), "on", "off");
    // Each circuit's words stand at its right: what goes into it, whether its pump runs, and what comes back.
    const int beside = ui::mm(8), first = supply + ui::mm(4), under = first + block_ + ui::mm(2);
    put(radiators_, RADIATORS, at.radiators + beside, first, at.floor - at.radiators - beside - ui::mm(8));
    put(floor_, FLOOR_SUPPLY, at.floor + beside, first, w_ - at.floor - beside);
    runs(runs_[Scheme::RADIATORS], PUMP_RADIATORS, at.radiators + beside, under, "pump_on", "pump_off");
    runs(runs_[Scheme::FLOOR], PUMP_FLOOR, at.floor + beside, under, "pump_on", "pump_off");
    const int last = back - block_ - ui::mm(4);
    if (last >= under + body + ui::mm(2)) put(floor_back_, FLOOR_BACK, at.floor + beside, last, w_ - at.floor - beside);
    else hide(floor_back_);
    put_right(second_, OUTSIDE, w_, 0);
  }
  // Whether a pump runs, in words: green while it does.
  void runs(lv_obj_t *label, Source pump, int x, int y, const char *on, const char *off) {
    const Reading &r = r_[pump];
    ui::show(label, r.chosen);
    if (!r.chosen) return;
    ui::set_text(label, text(r.on ? on : off));
    if (r.on) ui::set_color(label, Hue::GREEN);
    else ui::set_color(label, theme::MUTED);
    ui::put(label, x, y);
  }

  // The hero: the top of the tank in the largest digits of this room, or what to do while there is no sensor.
  // Returns how high it stands.
  int hero(int room, int high) {
    std::string unit;
    const std::string n = says(TOP, &unit);
    ui::show(hero_, !n.empty());
    ui::show(wait_, !r_[TOP].chosen);
    if (n.empty()) return 0;
    if (flat_) unit = "\u00b0";
    const Font face = ui::fit(n, room, high, unit);
    ui::set_value_font(hero_, face);
    ui::set_value(hero_, n, unit);
    return ui::cap_height(face);
  }

  // One row: the name over the temperature at the left, the tank at the right as high as the tile.
  void flat() {
    const bool wide = shape_ == Shape::WIDE;
    drawing_.tank(w_ - tank_, air_, tank_, h_ - 2 * air_);
    const int room = wide ? w_ * 40 / 100 : words_, cap = ui::cap_height(Font::BODY);
    ui::put(name_, 0, air_, room);
    const int top = air_ + cap + (roomy(h_) ? ui::mm(1) + ui::px(4) : ui::px(3)), foot = h_ - air_;
    const int high = hero(room, foot - top);
    ui::put(hero_, 0, foot - high);
    ui::put(wait_, 0, foot - cap, room);
    if (!wide) return;
    // The second question between the two, on the same lines: how warm its foot is.
    const int x = w_ * 44 / 100, to = words_ - x;
    foot_.there = r_[BOTTOM].chosen && r_[TOP].chosen;
    ui::show(foot_.word, foot_.there);
    ui::show(foot_.value, false);
    if (!foot_.there) return;
    ui::put(foot_.word, x, air_, to);
    std::string unit;
    const std::string n = says(BOTTOM, &unit);
    if (n.empty()) return;
    const Font face = ui::fit(n, to, std::max(high, cap) * 7 / 10 + 1, "\u00b0");  // quieter than the top
    ui::set_value_font(foot_.value, face);
    ui::set_value(foot_.value, n, "\u00b0");
    ui::show(foot_.value, true);
    ui::put(foot_.value, x, foot - ui::cap_height(face));
  }

  // A block, a standing tile and a page: the words at the left from the top to the foot, the drawing at the right.
  void beside() {
    const int head = ui::put(name_, 0, 0, words_);
    // From the foot up: the facts, then what the number is, then the number in all that is left.
    const int label = ui::cap_height(quiet_) + ui::mm(2);
    bool facts = h_ - head - ui::mm(3) - block_ - ui::mm(4) - label >= ui::cap_height(Font::TITLE);
    const bool named = facts || h_ - head - ui::mm(3) - label >= ui::cap_height(Font::TITLE);
    facts = facts && scheme_ && r_[TOP].chosen;
    const int foot = facts ? h_ - block_ - ui::mm(4) : h_, top = head + ui::mm(3);
    // Beside the scheme the number has the column to itself; over a list it takes two fifths of it.
    const int most = foot - top - (named ? label : 0);
    const int high = hero(words_, scheme_ ? most : std::clamp((h_ - top) * 2 / 5, ui::cap_height(Font::TITLE), std::max(ui::cap_height(Font::TITLE), most)));
    ui::put(hero_, 0, top);
    ui::put(wait_, 0, top, words_);
    ui::show(top_, named && high > 0);
    if (named && high > 0) ui::put(top_, 0, top + high + ui::mm(2), words_);
    if (!facts) {
      hide(foot_);
      hide(second_);
    } else {
      const Source other = scheme_ ? OUTSIDE : POWER;
      const int half = words_ / 2 - ui::mm(2);
      const bool two = fits(other, half) && wide(BOTTOM, fact_) <= half &&
                       ui::text_width(lv_label_get_text(second_.word), quiet_) <= half &&
                       ui::text_width(lv_label_get_text(foot_.word), quiet_) <= half;
      put(foot_, BOTTOM, 0, h_ - block_, two ? half : words_);
      if (two) put(second_, other, foot_.there ? words_ / 2 : 0, h_ - block_, half);
      else hide(second_);
    }
    drawing_.tank(w_ - tank_, 0, tank_, h_);
    rows(top + high + (named && high > 0 ? label : 0) + ui::mm(4));
  }

  // The list under the number: a word at the left, its value on the column's right edge. The last row stands on the
  // foot, and the rows that are there share the height up to 12 mm each.
  void rows(int from) {
    const int cap = ui::cap_height(row_value_), least = std::max(ui::mm(7), cap + ui::mm(2)), room = h_ - from - cap;
    int chosen = 0;
    for (const Source s : ROW) chosen += r_[s].chosen;
    const int n = r_[TOP].chosen && room >= 0 ? std::min(room / least + 1, chosen) : 0;
    const int pitch = n > 1 ? std::min(room / (n - 1), ui::mm(12)) : 0;
    for (int i = 0, shown = 0; i < ROWS; ++i) {
      const bool there = r_[ROW[i]].chosen && shown < n;
      ui::show(row_[i].word, there);
      if (!there) {
        ui::show(row_[i].value, false);
        continue;
      }
      const int y = h_ - cap - (n - 1 - shown++) * pitch, across = wide(ROW[i], row_value_);
      set(row_[i].value, ROW[i]);
      ui::put(row_[i].value, words_ - across, y);
      ui::put(row_[i].word, 0, y + cap - ui::cap_height(row_word_), words_ - across - ui::mm(2));
    }
  }

  const tessera::Plugin *plugin_;
  lv_obj_t *parent_{}, *name_{}, *hero_{}, *wait_{}, *top_{}, *warm_{}, *cold_{}, *round_{}, *runs_[Scheme::PUMPS] = {};
  Fact foot_, second_, heat_, supply_, back_, floor_back_, floor_, radiators_, row_[ROWS], list_[LISTED];
  Reading r_[SOURCES];
  int w_ = 0, h_ = 0, air_ = 0, gap_ = 0, words_ = 0, tank_ = 0, block_ = 0;  // block_: how high a fact is
  bool flat_ = false, scheme_ = false, whole_ = false;
  Shape shape_ = Shape::CELL;
  Font title_ = Font::TITLE, quiet_ = Font::BODY, fact_ = Font::TITLE, row_word_ = Font::BODY, row_value_ = Font::BODY;
  Scheme drawing_;
};

}  // namespace

void HeatingFlow::setup() {
  add_tile("scheme", [this]() { return new HeatTile(this); });
}

}  // namespace esphome::heating_flow
