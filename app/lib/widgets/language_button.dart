import 'package:flutter/material.dart';

/// The one control that carries both languages at once: it is labelled in the
/// language the window is not. That makes it the place where a missing font
/// face shows up first, so it is drawn by its own widget and captured on its
/// own in both modes.
class LanguageButton extends StatelessWidget {
  const LanguageButton({
    super.key,
    required this.localeCode,
    required this.onChanged,
  });

  /// The language the window is in now: "en" or "ar".
  final String localeCode;
  final ValueChanged<String> onChanged;

  @override
  Widget build(BuildContext context) {
    final bool arabic = localeCode == 'ar';
    return TextButton(
      onPressed: () => onChanged(arabic ? 'en' : 'ar'),
      child: Text(arabic ? 'English' : 'العربية'),
    );
  }
}
