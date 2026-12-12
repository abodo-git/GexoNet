import 'package:flutter/material.dart';

import '../chart/minute_buckets.dart';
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
  });

  final List<TrafficBucket> buckets;
  final bool rtl;

  /// The value the top of the box means. When the caller draws an axis it has to
  /// pass the same maximum it labels, or the tallest column can stand above the
  /// scale it is measured against.
  final int? maxTotal;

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
        painter: TrafficColumnPainter(buckets: ordered, maxTotal: peak),
      ),
    );
  }
}

class TrafficColumnPainter extends CustomPainter {
  const TrafficColumnPainter({required this.buckets, required this.maxTotal});

  final List<TrafficBucket> buckets;
  final int maxTotal;

  @override
  void paint(Canvas canvas, Size size) {
    if (buckets.isEmpty) return;
    final double gap = buckets.length > 40 ? 1 : 2;
    final double width = (size.width - gap * (buckets.length - 1)) / buckets.length;
    final Paint down = Paint()..color = GexoColors.down;
    final Paint up = Paint()..color = GexoColors.up;
    final double scale = maxTotal <= 0 ? 0 : size.height / maxTotal;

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
