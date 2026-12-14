import 'package:flutter/material.dart';

import '../app_state.dart';
import '../build_info.dart';
import '../l10n/app_localizations.dart';
import '../theme/appearance.dart';
import '../theme/gexo_colors.dart';

/// How the rectangle behaves. He asked to choose between always on top and on
/// the desktop; the other two were constants in the native code with no screen
/// able to reach them.
class RectangleScreen extends StatefulWidget {
  const RectangleScreen({super.key, required this.state});

  final AppState state;

  @override
  State<RectangleScreen> createState() => _RectangleScreenState();
}

class _RectangleScreenState extends State<RectangleScreen> {
  @override
  void initState() {
    super.initState();
    /* Re-read the settings when the screen opens. The card's own close button
     * hides the rectangle by saving this setting, and the window can outlive
     * that moment, so a switch drawn from what the app read at launch would
     * claim the rectangle is showing when it is not. */
    widget.state.loadStatus();
  }

  @override
  Widget build(BuildContext context) {
    final AppState state = widget.state;
    final AppLocalizations l10n = AppLocalizations.of(context)!;
    final Map<String, dynamic> settings = state.rectangleSettings;

    Widget switchRow(String key, String title, String body) {
      return SwitchListTile(
        value: settings[key] == true,
        onChanged: (bool value) => state.setRectangleSetting(key, value),
        title: Text(title,
            style: const TextStyle(color: GexoColors.primaryText)),
        subtitle: Text(body,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
        contentPadding: EdgeInsets.zero,
      );
    }

    Widget groupTitle(String text) => Padding(
          padding: const EdgeInsets.only(bottom: 4),
          child: Text(text,
              style: Theme.of(context)
                  .textTheme
                  .titleSmall
                  ?.copyWith(color: GexoColors.primaryText)),
        );

    /* Four groups, in the order a person arrives with the question: where the
     * window is, how not to fight it, what it shows, and what closing it does.
     * The click-through switch is not one row among the placement rows: it is
     * the only control here that can take away the way to undo itself, so it
     * has its own group with the key that rescues it beside it. */
    final bool above = settings['always_on_top'] == true;
    final bool behind = settings['on_desktop'] == true;

    /* The header, then the groups. The header spans the pane in both layouts;
     * the groups are two lists because at a wide window they sit side by side:
     * what the strip looks like and how not to fight it on the right, what it
     * shows and what closing it does on the left. A single column 1411 pixels
     * tall in a 720 window scrolled, and a heading could land on the fold with
     * its own control below it. */
    final List<Widget> header = <Widget>[
        Text(l10n.rectangleTitle,
            style: Theme.of(context)
                .textTheme
                .titleMedium
                ?.copyWith(color: GexoColors.primaryText)),
        const SizedBox(height: 4),
        Text(l10n.stripScreenBody,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
        const SizedBox(height: 8),
    ];
    final List<Widget> left = <Widget>[
        groupTitle(l10n.groupWhereItIs),
        // First, because it decides whether there is a window to configure.
        switchRow('rectangle_visible', l10n.showRectangle, l10n.showRectangleBody),
        /* One decision with two values, not two switches that switch each other
         * off. Two switches that undo one another is a control that surprises
         * the person and a state that can disagree with itself. */
        Padding(
          padding: const EdgeInsets.only(top: 12),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: <Widget>[
              Text(l10n.whereItSits,
                  style: const TextStyle(color: GexoColors.primaryText)),
              const SizedBox(height: 8),
              SegmentedButton<bool>(
                showSelectedIcon: false,
                segments: <ButtonSegment<bool>>[
                  ButtonSegment<bool>(value: true, label: Text(l10n.placementAbove)),
                  ButtonSegment<bool>(value: false, label: Text(l10n.placementBehind)),
                ],
                selected: <bool>{above},
                onSelectionChanged: (Set<bool> choice) =>
                    state.setRectangleSetting(choice.first ? 'always_on_top' : 'on_desktop', true),
              ),
              const SizedBox(height: 4),
              Text(l10n.placementBody,
                  style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
              if (!above && !behind)
                Text(l10n.placementBehind,
                    style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
            ],
          ),
        ),
        switchRow('hide_on_fullscreen', l10n.hideInFullscreen, l10n.hideInFullscreenBody),
        const SizedBox(height: 8),
        // The line that says it can be moved and sized, and that it comes back
        // where he left it.
        Text(l10n.stripDragLine,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
        const SizedBox(height: 20),
        groupTitle(l10n.groupOutOfWay),
        switchRow(
          'click_through',
          l10n.clickThrough,
          settings['hotkey_mouse_back'] == false
              ? l10n.clickThroughTaken
              : l10n.clickThroughBody,
        ),
        const SizedBox(height: 8),
        Text(
            settings['stay_after_exit'] == true
                ? (settings['hotkey_dashboard'] == false
                    ? l10n.rectangleHotkeysTaken
                    : l10n.rectangleHotkeys)
                : l10n.rectangleHotkeysNoStay,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
        // The gap between the second and the third group. It stays here so the
        // narrow layout keeps its order.
        const SizedBox(height: 12),
        /* «عند الإغلاق» rides with this column rather than with «ماذا تعرض»:
         * the appearance form is the tallest thing on the screen and the other
         * column had room, so this is what lets both columns fit a 720 window
         * instead of the pane scrolling 393 pixels. */
        groupTitle(l10n.groupOnClose),
        switchRow('stay_after_exit', l10n.stayAfterExit, l10n.stayAfterExitBody),
        const SizedBox(height: 8),
        Text(l10n.quitStopsMeter,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
    ];
    final List<Widget> right = <Widget>[
        groupTitle(l10n.groupWhatItShows),
        _AppearanceSection(state: widget.state),
        const SizedBox(height: 20),
    ];
    return LayoutBuilder(builder: (BuildContext context, BoxConstraints c) {
      if (c.maxWidth < 900) {
        return ListView(
          padding: const EdgeInsets.all(16),
          children: <Widget>[...header, ...left, ...right],
        );
      }
      return SingleChildScrollView(
        padding: const EdgeInsets.all(16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: <Widget>[
            ...header,
            Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: <Widget>[
                Expanded(
                    child: Column(
                        crossAxisAlignment: CrossAxisAlignment.start,
                        children: left)),
                const SizedBox(width: 28),
                Expanded(
                    child: Column(
                        crossAxisAlignment: CrossAxisAlignment.start,
                        children: right)),
              ],
            ),
          ],
        ),
      );
    });
  }
}

/// What the strip shows, how its bars are drawn, and the four colours.
///
/// The colours are his to choose, and the one thing this must not do with that
/// freedom is let him choose a pair he cannot read: the core refuses such a pair
/// by number and names the two colours and the ratio they measured, and a
/// refused choice is not applied here either.
class _AppearanceSection extends StatefulWidget {
  const _AppearanceSection({required this.state});

  final AppState state;

  @override
  State<_AppearanceSection> createState() => _AppearanceSectionState();
}

class _AppearanceSectionState extends State<_AppearanceSection> {
  late final Map<String, TextEditingController> _fields = <String, TextEditingController>{
    'background': TextEditingController(),
    'text': TextEditingController(),
    'down': TextEditingController(),
    'up': TextEditingController(),
  };
  bool _loaded = false;
  String _refusal = '';
  bool _saved = false;

  @override
  void initState() {
    super.initState();
    _syncFromState();
  }

  void _syncFromState() {
    final Appearance a = widget.state.appearance;
    _fields['background']!.text = a.background;
    _fields['text']!.text = a.text;
    _fields['down']!.text = a.down;
    _fields['up']!.text = a.up;
    _loaded = true;
  }

  @override
  void dispose() {
    for (final TextEditingController c in _fields.values) {
      c.dispose();
    }
    super.dispose();
  }

  Appearance _current() {
    final Appearance a = widget.state.appearance;
    return a.copyWith(
      background: _fields['background']!.text.trim(),
      text: _fields['text']!.text.trim(),
      down: _fields['down']!.text.trim(),
      up: _fields['up']!.text.trim(),
    );
  }

  /// The core refuses with a code, never with a sentence: it does not know what
  /// language the window is in. "contrast:down_on_background:2.1:3.0" becomes
  /// the sentence a person reads, in Arabic or in English.
  String _refusalSentence(AppLocalizations l10n) {
    final List<String> parts = _refusal.split(':');
    if (parts.length == 4 && parts[0] == 'contrast') {
      return l10n.appearanceRefusedContrast(parts[2], parts[3]);
    }
    /* Anything else is a code this build does not know how to word. The code is
     * shown rather than swallowed: a refusal nobody can read is worse than a
     * refusal that looks unfinished. */
    return l10n.appearanceRefused(_refusal);
  }

  Future<void> _save() async {
    final String? refusal = await widget.state.saveAppearance(_current());
    if (!mounted) return;
    setState(() {
      _refusal = refusal ?? '';
      _saved = refusal == null;
      if (refusal == null) _syncFromState();
    });
  }

  @override
  Widget build(BuildContext context) {
    final AppLocalizations l10n = AppLocalizations.of(context)!;
    final Appearance a = widget.state.appearance;
    if (!_loaded) _syncFromState();
    /* The mode decides the strip, so this list may not offer a chart the mode
     * cannot draw. In the two modes without a chart the third option is gone,
     * and a stored «with chart» shows as the closest thing actually drawn; the
     * preference itself is kept, so going back to «حساب الشهر» brings the chart
     * back. Offering the option and then saying "no chart in this mode" under
     * it made the screen contradict itself. */
    final bool chartMode = widget.state.mode == 2;
    final List<(StripView, String)> views = <(StripView, String)>[
      (StripView.figuresOnly, l10n.stripShowsFigures),
      (StripView.figuresAndProgram, l10n.stripShowsFiguresProgram),
      if (chartMode) (StripView.all, l10n.stripShowsAll),
    ];
    final StripView shownView = !chartMode && a.view == StripView.all
        ? StripView.figuresAndProgram
        : a.view;
    /* One column, capped. At 1280 the rows used to stretch the full width, so
     * «الخلفية» sat at the right edge and its value at the extreme left with
     * only a divider pairing them; a label and its value 1100 pixels apart are
     * two facts, not one. The cap keeps the label, the swatch and the value
     * within one glance. */
    /* The Align is load-bearing: the list gives its children a tight width, so
     * a bare ConstrainedBox is clamped back to full width and the cap does
     * nothing. Loosening the constraint is what lets the column keep 460. */
    return Align(
      alignment: AlignmentDirectional.centerStart,
      child: ConstrainedBox(
      constraints: const BoxConstraints(maxWidth: 460),
      child: Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: <Widget>[
        /* No heading of its own: «ماذا تعرض» is the group and «ما يعرضه
         * الشريط» says what the radios change. A third heading between them
         * named the same thing twice and made one screen read as three. */
        Text(l10n.stripShows,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
        for (final (StripView view, String label) in views)
          RadioListTile<StripView>(
            value: view,
            groupValue: shownView,
            contentPadding: EdgeInsets.zero,
            dense: true,
            visualDensity: VisualDensity.compact,
            title: Text(label),
            onChanged: (StripView? chosen) {
              if (chosen == null) return;
              widget.state.saveAppearance(a.copyWith(view: chosen));
            },
          ),
        const SizedBox(height: 4),
        if (widget.state.mode != 2)
          Padding(
            padding: const EdgeInsets.only(bottom: 4),
            /* A disabled control that only works after changing another control
             * is a dead end; a sentence is not. The bars are drawn in one mode,
             * and this says so where the control would be. */
            child: Text(l10n.barsNoneInThisMode,
                style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
          )
        else
          Column(crossAxisAlignment: CrossAxisAlignment.start, children: <Widget>[
            Text(l10n.stripBars,
                style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
            for (final (BarStyle style, String label) in <(BarStyle, String)>[
              (BarStyle.columns, l10n.barsColumns),
              (BarStyle.slimColumns, l10n.barsSlim),
              (BarStyle.dots, l10n.barsDots),
            ])
              RadioListTile<BarStyle>(
                value: style,
                groupValue: a.bars,
                dense: true,
                visualDensity: VisualDensity.compact,
                title: Text(label),
                onChanged: (BarStyle? chosen) {
                  if (chosen == null) return;
                  widget.state.saveAppearance(a.copyWith(bars: chosen));
                },
              ),
          ]),
        const SizedBox(height: 4),
        Text(l10n.stripColours,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
        for (final (String key, String label) in <(String, String)>[
          ('background', l10n.colourBackground),
          ('text', l10n.colourText),
          ('down', l10n.colourDown),
          ('up', l10n.colourUp),
        ])
          Padding(
            padding: const EdgeInsets.only(top: 4),
            child: Row(
              children: <Widget>[
                SizedBox(
                  width: 16,
                  height: 16,
                  child: DecoratedBox(
                    decoration: BoxDecoration(
                      color: Color(hexToArgb(
                          _fields[key]!.text.trim().isEmpty
                              ? '#000000'
                              : _fields[key]!.text.trim())),
                      borderRadius: const BorderRadius.all(Radius.circular(3)),
                    ),
                  ),
                ),
                const SizedBox(width: 8),
                Expanded(
                  child: TextField(
                    controller: _fields[key],
                    /* A colour value is Latin and left to right in both
                     * languages: in an Arabic window the '#' was drawn at the
                     * wrong end ("F2F3F5#"), which is a colour that reads as a
                     * different string from the one that will be saved. */
                    textDirection: TextDirection.ltr,
                    textAlign: TextAlign.left,
                    decoration: InputDecoration(
                      labelText: label,
                      hintText: l10n.appearanceHint,
                      isDense: true,
                    ),
                    onChanged: (String _) => setState(() {}),
                  ),
                ),
              ],
            ),
          ),
        const SizedBox(height: 8),
        FilledButton(
            style: FilledButton.styleFrom(visualDensity: VisualDensity.compact),
            onPressed: _save,
            child: Text(l10n.appearanceSave)),
        /* The published page promised the first-run explanation would be
         * reopenable. There is no About screen and this needs none. */
        /* «كيف يعمل» and, beside it, which build this is. Two builds went out
         * overnight both numbered 0.1.2 and the only way to tell them apart was
         * what the interface looked like; the commit and the build time come
         * from the build itself, so they cannot go stale, and a build that
         * carried neither draws nothing rather than a blank slot. */
        Align(
          alignment: AlignmentDirectional.centerStart,
          child: Wrap(
            crossAxisAlignment: WrapCrossAlignment.center,
            children: <Widget>[
              TextButton(
                style: TextButton.styleFrom(
                    visualDensity: VisualDensity.compact,
                    padding: const EdgeInsets.symmetric(horizontal: 4)),
                onPressed: () => widget.state.reopenFirstRun(),
                child: Text(l10n.firstRunReopen),
              ),
              if (BuildInfo.label.isNotEmpty) ...<Widget>[
                const SizedBox(width: 8),
                Text(BuildInfo.label,
                    textDirection: TextDirection.ltr,
                    style: const TextStyle(
                        color: GexoColors.secondaryText, fontSize: 11)),
              ],
            ],
          ),
        ),
        if (_saved && _refusal.isEmpty)
          Padding(
            padding: const EdgeInsets.only(top: 8),
            child: Text(l10n.appearanceSaved,
                style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
          ),
        if (_refusal.isNotEmpty)
          Padding(
            padding: const EdgeInsets.only(top: 8),
            child: Text(_refusalSentence(l10n),
                style: const TextStyle(color: Color(0xFFFFB4A9), fontSize: 12)),
          ),
        ],
      ),
      ),
    );
  }
}
