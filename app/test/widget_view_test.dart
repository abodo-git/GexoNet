import 'dart:convert';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/l10n/app_localizations.dart';
import 'package:gexonet/chart/minute_buckets.dart';
import 'package:gexonet/core/network_core.dart';
import 'package:gexonet/format/units.dart';
import 'package:gexonet/widgets/traffic_card.dart';
import 'package:gexonet/widgets/traffic_columns.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/widget_view.dart';

import 'support/fake_core.dart';

void main() {
  lastAppTests();
  rectangleIsTheCardTests();
  staleCardTests();
  Future<void> pumpWidgetCard(WidgetTester tester, FakeCore core) async {
    await tester.pumpWidget(
      MaterialApp(
        localizationsDelegates: AppLocalizations.localizationsDelegates,
        supportedLocales: AppLocalizations.supportedLocales,
        home: WidgetCard(core: core),
      ),
    );
    await tester.pump(const Duration(milliseconds: 100));
  }

  testWidgets('a figure published a minute ago is not shown as the current speed',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 - 60,
      'top_name': 'chrome.exe',
      'last_app_name': 'chrome.exe',
      'last_app_bps': 500000,
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));

    // The dashboard stopped publishing a minute ago: the numbers on screen are
    // what it last said, not the current speed, and the card says so.
    expect(find.textContaining('42.5'), findsNothing,
        reason: 'an old figure shown as the current speed is a lie');
    expect(find.text('—'), findsWidgets);
  });

  testWidgets('the rectangle shows the figures the dashboard published',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      // Published just now: the rectangle treats an old figure as history, so
      // this test is about the live case and has to be live.
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
      'top_name': 'chrome.exe',
      'last_app_name': 'chrome.exe',
      'last_app_bps': 500000,
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));

    expect(find.textContaining('42.5'), findsWidgets);
    expect(find.textContaining('chrome.exe'), findsWidgets);
    // Colour alone cannot say which number is down and which is up.
    expect(find.text('Down'), findsOneWidget);
    expect(find.text('Up'), findsOneWidget);
    // The chart is the reason the rectangle exists: it must draw columns, not
    // just numbers.
    final CustomPaint chart = tester.widgetList<CustomPaint>(find.byType(CustomPaint))
        .firstWhere((CustomPaint p) => p.painter != null);
    expect(chart.painter, isNotNull);
  });

  testWidgets('the strip carries today\'s down total and today\'s up total, apart',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      // The old combined total, which must not be what the strip draws.
      'bytes': 3000000000,
      'today_down_bytes': 2600000000,
      'today_up_bytes': 400000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
      'top_name': 'chrome.exe',
      'last_app_name': 'chrome.exe',
      'last_app_bps': 500000,
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));

    // Two figures, each with the word that says it is today's.
    expect(find.text(formatBytes(2600000000).toString()), findsOneWidget);
    expect(find.text(formatBytes(400000000).toString()), findsOneWidget);
    expect(find.text('Today'), findsNWidgets(2));
    // And not the sum of them: one number cannot say which way the bytes went.
    expect(find.text('3.0 GB'), findsNothing);
    expect(find.textContaining('3.0 GB Today'), findsNothing);
  });

  testWidgets('an Arabic window draws no English word at all',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['locale'] = 'ar';
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      'today_down_bytes': 2600000000,
      'today_up_bytes': 400000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
      'top_name': 'chrome.exe',
      'last_app_name': 'chrome.exe',
      'last_app_bps': 500000,
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));

    /* The card is drawn inside a localizations override for the saved language,
     * and every word it shows has to come from that language. This is the test
     * that would have caught the override being applied to the tree while the
     * widget still asked the app's own localizations and got English. */
    for (final String english in <String>['Down', 'Up', 'Today', 'Fastest']) {
      expect(find.text(english), findsNothing,
          reason: 'an Arabic window must not draw "$english"');
    }
    expect(find.text('تنزيل'), findsOneWidget);
    expect(find.text('رفع'), findsOneWidget);
    expect(find.text('اليوم'), findsNWidgets(2));
    // The peak is not on the card face at this width at all: the row gives the
    // two figures their own size, and the note would be squeezed to a smudge.
    // What must hold is the rule this test is named for - no English word in an
    // Arabic window - and the peak's figure is not an English word either way.
    expect(find.text('10.8 Kbps'), findsNothing);
  });

  testWidgets('a stopped meter says so on the strip, in the window\'s language',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['locale'] = 'ar';
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 0,
      'up_bps': 0,
      'bytes': 0,
      'today_down_bytes': 0,
      'today_up_bytes': 0,
      'etw_ended': 1,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
      'last_app_name': '',
      'last_app_bps': 0,
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));
    /* Zero while the meter is stopped is a lie; zero while nothing is moving is
     * the truth. The strip is the only window he usually has open, so it says
     * which one it is, in the language the window is in. */
    expect(find.text('توقّف القياس'), findsOneWidget);
  });

  testWidgets('the chart is dimmed while counting is stopped, and only then',
      (WidgetTester tester) async {
    /* The defect this holds: the opacity was written into the wrong branch of
     * the card and never reached the painter, so the chart drew at full
     * strength under a header saying counting had stopped. A test that reads
     * the number the painter is given catches that; a test that reads the
     * header would not. */
    Future<double?> opacityOnCard(WidgetTester tester, int etwEnded) async {
      /* Unmount first: the card keeps its state, and a second pump of the same
       * widget type would read the previous card's numbers rather than the new
       * ones. That is exactly how this test first passed 1.0 for a stopped
       * meter. */
      await tester.pumpWidget(const SizedBox.shrink());
      await tester.pump();
      final FakeCore core = FakeCore();
      core.settings['locale'] = 'ar';
      core.settings['live'] = jsonEncode(<String, dynamic>{
        'down_bps': 0,
        'up_bps': 0,
        'bytes': 0,
        'today_down_bytes': 0,
        'today_up_bytes': 0,
        'etw_ended': etwEnded,
        'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
        'last_app_name': 'chrome.exe',
        'last_app_bps': 0,
      });
      await pumpWidgetCard(tester, core);
      await tester.pump(const Duration(milliseconds: 100));
      final Finder chart = find.byWidgetPredicate(
          (Widget w) => w is CustomPaint && w.painter != null);
      if (chart.evaluate().isEmpty) return null;
      final Finder wrapper = find.ancestor(of: chart.first, matching: find.byType(Opacity));
      if (wrapper.evaluate().isEmpty) return 1.0;
      return tester.widget<Opacity>(wrapper.first).opacity;
    }

    expect(await opacityOnCard(tester, 0), 1.0);
    expect(await opacityOnCard(tester, 1), 0.35);
  });

  testWidgets('a running meter says nothing about stopping', (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['locale'] = 'ar';
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 1000,
      'up_bps': 100,
      'bytes': 1000,
      'today_down_bytes': 900,
      'today_up_bytes': 100,
      'etw_ended': 0,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
      'last_app_name': 'chrome.exe',
      'last_app_bps': 500,
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));
    expect(find.text('توقّف القياس'), findsNothing);
    expect(find.text('لسه ما اتسجلش'), findsNothing);
  });

  testWidgets('«سبب البطء» draws no chart and no day totals, whatever the appearance says',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['appearance'] = jsonEncode(<String, dynamic>{'view': 2});
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      'today_down_bytes': 1234567890,
      'today_up_bytes': 98765432,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
      'top_name': 'chrome.exe',
      'last_app_name': 'chrome.exe',
      'last_app_bps': 500000,
      'mode': 0,
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));

    // The stored appearance asks for a chart, and the mode has none: the mode
    // wins, because a chart in this mode would describe a question it does not
    // answer.
    expect(
        find.byWidgetPredicate((Widget w) =>
            w is CustomPaint && w.painter is TrafficColumnPainter),
        findsNothing,
        reason: 'a chart in the slow-now mode');
    // And its mode says it never shows usage totals or history: no day total,
    // no peak of the last half hour.
    expect(find.textContaining('1.2'), findsNothing);
    expect(find.textContaining('Fastest'), findsNothing);
  });

  testWidgets('«الباقي» leads with what is left and never with the speed',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['appearance'] = jsonEncode(<String, dynamic>{'view': 2});
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
      'top_name': 'chrome.exe',
      'last_app_name': 'chrome.exe',
      'last_app_bps': 500000,
      'mode': 1,
      'remaining_bytes': 58000000000,
      'package_bytes': 107374182400,
      'month_bytes': 49374182400,
      'renew_day': 3,
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));

    expect(find.text('58'), findsOneWidget, reason: 'the remaining figure');
    expect(find.textContaining('42.5'), findsNothing, reason: 'speed in the left mode');
    expect(
        find.byWidgetPredicate((Widget w) =>
            w is CustomPaint && w.painter is TrafficColumnPainter),
        findsNothing);
  });

  testWidgets('no monthly limit draws a dash and a sentence, never a zero',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
      'top_name': 'chrome.exe',
      'last_app_name': 'chrome.exe',
      'last_app_bps': 500000,
      'mode': 1,
      'remaining_bytes': -1,
      'package_bytes': -1,
      'month_bytes': 49374182400,
      'renew_day': 0,
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));

    // "No limit set" is not "nothing left": the figure is a dash and the
    // sentence says which of the two it is.
    expect(find.text('—'), findsWidgets);
    expect(find.textContaining('No monthly limit yet'), findsOneWidget);
    expect(find.text('0'), findsNothing);
  });

  testWidgets('at the smallest window «الباقي» keeps its figure', (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['appearance'] = jsonEncode(<String, dynamic>{'view': 2});
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
      'top_name': 'chrome.exe',
      'last_app_name': 'chrome.exe',
      'last_app_bps': 500000,
      'mode': 1,
      'remaining_bytes': 58000000000,
      'package_bytes': 107374182400,
      'month_bytes': 49374182400,
      'renew_day': 3,
    });
    // The smallest size the rectangle can be dragged to.
    tester.view.physicalSize = const Size(180, 100);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));

    // Rule 2: what is left is the one number the mode exists for, so it is the
    // last thing to give way, not the first.
    expect(find.text('58'), findsOneWidget);
    expect(tester.takeException(), isNull);
  });

  testWidgets('«حساب الشهر» draws the chart the appearance asks for',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['appearance'] = jsonEncode(<String, dynamic>{'view': 2});
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
      'top_name': 'chrome.exe',
      'last_app_name': 'chrome.exe',
      'last_app_bps': 500000,
      'mode': 2,
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));
    expect(
        find.byWidgetPredicate((Widget w) =>
            w is CustomPaint && w.painter is TrafficColumnPainter),
        findsWidgets);
    // The chart is what this mode draws; the peak lives in the detail view at
    // this width, so the card face carries no peak figure at all.
    expect(find.text('10.8 Kbps'), findsNothing);
  });

  testWidgets('the peak is not on the card face at the smallest size either',
      (WidgetTester tester) async {
    /* The peak was taken off the card at the width where it was measured and
     * stayed on the narrow layout, which drew it as small type instead. The
     * decision was that the card face keeps nothing. */
    for (final String locale in <String>['en', 'ar']) {
      final FakeCore core = FakeCore();
      core.settings['locale'] = locale;
      core.mode = 2;
      core.settings['live'] = jsonEncode(<String, dynamic>{
        'down_bps': 42500000,
        'up_bps': 3100000,
        'top_app_bps': 18400000,
        'events': 1200,
        'bytes': 3000000000,
        'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
        'top_name': 'chrome.exe',
        'last_app_name': 'chrome.exe',
        'last_app_bps': 500000,
        'mode': 2,
        'month_bytes': 49374182400,
      });
      tester.view.physicalSize = const Size(180, 100);
      tester.view.devicePixelRatio = 1.0;
      addTearDown(tester.view.reset);
      await pumpWidgetCard(tester, core);
      await tester.pump(const Duration(milliseconds: 100));
      expect(find.textContaining('Kbps'), findsWidgets,
          reason: 'the figures are still there');
      expect(find.textContaining('Fastest'), findsNothing,
          reason: 'no peak note in $locale at the smallest size');
      expect(find.textContaining('أعلى'), findsNothing,
          reason: 'no peak note in $locale at the smallest size');
      expect(tester.takeException(), isNull,
          reason: 'the smallest window must not overflow in $locale');
    }
  });

  testWidgets('a window that is not full yet says it is still collecting',
      (WidgetTester tester) async {
    /* The first day of an install: counting began two minutes ago, so the half
     * hour on the chart holds two bars at one edge of a wide empty box. That is
     * what a new user saw, and it reads as a broken chart. */
    final FakeCore core = FakeCore();
    core.mode = 2;
    core.settings['counting_since'] =
        '${DateTime.now().millisecondsSinceEpoch ~/ 1000 - 120}';
    core.settings['appearance'] = jsonEncode(<String, dynamic>{'view': 2});
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 120000,
      'up_bps': 40000,
      'top_app_bps': 120000,
      'events': 40,
      'bytes': 3000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
      'top_name': 'chrome.exe',
      'last_app_name': 'chrome.exe',
      'last_app_bps': 120000,
      'mode': 2,
      'month_bytes': 3000000,
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));

    expect(find.text('Still collecting'), findsOneWidget);
    expect(
        find.byWidgetPredicate((Widget w) =>
            w is CustomPaint && w.painter is TrafficColumnPainter),
        findsNothing,
        reason: 'two bars in a half-hour box is not a picture of a half hour');
  });

  testWidgets('a full window draws the columns, not the collecting line',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.mode = 2;
    core.settings['counting_since'] =
        '${DateTime.now().millisecondsSinceEpoch ~/ 1000 - 7200}';
    core.settings['appearance'] = jsonEncode(<String, dynamic>{'view': 2});
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 120000,
      'up_bps': 40000,
      'top_app_bps': 120000,
      'events': 40,
      'bytes': 3000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
      'top_name': 'chrome.exe',
      'last_app_name': 'chrome.exe',
      'last_app_bps': 120000,
      'mode': 2,
      'month_bytes': 3000000,
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));

    expect(find.text('Still collecting'), findsNothing);
    expect(
        find.byWidgetPredicate((Widget w) =>
            w is CustomPaint && w.painter is TrafficColumnPainter),
        findsWidgets);
  });

  testWidgets('the mode comes from the setting, not from a dashboard that has published',
      (WidgetTester tester) async {
    /* The mode is a setting he wrote. The strip used to learn it only from the
     * figures the dashboard publishes, so a strip running on its own - or
     * photographed before the dashboard's first publish - drew mode -1, the
     * month account, whatever mode was stored. That is how two different modes
     * came to be photographed as four copies of one picture. */
    final FakeCore core = FakeCore();
    core.mode = 1;
    // No live record at all: nothing has published yet.
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));

    expect(find.text('Left'), findsOneWidget,
        reason: 'the stored mode is what the strip draws');
    expect(
        find.byWidgetPredicate((Widget w) =>
            w is CustomPaint && w.painter is TrafficColumnPainter),
        findsNothing,
        reason: 'the month chart belongs to the month account');
  });

  testWidgets('the stored mode wins over a published copy of another mode',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.mode = 1;
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000,
      'top_name': 'chrome.exe',
      'last_app_name': 'chrome.exe',
      'last_app_bps': 500000,
      // A dashboard still publishing the mode it read before the change.
      'mode': 2,
      'remaining_bytes': 58000000000,
      'package_bytes': 107374182400,
      'month_bytes': 49374182400,
      'renew_day': 3,
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 100));

    expect(find.text('Left'), findsOneWidget);
    expect(
        find.byWidgetPredicate((Widget w) =>
            w is CustomPaint && w.painter is TrafficColumnPainter),
        findsNothing);
  });

  testWidgets('with nothing published it draws zeroes and does not crash',
      (WidgetTester tester) async {
    await pumpWidgetCard(tester, FakeCore());
    expect(find.byType(WidgetCard), findsOneWidget);
    expect(tester.takeException(), isNull);
  });

  testWidgets('a budget that was reached last night is not announced in the morning',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore(
      limitEvents: <Map<String, dynamic>>[<String, dynamic>{'kind': 'reached'}],
      // The event happened an hour ago: true, and not news.
      eventAgeSeconds: 3600,
    );
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 200));
    expect(find.textContaining('budget you set has been reached'), findsNothing,
        reason: 'an old event announced as if it just happened reads as broken');
  });

  testWidgets('a budget that fires while he is looking at the rectangle says so',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore(limitEvents: <Map<String, dynamic>>[
      <String, dynamic>{'kind': 'reached'},
    ]);
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 1000000,
      'up_bps': 100000,
      'top_app_bps': 500000,
      'events': 10,
      'bytes': 1000000,
      'ts': 1700000000,
      'top_name': 'chrome.exe',
      'last_app_name': 'chrome.exe',
      'last_app_bps': 500000,
    });
    await pumpWidgetCard(tester, core);
    await tester.pump(const Duration(milliseconds: 200));
    expect(find.textContaining('budget you set has been reached'), findsOneWidget);
  });
}

