import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/main.dart';

import 'support/fake_core.dart';

void main() {
  Future<void> pumpShell(WidgetTester tester, FakeCore core) async {
    final AppState state = AppState(core);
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
    expect(find.text('3 GB'), findsOneWidget);
    expect(find.textContaining('Today'), findsOneWidget);
  });

  testWidgets('limits screen says when there is nothing yet', (WidgetTester tester) async {
    await pumpShell(tester, FakeCore());
    await tester.tap(find.text('Limits'));
    await tester.pumpAndSettle();
    expect(find.text('No limits yet'), findsOneWidget);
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
    expect(find.textContaining('Daily 5 GB'), findsOneWidget);
    expect(find.textContaining('block when reached'), findsOneWidget);
  });

  testWidgets('access screen offers a switch per program', (WidgetTester tester) async {
    await pumpShell(
      tester,
      FakeCore(apps: <Map<String, dynamic>>[
        <String, dynamic>{'app_id': 5, 'name': 'game.exe', 'bytes': 900000},
      ]),
    );
    await tester.tap(find.text('Access'));
    await tester.pumpAndSettle();
    expect(find.byType(SwitchListTile), findsOneWidget);
    expect(find.textContaining('Allowed'), findsOneWidget);
  });
}
