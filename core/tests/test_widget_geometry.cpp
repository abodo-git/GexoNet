#include "common/widget_geometry.h"
#include "test_util.h"

#include <vector>

using gx::MonitorRect;
using gx::WidgetGeometry;
using gx::WidgetPlacement;

namespace {

MonitorRect Mon(int32_t x, int32_t y, int32_t w, int32_t h) {
  MonitorRect m;
  m.x = x;
  m.y = y;
  m.width = w;
  m.height = h;
  return m;
}

WidgetPlacement At(int32_t x, int32_t y, int32_t w, int32_t h) {
  WidgetPlacement p;
  p.x = x;
  p.y = y;
  p.width = w;
  p.height = h;
  return p;
}

}  // namespace

TEST(geometry_restores_the_same_spot_when_the_monitor_is_there) {
  const std::vector<MonitorRect> monitors{Mon(0, 0, 1920, 1040)};
  const WidgetPlacement saved = At(1500, 800, 320, 190);
  const WidgetPlacement restored = WidgetGeometry::restore(saved, monitors);
  CHECK_EQ(restored.x, 1500);
  CHECK_EQ(restored.y, 800);
  CHECK_EQ(restored.width, 320);
  CHECK_EQ(restored.height, 190);
}

TEST(geometry_comes_back_to_the_primary_when_its_monitor_is_gone) {
  /* Saved on a second monitor to the right that is no longer connected. */
  const std::vector<MonitorRect> monitors{Mon(0, 0, 1366, 728)};
  const WidgetPlacement restored = WidgetGeometry::restore(At(2000, 300, 320, 190), monitors);
  CHECK(restored.x >= 0);
  CHECK(restored.y >= 0);
  CHECK(restored.x + restored.width <= 1366);
  CHECK(restored.y + restored.height <= 728);
  CHECK_EQ(restored.width, 320);
}

TEST(geometry_pulls_a_partly_offscreen_widget_back_to_a_grabbable_edge) {
  const std::vector<MonitorRect> monitors{Mon(0, 0, 1366, 728)};
  const WidgetPlacement restored = WidgetGeometry::restore(At(1300, 700, 320, 190), monitors);
  /* At least a corner's worth stays on screen, and the whole thing stays
   * reachable rather than jumping to the middle. */
  CHECK(restored.x <= 1366 - 32);
  CHECK(restored.y <= 728 - 32);
  CHECK(restored.x >= 0);
  CHECK(restored.y >= 0);
}

TEST(geometry_clamps_size_to_the_usable_range) {
  const std::vector<MonitorRect> monitors{Mon(0, 0, 1920, 1040)};
  CHECK_EQ(WidgetGeometry::restore(At(10, 10, 40, 20), monitors).width,
           WidgetGeometry::kMinWidth);
  CHECK_EQ(WidgetGeometry::restore(At(10, 10, 40, 20), monitors).height,
           WidgetGeometry::kMinHeight);
  CHECK_EQ(WidgetGeometry::restore(At(10, 10, 5000, 5000), monitors).width,
           WidgetGeometry::kMaxWidth);
}

TEST(geometry_resize_keeps_the_minimum_and_the_maximum) {
  const std::vector<MonitorRect> monitors{Mon(0, 0, 1920, 1040)};
  const WidgetPlacement small = WidgetGeometry::resize(At(100, 100, 200, 120), -500, -500, monitors);
  CHECK_EQ(small.width, WidgetGeometry::kMinWidth);
  CHECK_EQ(small.height, WidgetGeometry::kMinHeight);
  const WidgetPlacement large = WidgetGeometry::resize(At(100, 100, 300, 200), 9000, 9000, monitors);
  CHECK_EQ(large.width, WidgetGeometry::kMaxWidth);
  CHECK_EQ(large.height, WidgetGeometry::kMaxHeight);
}

