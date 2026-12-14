/// Which build this is, read from the build itself.
///
/// Two builds went out overnight both numbered 0.1.2, and the only way to tell
/// them apart was what the interface looked like. The version number cannot fix
/// that until there are tags, so the short commit and the build time travel with
/// the build: CI passes them as compile-time defines, and nothing here is a
/// hand-edited constant that can go stale.
///
/// An empty commit means the build carried neither - a plain local `flutter run`
/// - and then nothing is drawn at all rather than a placeholder that reads as
/// information.
class BuildInfo {
  const BuildInfo._();

  static const String commit = String.fromEnvironment('GX_COMMIT');
  static const String builtAt = String.fromEnvironment('GX_BUILD_TIME');

  /// What the settings pane draws, or '' when the build says nothing.
  static String get label => describe(commit, builtAt);

  /// `a1b2c3d · 2026-12-14 06:20 UTC`, from whatever the build was given.
  static String describe(String commit, String builtAt) {
    final String short = commit.length > 7 ? commit.substring(0, 7) : commit;
    if (short.isEmpty) return '';
    final String when = _readable(builtAt);
    return when.isEmpty ? short : '$short · $when';
  }

  static String _readable(String builtAt) {
    if (builtAt.isEmpty) return '';
    final DateTime? parsed = DateTime.tryParse(builtAt);
    if (parsed == null) return builtAt;
    String two(int v) => v.toString().padLeft(2, '0');
    final String stamp = '${parsed.year}-${two(parsed.month)}-${two(parsed.day)} '
        '${two(parsed.hour)}:${two(parsed.minute)}';
    // Minutes and a zone: a build time to the second is noise on a label.
    if (parsed.isUtc) return '$stamp UTC';
    final int minutes = parsed.timeZoneOffset.inMinutes;
    final String sign = minutes.isNegative ? '-' : '+';
    final int abs = minutes.abs();
    return '$stamp $sign${two(abs ~/ 60)}:${two(abs % 60)}';
  }
}
