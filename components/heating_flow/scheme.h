#pragma once
// The drawing of the heating: the buffer tank, warm at its top and cooler at its foot, and the pipes that feed it and
// leave it. One object paints all of it; every colour is a temperature.
//
// From data to drawing: a temperature becomes a colour on one scale, cold (blue) over lukewarm (yellow) and warm
// (orange) to hot (red). The tank runs from the colour of its top sensor to the colour of its bottom one, so a tank
// that is loaded to the foot is one colour and one that is nearly empty shows how little of it is still warm.
//
// On a tile with the whole scheme the tank's two temperatures stand in the tank itself, and on a tile as wide as the
// page the house is drawn too: the supply and return headers, a circuit for the radiators and one for the floor
// heating, each with its pump, and the tap water with the pump that circulates it. A pump that runs is green.
#include "pen.h"

namespace esphome::heating_flow {

// Where a temperature stands on the scale, as a colour. NAN is a sensor that says nothing: the track's grey.
inline lv_color_t warmth(float celsius) {
  struct Stop { float at; Hue hue; };
  static constexpr Stop STOPS[] = {{20, Hue::BLUE}, {40, Hue::YELLOW}, {55, Hue::ORANGE}, {70, Hue::RED}};
  if (!std::isfinite(celsius)) return ui::color(theme::TRACK);
  if (celsius <= STOPS[0].at) return ui::pigment(STOPS[0].hue);
  for (int i = 1; i < 4; ++i)
    if (celsius <= STOPS[i].at) {
      const float share = (celsius - STOPS[i - 1].at) / (STOPS[i].at - STOPS[i - 1].at);
      return lv_color_mix(ui::pigment(STOPS[i].hue), ui::pigment(STOPS[i - 1].hue), uint8_t(share * 255));
    }
  return ui::pigment(STOPS[3].hue);
}

// What the whole scheme adds at the tank's right, in the drawing's own pixels. 0 leaves a part out.
struct House {
  int end = 0;                       // where the two headers end (or the two short pipes of the small scheme)
  int radiators = 0, floor = 0;      // the x of each circuit
  int pump_y = 0, load_y = 0, pump = 0;  // the pumps' row, the row of the radiator and the floor, a pump's radius
  int water = 0, water_end = 0, warm_y = 0, cold_y = 0;  // the circulation's x, where the tap water's pipes end, their rows
};

class Scheme : public Drawing {
 public:
  enum Pump : uint8_t { RADIATORS, FLOOR, CIRCULATION, PUMPS };

  // The tank, in the drawing's own pixels.
  void tank(int x, int y, int w, int h) {
    tx_ = x, ty_ = y, tw_ = w, th_ = h;
    again();
  }
  // The pipes: the upper pair is the supply, the lower the return. `from` to the tank; `thick` 0 for none.
  void pipes(int from, int supply_y, int return_y, int thick) {
    from_ = from, sy_ = supply_y, ry_ = return_y, thick_ = thick;
    again();
  }
  void house(const House &house) {
    house_ = house;
    again();
  }
  // The tap water's two pipes out of the tank's right side, this long: cold in at the foot, warm out at the top. 0 for none.
  void water(int stub) {
    stub_ = stub;
    again();
  }
  // The tank's two temperatures, written in its head and its foot; an empty number for none. `pad` is their distance
  // from the tank's ends.
  void written(const std::string &top, const std::string &foot, const std::string &unit, Font font, Font small, int pad) {
    top_ = top, foot_ = foot, unit_ = unit, font_ = font, small_ = small, pad_ = pad;
    again();
  }
  // Degrees Celsius, NAN for a sensor that is not there: the tank's top and foot, the pipes of the source at the left
  // (to the tank, back from it), the headers of the house (from the tank, back to it), and what goes to the radiators
  // and to the floor.
  void temperatures(float top, float foot, float in, float in_back, float out, float out_back, float radiators, float floor) {
    const float next[8] = {top, foot, in, in_back, out, out_back, radiators, floor};
    bool same = true;
    for (int i = 0; i < 8; ++i) same = same && (t_[i] == next[i] || (std::isnan(t_[i]) && std::isnan(next[i])));
    if (same) return;
    for (int i = 0; i < 8; ++i) t_[i] = next[i];
    again();
  }
  // A pump: whether somebody chose its entity, and whether it runs.
  void pump(Pump which, bool there, bool runs) {
    if (there_[which] == there && runs_[which] == runs) return;
    there_[which] = there, runs_[which] = runs;
    again();
  }

