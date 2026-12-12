import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/chart/minute_buckets.dart';

void main() {
  test('the peak is divided by the bucket size the data came in', () {
    // One column holding a whole minute of traffic: 1 MB in 60 seconds is
    // 133 kbit/s. Divided by five seconds it read as 1.6 Mbit/s, twelve times
    // the real figure, because the divisor was a number written beside the
    // code rather than the bucket's own duration.
    const TrafficBucket minute =
        TrafficBucket(startSecond: 0, down: 1000000, up: 0);
    expect(peakBitsPerSecond(<TrafficBucket>[minute], bucketSeconds: 60),
        closeTo(133333.33, 0.01));
    expect(peakBitsPerSecond(<TrafficBucket>[minute], bucketSeconds: 5),
        closeTo(1600000, 0.01));
    expect(peakBitsPerSecond(<TrafficBucket>[], bucketSeconds: 60), 0);
    // A zero or nonsense width must not divide by zero.
    expect(peakBitsPerSecond(<TrafficBucket>[minute], bucketSeconds: 0).isFinite,
        isTrue);
  });

  const ChartSpec spec = ChartSpec(window: Duration(minutes: 2), bucket: Duration(seconds: 5));

  test('every bucket in the window exists, oldest first', () {
    final List<TrafficBucket> buckets =
        bucketize(const <TrafficPoint>[], nowSecond: 1000, spec: spec);
    expect(buckets.length, 24);
    expect(buckets.first.startSecond, 1000 - 120 + 1);
    expect(buckets.last.startSecond, 1000 - 5 + 1);
    expect(buckets.every((TrafficBucket b) => b.total == 0), isTrue);
  });

  test('points land in their bucket and add up', () {
    final List<TrafficBucket> buckets = bucketize(
      const <TrafficPoint>[
        TrafficPoint(990, 100, 10),
        TrafficPoint(991, 50, 5),
        TrafficPoint(1000, 7, 3),
      ],
      nowSecond: 1000,
      spec: spec,
    );
    final int total = buckets.fold<int>(0, (int sum, TrafficBucket b) => sum + b.total);
    expect(total, 175);
  });

  test('points outside the window are ignored, not clamped to an edge', () {
    final List<TrafficBucket> buckets = bucketize(
      const <TrafficPoint>[
        TrafficPoint(800, 999, 999),
        TrafficPoint(1001, 999, 999),
      ],
      nowSecond: 1000,
      spec: spec,
    );
    expect(buckets.every((TrafficBucket b) => b.total == 0), isTrue);
  });

  test('reading order flips for Arabic', () {
    final List<TrafficBucket> buckets = bucketize(const <TrafficPoint>[], nowSecond: 1000, spec: spec);
    final List<TrafficBucket> rtl = inReadingOrder(buckets, rtl: true);
    expect(rtl.first.startSecond, buckets.last.startSecond);
    expect(inReadingOrder(buckets, rtl: false).first.startSecond, buckets.first.startSecond);
  });

  test('axis ticks are round numbers covering the peak', () {
    final List<double> ticks = axisTicks(98.9, count: 4);
    expect(ticks.length, 4);
    expect(ticks.first, 0);
    expect(ticks.last, greaterThanOrEqualTo(98.9));
    expect(ticks, <double>[0, 40, 80, 120]);
  });
}
