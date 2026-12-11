import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/format/units.dart';

void main() {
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
