
import 'package:flutter/material.dart';

import '../chart/minute_buckets.dart';
import '../core/network_core.dart';
import '../format/units.dart';
import '../theme/gexo_colors.dart';
import 'traffic_columns.dart';

/// The small rectangle: columns over the last minutes, the live figures, and
/// the top program right now.
///
/// Layout follows the rules agreed with the user: no frame, no title bar, no
/// bevels or shadows; one axis with few numbers and the unit written once; the
/// live figure large with the total and peak smaller beside it; one fixed
/// colour per direction; the axis flipping with the reading direction.
class TrafficCard extends StatelessWidget {
  const TrafficCard({
    super.key,
    required this.buckets,
    required this.snapshot,
    this.topProgramName = '',
    this.rtl = false,
    this.compact = false,
    this.totalLabel = '',
    this.peakLabel = '',
    this.downLabel = '',
    this.upLabel = '',
    this.stale = false,
    this.onShowAll,
    this.showAllLabel = '',
    this.onClose,
    this.closeLabel = '',
    this.bucketSeconds = 5,
  });

  final List<TrafficBucket> buckets;
  final LiveSnapshot snapshot;
  final String topProgramName;
  final bool rtl;

  /// What the two figures on the right are. A number without a label is not
  /// information, and the card is too small to guess from context.
  final String totalLabel;
  final String peakLabel;

  /// Which number is which. Colour alone cannot carry that: two figures with
  /// no words are two figures.
  final String downLabel;
  final String upLabel;
  final bool compact;

  /// True when the figures are not current. The rectangle reads what the
  /// dashboard last published, and a dashboard that stopped publishing leaves
  /// the last numbers behind; showing them as the current speed is the one
  /// thing this card must not do. A dash says "no figure", which is true.
  final bool stale;

  /// Tapping the program line opens the window. He asked for one program in the
  /// rectangle and a way from it into the app, so the line is the way in.
  final VoidCallback? onShowAll;
  final String showAllLabel;

  /// A small close button on the card. It hides the rectangle and nothing else:
  /// the meter lives in the dashboard, so hiding this window costs no data, and
  /// the switch in the window brings it back.
  final VoidCallback? onClose;
  final String closeLabel;

  /// How long each column covers. The peak is divided by this, never by a
  /// number written next to the code.
  final int bucketSeconds;

