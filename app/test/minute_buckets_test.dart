import 'package:flutter_test/flutter_test.dart';
import 'package:gexonet/chart/minute_buckets.dart';

void main() {
  _dayBucketTests();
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

/* A local day is not always 86400 seconds. When the caller hands over the real
 * day starts, a row for the day after a daylight-saving change lands in that
 * day rather than in the previous column, which is what put two "Thu" labels on
 * the seven-day chart. */
void _dayBucketTests() {
  test('day buckets come from the caller, not from adding 86400', () {
    // 26 Oct to 1 Nov 2026, with one 25-hour day in the middle.
    final List<int> starts = <int>[
      1792000000,
      1792086400,
      1792172800,
      1792259200,
      1792349200, // 25 hours after the day before
      1792435600,
      1792522000,
    ];
    final Map<String, dynamic> reply = <String, dynamic>{
      'points': <Map<String, dynamic>>[
        for (int i = 0; i < starts.length; ++i)
          <String, dynamic>{'ts': starts[i], 'dir': 0, 'bytes': (i + 1) * 100},
      ],
    };
    final List<TrafficBucket> buckets = bucketsFromRows(reply,
        startSecond: starts.first, bucketSeconds: 86400, count: 7, starts: starts);
    expect(buckets.length, 7);
    for (int i = 0; i < 7; ++i) {
      expect(buckets[i].startSecond, starts[i],
          reason: 'bucket $i must start when its day starts');
      expect(buckets[i].down, (i + 1) * 100,
          reason: 'bucket $i must hold its own day, not the day before');
    }
  });
}
