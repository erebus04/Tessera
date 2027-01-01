// Is the buffer tank warm, and is heat coming in? The tank itself, coloured by its sensors from top to foot, with the
// temperature at its top as large as it goes; on a large tile the pipes that feed it and leave it, each in the colour of
// its own sensor, with what flows in them beside it.
//
// From data to drawing: every sensor is an entity a person chooses in the tile's options. Its state is a number, and a
// temperature becomes a colour on one scale (scheme.h). Nothing moves: the tile is painted again when a sensor changes.
//
// Each size is its own design: a cell has the name, the top temperature and the tank; a block adds the tank's foot and
// the heat coming in; a wide block or a page draws the whole scheme, the tank cut open with its two coils.
#include "heating_flow.h"
#include "scheme.h"

namespace esphome::heating_flow {
namespace {

enum Source : uint8_t { TOP, BOTTOM, SUPPLY, BACK, FLOOR_SUPPLY, FLOOR_BACK, RADIATORS, POWER, OUTSIDE, SOURCES };
constexpr const char *OPTION[SOURCES] = {"store_top", "store_bottom", "supply", "back", "floor_supply",
                                         "floor_back", "radiator_supply", "power", "outside"};

// The rows of a block without the scheme, in the order somebody would ask for them.
constexpr int ROWS = 7;
constexpr Source ROW[ROWS] = {BOTTOM, POWER, SUPPLY, BACK, FLOOR_SUPPLY, RADIATORS, OUTSIDE};
constexpr const char *ROW_WORD[ROWS] = {"bottom", "power", "supply", "back", "floor", "radiators", "outside"};

struct Reading {
  bool chosen = false, valid = false;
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
    const bool vast = scheme_ && w_ >= ui::mm(150) && h_ >= ui::mm(70);
    title_ = flat_ ? Font::BODY : vast ? Font::HEADLINE : Font::TITLE;
    quiet_ = vast ? Font::BODY_LARGE : Font::BODY;
    fact_ = vast ? Font::VALUE : h_ < (scheme_ ? ui::mm(45) : ui::mm(30)) ? Font::TITLE : Font::HEADLINE;
    block_ = ui::cap_height(quiet_) + ui::mm(1) + ui::px(3) + ui::cap_height(fact_);
    row_word_ = h_ >= ui::mm(48) ? Font::BODY_LARGE : Font::BODY;
    row_value_ = h_ >= ui::mm(48) ? Font::TITLE : Font::BODY;

    drawing_.make(parent_);
    drawing_.place(0, 0, w_, h_);
    name_ = ui::label(parent_, title_, flat_ ? theme::MUTED : theme::INK);
    ui::set_text(name_, c.name && *c.name ? c.name : text("name"));
    hero_ = ui::value(parent_, Font::VALUE);
    wait_ = flat_ ? ui::label(parent_, Font::BODY, theme::INK) : ui::text(parent_, Font::TITLE, theme::INK);
    ui::set_text(wait_, text("choose"));
    if (!flat_) {
      top_ = ui::label(parent_, quiet_, theme::MUTED);
      ui::set_text(top_, text("top"));
    }
    if (scheme_ || shape_ == Shape::WIDE) make(foot_, "bottom");
    if (scheme_) make(second_, "outside");
    // Without the scheme the words' column is a list: every sensor somebody chose, as many as stand whole.
    for (int i = 0; !flat_ && !scheme_ && i < ROWS; ++i) {
      row_[i].word = ui::label(parent_, row_word_, theme::MUTED);
      ui::set_text(row_[i].word, text(ROW_WORD[i]));
      row_[i].value = ui::value(parent_, row_value_);
    }
    if (scheme_) {
      make(heat_, "heat");
      make(floor_, "floor");
      make(radiators_, "radiators");
      make(supply_, "supply");
      make(back_, "back");
      make(floor_back_, "back");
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
      const float v = strtof(state, const_cast<char **>(&end));
      r.valid = end != state && std::isfinite(v);
      r.value = r.valid ? v : NAN;
      snprintf(r.unit, sizeof(r.unit), "%s", e["attributes"]["unit_of_measurement"] | (i == POWER ? "kW" : "\u00b0C"));
    }
    drawing_.temperatures(r_[TOP].celsius(), r_[BOTTOM].celsius(), r_[SUPPLY].celsius(), r_[BACK].celsius(),
                          r_[TOP].celsius(), r_[FLOOR_BACK].celsius());
    if (flat_) flat();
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
    if (!scheme_) {
      drawing_.tank(w_ - tank_, 0, tank_, h_);
      return rows(top + high + (named && high > 0 ? label : 0) + ui::mm(4));
    }

