import 'package:flutter/material.dart';

import '../app_state.dart';
import '../core/models.dart';
import '../l10n/app_localizations.dart';
import '../format/units.dart';
import '../theme/gexo_colors.dart';

/// Daily and monthly budgets. The evaluator that fires them lives in the core
/// and is tested there; this screen only decides what the budget is.
class LimitsScreen extends StatelessWidget {
  const LimitsScreen({super.key, required this.state});

  final AppState state;

  @override
  Widget build(BuildContext context) {
    final AppLocalizations l10n = AppLocalizations.of(context)!;
    return ListView(
      padding: const EdgeInsets.all(16),
      children: <Widget>[
        Row(
          children: <Widget>[
            // The heading takes what is left of the row instead of its natural
            // width, so Windows' largest text size wraps it rather than pushing
            // the add button off the edge.
            Expanded(
              child: Text(l10n.limits,
                  style: Theme.of(context)
                      .textTheme
                      .titleMedium
                      ?.copyWith(color: GexoColors.primaryText)),
            ),
            const SizedBox(width: 12),
            /* The button takes what is left rather than its natural width: at
             * 225 percent its label alone is wider than a narrow window, and
             * the header row overflowed by 48 pixels. */
            /* The button takes what is left rather than its natural width: at
             * 225 percent its label alone is wider than a narrow window, and
             * the header row overflowed by 48 pixels. Its label wraps rather
             * than being clipped or shrunk. */
            Flexible(
              child: FilledButton.icon(
                onPressed: () => _addDialog(context),
                icon: const Icon(Icons.add, size: 18),
                label: Text(l10n.addLimit),
              ),
            ),
          ],
        ),
        /* One line, once, when this launch changed a setting the person chose:
         * a total limit set to block became a warning, because a total limit
         * cannot block. It says GexoNet changed it, not the person, and where
         * blocking actually lives. */
        if (state.limitBlockMigrated) ...<Widget>[
          const SizedBox(height: 12),
          Text(l10n.limitBlockMigrated,
              style: const TextStyle(color: GexoColors.up, fontSize: 12)),
        ],
        const SizedBox(height: 12),
        if (state.limits.isEmpty)
          Padding(
            padding: const EdgeInsets.symmetric(vertical: 24),
            /* What a limit is, not only that there is none: the empty screen is
             * where a person learns what the screen is for. */
            child: Text(l10n.limitsNoneBody,
                style: const TextStyle(color: GexoColors.secondaryText)),
          )
        else
          ...state.limits.map((LimitView limit) => Card(
                color: const Color(0xFF23262B),
                child: ListTile(
                  title: Text(
                    l10n.limitSummary(
                      // A program limit names its program: the row is the one
                      // place a person can still tell which limit is which when
                      // a notice says "that program" about an old event.
                      /* The phrase is a migration artefact, not a fallback in
                       * use. A program limit cannot be created without a
                       * program: the picker lists only recorded programs and
                       * the core refuses scope 1 with no app id, and a recorded
                       * program always has a name (the exe's own when it has no
                       * version strings). So every row written from version 4
                       * on carries a name, and only a row written before that
                       * column existed reads as «برنامج بعينه».
                       *
                       * The one way the phrase could come back after version 4
                       * is a limit pointing at an app row that no longer
                       * exists. It cannot: nothing in the store deletes from
                       * apps - not a cleanup, not an uninstall, not a rollup
                       * rebuild - and deleting a limit deletes the limit, not
                       * the program's row. So the join always finds its row. */
                      limit.scope == 1
                          ? (limit.appName.isNotEmpty
                              ? limit.appName
                              : l10n.limitScopeProgram)
                          : (limit.period == 0 ? l10n.daily : l10n.monthly),
                      // The size is a Latin run inside an Arabic sentence:
                      // unisolated it reorders and the row reads "GB 40".
                      '\u2066${formatBytes(limit.bytes)}\u2069',
                    ),
                    style: const TextStyle(color: GexoColors.primaryText),
                  ),
                  subtitle: Text(
                    /* A limit on the whole line can only warn, so naming the
                     * action on its row states the only possible value as if it
                     * were information - and after the migration every total
                     * limit says the same thing there. The action is named only
                     * where there is a choice to report. */
                    (limit.scope == 0
                            ? l10n.limitWarnOnly('${limit.warnPercent}')
                            : l10n.limitDetail(
                                '${limit.warnPercent}',
                                limit.onReach == 2
                                    ? l10n.actionBlock
                                    : limit.onReach == 1
                                        ? l10n.actionAlert
                                        : l10n.actionNone,
                              )) +
                        (limit.period == 1
                            ? '  -  ${l10n.billingDay('${limit.anchorDay}')}'
                            : ''),
                    style: const TextStyle(color: GexoColors.secondaryText),
                  ),
                  trailing: IconButton(
                    tooltip: l10n.remove,
                    icon: const Icon(Icons.delete_outline, color: GexoColors.secondaryText),
                    onPressed: () => state.deleteLimit(limit.id),
                  ),
                ),
              )),
      ],
    );
  }