  @override
  Widget build(BuildContext context) {
    final List<TrafficBucket> ordered = inReadingOrder(buckets, rtl: rtl);
    final int peak = ordered.fold<int>(0, (int m, TrafficBucket b) => b.total > m ? b.total : m);
    final double peakBps = peakBitsPerSecond(buckets, bucketSeconds: bucketSeconds);

    final Formatted down =
        stale ? const Formatted('—', '') : formatBitsPerSecond(snapshot.downBps);
    final Formatted up =
        stale ? const Formatted('—', '') : formatBitsPerSecond(snapshot.upBps);

    return Directionality(
      textDirection: rtl ? TextDirection.rtl : TextDirection.ltr,
      child: DefaultTextStyle.merge(
        style: const TextStyle(fontFamily: 'GexoLatin', fontFamilyFallback: <String>['GexoArabic']),
        child: Container(
        decoration: const BoxDecoration(
          color: GexoColors.cardBackground,
          borderRadius: BorderRadius.all(Radius.circular(10)),
        ),
        padding: EdgeInsets.all(compact ? 8 : 12),
        child: LayoutBuilder(builder: (BuildContext context, BoxConstraints constraints) {
          /* The rectangle is user-resizable, so the chart takes whatever height
           * is left rather than a height estimated from the rows above it. The
           * old estimate was a fixed number of pixels for three lines of type,
           * which stopped being true the moment Windows' text size grew: at 225
           * percent the card was taller than the window it was drawn in. The
           * chart is the flexible part and the rows keep their natural height. */
          final bool bounded = constraints.hasBoundedHeight;
          final double fixedChartHeight = compact ? 44 : 64;
          final double textScale = MediaQuery.textScalerOf(context).scale(1.0);
          /* The program line is the one row the card can do without. At the
           * smallest size the rectangle allows, with Windows' largest text, the
           * three rows need more height than the window has; dropping this one
           * leaves the figures and the chart, which are the reason it is on
           * screen at all. */
          final bool roomForProgram =
              !bounded || constraints.maxHeight >= (compact ? 86.0 : 104.0) * textScale;
          return Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          mainAxisSize: bounded ? MainAxisSize.max : MainAxisSize.min,
          children: <Widget>[
            Row(
              crossAxisAlignment: CrossAxisAlignment.end,
              mainAxisAlignment: MainAxisAlignment.spaceBetween,
              children: <Widget>[
                Flexible(
                  child: FittedBox(
                    fit: BoxFit.scaleDown,
                    alignment: AlignmentDirectional.centerStart,
                    child: _live(down, GexoColors.down, compact, downLabel),
                  ),
                ),
                SizedBox(width: compact ? 6 : 10),
                Flexible(
                  child: FittedBox(
                    fit: BoxFit.scaleDown,
                    alignment: AlignmentDirectional.centerStart,
                    child: _live(up, GexoColors.up, compact, upLabel),
                  ),
                ),
                SizedBox(width: compact ? 6 : 10),
                Flexible(
                  child: FittedBox(
                    fit: BoxFit.scaleDown,
                    alignment: AlignmentDirectional.centerEnd,
                    child: Column(
                      mainAxisSize: MainAxisSize.min,
                      crossAxisAlignment: CrossAxisAlignment.end,
                      children: <Widget>[
                        Text(
                          '${formatBytes(snapshot.bytes)} ${totalLabel}',
                          textDirection: TextDirection.ltr,
                          style: TextStyle(
                            color: GexoColors.secondaryText,
                            fontSize: compact ? 10 : 12,
                          ),
                        ),
                        if (peakBps > 0)
                          Text(
                            // The formatted value already carries its unit;
                            // adding the axis unit again printed "0 bps bps".
                            '${formatBitsPerSecond(peakBps).value} '
                            '${formatBitsPerSecond(peakBps).unit} $peakLabel',
                            textDirection: TextDirection.ltr,
                            style: TextStyle(
                              color: GexoColors.secondaryText,
                              fontSize: compact ? 10 : 12,
                            ),
                          ),
                      ],
                    ),
                  ),
                ),
                // Last in the row, so it lands in the card's top corner: the
                // top right in English, the top left in Arabic.
                if (onClose != null) ...<Widget>[
                  SizedBox(width: compact ? 4 : 6),
                  // A bare icon is silent to a screen reader, so the control
                  // names itself as well as showing a tooltip.
                  Semantics(
                    button: true,
                    label: closeLabel,
                    child: Tooltip(
                      message: closeLabel,
                      // The glyph stays small; the target does not. At 17x17 it
                      // was under the 24x24 a mouse target needs, and it is the
                      // one control on the card a person aims at.
                      child: InkWell(
                        onTap: onClose,
                        child: SizedBox(
                          width: 24,
                          height: 24,
                          child: Icon(Icons.close,
                              size: compact ? 11 : 13,
                              color: GexoColors.secondaryText),
                        ),
                      ),
                    ),
                  ),
                ],
              ],
            ),
            SizedBox(height: compact ? 6 : 10),
            if (bounded)
              Expanded(
                child: CustomPaint(
                  painter: TrafficColumnPainter(buckets: ordered, maxTotal: peak),
                  size: Size.infinite,
                ),
              )
            else
              SizedBox(
                height: fixedChartHeight,
                child: CustomPaint(
                  painter: TrafficColumnPainter(buckets: ordered, maxTotal: peak),
                  size: Size.infinite,
                ),
              ),
            if (roomForProgram) SizedBox(height: compact ? 6 : 8),
            // One program, not a list: the last one to use the connection, what
            // it is doing, and a way into the window. A list of programs inside
            // the rectangle needs a scrollbar and the card has no room for one.
            if (roomForProgram)
            InkWell(
              onTap: onShowAll,
              child: Row(
                children: <Widget>[
                  Flexible(
                    child: Text(
                      topProgramName.isEmpty ? '—' : topProgramName,
                      overflow: TextOverflow.ellipsis,
                      style: TextStyle(
                        color: GexoColors.primaryText,
                        fontSize: compact ? 11 : 13,
                      ),
                    ),
                  ),
                  const SizedBox(width: 8),
                  Flexible(
                    child: Text(
                      formatBitsPerSecond(snapshot.topAppBps).toString(),
                      textDirection: TextDirection.ltr,
                      overflow: TextOverflow.ellipsis,
                      style: TextStyle(
                        color: GexoColors.secondaryText,
                        fontSize: compact ? 11 : 13,
                      ),
                    ),
                  ),
                  if (showAllLabel.isNotEmpty) ...<Widget>[
                    const SizedBox(width: 8),
                    /* Flexible, because this label is a whole phrase and at
                     * 225 percent it was wider than the line it sits on. */
                    Flexible(
                      child: Text(
                        showAllLabel,
                        overflow: TextOverflow.ellipsis,
                        style: TextStyle(
                          color: GexoColors.down,
                          fontSize: compact ? 10 : 11,
                        ),
                      ),
                    ),
                  ],
                ],
              ),
            ),
          ],
          );
        }),
      ),
      ),
    );
  }

  Widget _live(Formatted value, Color colour, bool compact, String label) {
    // A value and its unit are one Latin run: it reads number then unit in both
    // languages, and only its position in the card flips with the direction.
    return Directionality(
      textDirection: TextDirection.ltr,
      child: Column(
      mainAxisSize: MainAxisSize.min,
      crossAxisAlignment: CrossAxisAlignment.start,
      children: <Widget>[
      Row(
      crossAxisAlignment: CrossAxisAlignment.baseline,
      textBaseline: TextBaseline.alphabetic,
      children: <Widget>[
        Text(
          value.value,
          textDirection: TextDirection.ltr,
          style: TextStyle(
            color: colour,
            fontSize: compact ? 22 : 30,
            fontWeight: FontWeight.w600,
            fontFeatures: const <FontFeature>[FontFeature.tabularFigures()],
          ),
        ),
        const SizedBox(width: 3),
        Text(
          value.unit,
          textDirection: TextDirection.ltr,
          style: TextStyle(color: colour, fontSize: compact ? 10 : 12),
        ),
      ],
      ),
      if (label.isNotEmpty)
        Text(
          label,
          textDirection: TextDirection.ltr,
          style: TextStyle(color: colour, fontSize: compact ? 9 : 10),
        ),
      ],
      ),
    );
  }
}
