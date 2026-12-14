import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/core/network_core.dart';
import 'package:gexonet/main.dart';
import 'package:gexonet/chart/minute_buckets.dart';
import 'package:gexonet/format/units.dart';
import 'package:gexonet/widgets/traffic_chart.dart';
import 'package:gexonet/widgets/traffic_columns.dart';

import 'support/fake_core.dart';

void main() {
  requestedScreenTests();
  historyFailureOnEveryScreenTests();
  firewallRuleCheckTests();
  emptyListReasonTests();
  stayAfterExitTests();
  Future<void> pumpShell(WidgetTester tester, FakeCore core) async {
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
  }

  testWidgets('dashboard lists programs with their usage', (WidgetTester tester) async {
    await pumpShell(
      tester,
      FakeCore(apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3000000000},
        <String, dynamic>{'app_id': 2, 'name': 'steam.exe', 'bytes': 1000000000},
      ]),
    );

    expect(find.text('chrome.exe'), findsOneWidget);
    expect(find.text('steam.exe'), findsOneWidget);
    // The figures come from the same hours the charts draw, so the exact value
    // depends on the fixture's window; what matters here is that a value in the
    // right unit is shown for each program.
    expect(find.textContaining('GB'), findsWidgets);
    expect(find.textContaining('Today'), findsOneWidget);
  });

  testWidgets('limits screen says when there is nothing yet', (WidgetTester tester) async {
    await pumpShell(tester, FakeCore());
    await tester.tap(find.text('Limits'));
    await tester.pumpAndSettle();
    // The empty state says what a limit is, not only that there is none.
    expect(find.textContaining('No limits yet. A limit warns you'), findsOneWidget);
  });

  testWidgets('a limit appears once the core reports it', (WidgetTester tester) async {
    await pumpShell(
      tester,
      FakeCore(limits: <Map<String, dynamic>>[
        <String, dynamic>{
          'id': 1,
          'scope': 0,
          'app_id': 0,
          'period': 0,
          'bytes': 5000000000,
          'warn_percent': 80,
          'on_reach': 2,
          'anchor_day': 1,
          'enabled': true,
        },
      ]),
    );
    await tester.tap(find.text('Limits'));
    await tester.pumpAndSettle();
    // The size is isolated from the sentence around it, so the word and the
    // figure are checked apart: the isolate characters are not part of either.
    expect(find.textContaining('Daily'), findsOneWidget);
    expect(find.textContaining('5 GB'), findsOneWidget);
    // A total limit can only warn, so its row names the threshold and not an
    // action, and the migration that changed it says so once.
    // The row names the threshold and no action, because a total limit has only
    // one. The migration's own notice is asserted in its own test.
    expect(find.textContaining('Warns at 80 percent'), findsOneWidget);
  });

  testWidgets('a refused budget keeps the dialog open and shows the reason', (WidgetTester tester) async {
    await pumpShell(tester, FakeCore(refuseLimits: true));
    await tester.tap(find.text('Limits'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Add limit'));
    await tester.pumpAndSettle();
    // A budget that is typed and then refused: the dialog must stay, the
    // sentence the core sent must be visible, and the number typed must still
    // be in the field so it can be corrected rather than retyped.
    expect(find.text('New limit'), findsOneWidget);
    await tester.tap(find.text('Save'));
    await tester.pumpAndSettle();
    expect(find.text('warn_percent must be between 1 and 100'), findsOneWidget);
    expect(find.text('New limit'), findsOneWidget);
    expect(find.widgetWithText(TextField, '5'), findsOneWidget);
    // And nothing was stored: the screen still says there is nothing yet.
    await tester.tap(find.text('Cancel'));
    await tester.pumpAndSettle();
    expect(find.textContaining('No limits yet. A limit warns you'), findsOneWidget);
  });

  testWidgets('a stored budget closes the dialog', (WidgetTester tester) async {
    await pumpShell(tester, FakeCore());
    await tester.tap(find.text('Limits'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Add limit'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Save'));
    await tester.pumpAndSettle();
    expect(find.text('New limit'), findsNothing);
  });

  testWidgets('a total limit set to block is changed to a warning, once', (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.limits.add(<String, dynamic>{
      'id': 1, 'scope': 0, 'app_id': 0, 'period': 1, 'bytes': 40000000000,
      'warn_percent': 80, 'on_reach': 2, 'anchor_day': 1, 'enabled': true,
    });
    core.limits.add(<String, dynamic>{
      'id': 2, 'scope': 1, 'app_id': 7, 'period': 1, 'bytes': 5000000000,
      'warn_percent': 80, 'on_reach': 2, 'anchor_day': 1, 'enabled': true,
    });
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await state.migrateTotalLimitsSetToBlock();

    final Map<String, dynamic> total =
        core.limits.firstWhere((Map<String, dynamic> l) => l['id'] == 1);
    final Map<String, dynamic> perProgram =
        core.limits.firstWhere((Map<String, dynamic> l) => l['id'] == 2);
    // The total limit becomes a warning; a per-program limit set to block is
    // legitimate and is not touched by the sweep.
    expect(total['on_reach'], 1);
    expect(perProgram['on_reach'], 2);
    expect(state.limitBlockMigrated, isTrue);

    // Once: a second launch finds the key set and changes nothing.
    state.limitBlockMigrated = false;
    await state.migrateTotalLimitsSetToBlock();
    expect(state.limitBlockMigrated, isFalse);
  });

  testWidgets('a program limit is written with its program, and it is the only kind that may block',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await state.addLimit(
      period: 1,
      bytes: 5000000000,
      warnPercent: 80,
      onReach: 2,
      scope: 1,
      appId: 7,
    );
    // The core refuses a program limit with no program, so the window must send
    // both the scope and the id, not one of them.
    expect(core.limits.last['scope'], 1);
    expect(core.limits.last['app_id'], 7);

    await pumpShell(tester, core);
    await tester.tap(find.text('Limits').first);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Add limit').first);
    await tester.pumpAndSettle();
    // The whole line first: no block on offer.
    expect(find.text('Block'), findsNothing);
    await tester.tap(find.text('One program').first);
    await tester.pumpAndSettle();
    // A program limit is the one that can block, so the choice appears there.
    expect(find.text('Block'), findsOneWidget);
  });

  testWidgets('a total limit does not offer a block it cannot perform',
      (WidgetTester tester) async {
    await pumpShell(tester, FakeCore());
    await tester.tap(find.text('Limits').first);
    await tester.pumpAndSettle();
    await tester.tap(find.text('Add limit').first);
    await tester.pumpAndSettle();

    // The core applies a block to the limit's own program, and a total limit
    // has none: choosing block recorded block_failed and blocked nothing.
    expect(find.textContaining('Blocking is for one program'), findsOneWidget);
    expect(find.text('Block'), findsNothing);
  });

  testWidgets('access screen offers a switch per program', (WidgetTester tester) async {
    await pumpShell(
      tester,
      FakeCore(apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 5, 'name': 'game.exe', 'bytes': 900000},
      ]),
    );
    await tester.tap(find.text('Block programs'));
    await tester.pumpAndSettle();
    expect(find.byType(SwitchListTile), findsOneWidget);
    expect(find.textContaining('Allowed'), findsOneWidget);
  });

  testWidgets('the window speaks Arabic and reads right to left',
      (WidgetTester tester) async {
    final AppState state = AppState(FakeCore(
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3000000000},
      ],
      limits: <Map<String, dynamic>>[
        <String, dynamic>{
          'id': 1,
          'scope': 0,
          'app_id': 0,
          'period': 0,
          'bytes': 5000000000,
          'warn_percent': 80,
          'on_reach': 2,
          'anchor_day': 1,
          'enabled': true,
        },
      ],
    ));
    await state.refresh();
    state.localeCode = 'ar';
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();

    // The rail and the dashboard are Arabic, not the English defaults.
    /* The rail's word for the strip is «الاستهلاك»; its screen header carries
     * the full «الاستهلاك المباشر». Both words are asserted so a rename in one
     * place cannot leave the other behind. */
    // The per-program screen is «البرامج» and the strip is «الاستهلاك المباشر»:
    // two screens, two names, no word standing for both.
    expect(find.text('البرامج'), findsOneWidget);
    expect(find.text('الاستهلاك المباشر'), findsOneWidget);
    expect(find.text('الحدود'), findsOneWidget);
    expect(find.textContaining('البرامج اليوم'), findsOneWidget);
    expect(find.textContaining('اليوم'), findsWidgets);

    // The whole window runs right to left.
    final Directionality direction =
        tester.widget<Directionality>(find.byType(Directionality).first);
    expect(direction.textDirection, TextDirection.rtl);

    // A limit reads in Arabic on the limits screen.
    await tester.tap(find.text('الحدود'));
    await tester.pumpAndSettle();
    expect(find.textContaining('يومي'), findsOneWidget);
    expect(find.textContaining('5 GB'), findsOneWidget);
    expect(find.textContaining('ينبّه عند 80 بالمئة'), findsOneWidget);

    // The language button offers the other language, in that language.
    expect(find.text('English'), findsOneWidget);
  });

  testWidgets('both faces are available in either language', (WidgetTester tester) async {
    // The English window still draws one Arabic word, the language button. If
    // the Arabic face is not a fallback, that word has no glyphs and renders as
    // empty boxes, which no assertion about text content would catch.
    await pumpShell(tester, FakeCore());
    expect(find.text('العربية'), findsOneWidget);
    final ThemeData theme = Theme.of(tester.element(find.text('العربية')));
    expect(theme.textTheme.bodyMedium?.fontFamilyFallback, contains('GexoArabic'));
    expect(theme.textTheme.bodyMedium?.fontFamilyFallback, contains('GexoLatin'));

    final AppState arabic = AppState(FakeCore());
    await arabic.refresh();
    arabic.localeCode = 'ar';
    await tester.pumpWidget(GexoNetApp(state: arabic));
    await tester.pumpAndSettle();
    expect(find.text('English'), findsOneWidget);
    final ThemeData arabicTheme = Theme.of(tester.element(find.text('English')));
    expect(arabicTheme.textTheme.bodyMedium?.fontFamilyFallback, contains('GexoLatin'));
  });

  testWidgets('the language choice is saved and survives a restart',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    final AppState state = AppState(core);
    await state.refresh();
    await state.setLocale('ar');
    expect(core.settings['locale'], 'ar');

    final AppState again = AppState(core);
    await again.loadLocale();
    expect(again.localeCode, 'ar');
  });

  testWidgets('a window without the rights says so instead of counting nothing',
      (WidgetTester tester) async {
    await pumpShell(tester, FakeCore(elevated: false));
    expect(find.textContaining('without the rights'), findsOneWidget);
    expect(find.textContaining('nothing is being counted'), findsOneWidget);
    expect(find.text('Start it with the rights it needs'), findsOneWidget);

    // And a window that has them says nothing about it.
    await pumpShell(tester, FakeCore(elevated: true));
    expect(find.textContaining('without the rights'), findsNothing);
  });

  testWidgets('an unelevated window is a notice, not a dashboard of zeros',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore(
      elevated: false,
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3000000000},
      ],
    );
    final AppState state = AppState(core);
    await state.start();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();

    expect(find.textContaining('without the rights'), findsOneWidget);
    expect(find.text('Start it with the rights it needs'), findsOneWidget);
    // Nothing that looks like a measurement: no live figures, no program list,
    // and the core was never asked to start.
    expect(find.text('Down'), findsNothing);
    expect(find.textContaining('Programs today'), findsNothing);
    expect(find.text('chrome.exe'), findsNothing);
    expect(state.started, isFalse);
  });

  testWidgets('a missing logon task is said in plain words', (WidgetTester tester) async {
    final AppState state = AppState(FakeCore(elevated: false, taskExists: false));
    await state.start();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    expect(find.textContaining('logon task'), findsOneWidget);
  });

  testWidgets('a core failure is a sentence, never the core\'s own words',
      (WidgetTester tester) async {
    final AppState state = AppState(FakeCore(
      startError: 'CoreException: {"error":"starting the ETW session needs administrator rights"}',
    ));
    await state.start();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();

    expect(find.textContaining('CoreException'), findsNothing);
    expect(find.textContaining('{"error"'), findsNothing);
    expect(find.textContaining('could not start measuring'), findsOneWidget);
    expect(state.errorKey, 'startFailed');
  });

  testWidgets('a budget that fires says so, and a refused block says that too',
      (WidgetTester tester) async {
    await pumpShell(
      tester,
      FakeCore(limitEvents: <Map<String, dynamic>>[
        <String, dynamic>{'kind': 'block_failed', 'app_name': 'chrome.exe'},
      ]),
    );
    // The event records the program it was about, and the sentence names it:
    // «that program» leaves the reader to guess which one.
    expect(find.textContaining('did not accept blocking chrome.exe'), findsOneWidget);

    await pumpShell(
      tester,
      FakeCore(limitEvents: <Map<String, dynamic>>[
        <String, dynamic>{'kind': 'blocked', 'app_name': 'chrome.exe'},
      ]),
    );
    expect(find.textContaining('is blocking chrome.exe now'), findsOneWidget);

    /* An event from before the record carried a name still reads as a sentence
     * rather than as a quotation mark pair with nothing between them. */
    await pumpShell(
      tester,
      FakeCore(limitEvents: <Map<String, dynamic>>[
        <String, dynamic>{'kind': 'blocked'},
      ]),
    );
    expect(find.textContaining('is blocking that program now'), findsOneWidget);
  });

  testWidgets('history answers what he used yesterday and over the week',
      (WidgetTester tester) async {
    final AppState state = AppState(FakeCore(apps: <Map<String, dynamic>>[
      <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3000000000},
      <String, dynamic>{'app_id': 2, 'name': 'steam.exe', 'bytes': 1000000000},
    ]));
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('History'));
    await tester.pumpAndSettle();
    expect(find.textContaining('Yesterday'), findsWidgets);
    // The per-program breakdown is there too, not only the charts.
    expect(find.text('chrome.exe'), findsOneWidget);
    expect(find.text('Last 24 hours'), findsOneWidget);
    expect(find.text('Last 7 days'), findsOneWidget);
    // Drawn, and readable: a scale in the same unit as the numbers, ticks under
    // the columns, and a legend for the two colours. A chart that is drawn but
    // cannot be read passes every "is it drawn" check ever written.
    expect(find.byType(TrafficColumns), findsNWidgets(2));
    expect(find.text('0'), findsWidgets);
    expect(find.textContaining('GB'), findsWidgets);
    expect(find.text('Down'), findsWidgets);
    expect(find.text('Up'), findsWidgets);

    /* The screen must not contradict itself. Yesterday's headline is drawn from
     * the same daily series the week chart uses, so the two have to agree, and
     * the 24-hour columns have to add up to something of the same order as the
     * days they cover. */
    expect(state.yesterdayBytes, state.last7Days[state.last7Days.length - 2].total);
    final int daySum = state.last24Hours.fold<int>(0, (int s, TrafficBucket b) => s + b.total);
    expect(daySum, greaterThan(0));
    expect(daySum, lessThanOrEqualTo(state.yesterdayBytes + state.last7Days.last.total));
  });

  test('the axis maximum is a round number at or above the tallest column', () {
    // A chart whose tallest bar stands above its own scale is the same defect as
    // numbers from two places, one layer down.
    for (final int peak in <int>[
      1,
      999,
      1200000000,
      1040000000,
      66000000,
      40000000000,
    ]) {
      final int axis = axisMaximumFor(peak);
      expect(axis, greaterThanOrEqualTo(peak), reason: 'peak $peak');
      final Formatted shown = formatBytes(axis);
      expect(shown.value.isNotEmpty, isTrue);
      // The label is the axis maximum itself, not the peak rounded by eye.
      expect(axis, axisMaximumFor(axis), reason: 'axis $axis must be stable');
    }
  });

  testWidgets('the rectangle settings are his to change, and they are saved',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();

    await tester.tap(find.text('Live usage'));
    await tester.pumpAndSettle();
    expect(find.text('Above all windows'), findsOneWidget);
    expect(find.text('Behind'), findsOneWidget);
    expect(find.text('Ignore the mouse'), findsOneWidget);
    expect(find.text('Hide in fullscreen'), findsOneWidget);

    // Where the window sits is one choice with two values, not two switches
    // that switch each other off: choosing "behind" clears "above", because a
    // window cannot be in front of everything and behind everything at once.
    await tester.tap(find.text('Behind'));
    await tester.pumpAndSettle();
    expect(core.settings['on_desktop'], isTrue);
    expect(core.settings['always_on_top'], isFalse);
  });

  testWidgets('hiding the rectangle is a saved choice, and it says so',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Live usage'));
    await tester.pumpAndSettle();

    // On by default, and the switch is the way back from the card's close
    // button, so it has to reach the runner as a saved value.
    final SwitchListTile tile = tester.widget<SwitchListTile>(
        find.widgetWithText(SwitchListTile, 'Show live usage'));
    expect(tile.value, isTrue);
    expect(find.textContaining('The meter keeps counting either way'),
        findsOneWidget);

    await tester.tap(find.text('Show live usage'));
    await tester.pumpAndSettle();
    expect(core.settings['rectangle_visible'], isFalse,
        reason: 'the switch has to reach the runner, which hides the window');
    expect(
        tester
            .widget<SwitchListTile>(
                find.widgetWithText(SwitchListTile, 'Show live usage'))
            .value,
        isFalse);
    state.dispose();
  });

  testWidgets('a write that failed says so instead of a quietly low total',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.start();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    // The live figures arrive as a tick, which is what carries the counters.
    core.emitTick(const LiveSnapshot(
      downBps: 1000000,
      upBps: 100000,
      topAppId: 1,
      topAppBps: 500000,
      events: 10,
      bytes: 1000,
      lostEvents: 0,
      decodeFailures: 0,
      lateEvents: 0,
      lateBytes: 0,
      persistFailures: 1,
      unsavedBytes: 2048,
    ));
    await tester.pump(const Duration(milliseconds: 50));

    // The live figures keep counting while the record is behind, so the screen
    // has to say which of the two it is showing.
    expect(find.textContaining('could not save what it counted'), findsOneWidget);
    expect(find.textContaining('KB'), findsWidgets);
    state.dispose();
  });

  testWidgets('one placement choice, two values, written in the same frame',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Live usage'));
    await tester.pumpAndSettle();

    bool segmentOf(String label) {
      final SegmentedButton<bool> button =
          tester.widget<SegmentedButton<bool>>(find.byType(SegmentedButton<bool>));
      final ButtonSegment<bool> above =
          button.segments.firstWhere((ButtonSegment<bool> s) => (s.label as Text).data == label);
      return button.selected.contains(above.value);
    }

    expect(segmentOf('Above all windows'), isTrue);
    await tester.tap(find.text('Behind'));
    // One frame, no settling: the other value losing its selection is the whole
    // explanation of what "one choice" means. A control that flips later, or in
    // the saved file only, reads as a bug.
    await tester.pump();
    expect(segmentOf('Behind'), isTrue);
    expect(segmentOf('Above all windows'), isFalse);
  });

  testWidgets('the click-through switch says how to get the mouse back',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Live usage'));
    await tester.pumpAndSettle();

    // With the mouse ignored there is nothing on the rectangle left to click,
    // so the switch that did it has to say how to undo it.
    expect(find.textContaining('Ctrl+Alt+L'), findsWidgets);
    // Ctrl+Alt+G is only promised when the window can be closed and the app kept
    // running, which is off by default; the footnote says what Quit does instead.
    expect(find.textContaining('Ctrl+Alt+G'), findsNothing);
    // The footnote sits under the switches, so it may need scrolling to.
    await tester.scrollUntilVisible(
        find.textContaining('Quit stops the meter'), 200);
    expect(find.textContaining('Quit stops the meter'), findsOneWidget);
  });

  testWidgets('a key another program already owns is said at the moment it is true',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    // The dashboard could not register Ctrl+Alt+L: something else has it.
    core.settings['hotkey_mouse_back'] = false;
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Live usage'));
    await tester.pumpAndSettle();

    expect(find.textContaining('already taken'), findsOneWidget);
    // And the sentence naming a key that does not work is gone, not left
    // beside it: two contradictory lines are worse than none.
    expect(find.textContaining('press Ctrl+Alt+L to give'), findsNothing);
  });
}

