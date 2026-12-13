#ifndef GX_COMMON_WIDGET_GEOMETRY_H
#define GX_COMMON_WIDGET_GEOMETRY_H

#include <cstdint>
#include <vector>

namespace gx {

/* A monitor's work area in physical pixels: the screen minus the taskbar. */
struct MonitorRect {
  int32_t x = 0;
  int32_t y = 0;
  int32_t width = 0;
  int32_t height = 0;
};

/* Where the rectangle sits, and how it behaves. Saved between runs. */
struct WidgetPlacement {
  int32_t x = 0;
  int32_t y = 0;
  int32_t width = 320;
  int32_t height = 190;
  bool always_on_top = true;
  bool on_desktop = false;
  bool click_through = false;
};

/* Keeps the rectangle usable on whatever monitors exist now.
 *
 * The rules, all testable without a screen: the size stays between the minimum
 * that still shows the chart and the maximum that stops it swallowing the
 * desktop; a placement whose monitor is gone comes back to the primary one; and
 * a widget dragged mostly off the edge keeps at least a corner's worth of
 * itself reachable, because a window you cannot grab is a window you cannot
 * fix. */
class WidgetGeometry {
 public:
  static constexpr int32_t kMinWidth = 180;
  static constexpr int32_t kMinHeight = 100;
  static constexpr int32_t kMaxWidth = 1600;
  static constexpr int32_t kMaxHeight = 1000;
  static constexpr int32_t kVisibleMargin = 32;

  static WidgetPlacement clampSize(const WidgetPlacement& p);
  static WidgetPlacement restore(const WidgetPlacement& saved,
                                 const std::vector<MonitorRect>& monitors);
  static WidgetPlacement move(const WidgetPlacement& p, int32_t dx, int32_t dy,
                              const std::vector<MonitorRect>& monitors);
  static WidgetPlacement resize(const WidgetPlacement& p, int32_t dw, int32_t dh,
                                const std::vector<MonitorRect>& monitors);

  /* Which side of the rectangle a person is holding. The width is the only
   * thing they can drag: the height follows the content, so a drag on the left
   * keeps the right edge where it is and a drag on the right keeps the left
   * edge, and neither touches the height. In Arabic the same two edges are the
   * same two edges, which is why nothing here reads a direction. */
  enum class WidthEdge { Left, Right };

  /* The rectangle at a new width, dragged from `edge`, kept inside the monitor
   * it is on and between the widths the layout can still read at. */
  static WidgetPlacement resizeFromEdge(const WidgetPlacement& p, WidthEdge edge,
                                        int32_t new_width,
                                        const std::vector<MonitorRect>& monitors);
};

}  // namespace gx

#endif
