import 'dart:convert';
import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter/semantics.dart';
import 'package:flutter/services.dart';
import 'package:flutter_localizations/flutter_localizations.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/l10n/app_localizations.dart';
import 'package:gexonet/l10n/app_localizations_ar.dart';
import 'package:gexonet/l10n/app_localizations_en.dart';
import 'package:gexonet/layout/window_floor.dart';
import 'package:gexonet/main.dart';
import 'package:gexonet/theme/gexo_colors.dart';
import 'package:gexonet/widget_view.dart';

import 'support/fake_core.dart';

/// The accessibility surface a runner can measure: every screen at Windows'
/// text sizes and at two window widths in both languages, the name every
/// control gives a screen reader, and whether the keyboard can reach and
/// operate the controls that matter.
///
/// What needs a desktop and is not here: the tray menu (it belongs to the
/// Windows shell), how a screen reader actually reads the window (Narrator on
/// a real machine), and whether a focused control looks focused to the eye on
/// a real display.

/// The dashboard sets no minimum window size, so "narrow" is a choice rather
/// than a product limit: 560 px is the narrowest a person is likely to drag it
/// to while still using it.
const double kNarrow = 560;
const double kNormal = 900;

/// Windows' text size slider, the ends and a middle.
const List<double> kScales = <double>[1.0, 1.5, 1.75, 2.25];

FakeCore populatedCore() {
  final FakeCore core = FakeCore(
    nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000,
    apps: List<Map<String, dynamic>>.generate(
        12,
        (int i) => <String, dynamic>{
              'app_id': i + 1,
              'name': 'program-number-$i-with-a-long-name.exe',
              'bytes': 1000000000 * (i + 1),
            }),
    limits: List<Map<String, dynamic>>.generate(
        12,
        (int i) => <String, dynamic>{
              'id': i + 1,
              'scope': i % 4 == 0 ? 0 : 1,
              'app_id': i + 1,
              'period': i % 2,
              'bytes': (i + 1) * 500000000,
              'warn_percent': 80,
              'on_reach': i % 3,
              'anchor_day': 1 + (i % 28),
              'enabled': true,
            }),
  );
  core.settings['live'] = jsonEncode(<String, dynamic>{
    'down_bps': 42500000,
    'up_bps': 3100000,
    'top_app_bps': 18400000,
    'events': 1200,
    'bytes': 3000000000,
    'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
    'top_name': 'chrome.exe',
  });
  return core;
}

/// First run: nothing measured yet, no budgets, and the app is not elevated,
/// which is the state a person sees before they do anything.
FakeCore firstRunCore() => FakeCore(
      nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000,
      elevated: false,
      taskExists: false,
    );

Future<AppState> pumpShell(
  WidgetTester tester, {
  required String locale,
  required double scale,
  required double width,
  double height = 720,
  required FakeCore core,
}) async {
  tester.view.physicalSize = Size(width, height);
  tester.view.devicePixelRatio = 1.0;
  addTearDown(tester.view.reset);
  tester.platformDispatcher.textScaleFactorTestValue = scale;
  addTearDown(tester.platformDispatcher.clearTextScaleFactorTestValue);
  final AppState state = AppState(core);
  await state.loadStatus();
  await state.refresh();
  state.localeCode = locale;
  await tester.pumpWidget(GexoNetApp(state: state));
  await tester.pumpAndSettle();
  return state;
}

/// Every exception the last frame left behind, newest first. One frame can
/// report more than one overflowing row.
List<String> drainErrors(WidgetTester tester) {
  final List<String> out = <String>[];
  Object? error;
  while ((error = tester.takeException()) != null) {
    out.add(error.toString().split('\n').first);
  }
  return out;
}

/// The rail's five destinations, by icon so the test does not depend on the
/// language it is checking.
const Map<String, IconData> kScreens = <String, IconData>{
  'Usage': Icons.speed,
  'Limits': Icons.data_usage,
  'Block programs': Icons.shield_outlined,
  'History': Icons.bar_chart,
  'Live usage': Icons.crop_square,
};

double _channel(double v) =>
    v <= 0.03928 ? v / 12.92 : math.pow((v + 0.055) / 1.055, 2.4).toDouble();

double _luminance(Color c) =>
    0.2126 * _channel(c.r) + 0.7152 * _channel(c.g) + 0.0722 * _channel(c.b);