// What closing the window does is his choice, and off is the default.
void stayAfterExitTests() {
  testWidgets('closing the window can stop everything or keep measuring',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Live usage'));
    await tester.pumpAndSettle();

    SwitchListTile tileOf(String title) =>
        tester.widget<SwitchListTile>(find.widgetWithText(SwitchListTile, title));

    // The last switch is below the fold of the test's window; scroll to it the
    // way a person would. Reading it before scrolling reads a tile that was
    // never built, which is a test artefact rather than a default - and a
    // ListView does not build what it has not shown, so this drags rather than
    // asking for a widget that does not exist yet.
    await tester.dragUntilVisible(
      find.text('Exit keeps live usage running'),
      find.descendant(of: find.byType(ListView), matching: find.byType(Scrollable)).first,
      const Offset(0, -200),
    );
    await tester.pumpAndSettle();

    // Off by default: closing the window closes the app.
    expect(tileOf('Exit keeps live usage running').value, isFalse);

    await tester.tap(find.text('Exit keeps live usage running'));
    await tester.pumpAndSettle();
    expect(core.settings['stay_after_exit'], isTrue,
        reason: 'the choice has to reach the runner, which reads it on close');

    // And the description says what the choice does not change, so the two
    // exits cannot be confused.
    // The switch is about Exit, and says so: closing the window never stopped
    // the meter, so a switch named after closing it was describing something
    // it does not do.
    expect(find.textContaining('Applies to Exit in the tray menu'), findsOneWidget);
    expect(find.textContaining('Quit in this window always stops everything'),
        findsOneWidget);
    state.dispose();
  });
}