 protected:
  // The tank is drawn cut open. Its jacket is a grey rim; the water in it runs from the colour of the top sensor to the
  // colour of the foot. In it, as in the real one: the heating's coil along the wall, seen as the cut pipe at each turn
  // with the turn behind it, and in the middle the corrugated coil the tap water runs up through, cold at its foot and
  // warm where it leaves.
  void paint(const Pen &pen) override {
    if (tw_ < 4 || th_ < 8) return;
    const int shell = tw_ < ui::px(16) ? 0 : std::clamp(tw_ * 5 / 100, ui::px(2), ui::mm(2));
    const int right = tx_ + tw_, middle = (sy_ + ry_) / 2;
    if (thick_ > 0) {
      const int left = tx_ - from_ + shell + thick_;  // under the tank's edge, so no seam shows
      pen.rect(from_, sy_ - thick_ / 2, left, thick_, LV_RADIUS_CIRCLE, warmth(t_[2]));
      pen.rect(from_, ry_ - thick_ / 2, left, thick_, LV_RADIUS_CIRCLE, warmth(t_[3]));
      if (house_.end > right) {
        const int at = right - shell - thick_, length = house_.end - at;
        pen.rect(at, sy_ - thick_ / 2, length, thick_, LV_RADIUS_CIRCLE, warmth(t_[4]));
        pen.rect(at, ry_ - thick_ / 2, length, thick_, LV_RADIUS_CIRCLE, warmth(t_[5]));
      }
      // A circuit: down from the supply header through its pump and what it heats, into the return header.
      if (house_.radiators > 0) circuit(pen, house_.radiators, t_[6], NAN, RADIATORS);
      if (house_.floor > 0) circuit(pen, house_.floor, t_[7], t_[5], FLOOR);
    }
    if (shell) pen.rect(tx_, ty_, tw_, th_, tw_ * 40 / 100, lv_color_mix(ui::color(theme::INK), ui::color(theme::TRACK), 100));
    // The water: one of its sensors alone colours all of it.
    const int ix = tx_ + shell, iy = ty_ + shell, iw = tw_ - 2 * shell, ih = th_ - 2 * shell;
    const float top = std::isfinite(t_[0]) ? t_[0] : t_[1], foot = std::isfinite(t_[1]) ? t_[1] : t_[0];
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = std::min(iw * 40 / 100, ih / 2);
    d.bg_color = warmth(top);
    d.bg_opa = LV_OPA_COVER;
    d.bg_grad.dir = LV_GRAD_DIR_VER;
    d.bg_grad.stops_count = 2;
    d.bg_grad.stops[0] = {warmth(top), LV_OPA_COVER, 38};
    d.bg_grad.stops[1] = {warmth(foot), LV_OPA_COVER, 217};
    lv_area_t a;
    a.x1 = pen.ox + ix, a.y1 = pen.oy + iy, a.x2 = a.x1 + iw - 1, a.y2 = a.y1 + ih - 1;
    lv_draw_rect(pen.layer, &d, &a);
    const lv_color_t ink = ui::color(theme::INK);
    const bool written = !top_.empty() || !foot_.empty();
    if (iw >= ui::px(30) && ih >= 2 * iw - (written ? iw / 2 : 0)) {  // else too small for what is in it
      const float pipe = std::clamp(iw * 0.05f, float(ui::px(5)) / 2, float(ui::mm(3)) / 2), cx = ix + iw / 2.0f;
      // The heating's coil, between its two pipes.
      const float y0 = thick_ > 0 ? sy_ : iy + ih * 0.20f, y1 = thick_ > 0 ? ry_ : iy + ih * 0.80f;
      const int turns = std::clamp(int((y1 - y0) / (pipe * 3.4f)), 3, 12);
      const float pitch = (y1 - y0) / turns, xl = ix + pipe * 2.1f, xr = ix + iw - pipe * 2.1f;
      const int thin = std::max(ui::px(2), int(pipe * 0.45f)), cut = std::max(3, int(lroundf(pipe * 2)));
      for (int i = 0; i < turns; ++i) {
        const float y = y0 + i * pitch;
        stroke(pen, xl, y, xr, y + pitch / 2, thin, ink, LV_OPA_30);
        stroke(pen, xr, y + pitch / 2, xl, y + pitch, thin, ink, LV_OPA_30);
      }
      for (int i = 0; i <= turns; ++i) {
        pen.disc(xl, y0 + i * pitch, cut, ink, LV_OPA_90);
        if (i < turns) pen.disc(xr, y0 + (i + 0.5f) * pitch, cut, ink, LV_OPA_90);
      }
      // The tap water's corrugated coil, wound tight in the middle from the foot up. Where the temperatures are
      // written it leaves the tank's head and foot to them.
      const float across = iw * 0.15f;
      const float z0 = written ? y0 - pitch * 0.2f : iy + ih * 0.10f, z1 = written ? y1 + pitch * 0.2f : iy + ih * 0.90f;
      const int folds = std::clamp(int((z1 - z0) / (pipe * 1.9f)), 6, 40) | 1;  // odd: it ends at the right, where it leaves
      const float step = (z1 - z0) / folds;
      const int width = std::max(ui::px(3), int(lroundf(pipe * 1.15f)));
      const lv_color_t cold = lv_color_mix(ink, ui::pigment(Hue::BLUE), 115);
      if (stub_ > 0 && !written) {  // in the tank the coil's own pipe, outside it the water's colour
        const float wall = ix + iw, end = right + stub_;
        stroke(pen, cx - across, z1, wall, z1, width, cold, LV_OPA_COVER);
        stroke(pen, cx + across, z0, wall, z0, width, ink, LV_OPA_COVER);
        stroke(pen, wall, z1, end, z1, width, ui::pigment(Hue::BLUE), LV_OPA_COVER);
        stroke(pen, wall, z0, end, z0, width, warmth(top), LV_OPA_COVER);
      }
      for (int i = 0; i < folds; ++i) {
        const float from = i % 2 ? cx + across : cx - across, to = i % 2 ? cx - across : cx + across;
        const int share = std::min(255, i * 408 / (folds - 1));  // white from five eighths of the way up
        stroke(pen, from, z1 - i * step, to, z1 - (i + 1) * step, width, lv_color_mix(ink, cold, uint8_t(share)), LV_OPA_COVER);
      }
    }
    // The tap water of the whole scheme: warm out of the tank's head, cold into its foot, and between the two the
    // pipe the circulation pump draws the warm water back through.
    if (house_.water_end > right) {
      const int width = std::max(ui::px(3), thick_ / 3), dot = std::max(ui::px(8), thick_);
      const lv_color_t warm = warmth(top), blue = ui::pigment(Hue::BLUE);
      stroke(pen, right - shell, house_.warm_y, house_.water_end, house_.warm_y, width, warm, LV_OPA_COVER);
      stroke(pen, right - shell, house_.cold_y, house_.water_end, house_.cold_y, width, blue, LV_OPA_COVER);
      if (house_.water > 0 && there_[CIRCULATION]) {
        const int gap = house_.pump + ui::px(3);
        stroke(pen, house_.water, house_.warm_y, house_.water, middle - gap, width, warm, LV_OPA_50);
        stroke(pen, house_.water, middle + gap, house_.water, house_.cold_y, width, warm, LV_OPA_50);
        pen.disc(house_.water, house_.warm_y, dot, warm);
        pen.disc(house_.water, house_.cold_y, dot, blue);
        wheel(pen, house_.water, middle, runs_[CIRCULATION]);
      }
    }
    // The tank's own temperatures, dark on its water: in its head and in its foot.
    if (written) {
      const int cap = ui::cap_height(font_);
      write(pen, top_, ix, iw, iy + pad_);
      write(pen, foot_, ix, iw, iy + ih - pad_ - cap);
    }
  }

