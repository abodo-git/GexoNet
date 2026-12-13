import 'package:flutter/material.dart';

import '../app_state.dart';
import '../l10n/app_localizations.dart';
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

    return ListView(
      padding: const EdgeInsets.all(16),
      children: <Widget>[
        Text(l10n.rectangleTitle,
            style: Theme.of(context)
                .textTheme
                .titleMedium
                ?.copyWith(color: GexoColors.primaryText)),
        const SizedBox(height: 8),
        // First, because it is the one that decides whether there is a rectangle
        // to configure at all.
        switchRow('rectangle_visible', l10n.showRectangle, l10n.showRectangleBody),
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
      ],
    );
  }
}
