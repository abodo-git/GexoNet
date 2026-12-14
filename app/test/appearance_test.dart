import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/chart/minute_buckets.dart';
import 'package:gexonet/core/network_core.dart';
import 'package:gexonet/main.dart';
import 'package:gexonet/theme/appearance.dart';
import 'package:gexonet/widgets/traffic_card.dart';
import 'package:gexonet/widgets/traffic_columns.dart';

import 'support/fake_core.dart';

/// The appearance section: what it saves, what it refuses, and that the strip
/// actually draws what was chosen. A setting that is stored and never drawn is
/// a switch that does nothing, and a refusal that is swallowed is a colour the
/// window shows and the strip does not.
void main() {
  const LiveSnapshot snapshot = LiveSnapshot(
    downBps: 42500000,
    upBps: 3100000,
    topAppId: 7,
    topAppBps: 18400000,
    events: 10,
    bytes: 1000,
    lostEvents: 0,
    decodeFailures: 0,
    lateEvents: 0,
    lateBytes: 0,
  );

  List<TrafficBucket> buckets() => List<TrafficBucket>.generate(
        6,
        (int i) => TrafficBucket(startSecond: i * 5, down: 1000000 + i, up: 200000),
      );

  test('a chosen appearance is saved and then used by the window', () async {
    final FakeCore core = FakeCore();
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    expect(state.appearance.bars, BarStyle.columns);

    const Appearance wanted = Appearance(
      bars: BarStyle.dots,
      down: '#112233',
      up: '#445566',
    );
    expect(await state.saveAppearance(wanted), isNull);
    expect(core.appearance['bars'], BarStyle.dots.index);
    expect(core.appearance['down'], '#112233');
    // The window follows the saved choice in the same step: otherwise the
    // screen and the strip disagree until the next refresh.
    expect(state.appearance.bars, BarStyle.dots);
  });

  test('a refused pair is the core code, and the window keeps the old one', () async {
    final FakeCore core = FakeCore()
      ..appearanceRefusal = 'contrast:down_on_background:2.1:3.0';
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();

    final String? refusal = await state.saveAppearance(
        const Appearance(down: '#101010', up: '#111111'));
    expect(refusal, 'contrast:down_on_background:2.1:3.0');
    // Nothing applied: the window must not show a colour the strip will not draw.
    expect(state.appearance.down, Appearance.defaults.down);
  });

  testWidgets('the section writes the refusal in its own language',
      (WidgetTester tester) async {
    tester.view.physicalSize = const Size(900, 1400);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    final FakeCore core = FakeCore()
      ..appearanceRefusal = 'contrast:down_on_background:2.1:3.0';
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Live usage'));
    await tester.pumpAndSettle();

    // The window is tall enough that the whole section, Save included, is on
    // screen: a scroll here would be testing the scroller, not the refusal.
    await tester.tap(find.text('Save'));
    await tester.pumpAndSettle();

    // The code becomes the sentence, in the window's own words: the core's
    // English never reaches a screen.
    expect(find.textContaining('2.1 to 1'), findsOneWidget);
    expect(find.textContaining('3.0 is the least this needs'), findsOneWidget);
    expect(find.textContaining('contrast:'), findsNothing);
    expect(find.textContaining('Saved'), findsNothing);
  });

  testWidgets('a colour value reads left to right inside an Arabic window',
      (WidgetTester tester) async {
    tester.view.physicalSize = const Size(900, 1400);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    final AppState state = AppState(FakeCore());
    await state.loadStatus();
    await state.refresh();
    state.localeCode = 'ar';
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('الاستهلاك المباشر'));
    await tester.pumpAndSettle();

    // In an Arabic window the '#' was drawn at the end ("F2F3F5#"), a string
    // that is not the colour that will be saved. The value fields are Latin
    // and left to right in both languages.
    final Iterable<TextField> fields = tester.widgetList<TextField>(find.byType(TextField));
    final Iterable<TextField> colourFields = fields.where((TextField f) =>
        (f.controller?.text ?? '').startsWith('#'));
    expect(colourFields.length, 4);
    for (final TextField field in colourFields) {
      expect(field.textDirection, TextDirection.ltr,
          reason: '${field.controller!.text} has to read left to right');
    }
  });

  testWidgets('outside the month mode the bars row is a sentence, not a dead control',
      (WidgetTester tester) async {
    tester.view.physicalSize = const Size(900, 1600);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    final FakeCore core = FakeCore();
    core.mode = 0; // «سبب البطء»: no chart in this mode
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    state.mode = 0;
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Live usage').first);
    await tester.pumpAndSettle();

    expect(find.textContaining('No chart in this mode'), findsOneWidget);
    // And no bar-shape radios to press: a control that only works after
    // changing another control is a dead end.
    expect(find.text('Dots'), findsNothing);
  });

  testWidgets('a mode without a chart does not offer a view that includes one',
      (WidgetTester tester) async {
    tester.view.physicalSize = const Size(900, 1600);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    final FakeCore core = FakeCore();
    core.mode = 0;
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    /* A refresh can adopt a stored mode as its own when the install has
     * history, so the mode is set here, after it: what this test is about is the
     * settings screen in a chartless mode, not how the mode was chosen. */
    state.mode = 0;
    // The stored preference still says "with chart", from a month-mode visit.
    state.appearance = state.appearance.copyWith(view: StripView.all);
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Live usage').first);
    await tester.pumpAndSettle();

    expect(find.text('Numbers, program and chart'), findsNothing);
    final RadioListTile<StripView> selected = tester
        .widgetList<RadioListTile<StripView>>(find.byType(RadioListTile<StripView>))
        .firstWhere((RadioListTile<StripView> t) => t.value == StripView.figuresAndProgram);
    expect(selected.groupValue, StripView.figuresAndProgram);
  });

  testWidgets('at a wide window the groups are two columns, at a narrow one a single list',
      (WidgetTester tester) async {
    Future<void> open(WidgetTester tester, Size size) async {
      tester.view.physicalSize = size;
      tester.view.devicePixelRatio = 1.0;
      final AppState state = AppState(FakeCore()..mode = 2);
      await state.loadStatus();
      await state.refresh();
      await tester.pumpWidget(GexoNetApp(state: state));
      await tester.pumpAndSettle();
      await tester.tap(find.text('Live usage').first);
      await tester.pumpAndSettle();
    }

    addTearDown(tester.view.reset);
    await open(tester, const Size(1280, 720));
    // Two columns, and all four group headings are in the tree at once.
    expect(find.byType(SingleChildScrollView), findsOneWidget);
    expect(find.byType(ListView), findsNothing);
    for (final String heading in <String>[
      'Where it is',
      'Out of your way',
      'What it shows',
      'When you close it',
    ]) {
      expect(find.text(heading), findsOneWidget, reason: 'heading $heading');
    }

    await open(tester, const Size(900, 560));
    // The same screen at the golden size is one scrolling list.
    expect(find.byType(ListView), findsOneWidget);
    expect(find.byType(SingleChildScrollView), findsNothing);
  });

  testWidgets('the strip paints the bars and colours it was given',
      (WidgetTester tester) async {
    await tester.pumpWidget(MaterialApp(
      home: Scaffold(
        body: SizedBox(
          width: 420,
          height: 180,
          child: TrafficCard(
            buckets: buckets(),
            snapshot: snapshot,
            rtl: false,
            compact: false,
            downLabel: 'Down',
            upLabel: 'Up',
            totalLabel: 'Today',
            peakLabel: 'Fastest',
            todayLabel: 'Today',
            appearance: const Appearance(
              bars: BarStyle.dots,
              down: '#112233',
              up: '#445566',
              text: '#AABBCC',
            ),
          ),
        ),
      ),
    ));
    await tester.pumpAndSettle();

    final CustomPaint paint = tester
        .widgetList<CustomPaint>(find.byType(CustomPaint))
        .firstWhere((CustomPaint c) => c.painter is TrafficColumnPainter);
    final TrafficColumnPainter painter = paint.painter! as TrafficColumnPainter;
    expect(painter.bars, BarStyle.dots);
    expect(painter.downColour, const Color(0xFF112233));
    expect(painter.upColour, const Color(0xFF445566));
  });
}
