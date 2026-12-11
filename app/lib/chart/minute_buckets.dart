/// The math behind the small rectangle: recent minutes as columns.
///
/// Kept separate from the widget so it can be tested without a screen, and so
/// the layout values the user may still change sit in one place.
library;

class TrafficPoint {
  const TrafficPoint(this.second, this.down, this.up);
  final int second;
  final int down;
  final int up;
}

class TrafficBucket {
  const TrafficBucket({required this.startSecond, required this.down, required this.up});
  final int startSecond;
  final int down;
  final int up;

  int get total => down + up;
}

class ChartSpec {
  const ChartSpec({
    this.window = const Duration(minutes: 2),
    this.bucket = const Duration(seconds: 5),
  });

  final Duration window;
  final Duration bucket;

  int get bucketCount => window.inSeconds ~/ bucket.inSeconds;
}

/// Fills every bucket in the window, oldest first, so a quiet minute shows as
/// empty columns rather than a gap that shifts the axis.
List<TrafficBucket> bucketize(
  Iterable<TrafficPoint> points, {
  required int nowSecond,
  ChartSpec spec = const ChartSpec(),
}) {
  final int windowSeconds = spec.window.inSeconds;
  final int bucketSeconds = spec.bucket.inSeconds;
  final int start = nowSecond - windowSeconds + 1;
  final int count = windowSeconds ~/ bucketSeconds;
  final List<int> down = List<int>.filled(count, 0);
  final List<int> up = List<int>.filled(count, 0);

  for (final TrafficPoint p in points) {
    if (p.second < start || p.second > nowSecond) continue;
    final int index = (p.second - start) ~/ bucketSeconds;
    if (index < 0 || index >= count) continue;
    down[index] += p.down;
    up[index] += p.up;
  }

  return List<TrafficBucket>.generate(
    count,
    (int i) => TrafficBucket(
      startSecond: start + i * bucketSeconds,
      down: down[i],
      up: up[i],
    ),
  );
}

/// Reading order. Arabic runs right to left, so the newest column sits on the
/// left there and on the right in English.
List<TrafficBucket> inReadingOrder(List<TrafficBucket> buckets, {required bool rtl}) {
  return rtl ? buckets.reversed.toList(growable: false) : buckets;
}

/// Axis labels: a handful of round numbers, never one per column.
List<double> axisTicks(double maxValue, {int count = 4}) {
  if (maxValue <= 0 || count < 2) return const <double>[0];
  final double rawStep = maxValue / (count - 1);
  final double magnitude = _pow10((rawStep.abs()).floorLog10());
  final double step = (rawStep / magnitude).ceil() * magnitude;
  return List<double>.generate(count, (int i) => i * step);
}

extension on double {
  int floorLog10() {
    if (this <= 0) return 0;
    int e = 0;
    double v = this;
    while (v >= 10) {
      v /= 10;
      e++;
    }
    while (v < 1) {
      v *= 10;
      e--;
    }
    return e;
  }
}

double _pow10(int exponent) {
  double v = 1;
  if (exponent >= 0) {
    for (int i = 0; i < exponent; i++) {
      v *= 10;
    }
  } else {
    for (int i = 0; i < -exponent; i++) {
      v /= 10;
    }
  }
  return v;
}
