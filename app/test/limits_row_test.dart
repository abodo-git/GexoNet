import 'dart:io';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/main.dart';

import 'golden_test.dart' show loadRealFonts;
import 'support/fake_core.dart';

/// The limits row is the last place a program's name can live.
///
/// The case that found this: a program limit whose program has transferred
/// nothing today, so it is not in the dashboard's list of programs. The row used
/// to fall back to «برنامج بعينه» - "a particular program" - which is a bug
/// reading like a policy: the name was never lost, the row just asked the wrong
/// place for it. It reads the name the limit carries now.
void main() {
  testWidgets('a program limit names its program even when it was quiet today',
      skip: !Platform.isLinux, (WidgetTester tester) async {
    await loadRealFonts();
    tester.view.physicalSize = const Size(900, 560);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);

    final FakeCore core = FakeCore(
      // No apps at all: nothing has transferred anything today.
      apps: const <Map<String, dynamic>>[],
      limits: <Map<String, dynamic>>[
        <String, dynamic>{
          'id': 1,
          'scope': 1,
          'app_id': 7,
          'period': 1,
          'bytes': 5000000000,
          'warn_percent': 80,
          'on_reach': 2,
          'anchor_day': 1,
          'enabled': true,
          'app_name': 'chrome.exe',
        },
      ],
    );
    final AppState state = AppState(core);
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Limits').first);
    await tester.pumpAndSettle();

    expect(find.textContaining('chrome.exe'), findsOneWidget);
    expect(find.text('One program'), findsNothing);
    await expectLater(
        find.byType(GexoNetApp), matchesGoldenFile('goldens/limits_row_program.png'));
  });
}