TEST(geometry_move_keeps_the_widget_on_a_monitor) {
  const std::vector<MonitorRect> monitors{Mon(0, 0, 1920, 1040), Mon(1920, 0, 1280, 1024)};
  const WidgetPlacement moved = WidgetGeometry::move(At(1800, 900, 320, 190), 600, 0, monitors);
  CHECK(moved.x >= 0);
  CHECK(moved.y >= 0);
  /* Dragging right across two monitors lands on the second one, not nowhere. */
  CHECK(moved.x + moved.width <= 1920 + 1280);
}

TEST(geometry_survives_no_monitors_at_all) {
  const WidgetPlacement restored = WidgetGeometry::restore(At(100, 100, 320, 190), {});
  CHECK_EQ(restored.width, 320);
  CHECK_EQ(restored.height, 190);
}

/* Dragging a side changes the width and nothing else. The height is the
 * content's, so a width drag that moved it would fight the layout, and the
 * edges are the two edges whatever language the window is in. */
TEST(width_drag_from_the_right_keeps_the_left_edge_where_it_is) {
  const std::vector<MonitorRect> monitors{Mon(0, 0, 1366, 728)};
  const WidgetPlacement wider =
      WidgetGeometry::resizeFromEdge(At(100, 200, 320, 190), WidgetGeometry::WidthEdge::Right,
                                     520, monitors);
  CHECK_EQ(wider.x, 100);
  CHECK_EQ(wider.width, 520);
  CHECK_EQ(wider.height, 190);
  CHECK_EQ(wider.y, 200);
}

TEST(width_drag_from_the_left_keeps_the_right_edge_where_it_is) {
  const std::vector<MonitorRect> monitors{Mon(0, 0, 1366, 728)};
  const WidgetPlacement wider =
      WidgetGeometry::resizeFromEdge(At(400, 200, 320, 190), WidgetGeometry::WidthEdge::Left,
                                     520, monitors);
  /* Right edge was 720; it stays 720, so x moves left to 200. */
  CHECK_EQ(wider.x, 720 - 520);
  CHECK_EQ(wider.width, 520);
  CHECK_EQ(wider.height, 190);
  /* Dragged further than the screen allows, it stops at the edge rather than
   * walking off it, and the right edge is what gives. */
  const WidgetPlacement off =
      WidgetGeometry::resizeFromEdge(At(100, 200, 320, 190), WidgetGeometry::WidthEdge::Left,
                                     520, monitors);
  CHECK_EQ(off.x, 0);
  CHECK_EQ(off.width, 520);
}

TEST(width_drag_stops_at_the_minimum_the_layout_still_reads) {
  const std::vector<MonitorRect> monitors{Mon(0, 0, 1366, 728)};
  const WidgetPlacement narrow =
      WidgetGeometry::resizeFromEdge(At(100, 200, 320, 190), WidgetGeometry::WidthEdge::Right,
                                     40, monitors);
  CHECK_EQ(narrow.width, WidgetGeometry::kMinWidth);
  CHECK_EQ(narrow.height, 190);
}

TEST(width_drag_stops_at_the_screen_it_is_on) {
  /* A narrow second monitor: the rectangle may fill it and no more, even though
   * the layout's own maximum is wider. */
  const std::vector<MonitorRect> monitors{Mon(0, 0, 1920, 1040), Mon(1920, 0, 800, 600)};
  const WidgetPlacement wide =
      WidgetGeometry::resizeFromEdge(At(2000, 100, 320, 190), WidgetGeometry::WidthEdge::Right,
                                     1500, monitors);
  CHECK_EQ(wide.width, 800);
  CHECK(wide.x + wide.width <= 1920 + 800);
}

TEST(width_drag_never_changes_the_height) {
  const std::vector<MonitorRect> monitors{Mon(0, 0, 1366, 728)};
  const WidgetPlacement p = At(100, 200, 320, 190);
  for (int32_t w : {180, 240, 500, 900}) {
    CHECK_EQ(WidgetGeometry::resizeFromEdge(p, WidgetGeometry::WidthEdge::Left, w, monitors).height,
             190);
    CHECK_EQ(WidgetGeometry::resizeFromEdge(p, WidgetGeometry::WidthEdge::Right, w, monitors).height,
             190);
  }
}
