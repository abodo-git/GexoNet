import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/core/models.dart';
import 'package:gexonet/format/units.dart';

void main() {
  unattributedLabelTests();
  test('speeds scale in powers of 1000 and keep the unit separate', () {
    expect(formatBitsPerSecond(0), const Formatted('0', 'bps'));
    expect(formatBitsPerSecond(999), const Formatted('999', 'bps'));
    expect(formatBitsPerSecond(1000), const Formatted('1', 'Kbps'));
    expect(formatBitsPerSecond(1500000), const Formatted('1.5', 'Mbps'));
    expect(formatBitsPerSecond(125000000), const Formatted('125', 'Mbps'));
  });

  test('byte totals honour the unit style', () {
    expect(formatBytes(0), const Formatted('0', 'B'));
    expect(formatBytes(1000), const Formatted('1', 'KB'));
    expect(formatBytes(1024), const Formatted('1.02', 'KB'));
    expect(formatBytes(1024, style: UnitStyle.iec), const Formatted('1', 'KiB'));
    expect(formatBytes(5000000000), const Formatted('5', 'GB'));
  });

  test('an axis picks one unit for every label', () {
    expect(axisUnitForBits(98000000), 'Mbps');
    expect(axisUnitForBits(2000), 'Kbps');
  });

  test('trailing zeros are trimmed, not padded', () {
    expect(formatBitsPerSecond(2000000).value, '2');
    expect(formatBitsPerSecond(2500000).value, '2.5');
  });
}

void unattributedLabelTests() {
  test('a row with no program name is a category, not a program', () {
    final AppUsage row =
        AppUsage.fromJson(<String, dynamic>{'app_id': 0, 'bytes': 6059378, 'name': ''});
    // The data carries no invented name; the screen supplies the localized
    // label, so an Arabic build does not print the English word "Unknown".
    expect(row.isUnattributed, isTrue);
    expect(row.name, isEmpty);
    expect(row.bytes, 6059378);
    final AppUsage named =
        AppUsage.fromJson(<String, dynamic>{'app_id': 7, 'bytes': 10, 'name': 'curl.exe'});
    expect(named.isUnattributed, isFalse);
    expect(named.name, 'curl.exe');
  });
}
