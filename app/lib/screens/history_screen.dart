import 'dart:ui' as ui;

import 'package:flutter/material.dart';
import 'package:intl/intl.dart';

import '../app_state.dart';
import '../chart/minute_buckets.dart';
import '../core/models.dart';
import '../format/digits.dart';
import '../format/units.dart';
import '../l10n/app_localizations.dart';
import '../theme/gexo_colors.dart';
import '../widgets/app_hour_chart.dart';
import '../widgets/traffic_chart.dart';

/// How much was used yesterday, over the last day and over the week, and on
/// what. Every chart carries a scale and ticks, because a column nobody can
/// read is a decoration.
class HistoryScreen extends StatelessWidget {
  const HistoryScreen({super.key, required this.state});

  final AppState state;

  /// Four ticks across twenty-four hours, and one per day for the week.
  List<String> _hourTicks(List<TrafficBucket> buckets, String locale) {
    final DateFormat format = DateFormat.H(locale);
    return <String>[
      for (int i = 0; i < buckets.length; ++i)
        if (i % 6 == 0)
          // Latin digits whatever the locale: the unit beside a number here is
          // "MB", and one screen does not use two numeral systems.
          latinDigits(format.format(
              DateTime.fromMillisecondsSinceEpoch(buckets[i].startSecond * 1000)))
        else
          '',
    ];
  }

  List<String> _dayTicks(List<TrafficBucket> buckets, String locale) {
    final DateFormat format = DateFormat.E(locale);
    return <String>[
      for (final TrafficBucket bucket in buckets)
        latinDigits(
            format.format(DateTime.fromMillisecondsSinceEpoch(bucket.startSecond * 1000))),
    ];
  }

  @override
  Widget build(BuildContext context) {
    final AppLocalizations l10n = AppLocalizations.of(context)!;
    final bool rtl = l10n.localeName == 'ar';
    final String locale = l10n.localeName;

    /* No record at all is one fact about the whole screen, not two charts of
     * zeros: a chart of nothing is a picture of a measurement that did not
     * happen, and the person reads it as a broken chart. */
    final bool noRecord = state.yesterdayBytes == 0 &&
        state.last7Days.every((TrafficBucket b) => b.total == 0) &&
        state.yesterdayApps.isEmpty;

    return ListView(
      padding: const EdgeInsets.all(16),
      children: <Widget>[
        Text(l10n.history,
            style: Theme.of(context)
                .textTheme
                .titleMedium
                ?.copyWith(color: GexoColors.primaryText)),
        const SizedBox(height: 8),
        if (noRecord)
          Text(l10n.historyNone,
              style: const TextStyle(color: GexoColors.secondaryText, fontSize: 13))
        else ...[
        // The date is on the headline on purpose: "yesterday" is a calendar day
        // and the chart below is a rolling twenty-four hours, so the two are
        // different windows. Saying which day it is stops the two numbers
        // reading as a contradiction.
        Text(
            l10n.totalYesterdayOn(
                latinDigits(DateFormat.MMMEd(locale).format(
                    DateTime.fromMillisecondsSinceEpoch(
                        state.yesterdayStartSecond * 1000))),
                /* Isolated, so the figure and its unit stay one left-to-right
                 * run inside an Arabic sentence. Unisolated they were reordered
                 * and the line read "GB 1.08": the unit in front of the number
                 * it belongs to, on the one line that says how much was used. */
                '\u2066${formatBytes(state.yesterdayBytes)}\u2069'),
            style: const TextStyle(color: GexoColors.primaryText, fontSize: 18)),
        /* The same sentence as the dashboard's, for the same reason: the list
         * of yesterday's programs does not add up to yesterday's figure, and
         * the bytes it cannot account for belong on the figure, not in the
         * list. Absent at zero. */
        if (state.yesterdayUnattributedShown > 0)
          Padding(
            padding: const EdgeInsets.only(top: 4),
            child: Text(
              l10n.yesterdayUnattributedNote(
                  formatBytes(state.yesterdayUnattributedShown).toString()),
              style: const TextStyle(
                  color: GexoColors.secondaryText, fontSize: 12),
            ),
          ),
        /* A zero for a day that had nothing in it, with the reason under it: a
         * quiet day is not a day the app failed to record. */
        if (state.yesterdayBytes == 0)
          Padding(
            padding: const EdgeInsets.only(top: 4),
            child: Text(l10n.yesterdayQuiet,
                style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
          ),
        const SizedBox(height: 16),
        Text(l10n.last24Hours,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
        const SizedBox(height: 6),
        TrafficChart(
          buckets: state.last24Hours,
          tickLabels: _hourTicks(state.last24Hours, locale),
          downLabel: l10n.liveDown,
          upLabel: l10n.liveUp,
          rtl: rtl,
          height: 150,
        ),
        const SizedBox(height: 24),
        Text(l10n.last7Days,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
        const SizedBox(height: 6),
        TrafficChart(
          buckets: state.last7Days,
          tickLabels: _dayTicks(state.last7Days, locale),
          downLabel: l10n.liveDown,
          upLabel: l10n.liveUp,
          rtl: rtl,
          height: 150,
        ),
        const SizedBox(height: 24),
        Text(l10n.yesterday,
            style: Theme.of(context)
                .textTheme
                .titleSmall
                ?.copyWith(color: GexoColors.primaryText)),
        const SizedBox(height: 8),
        if (state.yesterdayApps.isEmpty)
          Text(l10n.noData,
              style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12))
        else
          /* Programs only: a list of programs cannot carry a row that is not a
           * program. What it cannot name is said under the figure above. */
          ...state.yesterdayPrograms
              .take(8)
              .map((AppUsage app) => Padding(
                padding: const EdgeInsets.symmetric(vertical: 3),
                child: Row(
                  children: <Widget>[
                    Expanded(
                      child: app.isService
                          ? Tooltip(
                              message: '${app.name}\n${l10n.servicesRowTooltip}',
                              child: Text(l10n.servicesRow,
                                  overflow: TextOverflow.ellipsis,
                                  style: const TextStyle(
                                      color: GexoColors.primaryText)),
                            )
                          : Text(app.name,
                              overflow: TextOverflow.ellipsis,
                              style: const TextStyle(
                                  color: GexoColors.primaryText)),
                    ),
                    /* Isolated: in an Arabic window this read "MB 271", the
                     * unit in front of the number it belongs to. */
                    Text(formatBytes(app.bytes).toString(),
                        /* intl also defines a TextDirection, so the name alone
                         * here is not the one the painter reads. */
                        textDirection: ui.TextDirection.ltr,
                        style: const TextStyle(color: GexoColors.secondaryText)),
                  ],
                ),
              )),
        const SizedBox(height: 24),
        Text(l10n.perProgramByHour,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
        const SizedBox(height: 6),
        if (state.appHours.isEmpty)
          Text(l10n.noData,
              style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12))
        else
          AppHourChart(
            apps: state.appHours,
            tickLabels: _hourTicks(state.appHours.first.hours, locale),
            rtl: rtl,
            rowHeight: 44,
            // The same maximum as the 24-hour chart above, so a column is the
            // same number of bytes in both pictures.
            axisMax: axisMaximumFor(state.last24Hours
                .fold<int>(0, (int m, TrafficBucket b) => b.total > m ? b.total : m)),
          ),
        ],
      ],
    );
  }
}