// The rectangle must not present an old number as the current speed.
void staleCardTests() {
  group('the rectangle says when it is not live', () {
    testWidgets('a fresh figure is shown, a stale one is not',
        (WidgetTester tester) async {
      const LiveSnapshot snapshot = LiveSnapshot(
        downBps: 42500000,
        upBps: 3100000,
        topAppId: 1,
        topAppBps: 0,
        events: 0,
        bytes: 0,
        lostEvents: 0,
        decodeFailures: 0,
        lateEvents: 0,
        lateBytes: 0,
      );
      await tester.pumpWidget(const MaterialApp(
        home: Scaffold(
          body: SizedBox(
            width: 360,
            height: 160,
            child: TrafficCard(buckets: <TrafficBucket>[], snapshot: snapshot),
          ),
        ),
      ));
      await tester.pumpAndSettle();
      expect(find.textContaining('42.5'), findsWidgets);

      await tester.pumpWidget(const MaterialApp(
        home: Scaffold(
          body: SizedBox(
            width: 360,
            height: 160,
            child: TrafficCard(
              buckets: <TrafficBucket>[],
              snapshot: snapshot,
              stale: true,
            ),
          ),
        ),
      ));
      await tester.pumpAndSettle();
      expect(find.textContaining('42.5'), findsNothing,
          reason: 'an old figure shown as the current speed is a lie');
      expect(find.text('—'), findsWidgets);
    });
  });
}

