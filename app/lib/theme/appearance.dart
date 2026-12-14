import 'dart:convert';

/// What the strip may look like: what it shows, how its bars are drawn, and the
/// four colours. The rules live in the core (common/appearance.h), which refuses
/// a pair of colours a person cannot read and says so in words; this is the
/// shape the window reads and writes, not a second set of rules.
/// The mode drawn when none has been chosen. One definition, read by the
/// dashboard, the settings screen and the strip: three fallbacks for the same
/// missing value would let one machine show two modes at once.
const int modeWhenUnset = 2;

/* One mode axis, not two: the person-facing «الوضع» is the three modes, and
 * this is what a mode produces. "Figures only" is gone because no mode wants it
 * - in all three the program line is the point. */
enum StripView { figuresAndProgram, all }

enum BarStyle { columns, slimColumns, dots }

class Appearance {
  const Appearance({
    this.view = StripView.all,
    this.bars = BarStyle.columns,
    this.background = '#1B1D21',
    this.text = '#F2F3F5',
    this.down = '#2F9E8F',
    this.up = '#D98324',
  });

  final StripView view;
  final BarStyle bars;
  final String background;
  final String text;
  final String down;
  final String up;

  static const Appearance defaults = Appearance();

  factory Appearance.fromJson(Map<String, dynamic> json) {
    int index(Object? raw, int fallback, int count) {
      final int value = (raw as num?)?.toInt() ?? fallback;
      return value < 0 || value >= count ? fallback : value;
    }

    String colour(Object? raw, String fallback) {
      final String value = raw is String ? raw.trim() : '';
      return RegExp(r'^#?[0-9a-fA-F]{6}$').hasMatch(value) ? _withHash(value) : fallback;
    }

    /* The stored numbers predate the enum losing "figures only": 0 was figures
     * only, 1 was figures and the program, 2 was everything. Both of the first
     * two now mean the same thing, and clamping by index would have turned a
     * stored 1 into "everything". */
    StripView view(Object? raw) {
      final int stored = (raw as num?)?.toInt() ?? 2;
      return stored == 2 ? StripView.all : StripView.figuresAndProgram;
    }

    return Appearance(
      view: view(json['view']),
      bars: BarStyle.values[index(json['bars'], 0, BarStyle.values.length)],
      background: colour(json['background'], defaults.background),
      text: colour(json['text'], defaults.text),
      down: colour(json['down'], defaults.down),
      up: colour(json['up'], defaults.up),
    );
  }

  Map<String, Object?> toJson() => <String, Object?>{
        'view': view.index,
        'bars': bars.index,
        'background': background,
        'text': text,
        'down': down,
        'up': up,
      };

  Appearance copyWith({
    StripView? view,
    BarStyle? bars,
    String? background,
    String? text,
    String? down,
    String? up,
  }) =>
      Appearance(
        view: view ?? this.view,
        bars: bars ?? this.bars,
        background: background ?? this.background,
        text: text ?? this.text,
        down: down ?? this.down,
        up: up ?? this.up,
      );

  static String _withHash(String value) => value.startsWith('#') ? value : '#$value';
}

/// "#RRGGBB" as a colour. A value that is not one cannot reach here: the core
/// refuses it on save and [Appearance.fromJson] falls back to the default.
int hexToArgb(String hex) => int.parse('FF${hex.replaceFirst('#', '')}', radix: 16);

String jsonOf(Appearance appearance) => jsonEncode(appearance.toJson());
