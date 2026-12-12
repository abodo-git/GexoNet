import 'package:flutter/material.dart';

import '../app_state.dart';
import '../l10n/app_localizations.dart';
import '../theme/gexo_colors.dart';

/// How the rectangle behaves. He asked to choose between always on top and on
/// the desktop; the other two were constants in the native code with no screen
/// able to reach them.
class RectangleScreen extends StatelessWidget {
  const RectangleScreen({super.key, required this.state});

  final AppState state;

  @override
  Widget build(BuildContext context) {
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
        Text(l10n.rectangle,
            style: Theme.of(context)
                .textTheme
                .titleMedium
                ?.copyWith(color: GexoColors.primaryText)),
        const SizedBox(height: 8),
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
        const SizedBox(height: 12),
        Text(
            settings['hotkey_dashboard'] == false
                ? l10n.rectangleHotkeysTaken
                : l10n.rectangleHotkeys,
            style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
      ],
    );
  }
}
