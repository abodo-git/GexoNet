import 'package:flutter/material.dart';

import '../app_state.dart';
import '../l10n/app_localizations.dart';
import '../theme/gexo_colors.dart';

/// The screen a person meets once, instead of a dashboard of zeros.
///
/// A dialog over a screen of zeros still leaves the zeros behind it, so this is
/// the dashboard's own body: the rail stays visible, and the person learns where
/// things live while answering one question. The three cards are the three
/// modes; the two lines under them are the two facts a figure cannot state for
/// itself - where the strip is, and what closing does.
class FirstRunBody extends StatefulWidget {
  const FirstRunBody({super.key, required this.state});

  final AppState state;

  @override
  State<FirstRunBody> createState() => _FirstRunBodyState();
}

class _FirstRunBodyState extends State<FirstRunBody> {
  int? _chosen;

  /// The second step, for «الباقي» only: choosing it promises to show what is
  /// left, and that promise cannot be kept until the app knows the package.
  bool _askingPackage = false;
  final TextEditingController _gb = TextEditingController();
  final TextEditingController _day = TextEditingController(text: '1');
  String? _packageError;

  @override
  void dispose() {
    _gb.dispose();
    _day.dispose();
    super.dispose();
  }

  Future<void> _start() async {
    final int? chosen = _chosen;
    if (chosen == null) return;
    if (chosen == 1) {
      setState(() => _askingPackage = true);
      return;
    }
    await widget.state.completeFirstRun(chosen);
  }

  Future<void> _savePackage() async {
    final double? gb = double.tryParse(_gb.text.trim());
    final int? day = int.tryParse(_day.text.trim());
    if (gb == null || gb <= 0 || day == null || day < 1 || day > 31) {
      setState(() => _packageError = AppLocalizations.of(context)!.packageRenewsHint);
      return;
    }
    final String? refusal = await widget.state.addLimit(
      period: 1, // a month
      bytes: (gb * 1000 * 1000 * 1000).round(),
      warnPercent: 80,
      onReach: 2,
      anchorDay: day,
    );
    if (!mounted) return;
    if (refusal != null) {
      setState(() => _packageError = refusal);
      return;
    }
    await widget.state.completeFirstRun(1);
  }

  Future<void> _skipPackage() async => widget.state.completeFirstRun(1);

  @override
  Widget build(BuildContext context) {
    final AppLocalizations l10n = AppLocalizations.of(context)!;
    return ListView(
      padding: const EdgeInsets.all(24),
      children: _askingPackage ? _package(l10n) : _question(l10n),
    );
  }

