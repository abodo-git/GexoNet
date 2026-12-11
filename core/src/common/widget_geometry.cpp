#include "common/widget_geometry.h"

#include <algorithm>

namespace gx {

namespace {

bool Intersects(const WidgetPlacement& p, const MonitorRect& m) {
  const int64_t left = std::max<int64_t>(p.x, m.x);
  const int64_t top = std::max<int64_t>(p.y, m.y);
  const int64_t right = std::min<int64_t>(p.x + p.width, m.x + m.width);
  const int64_t bottom = std::min<int64_t>(p.y + p.height, m.y + m.height);
  return right - left > 0 && bottom - top > 0;
}

int64_t VisibleArea(const WidgetPlacement& p, const MonitorRect& m) {
  const int64_t left = std::max<int64_t>(p.x, m.x);
  const int64_t top = std::max<int64_t>(p.y, m.y);
  const int64_t right = std::min<int64_t>(p.x + p.width, m.x + m.width);
  const int64_t bottom = std::min<int64_t>(p.y + p.height, m.y + m.height);
  if (right <= left || bottom <= top) return 0;
  return (right - left) * (bottom - top);
}

/* Pulls the rect fully inside the monitor it overlaps most, keeping its size. */
WidgetPlacement FitInside(const WidgetPlacement& p, const MonitorRect& m) {
  WidgetPlacement out = p;
  out.width = std::min(out.width, m.width);
  out.height = std::min(out.height, m.height);
  if (out.x + out.width > m.x + m.width) out.x = m.x + m.width - out.width;
  if (out.y + out.height > m.y + m.height) out.y = m.y + m.height - out.height;
  if (out.x < m.x) out.x = m.x;
  if (out.y < m.y) out.y = m.y;
  return out;
}

}  // namespace

WidgetPlacement WidgetGeometry::clampSize(const WidgetPlacement& p) {
  WidgetPlacement out = p;
  out.width = std::clamp(out.width, kMinWidth, kMaxWidth);
  out.height = std::clamp(out.height, kMinHeight, kMaxHeight);
  return out;
}

WidgetPlacement WidgetGeometry::restore(const WidgetPlacement& saved,
                                        const std::vector<MonitorRect>& monitors) {
  WidgetPlacement out = clampSize(saved);
  if (monitors.empty()) return out;

  /* The monitor it was on may be gone. */
  size_t best = monitors.size();
  int64_t best_area = 0;
  for (size_t i = 0; i < monitors.size(); ++i) {
    const int64_t area = VisibleArea(out, monitors[i]);
    if (area > best_area) {
      best_area = area;
      best = i;
    }
  }
  if (best == monitors.size() || best_area == 0) {
    /* Nothing of it is on any screen: put it back on the primary monitor. */
    const MonitorRect& primary = monitors.front();
    out = FitInside(out, primary);
    out.x = primary.x + (primary.width - out.width) / 2;
    out.y = primary.y + (primary.height - out.height) / 2;
    return out;
  }

  /* Something is visible but it may hang off the edge: keep a corner grab. */
  const MonitorRect& m = monitors[best];
  const int32_t max_x = m.x + m.width - kVisibleMargin;
  const int32_t max_y = m.y + m.height - kVisibleMargin;
  out.x = std::clamp(out.x, m.x - out.width + kVisibleMargin, max_x);
  out.y = std::clamp(out.y, m.y, max_y);
  return out;
}

WidgetPlacement WidgetGeometry::move(const WidgetPlacement& p, int32_t dx, int32_t dy,
                                     const std::vector<MonitorRect>& monitors) {
  WidgetPlacement out = clampSize(p);
  out.x += dx;
  out.y += dy;
  return restore(out, monitors);
}

WidgetPlacement WidgetGeometry::resize(const WidgetPlacement& p, int32_t dw, int32_t dh,
                                       const std::vector<MonitorRect>& monitors) {
  WidgetPlacement out = clampSize(p);
  out.width += dw;
  out.height += dh;
  out = clampSize(out);
  return restore(out, monitors);
}

}  // namespace gx
