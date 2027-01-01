#pragma once
// The drawing of the heating: the buffer tank, warm at its top and cooler at its foot, and the pipes that feed it and
// leave it. One object paints all of it; every colour is a temperature.
//
// From data to drawing: a temperature becomes a colour on one scale, cold (blue) over lukewarm (yellow) and warm
// (orange) to hot (red). The tank runs from the colour of its top sensor to the colour of its bottom one, so a tank
// that is loaded to the foot is one colour and one that is nearly empty shows how little of it is still warm.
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

class Scheme : public Drawing {
 public:
  // The tank, in the drawing's own pixels.
  void tank(int x, int y, int w, int h) {
    tx_ = x, ty_ = y, tw_ = w, th_ = h;
    again();
  }
  // The pipes: the upper pair is the supply, the lower the return. `from` to the tank, and the tank to `to`; `thick` 0 for none.
  void pipes(int from, int to, int supply_y, int return_y, int thick) {
    from_ = from, to_ = to, sy_ = supply_y, ry_ = return_y, thick_ = thick;
    again();
  }
  // Degrees Celsius, NAN for a sensor that is not there: the tank's top and foot, the pipes of the source at the left
  // (to the tank, back from it) and of the house at the right (from the tank, back to it).
  void temperatures(float top, float foot, float in, float in_back, float out, float out_back) {
    const float next[6] = {top, foot, in, in_back, out, out_back};
    bool same = true;
    for (int i = 0; i < 6; ++i) same = same && (t_[i] == next[i] || (std::isnan(t_[i]) && std::isnan(next[i])));
    if (same) return;
    for (int i = 0; i < 6; ++i) t_[i] = next[i];
    again();
  }

 protected:
  void paint(const Pen &pen) override {
    if (tw_ < 4 || th_ < 8) return;
    if (thick_ > 0) {
      const int left = tx_ - from_ + thick_, right = to_ - tx_ - tw_ + thick_;  // under the tank's edge, so no seam shows
      pen.rect(from_, sy_ - thick_ / 2, left, thick_, LV_RADIUS_CIRCLE, warmth(t_[2]));
      pen.rect(from_, ry_ - thick_ / 2, left, thick_, LV_RADIUS_CIRCLE, warmth(t_[3]));
      pen.rect(tx_ + tw_ - thick_, sy_ - thick_ / 2, right, thick_, LV_RADIUS_CIRCLE, warmth(t_[4]));
      pen.rect(tx_ + tw_ - thick_, ry_ - thick_ / 2, right, thick_, LV_RADIUS_CIRCLE, warmth(t_[5]));
    }
    // The tank: one of its sensors alone colours all of it.
    const float top = std::isfinite(t_[0]) ? t_[0] : t_[1], foot = std::isfinite(t_[1]) ? t_[1] : t_[0];
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = std::min(tw_ * 32 / 100, th_ / 2);
    d.bg_color = warmth(top);
    d.bg_opa = LV_OPA_COVER;
    d.bg_grad.dir = LV_GRAD_DIR_VER;
    d.bg_grad.stops_count = 2;
    d.bg_grad.stops[0] = {warmth(top), LV_OPA_COVER, 38};
    d.bg_grad.stops[1] = {warmth(foot), LV_OPA_COVER, 217};
    lv_area_t a;
    a.x1 = pen.ox + tx_, a.y1 = pen.oy + ty_, a.x2 = a.x1 + tw_ - 1, a.y2 = a.y1 + th_ - 1;
    lv_draw_rect(pen.layer, &d, &a);
  }

 private:
  int tx_ = 0, ty_ = 0, tw_ = 0, th_ = 0, from_ = 0, to_ = 0, sy_ = 0, ry_ = 0, thick_ = 0;
  float t_[6] = {NAN, NAN, NAN, NAN, NAN, NAN};
};

}  // namespace esphome::heating_flow
