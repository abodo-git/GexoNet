import 'package:flutter/material.dart';

import '../chart/minute_buckets.dart';
import '../theme/appearance.dart';
import '../theme/gexo_colors.dart';

/// The columns themselves, in one place, so the rectangle and the dashboard
/// draw the same picture from the same numbers instead of keeping two painters
/// that drift apart.
class TrafficColumns extends StatelessWidget {
  const TrafficColumns({
    super.key,
    required this.buckets,
    this.rtl = false,
    this.maxTotal,
    this.bars = BarStyle.columns,
    this.downColour = GexoColors.down,
    this.upColour = GexoColors.up,
  });

  final List<TrafficBucket> buckets;
  final bool rtl;

  /// The value the top of the box means. When the caller draws an axis it has to
  /// pass the same maximum it labels, or the tallest column can stand above the
  /// scale it is measured against.
  final int? maxTotal;

  /// The shape he chose for the bars, and the two colours he chose for the
  /// directions. Passed in rather than read from the theme, because the strip's
  /// colours are his and the dashboard's are the house ones.
  final BarStyle bars;
  final Color downColour;
  final Color upColour;

  @override
  Widget build(BuildContext context) {
    final int peak = maxTotal ??
        (buckets.isEmpty
            ? 0
            : buckets
                .map((TrafficBucket b) => b.total)
                .reduce((int a, int b) => a > b ? a : b));
    // Oldest first, and reading order follows the language.
    final List<TrafficBucket> ordered = rtl
        ? buckets.reversed.toList(growable: false)
        : buckets;
    // Expand to whatever box it is given; a CustomPaint with no child keeps its
    // own size and would draw in a corner of the space instead of across it.
    return SizedBox.expand(
      child: CustomPaint(
        painter: TrafficColumnPainter(
          buckets: ordered,
          maxTotal: peak,
          bars: bars,
          downColour: downColour,
          upColour: upColour,
        ),
      ),
    );
  }
}

class TrafficColumnPainter extends CustomPainter {
  const TrafficColumnPainter({
    required this.buckets,
    required this.maxTotal,
    this.bars = BarStyle.columns,
    this.downColour = GexoColors.down,
    this.upColour = GexoColors.up,
  });

  final List<TrafficBucket> buckets;
  final int maxTotal;
  final BarStyle bars;
  final Color downColour;
  final Color upColour;

  @override
  void paint(Canvas canvas, Size size) {
    if (buckets.isEmpty) return;
    final double gap = buckets.length > 40 ? 1 : (bars == BarStyle.slimColumns ? 3 : 2);
    final double width = (size.width - gap * (buckets.length - 1)) / buckets.length;
    final Paint down = Paint()..color = downColour;
    final Paint up = Paint()..color = upColour;
    final double scale = maxTotal <= 0 ? 0 : size.height / maxTotal;
    /* Three shapes, three densities: a column per bucket, a thinner column per
     * bucket, or a dot per bucket. They differ in what is drawn rather than in
     * one style's thickness, so the choice is visible rather than cosmetic. */
    final bool dots = bars == BarStyle.dots;
    if (dots) {
      final double step = size.width / buckets.length;
      final double radius = (step / 2.4).clamp(0.6, 3.0);
      for (int i = 0; i < buckets.length; ++i) {
        final double total = (buckets[i].total * scale).clamp(0, size.height);
        final double centre = step * i + step / 2;
        final double downPart = buckets[i].total == 0
            ? 0
            : (buckets[i].down / buckets[i].total) * total;
        canvas.drawCircle(Offset(centre, size.height - total + downPart / 2),
            radius, down);
        if (total - downPart > 0) {
          canvas.drawCircle(Offset(centre, size.height - (total - downPart) / 2),
              radius, up);
        }
      }
      return;
    }

    for (int i = 0; i < buckets.length; ++i) {
      final TrafficBucket b = buckets[i];
      final double x = i * (width + gap);
      final double totalHeight = b.total * scale;
      final double downHeight = b.down * scale;
      final double upHeight = totalHeight - downHeight;
      if (totalHeight <= 0) continue;
      canvas.drawRect(Rect.fromLTWH(x, size.height - totalHeight, width, upHeight), up);
      canvas.drawRect(Rect.fromLTWH(x, size.height - downHeight, width, downHeight), down);
    }
  }

  @override
  bool shouldRepaint(covariant TrafficColumnPainter old) =>
      old.maxTotal != maxTotal || old.buckets.length != buckets.length;
}
