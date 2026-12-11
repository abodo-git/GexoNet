import 'package:flutter/material.dart';

import '../app_state.dart';
import '../core/models.dart';
import '../l10n/app_localizations.dart';
import '../format/units.dart';
import '../theme/gexo_colors.dart';

/// Which programs may use the network. The intent is stored here; applying it
/// to Windows Firewall is the administrator-gated step.
class RulesScreen extends StatelessWidget {
  const RulesScreen({super.key, required this.state});

  final AppState state;

  @override
  Widget build(BuildContext context) {
    final AppLocalizations l10n = AppLocalizations.of(context)!;
    final Map<int, RuleView> byApp = <int, RuleView>{
      for (final RuleView r in state.rules) r.appId: r,
    };

    return ListView(
      padding: const EdgeInsets.all(16),
      children: <Widget>[
        Text(l10n.networkAccess,
            style: Theme.of(context)
                .textTheme
                .titleMedium
                ?.copyWith(color: GexoColors.primaryText)),
        const SizedBox(height: 4),
        Text(
          l10n.blockingNote,
          style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12),
        ),
        const SizedBox(height: 8),
        Row(
          children: <Widget>[
            OutlinedButton.icon(
              onPressed: () => state.revertRules(),
              icon: const Icon(Icons.layers_clear, size: 18),
              label: Text(l10n.removeAllRules),
            ),
            const SizedBox(width: 12),
            if (state.lastRuleError != null)
              Expanded(
                child: Text(
                  state.lastRuleError!,
                  style: const TextStyle(color: Color(0xFFE57373), fontSize: 12),
                ),
              ),
          ],
        ),
        const SizedBox(height: 12),
        if (state.apps.isEmpty)
          Padding(
            padding: const EdgeInsets.symmetric(vertical: 24),
            child: Text(l10n.noPrograms,
                style: const TextStyle(color: GexoColors.secondaryText)),
          )
        else
          ...state.apps.map((AppUsage app) {
            final RuleView? rule = byApp[app.appId];
            final bool blocked = rule != null && rule.action == 1;
            return SwitchListTile(
              value: blocked,
              onChanged: (bool v) => state.setRule(appId: app.appId, blocked: v),
              title: Text(app.name,
                  overflow: TextOverflow.ellipsis,
                  style: const TextStyle(color: GexoColors.primaryText)),
              subtitle: Text(
                l10n.appToday(
                  formatBytes(app.bytes).toString(),
                  blocked ? l10n.blocked : l10n.allowed,
                ),
                style: const TextStyle(color: GexoColors.secondaryText),
              ),
            );
          }),
      ],
    );
  }
}
