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
  // The pipes: the upper pair is the supply, the lower the return. `from` to the tank, and the tank to `to`; `thick` 0
  // for none, and a `to` that is not right of the tank for none at its right.
  void pipes(int from, int to, int supply_y, int return_y, int thick) {
    from_ = from, to_ = to, sy_ = supply_y, ry_ = return_y, thick_ = thick;
    again();
  }
  // The tap water's two pipes out of the tank's right side, this long: cold in at the foot, warm out at the top. 0 for none.
  void water(int stub) {
    stub_ = stub;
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
  // The tank is drawn cut open. Its jacket is a grey rim; the water in it runs from the colour of the top sensor to the
  // colour of the foot. In it, as in the real one: the heating's coil along the wall, seen as the cut pipe at each turn
  // with the turn behind it, and in the middle the corrugated coil the tap water runs up through, cold at its foot and
  // warm where it leaves.
  void paint(const Pen &pen) override {
    if (tw_ < 4 || th_ < 8) return;
    const int shell = tw_ < ui::px(16) ? 0 : std::clamp(tw_ * 5 / 100, ui::px(2), ui::mm(2));
    if (thick_ > 0) {
      const int left = tx_ - from_ + shell + thick_;  // under the tank's edge, so no seam shows
      pen.rect(from_, sy_ - thick_ / 2, left, thick_, LV_RADIUS_CIRCLE, warmth(t_[2]));
      pen.rect(from_, ry_ - thick_ / 2, left, thick_, LV_RADIUS_CIRCLE, warmth(t_[3]));
      if (to_ > tx_ + tw_) {
        const int at = tx_ + tw_ - shell - thick_, right = to_ - at;
        pen.rect(at, sy_ - thick_ / 2, right, thick_, LV_RADIUS_CIRCLE, warmth(t_[4]));
        pen.rect(at, ry_ - thick_ / 2, right, thick_, LV_RADIUS_CIRCLE, warmth(t_[5]));
      }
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
    if (iw < ui::px(30) || ih < 2 * iw) return;  // too small for what is in it: the colour says it all

    const lv_color_t ink = ui::color(theme::INK);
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
    // The tap water's corrugated coil, wound tight in the middle from the foot up.
    const float across = iw * 0.15f, z0 = iy + ih * 0.10f, z1 = iy + ih * 0.90f;
    const int folds = std::clamp(int((z1 - z0) / (pipe * 1.9f)), 6, 40) | 1;  // odd: it ends at the right, where it leaves
    const float step = (z1 - z0) / folds;
    const int width = std::max(ui::px(3), int(lroundf(pipe * 1.15f)));
    const lv_color_t cold = lv_color_mix(ink, ui::pigment(Hue::BLUE), 115);
    if (stub_ > 0) {  // in the tank the coil's own pipe, outside it the water's colour
      const float wall = ix + iw, end = tx_ + tw_ + stub_;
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

  int tx_ = 0, ty_ = 0, tw_ = 0, th_ = 0, from_ = 0, to_ = 0, sy_ = 0, ry_ = 0, thick_ = 0, stub_ = 0;
  float t_[6] = {NAN, NAN, NAN, NAN, NAN, NAN};
};

}  // namespace esphome::heating_flow
