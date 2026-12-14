import 'dart:convert';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

/// Every sentence in English has to exist in Arabic.
///
/// The generated localizations fall back to the English string when a key is
/// missing from the Arabic file, so an English sentence added without its
/// Arabic counterpart builds, passes every other test, and shows up in an
/// Arabic window as English. That is the one thing an Arabic-first product
/// cannot ship, and nothing else in the suite looks at the arb files.
void main() {
  Map<String, String> strings(String path) {
    final Map<String, dynamic> raw =
        jsonDecode(File(path).readAsStringSync()) as Map<String, dynamic>;
    return <String, String>{
      for (final MapEntry<String, dynamic> entry in raw.entries)
        // "@key" entries are metadata for the generator, not text.
        if (!entry.key.startsWith('@')) entry.key: entry.value as String,
    };
  }

  test('the Arabic file has every sentence the English file has', () {
    final Map<String, String> en = strings('lib/l10n/app_en.arb');
    final Map<String, String> ar = strings('lib/l10n/app_ar.arb');

    final List<String> missing = <String>[
      for (final String key in en.keys)
        if (!ar.containsKey(key)) key,
    ];
    expect(missing, isEmpty,
        reason: 'these keys would show English words in an Arabic window: $missing');

    final List<String> extra = <String>[
      for (final String key in ar.keys)
        if (!en.containsKey(key)) key,
    ];
    expect(extra, isEmpty,
        reason: 'these keys are in Arabic only and can never be drawn: $extra');
  });

  test('no Arabic sentence is empty or still English', () {
    final Map<String, String> en = strings('lib/l10n/app_en.arb');
    final Map<String, String> ar = strings('lib/l10n/app_ar.arb');

    for (final MapEntry<String, String> entry in ar.entries) {
      expect(entry.value.trim(), isNotEmpty, reason: '${entry.key} is empty');
      /* Identical text is allowed only where the sentence has no words: a
       * symbol, a number, a product name. Anything with letters that reads the
       * same in both files was copied and never translated. */
      /* Placeholders are not words: "{period} {bytes}" is a pattern, and the
       * same pattern in both files is correct. */
      final String withoutPlaceholders = entry.value.replaceAll(RegExp(r'\{\w+\}'), ' ');
      final bool hasLetters = RegExp(r'[A-Za-z]{3,}').hasMatch(withoutPlaceholders);
      /* A single token with no spaces is a name ("GexoNet"), not a sentence:
       * it is the same in both files on purpose. */
      /* A value with no whitespace is a name or a token, not a sentence:
       * "GexoNet", or a format hint like "#RRGGBB". A forgotten single English
       * word ("Blocked") is still caught, because it is letters only. */
      final bool isName = !withoutPlaceholders.trim().contains(' ') &&
          (RegExp(r'^\s*[A-Za-z][A-Za-z0-9_.+-]*\s*$').hasMatch(withoutPlaceholders) ||
              RegExp(r'[^A-Za-z]').hasMatch(withoutPlaceholders));
      if (hasLetters && !isName) {
        expect(entry.value, isNot(equals(en[entry.key])),
            reason: '${entry.key} is the English sentence in the Arabic file');
      }
      /* A placeholder the English sentence has and the Arabic one lost is a
       * sentence with a hole in it: "{bytes}" missing means the figure is
       * never drawn. */
      final Set<String> enPlaceholders =
          RegExp(r'\{(\w+)\}').allMatches(en[entry.key] ?? '').map((Match m) => m[1]!).toSet();
      final Set<String> arPlaceholders =
          RegExp(r'\{(\w+)\}').allMatches(entry.value).map((Match m) => m[1]!).toSet();
      expect(arPlaceholders, equals(enPlaceholders),
          reason: '${entry.key} lost or gained a placeholder');
    }
  });
}