  Future<void> _addDialog(BuildContext context) async {
    final AppLocalizations l10n = AppLocalizations.of(context)!;
    int period = 0;
    int onReach = 1;
    int scope = 0;
    int appId = 0;
    // The core's own sentence when it refuses the budget, shown in the dialog
    // and left there until the value is corrected.
    String? refusal;
    final TextEditingController budget = TextEditingController(text: '5');
    final TextEditingController warn = TextEditingController(text: '80');

    await showDialog<void>(
      context: context,
      builder: (BuildContext ctx) => StatefulBuilder(
        builder: (BuildContext ctx, StateSetter setLocal) => AlertDialog(
          title: Text(l10n.newLimit),
          content: Column(
            mainAxisSize: MainAxisSize.min,
            children: <Widget>[
              /* Which limit this is. A limit on one program is the only kind
               * that can block, because the core applies the block to the
               * limit's own program. */
              SegmentedButton<int>(
                segments: <ButtonSegment<int>>[
                  ButtonSegment<int>(value: 0, label: Text(l10n.limitScopeLine)),
                  ButtonSegment<int>(value: 1, label: Text(l10n.limitScopeProgram)),
                ],
                selected: <int>{scope},
                onSelectionChanged: (Set<int> v) => setLocal(() {
                  scope = v.first;
                  if (scope == 0) onReach = 1;
                }),
              ),
              const SizedBox(height: 12),
              if (scope == 1) ...<Widget>[
                if (state.apps.isEmpty)
                  Text(l10n.limitNoPrograms,
                      style: const TextStyle(
                          color: GexoColors.secondaryText, fontSize: 12))
                else
                  DropdownButton<int>(
                    isExpanded: true,
                    hint: Text(l10n.limitChooseProgram),
                    value: appId == 0 ? null : appId,
                    items: <DropdownMenuItem<int>>[
                      for (final AppUsage app in state.apps)
                        if (!app.isUnattributed)
                          DropdownMenuItem<int>(
                              value: app.appId, child: Text(app.name)),
                    ],
                    onChanged: (int? v) => setLocal(() => appId = v ?? 0),
                  ),
                const SizedBox(height: 12),
              ],
              Row(
                children: <Widget>[
                  Text(l10n.budgetGb),
                  const SizedBox(width: 12),
                  SizedBox(
                    width: 90,
                    child: TextField(controller: budget, keyboardType: TextInputType.number),
                  ),
                  const SizedBox(width: 12),
                  Text(l10n.warnPercent),
                  const SizedBox(width: 8),
                  SizedBox(
                    width: 70,
                    child: TextField(controller: warn, keyboardType: TextInputType.number),
                  ),
                ],
              ),
              const SizedBox(height: 12),
              SegmentedButton<int>(
                segments: <ButtonSegment<int>>[
                  ButtonSegment<int>(value: 0, label: Text(l10n.daily)),
                  ButtonSegment<int>(value: 1, label: Text(l10n.monthly)),
                ],
                selected: <int>{period},
                onSelectionChanged: (Set<int> v) => setLocal(() => period = v.first),
              ),
              const SizedBox(height: 12),
              /* «حجب» appears only where it can happen. A limit on the whole
               * line has no program to block, so choosing block there recorded
               * block_failed and blocked nothing: a control that promises an
               * action it cannot take is worse than a missing feature. */
              if (scope == 0)
                Text(l10n.totalLimitWarnsOnly,
                    style: const TextStyle(
                        color: GexoColors.secondaryText, fontSize: 12))
              else
                SegmentedButton<int>(
                  segments: <ButtonSegment<int>>[
                    ButtonSegment<int>(value: 1, label: Text(l10n.alert)),
                    ButtonSegment<int>(value: 2, label: Text(l10n.block)),
                  ],
                  selected: <int>{onReach},
                  onSelectionChanged: (Set<int> v) => setLocal(() => onReach = v.first),
                ),
              const SizedBox(height: 8),
              if (refusal != null) ...<Widget>[
                const SizedBox(height: 12),
                /* The core names the field and both bounds. The window shows
                 * that sentence as it comes: it knows the rule, this screen does
                 * not, and inventing a second wording would be a second place to
                 * be wrong. */
                Text(
                  refusal!,
                  style: const TextStyle(color: GexoColors.up),
                ),
              ],
            ],
          ),
          actions: <Widget>[
            TextButton(onPressed: () => Navigator.pop(ctx), child: Text(l10n.cancel)),
            FilledButton(
              onPressed: () async {
                final double gb = double.tryParse(budget.text) ?? 0;
                final int percent = int.tryParse(warn.text) ?? 80;
                if (gb <= 0) {
                  setLocal(() => refusal = l10n.limitRefused);
                  return;
                }
                /* The dialog stays open on a refusal, with what was typed still
                 * in the fields: a budget that was not stored must not look
                 * stored. */
                if (scope == 1 && appId == 0) {
                  setLocal(() => refusal = l10n.limitChooseProgram);
                  return;
                }
                final String? refused = await state.addLimit(
                  period: period,
                  bytes: (gb * 1000 * 1000 * 1000).round(),
                  warnPercent: percent.clamp(1, 100),
                  onReach: onReach,
                  scope: scope,
                  appId: appId,
                );
                if (refused == null) {
                  if (ctx.mounted) Navigator.pop(ctx);
                  return;
                }
                setLocal(() => refusal = refused);
              },
              child: Text(l10n.save),
            ),
          ],
        ),
      ),
    );
  }
}