 private:
  static void stroke(const Pen &pen, float x1, float y1, float x2, float y2, int width, lv_color_t c, lv_opa_t opa) {
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1.x = pen.ox + x1, d.p1.y = pen.oy + y1, d.p2.x = pen.ox + x2, d.p2.y = pen.oy + y2;
    d.color = c;
    d.opa = opa;
    d.width = width;
    d.round_start = d.round_end = 1;
    lv_draw_line(pen.layer, &d);
  }
  // A pump: a ring with an arrow the way the water goes, down. Green while it runs, grey while it stands.
  void wheel(const Pen &pen, int cx, int cy, bool runs) const {
    const lv_color_t c = runs ? ui::pigment(Hue::GREEN) : ui::color(theme::MUTED);
    const int r = house_.pump, line = std::max(ui::px(2), r / 5);
    pen.arc(cx, cy, r, line, 0, 359.5f, c);
    const float s = r * 0.42f;
    stroke(pen, cx - s, cy - s * 0.6f, cx, cy + s * 0.7f, line, c, LV_OPA_COVER);
    stroke(pen, cx + s, cy - s * 0.6f, cx, cy + s * 0.7f, line, c, LV_OPA_COVER);
  }
  // One circuit at x: the pipe in the colour of what goes into it down to what it heats, and in the colour of what
  // comes back from there on. The pipe stops for the pump and for the radiator or the floor.
  void circuit(const Pen &pen, int x, float supply, float back, Pump which) const {
    const lv_color_t in = warmth(supply), out = warmth(back);
    const int half = thick_ / 2, gap = house_.pump + ui::px(3);
    const int high = ui::mm(8), wide = ui::mm(which == FLOOR ? 12 : 11), top = house_.load_y - high / 2, foot = top + high;
    const bool wheel_there = there_[which];
    if (wheel_there) {
      pen.rect(x - half, sy_, thick_, house_.pump_y - gap - sy_, 0, in);
      pen.rect(x - half, house_.pump_y + gap, thick_, top - house_.pump_y - gap, 0, in);
      wheel(pen, x, house_.pump_y, runs_[which]);
    } else {
      pen.rect(x - half, sy_, thick_, top - sy_, 0, in);
    }
    pen.rect(x - half, foot, thick_, ry_ - foot, 0, out);
    // What it heats, in the colour of what goes into it: a radiator's ribs, or the floor's loop of pipe.
    pen.rect(x - wide / 2, top, wide, high, ui::mm(1), in, LV_OPA_30);
    const int pad = ui::mm(1) + ui::px(2), line = std::max(ui::px(3), ui::mm(1) / 2 + 1);
    if (which == RADIATORS) {
      const int ribs = 5, room = wide - 2 * pad, rib = std::max(ui::px(3), room / (2 * ribs - 1));
      for (int i = 0; i < ribs; ++i)
        pen.rect(x - wide / 2 + pad + i * (room - rib) / (ribs - 1), top + pad, rib, high - 2 * pad, rib / 2, in);
    } else {
      const int runs = 5, room = wide - 2 * pad - line;
      for (int i = 0; i < runs; ++i) {
        const float at = x - wide / 2.0f + pad + line / 2.0f + i * room / float(runs - 1);
        stroke(pen, at, top + pad, at, foot - pad, line, in, LV_OPA_COVER);
        if (i + 1 < runs) {
          const float y = i % 2 ? top + pad : foot - pad;
          stroke(pen, at, y, at + room / float(runs - 1), y, line, in, LV_OPA_COVER);
        }
      }
    }
  }
  // A number with its unit, centred in the tank, its capitals' top at y.
  void write(const Pen &pen, const std::string &number, int x, int width, int y) const {
    if (number.empty()) return;
    const lv_color_t dark = lv_color_mix(lv_color_black(), ui::pigment(Hue::ORANGE), 215);
    const std::string unit = " " + unit_;
    const int wn = ui::text_width(number, font_), wu = ui::text_width(unit, small_);
    const int at = x + (width - wn - wu) / 2;
    word(pen, number, font_, at, y, wn, dark);
    word(pen, unit, small_, at + wn, y + ui::cap_height(font_) - ui::cap_height(small_), wu, dark);
  }
  static void word(const Pen &pen, const std::string &text, Font font, int x, int y, int width, lv_color_t c) {
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = ui::font(font);
    d.color = c;
    d.text = text.c_str();
    d.text_local = 1;  // the drawing is done later: it keeps its own copy of the words
    lv_area_t a;
    a.x1 = pen.ox + x, a.y1 = pen.oy + y - ui::cap_top(font);
    a.x2 = a.x1 + width + ui::px(4), a.y2 = a.y1 + lv_font_get_line_height(d.font);
    lv_draw_label(pen.layer, &d, &a);
  }

  int tx_ = 0, ty_ = 0, tw_ = 0, th_ = 0, from_ = 0, sy_ = 0, ry_ = 0, thick_ = 0, stub_ = 0, pad_ = 0;
  House house_;
  float t_[8] = {NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN};
  bool there_[PUMPS] = {}, runs_[PUMPS] = {};
  std::string top_, foot_, unit_;
  Font font_ = Font::HEADLINE, small_ = Font::BODY;
};

}  // namespace esphome::heating_flow
