import 'package:flutter/material.dart';

import '../app_state.dart';
import '../core/models.dart';
import '../format/units.dart';
import '../theme/gexo_colors.dart';

/// Daily and monthly budgets. The evaluator that fires them lives in the core
/// and is tested there; this screen only decides what the budget is.
class LimitsScreen extends StatelessWidget {
  const LimitsScreen({super.key, required this.state});

  final AppState state;

  @override
  Widget build(BuildContext context) {
    return ListView(
      padding: const EdgeInsets.all(16),
      children: <Widget>[
        Row(
          children: <Widget>[
            Text('Limits',
                style: Theme.of(context)
                    .textTheme
                    .titleMedium
                    ?.copyWith(color: GexoColors.primaryText)),
            const Spacer(),
            FilledButton.icon(
              onPressed: () => _addDialog(context),
              icon: const Icon(Icons.add, size: 18),
              label: const Text('Add limit'),
            ),
          ],
        ),
        const SizedBox(height: 12),
        if (state.limits.isEmpty)
          const Padding(
            padding: EdgeInsets.symmetric(vertical: 24),
            child: Text('No limits yet', style: TextStyle(color: GexoColors.secondaryText)),
          )
        else
          ...state.limits.map((LimitView limit) => Card(
                color: const Color(0xFF23262B),
                child: ListTile(
                  title: Text(
                    '${limit.period == 0 ? 'Daily' : 'Monthly'} ${formatBytes(limit.bytes)}',
                    style: const TextStyle(color: GexoColors.primaryText),
                  ),
                  subtitle: Text(
                    'Warn at ${limit.warnPercent} percent  -  '
                    '${limit.onReach == 2 ? 'block when reached' : limit.onReach == 1 ? 'alert when reached' : 'no action'}'
                    '${limit.period == 1 ? '  -  billing day ${limit.anchorDay}' : ''}',
                    style: const TextStyle(color: GexoColors.secondaryText),
                  ),
                  trailing: IconButton(
                    tooltip: 'Remove',
                    icon: const Icon(Icons.delete_outline, color: GexoColors.secondaryText),
                    onPressed: () => state.deleteLimit(limit.id),
                  ),
                ),
              )),
      ],
    );
  }

  Future<void> _addDialog(BuildContext context) async {
    int period = 0;
    int onReach = 1;
    final TextEditingController budget = TextEditingController(text: '5');
    final TextEditingController warn = TextEditingController(text: '80');

    await showDialog<void>(
      context: context,
      builder: (BuildContext ctx) => StatefulBuilder(
        builder: (BuildContext ctx, StateSetter setLocal) => AlertDialog(
          title: const Text('New limit'),
          content: Column(
            mainAxisSize: MainAxisSize.min,
            children: <Widget>[
              Row(
                children: <Widget>[
                  const Text('Budget, GB'),
                  const SizedBox(width: 12),
                  SizedBox(
                    width: 90,
                    child: TextField(controller: budget, keyboardType: TextInputType.number),
                  ),
                  const SizedBox(width: 12),
                  const Text('Warn, percent'),
                  const SizedBox(width: 8),
                  SizedBox(
                    width: 70,
                    child: TextField(controller: warn, keyboardType: TextInputType.number),
                  ),
                ],
              ),
              const SizedBox(height: 12),
              SegmentedButton<int>(
                segments: const <ButtonSegment<int>>[
                  ButtonSegment<int>(value: 0, label: Text('Daily')),
                  ButtonSegment<int>(value: 1, label: Text('Monthly')),
                ],
                selected: <int>{period},
                onSelectionChanged: (Set<int> v) => setLocal(() => period = v.first),
              ),
              const SizedBox(height: 12),
              SegmentedButton<int>(
                segments: const <ButtonSegment<int>>[
                  ButtonSegment<int>(value: 1, label: Text('Alert')),
                  ButtonSegment<int>(value: 2, label: Text('Block')),
                ],
                selected: <int>{onReach},
                onSelectionChanged: (Set<int> v) => setLocal(() => onReach = v.first),
              ),
            ],
          ),
          actions: <Widget>[
            TextButton(onPressed: () => Navigator.pop(ctx), child: const Text('Cancel')),
            FilledButton(
              onPressed: () {
                final double gb = double.tryParse(budget.text) ?? 0;
                final int percent = int.tryParse(warn.text) ?? 80;
                if (gb > 0) {
                  state.addLimit(
                    period: period,
                    bytes: (gb * 1000 * 1000 * 1000).round(),
                    warnPercent: percent.clamp(1, 100),
                    onReach: onReach,
                  );
                }
                Navigator.pop(ctx);
              },
              child: const Text('Save'),
            ),
          ],
        ),
      ),
    );
  }
}
