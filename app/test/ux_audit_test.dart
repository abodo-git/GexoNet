import 'dart:convert';
import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/core/models.dart';
import 'package:gexonet/l10n/app_localizations.dart';
import 'package:gexonet/main.dart';
import 'package:flutter_localizations/flutter_localizations.dart';
import 'package:gexonet/theme/gexo_colors.dart';
import 'package:gexonet/widget_view.dart';

import 'support/fake_core.dart';

/// UX properties that can be measured without a screen: contrast, overflow at
/// the sizes the rectangle actually uses, numerals and direction in Arabic, and
/// whether a control says what it does to a screen reader.
///
/// What cannot be measured here, and needs a desktop: real rendering, real
/// clicks, tray behaviour, DPI switching on a live window, and how any of it
/// feels.

double _luminance(Color c) {
  double channel(double v) =>
      v <= 0.03928 ? v / 12.92 : math.pow((v + 0.055) / 1.055, 2.4).toDouble();
  return 0.2126 * channel(c.r) + 0.7152 * channel(c.g) + 0.0722 * channel(c.b);
}

double contrast(Color a, Color b) {
  final double la = _luminance(a);
  final double lb = _luminance(b);
  final double hi = la > lb ? la : lb;
  final double lo = la > lb ? lb : la;
  return (hi + 0.05) / (lo + 0.05);
}

void main() {
  test('the text on the card meets the contrast a reader needs', () {
    // The card paints over a dark desktop, so its own colour is the background.
    const Color bg = Color(0xFF1B1D21);
    final double primary = contrast(GexoColors.primaryText, bg);
    final double secondary = contrast(GexoColors.secondaryText, bg);
    final double down = contrast(GexoColors.down, bg);
    final double up = contrast(GexoColors.up, bg);
    // ignore: avoid_print
    print('contrast: primary ${primary.toStringAsFixed(2)}:1, '
        'secondary ${secondary.toStringAsFixed(2)}:1, '
        'down ${down.toStringAsFixed(2)}:1, up ${up.toStringAsFixed(2)}:1');
    expect(primary, greaterThan(4.5), reason: 'body text needs 4.5:1');
    expect(secondary, greaterThan(4.5), reason: 'the small labels need 4.5:1');
    // The big figures are large text: 3:1 is the bar they have to clear.
    expect(down, greaterThan(3.0));
    expect(up, greaterThan(3.0));
  });

  testWidgets('a very long program name does not overflow the card',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000000,
      'up_bps': 3100000000,
      'top_app_bps': 18400000000,
      'events': 1200,
      'bytes': 3000000000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
      'top_name': 'a-very-long-program-name-that-keeps-going-and-going.exe',
    });
    await tester.pumpWidget(MaterialApp(
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core),
    ));
    await tester.pump(const Duration(milliseconds: 200));
    expect(tester.takeException(), isNull,
        reason: 'the rectangle must not throw a layout overflow');
  });

  testWidgets('the small controls are big enough to hit', (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    await tester.pumpWidget(MaterialApp(
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core),
    ));
    await tester.pump(const Duration(milliseconds: 200));

    // Microsoft's own desktop guidance is 24x24 for a mouse target and 32x32
    // for touch; 48x48 is the Material figure. The rectangle is a mouse-first
    // control, so 24x24 is the bar, measured on the tappable area rather than
    // on the glyph drawn inside it.
    final Size closeSize = tester.getSize(find.byType(InkWell).first);
    // ignore: avoid_print
    print('close button tap target: ${closeSize.width}x${closeSize.height}');
    expect(closeSize.width, greaterThanOrEqualTo(24.0));
    expect(closeSize.height, greaterThanOrEqualTo(24.0));
  });

  testWidgets('the card survives the text sizes Windows offers',
      (WidgetTester tester) async {
    for (final double scale in <double>[1.25, 1.5]) {
      final FakeCore core = FakeCore();
      core.settings['live'] = jsonEncode(<String, dynamic>{
        'down_bps': 42500000,
        'up_bps': 3100000,
        'top_app_bps': 18400000,
        'events': 1200,
        'bytes': 3000000000,
        'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
        'top_name': 'chrome.exe',
      });
      await tester.pumpWidget(MaterialApp(
        localizationsDelegates: AppLocalizations.localizationsDelegates,
        supportedLocales: AppLocalizations.supportedLocales,
        builder: (BuildContext context, Widget? child) => MediaQuery(
          data: MediaQuery.of(context).copyWith(textScaler: TextScaler.linear(scale)),
          child: child!,
        ),
        home: WidgetCard(core: core),
      ));
      await tester.pump(const Duration(milliseconds: 200));
      expect(tester.takeException(), isNull,
          reason: 'the rectangle must not overflow at text scale $scale');
    }
  });

  testWidgets('the close button says what it does to a screen reader',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    final SemanticsHandle handle = tester.ensureSemantics();
    await tester.pumpWidget(MaterialApp(
      localizationsDelegates: AppLocalizations.localizationsDelegates,
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core),
    ));
    await tester.pump(const Duration(milliseconds: 200));

    // A bare icon is silent to a screen reader; the control has to name itself.
    final Finder closeButton = find.bySemanticsLabel(RegExp('Hide the rectangle'));
    expect(closeButton, findsOneWidget,
        reason: 'the close button must expose its label, not just its icon');
    handle.dispose();
  });

  testWidgets('a long history list builds without breaking', (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    // A year of browsing leaves hundreds of programs; the screen has to build
    // with them rather than assume a handful.
    state.apps = List<AppUsage>.generate(
        400,
        (int i) => AppUsage(
            appId: i + 1, name: 'program-number-$i-with-a-long-name.exe', bytes: 1000000 * (i + 1)));
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    expect(tester.takeException(), isNull,
        reason: 'a long program list must not throw or overflow');
    state.dispose();
  });

  testWidgets('the Arabic build shows Latin numerals and reads right to left',
      (WidgetTester tester) async {
    final FakeCore core = FakeCore();
    core.settings['locale'] = 'ar';
    core.settings['live'] = jsonEncode(<String, dynamic>{
      'down_bps': 42500000,
      'up_bps': 3100000,
      'top_app_bps': 18400000,
      'events': 1200,
      'bytes': 3000000000,
      'ts': DateTime.now().millisecondsSinceEpoch ~/ 1000 + 3600,
      'top_name': 'chrome.exe',
    });
    await tester.pumpWidget(MaterialApp(
      locale: const Locale('ar'),
      localizationsDelegates: const <LocalizationsDelegate<dynamic>>[
        ...AppLocalizations.localizationsDelegates,
        GlobalMaterialLocalizations.delegate,
        GlobalWidgetsLocalizations.delegate,
        GlobalCupertinoLocalizations.delegate,
      ],
      supportedLocales: AppLocalizations.supportedLocales,
      home: WidgetCard(core: core),
    ));
    await tester.pump(const Duration(milliseconds: 200));

    final Iterable<String> texts = tester
        .widgetList<Text>(find.byType(Text))
        .map((Text t) => t.data ?? '')
        .where((String s) => s.isNotEmpty);
    for (final String s in texts) {
      expect(RegExp(r'[٠-٩۰-۹]').hasMatch(s), isFalse,
          reason: 'Arabic build printed Arabic-Indic digits in "$s"');
    }
    expect(
        Directionality.of(tester.element(find.byType(WidgetCard))), TextDirection.rtl,
        reason: 'an Arabic build has to lay out right to left');
  });
}
