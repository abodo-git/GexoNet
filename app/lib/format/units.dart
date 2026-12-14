/// Number formatting for speeds and totals.
///
/// The reference display this project replaces wrote the unit on every row and
/// changed scale mid-chart. One rule here instead: bits per second for live
/// speed, bytes for totals, the unit written once by the caller, and the same
/// rounding everywhere so two screens never disagree about the same number.
library;

enum UnitStyle {
  /// Powers of 1000, what network providers and Windows report.
  si,

  /// Powers of 1024, what file sizes usually mean.
  iec,
}

const List<String> _bitUnits = <String>['bps', 'Kbps', 'Mbps', 'Gbps', 'Tbps'];
const List<String> _byteUnitsSi = <String>['B', 'KB', 'MB', 'GB', 'TB', 'PB'];
const List<String> _byteUnitsIec = <String>['B', 'KiB', 'MiB', 'GiB', 'TiB', 'PiB'];

class Formatted {
  const Formatted(this.value, this.unit);
  final String value;
  final String unit;

  @override
  String toString() => '$value $unit';

  @override
  bool operator ==(Object other) =>
      other is Formatted && other.value == value && other.unit == unit;

  @override
  int get hashCode => Object.hash(value, unit);
}

String _trim(double v, int decimals) {
  final String text = v.toStringAsFixed(decimals);
  if (!text.contains('.')) return text;
  return text.replaceFirst(RegExp(r'\.?0+$'), '');
}

/// Bits per second, scaled to one of bps, Kbps, Mbps, Gbps, Tbps.
Formatted formatBitsPerSecond(double bitsPerSecond) {
  if (!bitsPerSecond.isFinite || bitsPerSecond <= 0) return const Formatted('0', 'bps');
  int index = 0;
  double value = bitsPerSecond;
  while (value >= 1000 && index < _bitUnits.length - 1) {
    value /= 1000;
    index++;
  }
  final int decimals = value >= 100 ? 0 : (value >= 10 ? 1 : 2);
  return Formatted(_trim(value, decimals), _bitUnits[index]);
}

/// The byte count [formatBytes] actually draws, put back into bytes: the same
/// figure after its own rounding, in the unit it was drawn in.
///
/// Two figures a person is meant to subtract from each other have to subtract
/// on the screen, not only in the data, so the difference a note carries is
/// computed from these and not from the measured values.
int displayBytes(int bytes, {UnitStyle style = UnitStyle.si}) {
  if (bytes <= 0) return 0;
  final int base = style == UnitStyle.si ? 1000 : 1024;
  final List<String> units = style == UnitStyle.si ? _byteUnitsSi : _byteUnitsIec;
  int index = 0;
  double value = bytes.toDouble();
  while (value >= base && index < units.length - 1) {
    value /= base;
    index++;
  }
  final int decimals = value >= 100 ? 0 : (value >= 10 ? 1 : 2);
  final double drawn = double.parse(_trim(value, decimals));
  double scale = 1;
  for (int i = 0; i < index; i++) {
    scale *= base;
  }
  return (drawn * scale).round();
}

/// A byte count, in the chosen unit style.
Formatted formatBytes(int bytes, {UnitStyle style = UnitStyle.si}) {
  if (bytes <= 0) return const Formatted('0', 'B');
  final int base = style == UnitStyle.si ? 1000 : 1024;
  final List<String> units = style == UnitStyle.si ? _byteUnitsSi : _byteUnitsIec;
  int index = 0;
  double value = bytes.toDouble();
  while (value >= base && index < units.length - 1) {
    value /= base;
    index++;
  }
  final int decimals = value >= 100 ? 0 : (value >= 10 ? 1 : 2);
  return Formatted(_trim(value, decimals), units[index]);
}

