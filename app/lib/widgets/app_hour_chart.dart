import 'package:flutter/material.dart';

import '../core/models.dart';
import '../format/units.dart';
import '../theme/gexo_colors.dart';
import 'traffic_chart.dart';
import 'traffic_columns.dart';

/// Programs, hour by hour, over the last day.
///
/// One axis for every row, stated once at the top: with a scale per program the
/// rows would be the same height whatever the numbers, and the question "which
/// program was busy at four" would have no answer on the screen. The total on
/// the right of each row is the sum of that row's columns.
class AppHourChart extends StatelessWidget {
  const AppHourChart({
    super.key,
    required this.apps,
    required this.tickLabels,
    this.rtl = false,
    this.rowHeight = 24,
  });

  final List<AppHourUsage> apps;

  /// One entry per hour; empty strings draw nothing, so four ticks is enough.
  final List<String> tickLabels;
  final bool rtl;
  final double rowHeight;

  /// The tallest single hour across every program, which is what the shared
  /// axis has to cover.
  static int peakOf(List<AppHourUsage> apps) {
    int peak = 0;
    for (final AppHourUsage app in apps) {
      for (final bucket in app.hours) {
        if (bucket.total > peak) peak = bucket.total;
      }
    }
    return peak;
  }

  @override
  Widget build(BuildContext context) {
    final int axisMax = axisMaximumFor(peakOf(apps));
    final Formatted top = formatBytes(axisMax);
    const double nameWidth = 130;
    const double totalWidth = 78;

    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: <Widget>[
        Row(
          children: <Widget>[
            const SizedBox(width: nameWidth),
            Expanded(
              child: Text('${top.value} ${top.unit}',
                  textAlign: rtl ? TextAlign.left : TextAlign.right,
                  style: const TextStyle(
                      color: GexoColors.secondaryText, fontSize: 10)),
            ),
            const SizedBox(width: totalWidth),
          ],
        ),
        const SizedBox(height: 4),
        for (final AppHourUsage app in apps)
          Padding(
            padding: const EdgeInsets.symmetric(vertical: 2),
            child: SizedBox(
              height: rowHeight,
              child: Row(
                children: <Widget>[
                  SizedBox(
                    width: nameWidth,
                    child: Text(app.name,
                        overflow: TextOverflow.ellipsis,
                        style: const TextStyle(
                            color: GexoColors.primaryText, fontSize: 12)),
                  ),
                  Expanded(
                    child: TrafficColumns(
                        buckets: app.hours, rtl: rtl, maxTotal: axisMax),
                  ),
                  SizedBox(
                    width: totalWidth,
                    child: Text(formatBytes(app.bytes).toString(),
                        textAlign: rtl ? TextAlign.left : TextAlign.right,
                        style: const TextStyle(
                            color: GexoColors.secondaryText, fontSize: 12)),
                  ),
                ],
              ),
            ),
          ),
        const SizedBox(height: 4),
        Row(
          children: <Widget>[
            const SizedBox(width: nameWidth),
            Expanded(
              child: Row(
                mainAxisAlignment: MainAxisAlignment.spaceBetween,
                children: <Widget>[
                  for (final String label in tickLabels)
                    if (label.isNotEmpty)
                      Text(label,
                          style: const TextStyle(
                              color: GexoColors.secondaryText, fontSize: 10))
                    else
                      const SizedBox.shrink(),
                ],
              ),
            ),
            const SizedBox(width: totalWidth),
          ],
        ),
      ],
    );
  }
}