/// The rectangle is the card, not the dashboard squeezed into a small window.
void rectangleIsTheCardTests() {
  testWidgets('the rectangle builds the card and no dashboard shell',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['locale'] = 'ar';
    // What the native side passes to Dart for the rectangle's own process.
    await tester.pumpWidget(const SizedBox.shrink());
    final Widget rectangle = WidgetApp(core: core);
    await tester.pumpWidget(rectangle);
    await tester.pump(const Duration(milliseconds: 200));

    // The card, and none of the window's furniture: he asked for the rectangle
    // to carry no tabs, and the rail was reaching it because the flag that says
    // "this is the rectangle" never got to Dart.
    expect(find.byType(WidgetCard), findsOneWidget);
    expect(find.byType(NavigationRail), findsNothing,
        reason: 'the dashboard rail has no business inside the rectangle');
    expect(find.text('Limits'), findsNothing);
    expect(find.text('Block programs'), findsNothing);
  });

  testWidgets('the strip has no controls at all', (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 1000000,
      'up_bps': 100000,
      'top_app_bps': 500000,
      'events': 10,
      'bytes': 1000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
      'top_name': 'chrome.exe',
      'last_app_name': 'chrome.exe',
      'last_app_bps': 500000,
    });
    await tester.pumpWidget(MaterialApp(
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core),
    ));
    await tester.pump(const Duration(milliseconds: 200));
    /* He asked for a strip that displays and nothing else: no close button, no
     * Show all, nothing to click, nothing to focus, nothing to hover. */
    expect(find.byType(IconButton), findsNothing);
    expect(find.byType(TextButton), findsNothing);
    expect(find.byType(InkWell), findsNothing);
    expect(find.byType(GestureDetector), findsNothing);
    expect(find.text('Show all'), findsNothing);
    expect(find.byIcon(Icons.close), findsNothing);
    /* And the program line is still drawn, because it is the one line. */
    expect(find.textContaining('chrome.exe'), findsOneWidget);
  });
}

