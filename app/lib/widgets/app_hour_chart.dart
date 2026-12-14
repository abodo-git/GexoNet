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
    this.axisMax,
  });

  final List<AppHourUsage> apps;

  /// One entry per hour; empty strings draw nothing, so four ticks is enough.
  final List<String> tickLabels;
  final bool rtl;
  final double rowHeight;

  /// The maximum the columns are drawn against. The caller passes the same
  /// maximum the chart above uses, so a column means the same thing in both:
  /// otherwise "chrome's busy hour" and "the machine's busy hour" cannot be
  /// compared without arithmetic, and the traffic the top few programs do not
  /// account for stays invisible.
  final int? axisMax;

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
    final int maximum = axisMax ?? axisMaximumFor(peakOf(apps));
    final Formatted top = formatBytes(maximum);
    /* Shares of the row rather than fixed pixel columns: at the window floor
     * with Windows' larger text the two fixed columns plus a chart came to
     * twenty-nine pixels more than the row had, and the row overflowed. Every
     * row takes the same shares, so the columns still line up down the chart. */
    const int nameFlex = 3;
    const int chartFlex = 5;
    const int totalFlex = 2;

    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: <Widget>[
        Row(
          children: <Widget>[
            const Expanded(flex: nameFlex, child: SizedBox.shrink()),
            Expanded(
              flex: chartFlex,
              child: Text('${top.value} ${top.unit}',
                  /* One Latin run: an Arabic window drew this scale as
                   * "MB 250", the unit in front of its figure. */
                  textDirection: TextDirection.ltr,
                  textAlign: rtl ? TextAlign.left : TextAlign.right,
                  style: const TextStyle(
                      color: GexoColors.secondaryText, fontSize: 10)),
            ),
            const Expanded(flex: totalFlex, child: SizedBox.shrink()),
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
                  Expanded(
                    flex: nameFlex,
                    child: Text(app.name,
                        overflow: TextOverflow.ellipsis,
                        style: const TextStyle(
                            color: GexoColors.primaryText, fontSize: 12)),
                  ),
                  Expanded(
                    flex: chartFlex,
                    child: TrafficColumns(
                        buckets: app.hours, rtl: rtl, maxTotal: maximum),
                  ),
                  Expanded(
                    flex: totalFlex,
                    child: Text(formatBytes(app.bytes).toString(),
                        /* The figure and its unit are one Latin run: without
                         * this an Arabic window drew "MB 714", the unit in
                         * front of the number it belongs to. */
                        textDirection: TextDirection.ltr,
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
            const Expanded(flex: nameFlex, child: SizedBox.shrink()),
            Expanded(
              flex: chartFlex,
              /* Each tick takes an equal share of the axis and shrinks to fit
               * it, the same way the day chart's ticks do: as plain Texts in a
               * spaceBetween row they kept their natural width and the row
               * overflowed by up to fifty-four pixels at Windows' larger text
               * sizes. */
              child: Row(
                children: <Widget>[
                  for (final String label in tickLabels)
                    Expanded(
                      child: label.isEmpty
                          ? const SizedBox.shrink()
                          : FittedBox(
                              fit: BoxFit.scaleDown,
                              alignment: Alignment.center,
                              child: Text(label,
                                  maxLines: 1,
                                  style: const TextStyle(
                                      color: GexoColors.secondaryText,
                                      fontSize: 10)),
                            ),
                    ),
                ],
              ),
            ),
            const Expanded(flex: totalFlex, child: SizedBox.shrink()),
          ],
        ),
      ],
    );
  }
}