    // The scheme: the source at the left, the tank cut open, the house at the right. The supply runs above, the return
    // below, and each pipe carries its word and its temperature on its outer side. Without a sensor of the house the
    // tank stands at the right, and the tap water's two pipes leave it there.
    const bool house = r_[FLOOR_SUPPLY].chosen || r_[FLOOR_BACK].chosen || r_[RADIATORS].chosen;
    const int from = words_ + gap_, room = w_ - from, stub = house ? 0 : ui::mm(5);
    const int tank = std::clamp(h_ * 44 / 100, ui::mm(14), std::max(ui::mm(14), room * 40 / 100));
    const int x = house ? from + (room - tank) / 2 : w_ - tank - stub - ui::mm(1);
    const int thick = std::clamp(tank / 11, ui::px(5), ui::mm(3)), off = thick / 2 + ui::mm(2);
    const int supply = std::max(h_ * 24 / 100, block_ + off), back = h_ - supply;
    const int left = x - from - ui::mm(3);
    drawing_.tank(x, 0, tank, h_);
    drawing_.pipes(from, house ? w_ : 0, supply, back, thick);
    drawing_.water(stub);
    put(supply_, SUPPLY, from, supply - off - block_, left);
    put(back_, BACK, from, back + off, left);
    const int between = back - supply - 2 * off, middle = (supply + back) / 2;
    if (between >= block_) put(heat_, POWER, from, middle - block_ / 2, left);
    else hide(heat_);
    // The house: the floor heating and the radiators between its pipes, one under the other or side by side.
    const int right = x + tank + ui::mm(4), rest = w_ - right;
    put(floor_back_, FLOOR_BACK, right, back + off, rest);
    const bool both = r_[FLOOR_SUPPLY].chosen && r_[RADIATORS].chosen;
    if (between < block_) {
      hide(floor_);
      hide(radiators_);
    } else if (!both) {
      put(floor_, FLOOR_SUPPLY, right, middle - block_ / 2, rest);
      put(radiators_, RADIATORS, right, middle - block_ / 2, rest);
    } else if (between >= 2 * block_ + ui::mm(3)) {
      const int y = middle - (2 * block_ + ui::mm(3)) / 2;
      put(floor_, FLOOR_SUPPLY, right, y, rest);
      put(radiators_, RADIATORS, right, y + block_ + ui::mm(3), rest);
    } else {
      const int half = rest / 2 - ui::mm(2);
      const bool two = wide(FLOOR_SUPPLY, fact_) <= half && wide(RADIATORS, fact_) <= half &&
                       ui::text_width(lv_label_get_text(floor_.word), quiet_) <= half &&
                       ui::text_width(lv_label_get_text(radiators_.word), quiet_) <= half;
      put(floor_, FLOOR_SUPPLY, right, middle - block_ / 2, two ? half : rest);
      if (two) put(radiators_, RADIATORS, right + rest / 2, middle - block_ / 2, half);
      else hide(radiators_);
    }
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
  lv_obj_t *parent_{}, *name_{}, *hero_{}, *wait_{}, *top_{};
  Fact foot_, second_, heat_, supply_, back_, floor_back_, floor_, radiators_, row_[ROWS];
  Reading r_[SOURCES];
  int w_ = 0, h_ = 0, air_ = 0, gap_ = 0, words_ = 0, tank_ = 0, block_ = 0;  // block_: how high a fact is
  bool flat_ = false, scheme_ = false;
  Shape shape_ = Shape::CELL;
  Font title_ = Font::TITLE, quiet_ = Font::BODY, fact_ = Font::TITLE, row_word_ = Font::BODY, row_value_ = Font::BODY;
  Scheme drawing_;
};

}  // namespace

void HeatingFlow::setup() {
  add_tile("scheme", [this]() { return new HeatTile(this); });
}

}  // namespace esphome::heating_flow
