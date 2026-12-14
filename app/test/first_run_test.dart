import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/main.dart';
import 'package:gexonet/theme/appearance.dart';

import 'support/fake_core.dart';

/// The first run: one screen that asks the only question worth asking, states
/// the two facts a figure cannot state for itself, and keeps the promise each
/// mode makes.
void main() {
  Future<AppState> pumpFirstRun(WidgetTester tester, FakeCore core,
      {String locale = 'en'}) async {
    // Tall enough that the whole body, Start included, is built: a ListView
    // only builds what it shows, and a button below the fold is not a button
    // the test can press.
    tester.view.physicalSize = const Size(900, 1200);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.start();
    addTearDown(state.dispose);
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    state.localeCode = locale;
    await tester.pumpAndSettle();
    return state;
  }

  FakeCore newInstall() => FakeCore(emptyHistory: true)..welcomed = false;

  testWidgets('a new install is asked instead of shown a screen of zeros',
      (WidgetTester tester) async {
    await pumpFirstRun(tester, newInstall());
    expect(find.text('What matters to you about your internet?'), findsOneWidget);
    expect(find.text("Why it's slow"), findsOneWidget);
    expect(find.text("What's left"), findsOneWidget);
    expect(find.text("The month's account"), findsOneWidget);
    // The two facts, not decoration: where the strip is and what closing does.
    expect(find.textContaining('Live usage is the small window'), findsOneWidget);
    expect(find.textContaining('Closing this window hides it'), findsOneWidget);
    // And none of the zeros the body exists to replace.
    expect(find.text('Programs today'), findsNothing);
  });

  testWidgets('Start is dead until a mode is chosen, then writes it',
      (WidgetTester tester) async {
    final FakeCore core = newInstall();
    final AppState state = await pumpFirstRun(tester, core);

    final Finder start = find.widgetWithText(FilledButton, 'Start');
    expect(tester.widget<FilledButton>(start).onPressed, isNull);

    await tester.tap(find.text("The month's account"));
    await tester.pumpAndSettle();
    await tester.tap(start);
    await tester.pumpAndSettle();

    expect(core.welcomed, isTrue);
    expect(core.mode, 2);
    // The strip is drawn the way the mode asks in the same step.
    expect(state.appearance.view, StripView.all);
    // The body is gone: the dashboard it replaced is back.
    expect(find.text('What matters to you about your internet?'), findsNothing);
  });

  testWidgets('choosing What is left asks for the package before it promises anything',
      (WidgetTester tester) async {
    final FakeCore core = newInstall();
    final AppState state = await pumpFirstRun(tester, core);

    await tester.tap(find.text("What's left"));
    await tester.pumpAndSettle();
    await tester.tap(find.widgetWithText(FilledButton, 'Start'));
    await tester.pumpAndSettle();

    // The step, not the dashboard: without the package the mode opens on
    // another zero with no reason.
    expect(find.textContaining('How many gigabytes'), findsOneWidget);
    expect(find.textContaining('If you skip'), findsOneWidget);
    expect(core.mode, isNull, reason: 'nothing is written until the step ends');

    await tester.enterText(find.byType(TextField).first, '120');
    await tester.enterText(find.byType(TextField).last, '17');
    await tester.tap(find.widgetWithText(FilledButton, 'Save'));
    await tester.pumpAndSettle();

    expect(core.mode, 1);
    expect(core.limits, isNotEmpty);
    expect(core.limits.first['bytes'], 120000000000);
    expect(core.limits.first['anchor_day'], 17);
    expect(core.limits.first['period'], 1);
    expect(state.appearance.view, StripView.figuresAndProgram);
  });

  testWidgets('skipping the package says what it costs and leaves it empty',
      (WidgetTester tester) async {
    final FakeCore core = newInstall();
    await pumpFirstRun(tester, core);

    await tester.tap(find.text("What's left"));
    await tester.pumpAndSettle();
    await tester.tap(find.widgetWithText(FilledButton, 'Start'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Skip for now'));
    await tester.pumpAndSettle();

    expect(core.mode, 1);
    expect(core.limits, isEmpty);
    expect(core.welcomed, isTrue);
  });

  test('an install that already has history is not asked again', () async {
    final FakeCore core = FakeCore(
      apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 1, 'name': 'chrome.exe', 'bytes': 3100000000},
      ],
    )..welcomed = false;
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();

    expect(state.welcomed, isTrue);
    expect(state.mode, 2, reason: 'it starts in the mode the old build showed');
    expect(core.mode, 2);
  });
}
