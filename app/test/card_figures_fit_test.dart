import 'dart:convert';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/l10n/app_localizations.dart';
import 'package:gexonet/widget_view.dart';

import 'support/fake_core.dart';

/// The width a string wants at the card's note size, in the card's own face.
Size _textSize(String text) {
  final TextPainter painter = TextPainter(
    text: TextSpan(text: text, style: const TextStyle(fontSize: 12)),
    textDirection: TextDirection.ltr,
  )..layout();
  final Size size = painter.size;
  painter.dispose();
  return size;
}

/// Whether the card's figures are drawn at their own size or squeezed to fit.
///
/// Each of the three blocks in the card's top row sits in a FittedBox that
/// scales down, so an over-full row does not overflow and does not wrap: it
/// draws the figures smaller than the size they were given. That is invisible in
/// a golden unless you know to look for it, and it is the difference between a
/// card that fits and a card that lies about its own type size.
///
/// This measures the two sizes: the box the block was given and the size its
/// text wanted. A child wider than its box was scaled down.
Future<void> _pumpCard(WidgetTester tester,
    {required String locale, Size size = const Size(320, 190)}) async {
  tester.view.physicalSize = size;
  tester.view.devicePixelRatio = 1.0;
  addTearDown(tester.view.reset);
  final FakeCore core = FakeCore(
      nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000);
  core.settings['locale'] = locale;
  core.settings['live'] = jsonEncode(<String, dynamic>{
    'down_bps': 42500000,
    'up_bps': 3100000,
    'top_app_bps': 18400000,
    'events': 1200,
    'bytes': 3000000000,
    'today_down_bytes': 2600000000,
    'today_up_bytes': 400000000,
    'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
    'top_name': 'chrome.exe',
  });
  await tester.pumpWidget(MaterialApp(
    localizationsDelegates: AppLocalizations.localizationsDelegates,
    supportedLocales: AppLocalizations.supportedLocales,
    home: WidgetCard(core: core, clock: () => DateTime(2026, 12, 11, 14, 30)),
  ));
  await tester.pump(const Duration(milliseconds: 200));
}

/// The blocks that were scaled down to fit, with the numbers behind each.
///
/// The peak note is allowed to be the one that gives way - it is a corner note
/// and the figures are what the card is for - so only the first two blocks, the
/// download and upload figures, are held to their own size.
List<String> _squeezed(WidgetTester tester) {
  final Finder boxes = find.byType(FittedBox);
  final List<String> squeezed = <String>[];
  for (int i = 0; i < boxes.evaluate().length; i++) {
    final Finder box = boxes.at(i);
    final Finder text = find.descendant(of: box, matching: find.byType(Text));
    if (text.evaluate().isEmpty) continue;
    final Size given = tester.getSize(box);
    final Size wanted = tester.getSize(text.first);
    final String label = (tester.widget<Text>(text.first)).data ?? '';
    print('block "$label": box ${given.width.toStringAsFixed(1)}, '
        'wanted ${wanted.width.toStringAsFixed(1)}');
    if (i < 2 && wanted.width > given.width + 0.5) {
      squeezed.add('"$label" wanted ${wanted.width.toStringAsFixed(1)} in '
          '${given.width.toStringAsFixed(1)}');
    }
  }
  return squeezed;
}

void main() {
  testWidgets('how wide the peak note would need to be, with a word', (WidgetTester tester) async {
    /* Measured before deciding: the card face has 64 px for the peak block when
     * the two figures are drawn at their own size, and the figure alone takes
     * most of it. */
    for (final List<String> candidate in <List<String>>[
      <String>['10.3 Kbps', '10.3 Kbps أعلى', '10.3 Kbps peak', '10.3 Kbps أعلى 30 دقيقة'],
    ]) {
      for (final String text in candidate) {
        final Size size = _textSize(text);
        print('candidate "$text": ${size.width.toStringAsFixed(1)} px at 12 px type');
      }
    }
    expect(tester.takeException(), isNull);
  });

  testWidgets('the compact card still lays out, where the split is not used', (WidgetTester tester) async {
    /* The 4:3 split is switched off in the compact layout, so the equal split
     * has to keep working there. A test that only guards the case that was
     * fixed would leave this one to be found by a person. */
    await _pumpCard(tester, locale: 'ar', size: const Size(180, 100));
    expect(tester.takeException(), isNull);
  });

  testWidgets('the card draws its figures at their own size in Arabic', (WidgetTester tester) async {
    await _pumpCard(tester, locale: 'ar');
    final List<String> squeezed = _squeezed(tester);
    expect(squeezed, isEmpty,
        reason: 'a figure was scaled down to fit its row: ${squeezed.join('; ')}');
  });

  testWidgets('the card draws its figures at their own size in English', (WidgetTester tester) async {
    await _pumpCard(tester, locale: 'en');
    final List<String> squeezed = _squeezed(tester);
    expect(squeezed, isEmpty,
        reason: 'a figure was scaled down to fit its row: ${squeezed.join('; ')}');
  });
}
