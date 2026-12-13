import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/app_state.dart';
import 'package:gexonet/layout/window_floor.dart';
import 'package:gexonet/main.dart';

import 'support/fake_core.dart';

void main() {
  test('the window floor follows the text size', () {
    expect(windowFloorFor(1.0).width, 382);
    expect(windowFloorFor(1.5).width, closeTo(519, 1));
    expect(windowFloorFor(1.75).width, closeTo(588, 1));
    expect(windowFloorFor(2.25).width, 725);
    // The height does not move: the screens scroll instead.
    for (final double scale in <double>[1.0, 1.5, 2.25]) {
      expect(windowFloorFor(scale).height, 440);
    }
    // And the rail always gets exactly what its labels need, with the body
    // keeping the width it is laid out for.
    for (final double scale in <double>[1.0, 1.5, 2.25]) {
      expect(windowFloorFor(scale).width, railWidthFor(scale) + bodyWidthFor(scale));
    }
  });

  testWidgets('the app asks the window for that floor', (WidgetTester tester) async {
    final List<MethodCall> calls = <MethodCall>[];
    tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
      const MethodChannel('gexonet/window'),
      (MethodCall call) async {
        calls.add(call);
        return null;
      },
    );
    addTearDown(() => tester.binding.defaultBinaryMessenger
        .setMockMethodCallHandler(const MethodChannel('gexonet/window'), null));

    tester.view.physicalSize = const Size(900, 700);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.reset);
    tester.platformDispatcher.textScaleFactorTestValue = 1.5;
    addTearDown(tester.platformDispatcher.clearTextScaleFactorTestValue);

    final AppState state = AppState(FakeCore());
    await state.loadStatus();
    await state.refresh();
    await tester.pumpWidget(GexoNetApp(state: state));
    await tester.pumpAndSettle();

    final MethodCall call = calls.lastWhere((MethodCall c) => c.method == 'setMinSize');
    final Map<dynamic, dynamic> args = call.arguments as Map<dynamic, dynamic>;
    expect(args['width'], closeTo(519, 1));
    expect(args['height'], 440);
  });
}

// A second group of assertions about today's totals, kept here so the file
// named for the day boundary is the one that holds them.
