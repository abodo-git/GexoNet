import 'package:flutter/material.dart';

import '../chart/minute_buckets.dart';
import '../format/units.dart';
import '../theme/gexo_colors.dart';
import 'traffic_columns.dart';

/// A column chart that can be read: an axis with the peak and zero in the same
/// unit as the numbers, a baseline, ticks under the columns, and a legend for
/// the two colours. A chart with no scale is a picture, not information.
/// A round number at or above [peak], in the steps people read: 1, 1.5, 2, 2.5,
/// 3, 4, 5, 6, 8, 10. The axis maximum is this, so the top label and the tallest
/// column are the same number and no bar can stand above its own scale.
int axisMaximumFor(int peak) {
  if (peak <= 0) return 1;
  final int magnitude = _magnitude(peak);
  const List<double> steps = <double>[1, 1.5, 2, 2.5, 3, 4, 5, 6, 8, 10];
  for (final double step in steps) {
    final int candidate = (step * magnitude).round();
    if (candidate >= peak) return candidate;
  }
  return 10 * magnitude;
}

int _magnitude(int value) {
  int magnitude = 1;
  while (value ~/ magnitude >= 10) {
    magnitude *= 10;
  }
  return magnitude;
}

class TrafficChart extends StatelessWidget {
  const TrafficChart({
    super.key,
    required this.buckets,
    required this.tickLabels,
    required this.downLabel,
    required this.upLabel,
    this.rtl = false,
    this.height = 150,
  });

  final List<TrafficBucket> buckets;

  /// One entry per bucket; empty strings draw nothing, so a 24-hour chart can
  /// show four ticks rather than twenty-four.
  final List<String> tickLabels;
  final String downLabel;
  final String upLabel;
  final bool rtl;
  final double height;

  @override
  Widget build(BuildContext context) {
    final int peak = buckets.isEmpty
        ? 0
        : buckets.map((TrafficBucket b) => b.total).reduce((int a, int b) => a > b ? a : b);
    final int axisMax = axisMaximumFor(peak);
    final Formatted peakValue = formatBytes(axisMax);

    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: <Widget>[
        Row(
          children: <Widget>[
            _swatch(GexoColors.down, downLabel),
            const SizedBox(width: 12),
            _swatch(GexoColors.up, upLabel),
          ],
        ),
        const SizedBox(height: 6),
        SizedBox(
          height: height,
          child: Row(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: <Widget>[
              // The scale. Same unit as the headline numbers, so the height of a
              // column can be turned into a number by eye.
              SizedBox(
                width: 54,
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.end,
                  mainAxisAlignment: MainAxisAlignment.spaceBetween,
                  children: <Widget>[
                    Text('${peakValue.value} ${peakValue.unit}',
                        /* The axis maximum is a Latin figure and its unit, and
                         * in an Arabic window it was drawn as "MB 250". */
                        textDirection: TextDirection.ltr,
                        style: const TextStyle(
                            color: GexoColors.secondaryText, fontSize: 10)),
                    const Text('0',
                        style: TextStyle(color: GexoColors.secondaryText, fontSize: 10)),
                  ],
                ),
              ),
              const SizedBox(width: 6),
              Expanded(
                child: Stack(
                  children: <Widget>[
                    // Halfway gridline, so a column between two labels can be
                    // read without measuring pixels.
                    Positioned.fill(
                      child: CustomPaint(painter: _GridPainter()),
                    ),
                    Positioned.fill(
                      child: TrafficColumns(buckets: buckets, rtl: rtl, maxTotal: axisMax),
                    ),
                  ],
                ),
              ),
            ],
          ),
        ),
        const SizedBox(height: 4),
        Row(
          children: <Widget>[
            const SizedBox(width: 60),
            Expanded(
              child: Row(
                mainAxisAlignment: MainAxisAlignment.spaceBetween,
                children: <Widget>[
                  /* Each tick takes an equal share of the axis and shrinks to
                   * fit it. Seven day names in Arabic at Windows' larger text
                   * sizes are wider than the chart: they used to run off its
                   * edge, and the row overflowed by up to 511 pixels. */
                  for (final String label in tickLabels)
                    if (label.isNotEmpty)
                      Expanded(
                        child: FittedBox(
                          fit: BoxFit.scaleDown,
                          alignment: Alignment.center,
                          child: Text(label,
                              maxLines: 1,
                              style: const TextStyle(
                                  color: GexoColors.secondaryText, fontSize: 10)),
                        ),
                      )
                    else
                      const Expanded(child: SizedBox.shrink()),
                ],
              ),
            ),
          ],
        ),
      ],
    );
  }

  Widget _swatch(Color colour, String label) {
    return Row(
      mainAxisSize: MainAxisSize.min,
      children: <Widget>[
        Container(width: 8, height: 8, color: colour),
        const SizedBox(width: 4),
        Text(label,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 10)),
      ],
    );
  }
}

class _GridPainter extends CustomPainter {
  @override
  void paint(Canvas canvas, Size size) {
    final Paint line = Paint()
      ..color = const Color(0x22FFFFFF)
      ..strokeWidth = 1;
    canvas.drawLine(Offset(0, size.height / 2), Offset(size.width, size.height / 2), line);
    canvas.drawLine(
        Offset(0, size.height - 0.5), Offset(size.width, size.height - 0.5), line);
  }

  @override
  bool shouldRepaint(covariant _GridPainter oldDelegate) => false;
}
