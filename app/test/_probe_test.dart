import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/l10n/app_localizations.dart';
import 'package:gexonet/main.dart';

import 'accessibility_test.dart' as acc;
import 'support/fake_core.dart';

void main() {
  testWidgets('limits screen alone: does Tab reach Add limit', (WidgetTester tester) async {
    tester.view.physicalSize = const Size(900, 720);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    final AppState state = AppState(FakeCore(
      nowSeconds: DateTime(2026, 12, 11, 14, 30).millisecondsSinceEpoch ~/ 1000,
      limits: <Map<String, dynamic>>[
        <String, dynamic>{
          'id': 1, 'scope': 0, 'app_id': 0, 'period': 0, 'bytes': 5000000000,
          'warn_percent': 80, 'on_reach': 2, 'anchor_day': 1, 'enabled': true,
        },
      ],
    ));
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();
    await tester.tap(find.byIcon(Icons.data_usage).first);
    await tester.pumpAndSettle();
    for (int i = 0; i < 14; i++) {
      await tester.sendKeyEvent(LogicalKeyboardKey.tab);
      await tester.pumpAndSettle();
      // ignore: avoid_print
      print('STOP $i ${acc.describeFocus()}');
    }
    await tester.pumpWidget(const SizedBox.shrink());
    state.dispose();
  });
}
