import 'package:flutter/material.dart';

import '../app_state.dart';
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

    return ListView(
      padding: const EdgeInsets.all(16),
      children: <Widget>[
        Text(l10n.rectangleTitle,
            style: Theme.of(context)
                .textTheme
                .titleMedium
                ?.copyWith(color: GexoColors.primaryText)),
        const SizedBox(height: 8),
        /* Three groups rather than six equal rows. Six rows of equal weight read
         * as a list of toggles; these are three different questions — whether
         * the strip exists, where it sits, and what closing the window does —
         * and the grouping is the difference between a list and a decision. */
        groupTitle(l10n.groupStrip),
        // First, because it is the one that decides whether there is a rectangle
        // to configure at all.
        switchRow('rectangle_visible', l10n.showRectangle, l10n.showRectangleBody),
        const SizedBox(height: 16),
        groupTitle(l10n.groupWhere),
        switchRow('always_on_top', l10n.alwaysOnTop, l10n.alwaysOnTopBody),
        switchRow('on_desktop', l10n.onDesktop, l10n.onDesktopBody),
        switchRow(
          'click_through',
          l10n.clickThrough,
          // The switch's own description names the key that undoes it, unless
          // the key was already taken, in which case it says that instead.
          settings['hotkey_mouse_back'] == false
              ? l10n.clickThroughTaken
              : l10n.clickThroughBody,
        ),
        switchRow('hide_on_fullscreen', l10n.hideInFullscreen, l10n.hideInFullscreenBody),
        const SizedBox(height: 16),
        groupTitle(l10n.groupClosing),
        // What closing the window does. Off by default: closing the window
        // closes the app, and nothing of ours keeps running behind his back.
        switchRow('stay_after_exit', l10n.stayAfterExit, l10n.stayAfterExitBody),
        const SizedBox(height: 12),
        Text(
            // Ctrl+Alt+G is only a way back when the window can be closed and
            // the app kept running; with the default it cannot, so promising it
            // would be a key that does nothing.
            settings['stay_after_exit'] == true
                ? (settings['hotkey_dashboard'] == false
                    ? l10n.rectangleHotkeysTaken
                    : l10n.rectangleHotkeys)
                : l10n.rectangleHotkeysNoStay,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
        const SizedBox(height: 20),
        _AppearanceSection(state: widget.state),
      ],
    );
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
    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: <Widget>[
        Text(l10n.appearanceSection,
            style: Theme.of(context)
                .textTheme
                .titleMedium
                ?.copyWith(color: GexoColors.primaryText)),
        const SizedBox(height: 8),
        Text(l10n.stripShows,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
        for (final (StripView view, String label) in <(StripView, String)>[
          (StripView.figuresOnly, l10n.stripShowsFigures),
          (StripView.figuresAndProgram, l10n.stripShowsFiguresProgram),
          (StripView.all, l10n.stripShowsAll),
        ])
          RadioListTile<StripView>(
            value: view,
            groupValue: a.view,
            contentPadding: EdgeInsets.zero,
            dense: true,
            title: Text(label),
            onChanged: (StripView? chosen) {
              if (chosen == null) return;
              widget.state.saveAppearance(a.copyWith(view: chosen));
            },
          ),
        const SizedBox(height: 8),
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
            contentPadding: EdgeInsets.zero,
            dense: true,
            title: Text(label),
            onChanged: (BarStyle? chosen) {
              if (chosen == null) return;
              widget.state.saveAppearance(a.copyWith(bars: chosen));
            },
          ),
        const SizedBox(height: 8),
        Text(l10n.stripColours,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
        for (final (String key, String label) in <(String, String)>[
          ('background', l10n.colourBackground),
          ('text', l10n.colourText),
          ('down', l10n.colourDown),
          ('up', l10n.colourUp),
        ])
          Padding(
            padding: const EdgeInsets.only(top: 8),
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
        const SizedBox(height: 12),
        FilledButton(onPressed: _save, child: Text(l10n.appearanceSave)),
        /* The published page promised the first-run explanation would be
         * reopenable. There is no About screen and this needs none. */
        Align(
          alignment: AlignmentDirectional.centerStart,
          child: TextButton(
            onPressed: () => widget.state.reopenFirstRun(),
            child: Text(l10n.firstRunReopen),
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
    );
  }
}
