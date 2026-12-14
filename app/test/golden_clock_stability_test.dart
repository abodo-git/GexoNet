import 'dart:io' show Platform;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart' show FontLoader, rootBundle;
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/main.dart';

import 'support/fake_core.dart';

/// The same screen on two different days, compared by layout.
///
/// A golden pins one clock, so a screen whose *layout* moves with the day
/// passes today and fails tomorrow with a pixel diff nobody can read. This
/// renders the dashboard and the strip at two pinned clocks and compares every
/// box's position and size: the words may change with the day (a total, a
/// date), the places they sit may not.
Future<void> loadFonts() async {
  final FontLoader latin = FontLoader('GexoLatin')
    ..addFont(rootBundle.load('assets/fonts/IBMPlexSans-Regular.ttf'));
  final FontLoader arabic = FontLoader('GexoArabic')
    ..addFont(rootBundle.load('assets/fonts/IBMPlexSansArabic-Regular.ttf'));
  await latin.load();
  await arabic.load();
}

void main() {
  // Once, before any tree exists: loading a face schedules a relayout, and a
  // relayout after the tree is gone fails the next test for the wrong reason.
  setUpAll(loadFonts);

  /// Every laid-out box, as "type x,y wxh", in paint order.
  List<String> geometry(WidgetTester tester) {
    final List<String> out = <String>[];
    /* Every element in the tree, not find.byType(Widget): a finder matches the
     * exact runtime type, so that finder found nothing and the comparison
     * passed on two empty lists. */
    for (final Element e in tester.allElements) {
      /* Text boxes are left out: their width is their words, and a tick label
       * that says "Wed" one week and "Mon" the next is a different width by a
       * fraction of a pixel. What must not move is the frame around them. */
      if (e.widget is Text || e.widget is RichText) continue;
      final RenderObject? render = e.renderObject;
      if (render is! RenderBox || !render.hasSize) continue;
      final Offset at = render.localToGlobal(Offset.zero);
      out.add('${e.widget.runtimeType} '
          '${at.dx.toStringAsFixed(1)},${at.dy.toStringAsFixed(1)} '
          '${render.size.width.toStringAsFixed(1)}x${render.size.height.toStringAsFixed(1)}');
    }
    return out;
  }

  /// Every string on screen, so the test can prove the two days really are
  /// different days: a comparison of two identical screens proves nothing.
  List<String> words(WidgetTester tester) => <String>[
        for (final Element e in find.byType(Text).evaluate())
          if ((e.widget as Text).data != null) (e.widget as Text).data!,
      ];

  Future<List<String>> at(WidgetTester tester, String locale, DateTime clock,
      {String? open}) async {
    /* Both clocks pinned: the core's fixture and the window's own clock. With
     * only the core's pinned, the window asks for windows around the real
     * today and both renders come back identical, which proves nothing. */
    final AppState state = AppState(FakeCore(
      nowSeconds: clock.millisecondsSinceEpoch ~/ 1000,
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3100000000},
      ],
    ), clock: () => clock);
    await state.loadStatus();
    await state.refresh();
    state.localeCode = locale;
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    if (open != null) {
      // The rail's destination: the same word is also the screen's own title.
      await tester.tap(find.text(open).first);
      await tester.pumpAndSettle();
    }
    return geometry(tester);
  }

  for (final String locale in <String>['en', 'ar']) {
    final String history = locale == 'ar' ? 'السجل' : 'History';
    testWidgets('the $locale history lays out the same on two days',
        skip: !Platform.isLinux, (WidgetTester tester) async {
      tester.view.physicalSize = const Size(900, 560);
      tester.view.devicePixelRatio = 1.0;
      addTearDown(tester.view.reset);

      // A Friday afternoon in December, and a Monday ten minutes into January.
      /* History rather than the dashboard: its labels are days, so the words
       * really do change with the clock, and the guard below means something.
       * The dashboard's figures are the fixture's, identical on any day. */
      final List<String> first =
          await at(tester, locale, DateTime(2026, 12, 11, 14, 30), open: history);
      final List<String> firstWords = words(tester);
      /* A different weekday, a different month and a different year: the day
       * letters on the week chart are part of the words, so the two renders
       * are provably different screens and not the same picture twice. */
      final List<String> second =
          await at(tester, locale, DateTime(2027, 1, 4, 0, 10), open: history);
      final List<String> secondWords = words(tester);

      // The guard against a test that passes because nothing was compared.
      expect(first.length, greaterThan(40), reason: 'almost nothing was laid out');
      expect(secondWords, isNot(equals(firstWords)),
          reason: 'the two clocks drew the same words, so the fixture ignores '
              'the clock and this test proves nothing');

      expect(second.length, first.length,
          reason: 'the two days do not even have the same widgets on screen');
      final List<String> moved = <String>[
        for (int i = 0; i < first.length; ++i)
          if (first[i] != second[i]) '${first[i]}  ->  ${second[i]}',
      ];
      expect(moved, isEmpty,
          reason: 'a box moved or changed size with the day: ${moved.take(6).toList()}');
    });
  }
}