double contrastOn(Color fg, Color bg) {
  final double a = _luminance(fg);
  final double b = _luminance(bg);
  final double hi = a > b ? a : b;
  final double lo = a > b ? b : a;
  return (hi + 0.05) / (lo + 0.05);
}

/// Every text colour the screens paint, against the surfaces they paint it on.
/// The card's own pair was measured before; these are the window's.
void contrastSweep() {
  const Color scaffold = Color(0xFF15171A);
  const Color rail = Color(0xFF1B1E22);
  const Color card = Color(0xFF23262B);
  const Color banner = Color(0xFF2A2226);
  final Map<String, Color> foregrounds = <String, Color>{
    'primary text': GexoColors.primaryText,
    'secondary text': GexoColors.secondaryText,
    'down': GexoColors.down,
    'up': GexoColors.up,
    'error text': const Color(0xFFE57373),
    'warning text': const Color(0xFFFFD180),
    'banner text': const Color(0xFFFFB4A9),
  };
  final Map<String, Color> surfaces = <String, Color>{
    'window': scaffold,
    'rail': rail,
    'card': card,
    'banner': banner,
  };
  final List<String> failures = <String>[];
  final StringBuffer report = StringBuffer();
  foregrounds.forEach((String name, Color fg) {
    surfaces.forEach((String surfaceName, Color bg) {
      final double ratio = contrastOn(fg, bg);
      report.write('$name on $surfaceName ${ratio.toStringAsFixed(2)}:1; ');
      // 4.5:1 is the bar for body text; the two figure colours are used at 26
      // points, where 3:1 is the bar, so they are judged at that one.
      final double bar = (name == 'down' || name == 'up') ? 3.0 : 4.5;
      if (ratio < bar) {
        failures.add('$name on $surfaceName is ${ratio.toStringAsFixed(2)}:1, under $bar:1');
      }
    });
  });
  // ignore: avoid_print
  print('contrast: $report');
  expect(failures, isEmpty);
}

/// What the focus is on, in words: the nearest semantics label or tooltip
/// above the focused element, so the order can be read rather than inferred.
String describeFocus() {
  final Element? focused = FocusManager.instance.primaryFocus?.context as Element?;
  if (focused == null) return '(none)';
  String? label;

  bool look(Element e) {
    final Widget widget = e.widget;
    // The name a screen reader would say first: an explicit semantics label,
    // then the visible word, and only then a tooltip's explanation.
    if (widget is Semantics) {
      final String? text = widget.properties.label;
      if (text != null && text.isNotEmpty) {
        label = text;
        return false;
      }
    }
    if (widget is Text && (widget.data ?? '').isNotEmpty) {
      label = widget.data;
      return false;
    }
    if (widget is Tooltip && (widget.message ?? '').isNotEmpty) {
      label = widget.message;
      return false;
    }
    return true;
  }

  // A button's own word is inside it, so look down first, then up.
  void down(Element e) {
    if (label != null) return;
    e.visitChildren((Element child) {
      if (label != null) return;
      if (look(child)) down(child);
    });
  }

  // Two passes, so a tooltip's explanation never wins over the visible word.
  bool word(Element e) {
    final Widget widget = e.widget;
    if (widget is Semantics) {
      final String? text = widget.properties.label;
      if (text != null && text.isNotEmpty) {
        label = text;
        return false;
      }
    }
    if (widget is Text && (widget.data ?? '').isNotEmpty) {
      label = widget.data;
      return false;
    }
    return true;
  }

  void downWord(Element e) {
    if (label != null) return;
    e.visitChildren((Element child) {
      if (label != null) return;
      if (word(child)) downWord(child);
    });
  }

  downWord(focused);
  if (label == null && word(focused)) focused.visitAncestorElements(word);
  if (label == null) {
    down(focused);
    if (label == null && look(focused)) focused.visitAncestorElements(look);
  }
  return label ?? '(unnamed)';
}