/// The rectangle shows the program that used the connection last, not the
/// biggest of the day: "آخر برنامج" is what he asked for.
void lastAppTests() {
  testWidgets('a tap on the strip sends nothing to the core', (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    await tester.pumpWidget(MaterialApp(
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core),
    ));
    await tester.pump(const Duration(milliseconds: 200));
    final int before = core.requests.length;
    await tester.tapAt(tester.getCenter(find.byType(WidgetCard)));
    await tester.pump(const Duration(milliseconds: 100));
    final List<String> sent = core.requests.sublist(before);
    expect(sent.where((String r) => r.contains('widget.hide_self')), isEmpty,
        reason: 'hiding moved to the window\'s own switch');
    expect(sent.where((String r) => r.contains('app.show_dashboard')), isEmpty,
        reason: 'the strip does not open the window');
  });

  testWidgets('the card shows the most recent program the core names',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    // The dashboard publishes what the core says is the most recent program.
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 1000000,
      'up_bps': 100000,
      'top_app_bps': 500000,
      'events': 10,
      'bytes': 1000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
      'top_name': 'firefox.exe',
      'last_app_name': 'firefox.exe',
      'last_app_bps': 500000,
    });
    await tester.pumpWidget(MaterialApp(
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core),
    ));
    await tester.pump(const Duration(milliseconds: 200));
    expect(find.textContaining('firefox.exe'), findsOneWidget);
  });

  test('the published name comes from the most recent program, not the top one',
      () async {
    final FakeCore core = FakeCore();
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    state.snapshot = const LiveSnapshot(
      downBps: 1000,
      upBps: 100,
      topAppId: 1,
      topAppBps: 9000,
      events: 1,
      bytes: 1,
      lostEvents: 0,
      decodeFailures: 0,
      lateEvents: 0,
      lateBytes: 0,
      lastAppName: 'firefox.exe',
      lastAppBps: 500,
    );
    await state.publishLive();
    final Map<String, dynamic> published =
        jsonDecode(core.settings['live'] as String) as Map<String, dynamic>;
    expect(published['top_name'], 'firefox.exe');
    /* The packaging check reads this published copy and nothing else, so a
     * health counter that never reaches it leaves a short transfer with no
     * stated cause. Every one of them has to be in the copy. */
    for (final String key in <String>[
      'lost_events',
      'decode_failures',
      'late_events',
      'late_bytes',
      'discarded_bytes',
      'etw_ended',
      'unattributed_events',
      'name_lookups_failed',
      'pid_reuses',
    ]) {
      expect(published.containsKey(key), isTrue,
          reason: 'the published figures have to carry $key');
    }
    /* And the day's two directions, apart and both present: the strip shows a
     * down total and an up total, so a direction missing from this copy is a
     * zero drawn on the window he reads. */
    expect(published['today_down_bytes'], state.todayDownBytes);
    expect(published['today_up_bytes'], state.todayUpBytes);
    expect(state.todayDownBytes, greaterThan(0));
    expect(state.todayUpBytes, greaterThan(0));
    expect(state.todayDownBytes, greaterThan(state.todayUpBytes),
        reason: 'the fake core sends nine tenths of the traffic down');
  });
}