  List<Widget> _question(AppLocalizations l10n) {
    /* The fourth line is the measured size, not a guess: the month mode draws
     * its chart from 260 by 150 and the other two draw none at all, which is a
     * designed state and not a squeezed one. */
    final List<(int, String, String, String, String)> modes =
        <(int, String, String, String, String)>[
      (0, l10n.modeSlowName, l10n.modeSlowLine, l10n.modeSlowLeaves,
          l10n.modeNoChartSize),
      (1, l10n.modeLeftName, l10n.modeLeftLine, l10n.modeLeftLeaves,
          l10n.modeNoChartSize),
      (2, l10n.modeMonthName, l10n.modeMonthLine, l10n.modeMonthLeaves,
          l10n.modeMonthChartSize),
    ];
    return <Widget>[
      Text(l10n.firstRunQuestion,
          style: Theme.of(context)
              .textTheme
              .titleLarge
              ?.copyWith(color: GexoColors.primaryText)),
      const SizedBox(height: 8),
      Text(l10n.firstRunIntro,
          style: const TextStyle(color: GexoColors.secondaryText, fontSize: 13)),
      const SizedBox(height: 16),
      for (final (int value, String name, String line, String leaves,
              String size) in modes)
        Padding(
          padding: const EdgeInsets.only(bottom: 8),
          child: _ModeCard(
            name: name,
            line: line,
            leaves: leaves,
            size: size,
            selected: _chosen == value,
            onTap: () => setState(() => _chosen = value),
          ),
        ),
      const SizedBox(height: 8),
      Text(l10n.firstRunWhere,
          style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
      const SizedBox(height: 4),
      Text(l10n.firstRunClosing,
          style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
      const SizedBox(height: 16),
      Row(
        children: <Widget>[
          FilledButton(
            onPressed: _chosen == null ? null : _start,
            child: Text(l10n.firstRunStart),
          ),
          const SizedBox(width: 12),
          Flexible(
            child: Text(l10n.firstRunChangeLater,
                style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
          ),
        ],
      ),
    ];
  }

  List<Widget> _package(AppLocalizations l10n) {
    return <Widget>[
      Text(l10n.firstRunPackageTitle,
          style: Theme.of(context)
              .textTheme
              .titleLarge
              ?.copyWith(color: GexoColors.primaryText)),
      const SizedBox(height: 8),
      Text(l10n.firstRunPackageBody,
          style: const TextStyle(color: GexoColors.secondaryText, fontSize: 13)),
      const SizedBox(height: 16),
      TextField(
        controller: _gb,
        keyboardType: TextInputType.number,
        textDirection: TextDirection.ltr,
        textAlign: TextAlign.end,
        decoration: InputDecoration(labelText: l10n.packageGb, isDense: true),
      ),
      const SizedBox(height: 12),
      TextField(
        controller: _day,
        keyboardType: TextInputType.number,
        textDirection: TextDirection.ltr,
        /* The hint says "leave it at 1", so the field opens holding 1 and the
         * figure sits at the edge nearest its label instead of the far one. */
        textAlign: TextAlign.end,
        decoration: InputDecoration(
          labelText: l10n.packageRenewsOn,
          helperText: l10n.packageRenewsHint,
          isDense: true,
        ),
      ),
      if (_packageError != null) ...<Widget>[
        const SizedBox(height: 8),
        Text(_packageError!,
            style: const TextStyle(color: Color(0xFFFFB4A9), fontSize: 12)),
      ],
      const SizedBox(height: 16),
      Wrap(
        spacing: 12,
        runSpacing: 8,
        crossAxisAlignment: WrapCrossAlignment.center,
        children: <Widget>[
          FilledButton(onPressed: _savePackage, child: Text(l10n.appearanceSave)),
          TextButton(onPressed: _skipPackage, child: Text(l10n.firstRunSkip)),
        ],
      ),
      const SizedBox(height: 8),
      Text(l10n.firstRunSkipNote,
          style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
    ];
  }
}

class _ModeCard extends StatelessWidget {
  const _ModeCard({
    required this.name,
    required this.line,
    required this.leaves,
    required this.size,
    required this.selected,
    required this.onTap,
  });

  final String name;
  final String line;
  final String leaves;
  final String size;
  final bool selected;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    return InkWell(
      onTap: onTap,
      borderRadius: const BorderRadius.all(Radius.circular(10)),
      child: Container(
        padding: const EdgeInsets.all(12),
        decoration: BoxDecoration(
          color: GexoColors.cardBackground,
          borderRadius: const BorderRadius.all(Radius.circular(10)),
          border: Border.all(
            color: selected ? GexoColors.down : Colors.transparent,
            width: 2,
          ),
        ),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: <Widget>[
            Row(
              children: <Widget>[
                /* A radio, not a checkbox and not a checkbox-shaped icon: one
                 * of these three can be chosen, and the settings screen's mode
                 * row uses the same control. The first screen anyone sees must
                 * not teach a shape the next screen contradicts. */
                Radio<bool>(
                  value: true,
                  groupValue: selected,
                  onChanged: (_) => onTap(),
                  visualDensity: VisualDensity.compact,
                  materialTapTargetSize: MaterialTapTargetSize.shrinkWrap,
                ),
                const SizedBox(width: 8),
                Text(name,
                    style: const TextStyle(
                        color: GexoColors.primaryText, fontSize: 15, fontWeight: FontWeight.w600)),
              ],
            ),
            const SizedBox(height: 4),
            Text(line, style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
            const SizedBox(height: 2),
            Text(leaves, style: const TextStyle(color: GexoColors.secondaryText, fontSize: 11)),
            const SizedBox(height: 2),
            Text(size,
                style: const TextStyle(color: GexoColors.secondaryText, fontSize: 11)),
          ],
        ),
      ),
    );
  }
}