void main() {
  test('every text colour clears its bar on every surface it is painted on', () {
    contrastSweep();
  });

  testWidgets('every screen holds at every text size and width, in both languages',
      (WidgetTester tester) async {
    final List<String> failures = <String>[];
    int checked = 0;
    for (final String locale in <String>['en', 'ar']) {
      /* At the floor the window actually allows at that text size, and at a
       * comfortable width: green only at a width the user cannot be held to is
       * green for the wrong reason. */
      for (final double scale in kScales) {
        for (final double width in <double>[windowFloorFor(scale).width, kNormal]) {
          final AppState state =
              await pumpShell(tester, locale: locale, scale: scale, width: width, core: populatedCore());
          for (final MapEntry<String, IconData> screen in kScreens.entries) {
            await tester.tap(find.byIcon(screen.value).first);
            await tester.pumpAndSettle();
            checked++;
            for (final String error in drainErrors(tester)) {
              failures.add('$locale ${width.toInt()}px ${scale}x ${screen.key}: $error');
            }
          }
          await tester.pumpWidget(const SizedBox.shrink());
          await tester.pumpAndSettle();
          state.dispose();
        }
      }
    }
    // ignore: avoid_print
    print('text scale matrix: $checked screen builds, ${failures.length} with a layout error');
    for (final String failure in failures) {
      // ignore: avoid_print
      print('  $failure');
    }
    expect(failures, isEmpty);
  });

  testWidgets('the unattributed note holds at every text size, in both languages',
      (WidgetTester tester) async {
    /* The note under the totals is one wrapped sentence in a row of figures, and
     * that row is where a long sentence at 225 percent overflows. Same walk as
     * the settings pane: every text size, both languages, the narrowest window
     * each size allows, on the dashboard and on the record, with an unattributed
     * row in the data so the sentence is actually drawn. */
    final List<String> failures = <String>[];
    int checked = 0;
    for (final String locale in <String>['en', 'ar']) {
      for (final double scale in kScales) {
        final FakeCore core = FakeCore(
          nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000,
          apps: <Map<String, dynamic>>[
            <String, dynamic>{'app_id': 0, 'name': ''},
            for (int i = 1; i <= 6; i++)
              <String, dynamic>{
                'app_id': i,
                'name': 'program-number-$i-with-a-long-name.exe',
                'bytes': 1000000000 * i,
              },
          ],
        );
        final AppState state = await pumpShell(
          tester,
          locale: locale,
          scale: scale,
          width: windowFloorFor(scale).width,
          core: core,
        );
        for (final IconData screen in <IconData>[
          Icons.speed, // Usage: the note under today's figures
          Icons.bar_chart, // History: the same sentence about yesterday
        ]) {
          await tester.tap(find.byIcon(screen).first);
          await tester.pumpAndSettle();
          final Finder scroller = find.byType(Scrollable).first;
          final ScrollableState scroll =
              tester.state<ScrollableState>(find.byType(Scrollable).first);
          double last = -1;
          for (int page = 0; page < 12; page++) {
            checked++;
            for (final String error in drainErrors(tester)) {
              failures.add('$locale ${scale}x page $page: $error');
            }
            if (scroll.position.pixels >= scroll.position.maxScrollExtent) break;
            if (scroll.position.pixels == last) break;
            last = scroll.position.pixels;
            await tester.drag(scroller, const Offset(0, -300));
            await tester.pumpAndSettle();
          }
        }
        await tester.pumpWidget(const SizedBox.shrink());
        await tester.pumpAndSettle();
        state.dispose();
      }
    }
    // ignore: avoid_print
    print('note walk: $checked pages, ${failures.length} with a layout error');
    for (final String failure in failures) {
      // ignore: avoid_print
      print('  $failure');
    }
    expect(failures, isEmpty);
  });

  testWidgets('the settings pane holds all the way down at every text size',
      (WidgetTester tester) async {
    /* The matrix above builds each screen's first frame. The settings pane is a
     * scrolling list, so a row below the fold is never built there - and the
     * rows §8 warned about are exactly those: a long body beside a switch at 225
     * percent. This walks the whole pane, a screenful at a time, and reports the
     * page that does not fit. */
    final List<String> failures = <String>[];
    int checked = 0;
    for (final String locale in <String>['en', 'ar']) {
      for (final double scale in kScales) {
        final AppState state = await pumpShell(
          tester,
          locale: locale,
          scale: scale,
          width: windowFloorFor(scale).width,
          core: populatedCore(),
        );
        await tester.tap(find.byIcon(Icons.crop_square).first);
        await tester.pumpAndSettle();

        final Finder scroller = find.byType(Scrollable).first;
        final ScrollableState scroll =
            tester.state<ScrollableState>(find.byType(Scrollable).first);
        double last = -1;
        for (int page = 0; page < 20; page++) {
          checked++;
          for (final String error in drainErrors(tester)) {
            failures.add('$locale ${scale}x settings page $page: $error');
          }
          if (scroll.position.pixels >= scroll.position.maxScrollExtent) break;
          if (scroll.position.pixels == last) break;
          last = scroll.position.pixels;
          await tester.drag(scroller, const Offset(0, -300));
          await tester.pumpAndSettle();
        }
        await tester.pumpWidget(const SizedBox.shrink());
        await tester.pumpAndSettle();
        state.dispose();
      }
    }
    // ignore: avoid_print
    print('settings walk: $checked pages, ${failures.length} with a layout error');
    for (final String failure in failures) {
      // ignore: avoid_print
      print('  $failure');
    }
    expect(failures, isEmpty);
  });

  testWidgets('the size the window opens at holds at every text size',
      (WidgetTester tester) async {
    /* The dashboard opens at 1280x720 and does not remember a size (the runner
     * creates it at that size every time), so the launch-broken case is a
     * question about this one size. If a saved size is ever added, this is the
     * test that has to grow with it. */
    final List<String> failures = <String>[];
    for (final String locale in <String>['en', 'ar']) {
      for (final double scale in kScales) {
        final AppState state = await pumpShell(
            tester, locale: locale, scale: scale, width: 1280, core: populatedCore());
        for (final MapEntry<String, IconData> screen in kScreens.entries) {
          await tester.tap(find.byIcon(screen.value).first);
          await tester.pumpAndSettle();
          for (final String error in drainErrors(tester)) {
            failures.add('$locale ${scale}x at 1280x720 $screen.key: $error');
          }
        }
        await tester.pumpWidget(const SizedBox.shrink());
        await tester.pumpAndSettle();
        state.dispose();
      }
    }
    expect(failures, isEmpty);
  });

  testWidgets('the keyboard reaches the controls, in a sensible order',
      (WidgetTester tester) async {
    final AppState state = await pumpShell(
        tester, locale: 'en', scale: 1.0, width: kNormal, core: populatedCore());

    /// Every stop the keyboard makes while the given screen is open.
    Future<List<String>> stopsOn(IconData screen, {int presses = 12}) async {
      await tester.tap(find.byIcon(screen).first);
      await tester.pumpAndSettle();
      final List<String> stops = <String>[];
      for (int i = 0; i < presses; i++) {
        await tester.sendKeyEvent(LogicalKeyboardKey.tab);
        await tester.pumpAndSettle();
        stops.add(describeFocus());
      }
      return stops;
    }

    final List<String> usageStops = await stopsOn(Icons.speed);
    final List<String> limitStops = await stopsOn(Icons.data_usage);
    final List<String> accessStops = await stopsOn(Icons.shield_outlined);
    final List<String> settingsStops = await stopsOn(Icons.crop_square);
    // ignore: avoid_print
    print('keyboard on Usage: ${usageStops.join(' > ')}');
    // ignore: avoid_print
    print('keyboard on Limits: ${limitStops.join(' > ')}');
    // ignore: avoid_print
    print('keyboard on Access: ${accessStops.join(' > ')}');
    // ignore: avoid_print
    print('keyboard on Rectangle: ${settingsStops.join(' > ')}');

    // Using the keyboard has to turn focus highlights on, or a focused control
    // looks exactly like an idle one.
    expect(FocusManager.instance.highlightMode, FocusHighlightMode.traditional,
        reason: 'the keyboard has to turn focus highlights on');

    // The rail, in order, from a screen with nothing else to reach.
    expect(usageStops, containsAllInOrder(<String>[
      'Usage',
      'Limits',
      'Block programs',
      'History',
      'Live usage',
    ]));

    /* The body of each screen, not only the rail. The dashboard has no control
     * to reach, which is why it is the control for "the rail is all there is":
     * every stop on it belongs to the rail. The other three have controls and
     * the keyboard has to reach them. */
    expect(limitStops, contains('Add limit'));
    expect(limitStops, contains('Remove'));
    expect(accessStops, contains('Remove all GexoNet rules'));
    expect(settingsStops, contains('Show live usage'));

    await tester.pumpWidget(const SizedBox.shrink());
    await tester.pumpAndSettle();
    state.dispose();
  });

  testWidgets('the size the window opens at holds at every text size',
      (WidgetTester tester) async {
    /* The dashboard opens at 1280x720 and does not remember a size (the runner
     * creates it at that size every time), so the launch-broken case is a
     * question about this one size. If a saved size is ever added, this is the
     * test that has to grow with it. */
    final List<String> failures = <String>[];
    for (final String locale in <String>['en', 'ar']) {
      for (final double scale in kScales) {
        final AppState state = await pumpShell(
            tester, locale: locale, scale: scale, width: 1280, core: populatedCore());
        for (final MapEntry<String, IconData> screen in kScreens.entries) {
          await tester.tap(find.byIcon(screen.value).first);
          await tester.pumpAndSettle();
          for (final String error in drainErrors(tester)) {
            failures.add('$locale ${scale}x at 1280x720 $screen.key: $error');
          }
        }
        await tester.pumpWidget(const SizedBox.shrink());
        await tester.pumpAndSettle();
        state.dispose();
      }
    }
    expect(failures, isEmpty);
  });

  testWidgets('the window minimum is a size the layout actually fits in',
      (WidgetTester tester) async {
    /* The runner refuses to make the window smaller than this (see
     * WM_GETMINMAXINFO in app/windows/runner/win32_window.cpp). It is the
     * smallest size at which every screen lays out with no overflow at 100
     * percent text in both languages. The height is what binds: 400 high
     * overflows at every width tried and 420 is the first that holds, because
     * the rail's five destinations and its two buttons need that much; 300 wide
     * is where the live figure row breaks. 360x440 leaves a little air on both.
     * If the layout grows past this, this test fails rather than letting the
     * window enforce a size the app no longer fits in.
     *
     * Larger text needs a larger window; at 225 percent even 500 wide
     * overflows, and 560 is the smallest that holds. The floor cannot scale
     * with the text without making the window unusable at the default size, so
     * the floor is the 100 percent measurement and the limit is stated. */
    final double kMinClientWidth = windowFloorFor(1.0).width;
    final double kMinClientHeight = windowFloorFor(1.0).height;
    final List<String> failures = <String>[];
    for (final String locale in <String>['en', 'ar']) {
      final AppState state = await pumpShell(
          tester,
          locale: locale,
          scale: 1.0,
          width: kMinClientWidth,
          height: kMinClientHeight,
          core: populatedCore());
      for (final MapEntry<String, IconData> screen in kScreens.entries) {
        await tester.tap(find.byIcon(screen.value).first);
        await tester.pumpAndSettle();
        for (final String error in drainErrors(tester)) {
          failures.add('$locale at the minimum $screen.key: $error');
        }
      }
      await tester.pumpWidget(const SizedBox.shrink());
      await tester.pumpAndSettle();
      state.dispose();
    }
    expect(failures, isEmpty);
  });

  testWidgets('every control a person must reach names itself, in both languages',
      (WidgetTester tester) async {
    final List<String> failures = <String>[];
    int named = 0;
    for (final String locale in <String>['en', 'ar']) {
      final AppLocalizations l10n = locale == 'ar'
          ? AppLocalizationsAr()
          : AppLocalizationsEn();
      final SemanticsHandle handle = tester.ensureSemantics();
      final AppState state = await pumpShell(
          tester, locale: locale, scale: 1.0, width: kNormal, core: populatedCore());
      for (final MapEntry<String, IconData> screen in kScreens.entries) {
        await tester.tap(find.byIcon(screen.value).first);
        await tester.pumpAndSettle();
        final SemanticsNode? root =
            tester.binding.pipelineOwner.semanticsOwner?.rootSemanticsNode;
        if (root == null) continue;
        final List<SemanticsNode> queue = <SemanticsNode>[root];
        while (queue.isNotEmpty) {
          final SemanticsNode node = queue.removeLast();
          final SemanticsData data = node.getSemanticsData();
          /* A merged node is announced as one thing with its children's words
           * folded in, so its children are not separate controls and must not
           * be judged as if they were. */
          final bool merged = node.mergeAllDescendantsIntoThisNode;
          if (!merged) {
            node.visitChildren((SemanticsNode child) {
              queue.add(child);
              return true;
            });
          }
          if (node.isMergedIntoParent) continue;
          if (data.hasFlag(SemanticsFlag.isHidden)) continue;
          final bool acts = data.hasAction(SemanticsAction.tap) ||
              data.hasAction(SemanticsAction.longPress);
          if (!acts) continue;
          named++;
          if (data.label.trim().isEmpty && data.tooltip.trim().isEmpty) {
            failures.add('$locale $screen.key: a control with a tap action has no '
                'label and no tooltip (rect ${node.rect})');
          }
        }
      }
      /* Quit says Quit. The tooltip explains what it does, and an explanation
       * is not a name: a screen reader reading a whole sentence for a button
       * labelled Quit is the label coming from the wrong source. */
      expect(find.bySemanticsLabel(RegExp('^${RegExp.escape(l10n.quit)}\$')), findsWidgets,
          reason: '$locale: the Quit button has to announce its own word');
      /* Scoped to controls: the same sentence is legitimately a line of text in
       * the settings pane, and a plain text node is not a control name. What
       * must never carry it is a control. */
      expect(
          find.descendant(
              of: find.byWidgetPredicate((Widget w) =>
                  w is TextButton || w is FilledButton || w is IconButton),
              matching:
                  find.bySemanticsLabel(RegExp(RegExp.escape(l10n.quitStopsMeter)))),
          findsNothing,
          reason: '$locale: a tooltip explanation must not become a control name');

      // The controls whose wording matters are the app's own, not a fallback.
      for (final String word in <String>[
        l10n.usage,
        l10n.limits,
        l10n.access,
        l10n.history,
        l10n.rectangle,
        l10n.quit,
      ]) {
        if (find.bySemanticsLabel(RegExp(RegExp.escape(word))).evaluate().isEmpty) {
          failures.add('$locale: nothing announces "$word"');
        }
      }
      await tester.pumpWidget(const SizedBox.shrink());
      await tester.pumpAndSettle();
      state.dispose();
      handle.dispose();
    }
    // ignore: avoid_print
    print('semantics: $named controls with an action, ${failures.length} unnamed');
    for (final String failure in failures) {
      // ignore: avoid_print
      print('  $failure');
    }
    expect(failures, isEmpty);
  });

  testWidgets('the first-run screens hold at every text size, in both languages',
      (WidgetTester tester) async {
    final List<String> failures = <String>[];
    int checked = 0;
    for (final String locale in <String>['en', 'ar']) {
      for (final double scale in kScales) {
        final AppState state = await pumpShell(
            tester,
            locale: locale,
            scale: scale,
            width: windowFloorFor(scale).width,
            core: firstRunCore());
        for (final MapEntry<String, IconData> screen in kScreens.entries) {
          await tester.tap(find.byIcon(screen.value).first);
          await tester.pumpAndSettle();
          checked++;
          for (final String error in drainErrors(tester)) {
            failures.add('first run $locale ${scale}x ${screen.key}: $error');
          }
        }
        await tester.pumpWidget(const SizedBox.shrink());
        await tester.pumpAndSettle();
        state.dispose();
      }
    }
    // ignore: avoid_print
    print('first-run matrix: $checked screen builds, ${failures.length} with a layout error');
    for (final String failure in failures) {
      // ignore: avoid_print
      print('  $failure');
    }
    expect(failures, isEmpty);
  });

  testWidgets('the rectangle holds at every text size, in both languages',
      (WidgetTester tester) async {
    final List<String> failures = <String>[];
    int checked = 0;
    for (final String locale in <String>['en', 'ar']) {
      for (final double scale in kScales) {
        for (final double width in <double>[180, 360]) {
          tester.view.physicalSize = Size(width, 120);
          tester.view.devicePixelRatio = 1.0;
          addTearDown(tester.view.reset);
          tester.platformDispatcher.textScaleFactorTestValue = scale;
          addTearDown(tester.platformDispatcher.clearTextScaleFactorTestValue);
          await tester.pumpWidget(MaterialApp(
            locale: Locale(locale),
            localizationsDelegates: const <LocalizationsDelegate<dynamic>>[
              ...AppLocalizations.localizationsDelegates,
              GlobalMaterialLocalizations.delegate,
              GlobalWidgetsLocalizations.delegate,
              GlobalCupertinoLocalizations.delegate,
            ],
            supportedLocales: AppLocalizations.supportedLocales,
            home: WidgetCard(core: populatedCore()),
          ));
          await tester.pump(const Duration(milliseconds: 200));
          checked++;
          for (final String error in drainErrors(tester)) {
            failures.add('rectangle $locale ${width.toInt()}px ${scale}x: $error');
          }
        }
      }
    }
    // ignore: avoid_print
    print('rectangle matrix: $checked builds, ${failures.length} with a layout error');
    for (final String failure in failures) {
      // ignore: avoid_print
      print('  $failure');
    }
    expect(failures, isEmpty);
  });
}