// "Show all" on the rectangle asks for the usage list, not for whatever screen
// the window was last left on.

// "Show all" on the rectangle asks for the usage list, not for whatever screen
// the window was last left on.

void requestedScreenTests() {
  testWidgets('a request for the usage list moves the window there',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();

    int? selected() =>
        tester.widget<NavigationRail>(find.byType(NavigationRail)).selectedIndex;

    // Go somewhere else first, so the jump is visible.
    await tester.tap(find.text('History'));
    await tester.pumpAndSettle();
    expect(selected(), isNot(0));

    // The way it really arrives: the rectangle's show all writes it, and the
    // window's next refresh reads it.
    core.settings['requested_screen'] = 'usage';
    await state.refresh();
    await tester.pumpAndSettle();
    expect(selected(), 0, reason: 'show all asks for the usage list');
    expect(state.requestedScreen, isNull, reason: 'and the request is consumed');
    state.dispose();
  });
}

/// The line that says a reading failed belongs to the window, not to one
/// screen: a history read that fails while he is on History, Access or Limits
/// used to leave those screens showing the last good numbers with nothing
/// saying they were old.
void historyFailureOnEveryScreenTests() {
  testWidgets('a failed reading says so on the screen he is looking at',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore()..failHistory = true;
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    const String sentence =
        'The numbers could not be read just now. What you see is the last reading that worked.';

    expect(state.errorKey, 'historyFailed');
    expect(find.text(sentence), findsOneWidget);

    for (final String destination in <String>['History', 'Block programs', 'Limits']) {
      await tester.tap(find.text(destination));
      await tester.pumpAndSettle();
      expect(find.text(sentence), findsOneWidget,
          reason: 'the failure line must still be there on $destination');
    }
  });
}

