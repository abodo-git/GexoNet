import 'package:flutter/material.dart';

import '../app_state.dart';
import '../format/units.dart';
import '../l10n/app_localizations.dart';
import '../theme/gexo_colors.dart';
import '../widgets/traffic_columns.dart';

/// How much was used yesterday, over the last day and over the week, and on
/// what. A history nobody can look at is the same as no history.
class HistoryScreen extends StatelessWidget {
  const HistoryScreen({super.key, required this.state});

  final AppState state;

  @override
  Widget build(BuildContext context) {
    final AppLocalizations l10n = AppLocalizations.of(context)!;
    final bool rtl = l10n.localeName == 'ar';

    return ListView(
      padding: const EdgeInsets.all(16),
      children: <Widget>[
        Text(l10n.history,
            style: Theme.of(context)
                .textTheme
                .titleMedium
                ?.copyWith(color: GexoColors.primaryText)),
        const SizedBox(height: 12),
        Text(l10n.totalYesterday(formatBytes(state.yesterdayBytes).toString()),
            style: const TextStyle(color: GexoColors.primaryText)),
        const SizedBox(height: 16),
        Text(l10n.last24Hours,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
        const SizedBox(height: 4),
        SizedBox(
          height: 72,
          width: double.infinity,
          child: TrafficColumns(buckets: state.last24Hours, rtl: rtl),
        ),
        const SizedBox(height: 20),
        Text(l10n.last7Days,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
        const SizedBox(height: 4),
        SizedBox(
          height: 72,
          width: double.infinity,
          child: TrafficColumns(buckets: state.last7Days, rtl: rtl),
        ),
      ],
    );
  }
}
