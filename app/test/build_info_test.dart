import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/build_info.dart';

void main() {
  test('the label carries the short commit and the build time', () {
    expect(BuildInfo.describe('a1b2c3d4e5f6', '2026-12-14T06:20:31.123Z'),
        'a1b2c3d · 2026-12-14 06:20 UTC');
  });

  test('a commit without a time is still a label', () {
    expect(BuildInfo.describe('a1b2c3d4e5f6', ''), 'a1b2c3d');
  });

  test('a build that carried nothing draws nothing', () {
    // A plain local run must not show a blank slot that reads as information.
    expect(BuildInfo.describe('', '2026-12-14T06:20:31Z'), '');
    expect(BuildInfo.describe('', ''), '');
  });

  test('an offset timestamp is normalised to UTC, so two builds compare', () {
    expect(BuildInfo.describe('abc1234', '2026-12-14T08:20:00+02:00'),
        'abc1234 · 2026-12-14 06:20 UTC');
  });
}