/// A block the app recorded is not a block Windows is enforcing: the rule can
/// vanish under us. The Access screen says so instead of promising a block
/// nothing keeps, and a firewall it cannot read is said out loud rather than
/// drawn as "every rule is gone".
void firewallRuleCheckTests() {
  Map<String, dynamic> blockedRule(int appId) => <String, dynamic>{
        'id': appId,
        'app_id': appId,
        'direction': 0,
        'action': 1,
        'source': 'manual',
      };

  testWidgets('a block whose Windows rule vanished says it is gone',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore(
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3000000},
      ],
      rules: <Map<String, dynamic>>[blockedRule(1)],
    );
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Block programs'));
    await tester.pumpAndSettle();

    expect(find.textContaining('Windows is no longer blocking this program'), findsOneWidget);
  });

  testWidgets('a rule Windows still has says nothing extra', (WidgetTester tester) async {
    final FakeCore core = FakeCore(
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3000000},
      ],
      rules: <Map<String, dynamic>>[blockedRule(1)],
    )..firewallPresent = <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'outbound': true},
      ];
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Block programs'));
    await tester.pumpAndSettle();

    expect(find.textContaining('Windows is no longer blocking this program'), findsNothing);
    expect(find.textContaining('could not ask Windows'), findsNothing);
  });

  testWidgets('a firewall it cannot read is said, not drawn as an empty one',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore(
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3000000},
      ],
      rules: <Map<String, dynamic>>[blockedRule(1)],
    )..firewallReadError = 'the Windows Firewall API is not reachable';
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Block programs'));
    await tester.pumpAndSettle();

    expect(find.textContaining('could not ask Windows'), findsOneWidget);
    expect(find.textContaining('Windows is no longer blocking this program'), findsNothing);
  });
}

/// The zero rule: a zero is only allowed when the screen says why. An empty
/// list on the Access screen has two possible reasons, and "no programs seen
/// yet" is the wrong one when Windows has ended the measurement session.
void emptyListReasonTests() {
  testWidgets('a stopped meter explains the empty Access list as stopped',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore()..etwEnded = true;
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.start();
    addTearDown(state.dispose);
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    // The live figures arrive as a tick, not from refresh: without one the
    // window still holds the empty snapshot and knows nothing about a stop.
    core.emitTick(await core.snapshot());
    await tester.pumpAndSettle();
    await tester.tap(find.text('Block programs'));
    await tester.pumpAndSettle();

    expect(find.textContaining('Measurement stopped'), findsWidgets);
    expect(find.text('No programs seen yet'), findsNothing);
  });

  testWidgets('a running meter with nothing seen says so', (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.start();
    addTearDown(state.dispose);
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    core.emitTick(await core.snapshot());
    await tester.pumpAndSettle();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Block programs'));
    await tester.pumpAndSettle();

    expect(find.text('No programs seen yet'), findsOneWidget);
  });
}
