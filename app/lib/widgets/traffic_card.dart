
import 'package:flutter/material.dart';

import '../chart/minute_buckets.dart';
import '../core/network_core.dart';
import '../format/units.dart';
import '../theme/appearance.dart';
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
    this.todayLabel = '',
    this.todayDownBytes = 0,
    this.todayUpBytes = 0,
    this.stale = false,
    this.bucketSeconds = 5,
    this.stoppedLabel = '',
    this.behindLabel = '',
    this.meterStopped = false,
    this.recordBehind = false,
    this.chartBeforeStopLabel = '',
    this.peakWindowLabel = '',
    this.appearance = Appearance.defaults,
    this.nothingYetLabel = '',
    this.chartCollecting = false,
    this.collectingLabel = '',
    this.chartAllowed = true,
    this.peakVisible = true,
    this.headlineValue = '',
    this.headlineUnit = '',
    this.headlineLabel = '',
    this.headlineNote = '',
  });

  /// The one figure the mode exists for: what is left of the package, or the
  /// month to date. Empty in «سبب البطء», which draws the live pair instead.
  /// It is given the space before anything else, so a short window loses the
  /// chart and never this number.
  final String headlineValue;
  final String headlineUnit;
  final String headlineLabel;
  final String headlineNote;

  /// False in the mode that shows only the speed now: the peak of the last
  /// half hour is history, and that mode says it never shows history.
  final bool peakVisible;

  /// False in the modes that have no chart. The mode decides the strip, so a
  /// stored appearance that asks for a chart cannot put one in a mode that
  /// does not describe it. Unknown mode leaves this true: an older dashboard
  /// that publishes no mode must not silently lose the chart.
  final bool chartAllowed;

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

  /// Today's totals, one per direction. Two numbers, never their sum: a single
  /// total cannot say which way the bytes went, and that is the only reason to
  /// put a day's total on this window at all.
  final String todayLabel;
  final int todayDownBytes;
  final int todayUpBytes;
  final bool compact;

  /// True when the figures are not current. The rectangle reads what the
  /// dashboard last published, and a dashboard that stopped publishing leaves
  /// the last numbers behind; showing them as the current speed is the one
  /// thing this card must not do. A dash says "no figure", which is true.
  final bool stale;

  /// What he chose the strip to look like: what it shows, the shape of the
  /// bars, and the four colours. Every one of them is drawn from here rather
  /// than from the house palette, because these are his choices.
  final Appearance appearance;

  /// The words in the space a chart would take when nothing has been measured.
  final String nothingYetLabel;

  /// The half hour on the chart is not over yet: counting started less than a
  /// window ago, so the columns would be a few bars at one edge of a wide empty
  /// box. That is what a new install looked like on its first day, and it reads
  /// as a broken chart rather than a young one.
  final bool chartCollecting;

  /// What the chart says instead of those few bars.
  final String collectingLabel;

  /// Tapping the program line opens the window. He asked for one program in the
  /// rectangle and a way from it into the app, so the line is the way in.

  /// A small close button on the card. It hides the rectangle and nothing else:
  /// the meter lives in the dashboard, so hiding this window costs no data, and
  /// the switch in the window brings it back.

  /// What the strip says when counting has stopped, and when the record is
  /// behind. 0 bps on a stopped meter is a lie, and the difference between
  /// nothing moving and nothing being measured is what stops a person
  /// distrusting the numbers. Empty strings mean the caller supplied no words,
  /// and then nothing is drawn.
  final String stoppedLabel;
  final String behindLabel;
  final bool meterStopped;
  final bool recordBehind;

  /// What the bars are when counting has stopped, and which window the peak
  /// belongs to. A stopped meter must not look busy: the columns are real data
  /// from before the stop, so they stay, dimmed, with the period written on
  /// them rather than a full-brightness chart under a header that says nothing
  /// is being counted.
  final String chartBeforeStopLabel;
  final String peakWindowLabel;

  /// How long each column covers. The peak is divided by this, never by a
  /// number written next to the code.
  final int bucketSeconds;

  @override
  Widget build(BuildContext context) {
    final List<TrafficBucket> ordered = inReadingOrder(buckets, rtl: rtl);
    final int peak = ordered.fold<int>(0, (int m, TrafficBucket b) => b.total > m ? b.total : m);
    final double peakBps = peakBitsPerSecond(buckets, bucketSeconds: bucketSeconds);

    final Color downColour = Color(hexToArgb(appearance.down));
    final Color upColour = Color(hexToArgb(appearance.up));
    final Color textColour = Color(hexToArgb(appearance.text));
    /* The mode decides, and it is the only thing that decides. A stored view
     * used to be ANDed in here, so a card in a mode that wants a chart could
     * draw none because a copy of the answer said otherwise. */
    final bool showChart = chartAllowed;
    final bool hasHeadline = headlineValue.isNotEmpty;
    const bool showProgram = true;
    final Formatted down =
        stale ? const Formatted('—', '') : formatBitsPerSecond(snapshot.downBps);
    final Formatted up =
        stale ? const Formatted('—', '') : formatBitsPerSecond(snapshot.upBps);

    return Directionality(
      textDirection: rtl ? TextDirection.rtl : TextDirection.ltr,
      child: DefaultTextStyle.merge(
        style: const TextStyle(fontFamily: 'GexoLatin', fontFamilyFallback: <String>['GexoArabic']),
        child: Container(
        decoration: BoxDecoration(
          /* The card's surface keeps the opacity it has always had (95 percent,
           * GexoColors.cardBackground's own alpha). Painting the chosen colour
           * opaque changed the default card by two levels of brightness, which
           * is the kind of change a setting must never make: choosing nothing
           * has to look exactly like today. */
          color: Color(hexToArgb(appearance.background)).withAlpha(0xF2),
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
          /* What gives way when the height is short, in order: the chart, never
           * the program line. The line is the fact he asked the strip to carry;
           * the chart is decoration. A card that can hide the line while keeping
           * a bar chart is upside down, which is what it did at 180 by 100
           * until the frames showed it.
           *
           * The figures and the line keep their natural height, so the chart
           * gets what is left, and below a floor of a few pixels it is not drawn
           * at all rather than drawn as a smear. */
          const double chartFloor = 24.0;
          final double rowsHeight = (compact ? 70.0 : 90.0) * textScale;
          final bool measuredNothing = buckets.every((TrafficBucket b) => b.total == 0) &&
              snapshot.lastAppName.isEmpty &&
              snapshot.downBps == 0 &&
              snapshot.upBps == 0;
          /* A window with two minutes in it is not a picture of a half hour.
           * Nothing measured at all keeps its own sentence; anything else is
           * "still collecting" until the window is full. */
          final bool collecting = chartCollecting && !measuredNothing;
          final bool roomForChart = showChart &&
              (!bounded || constraints.maxHeight - rowsHeight >= chartFloor);
          return Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          mainAxisSize: bounded ? MainAxisSize.max : MainAxisSize.min,
          /* With the chart gone the card would keep its rows at the top and
           * leave a band of nothing under them, which is the empty space he
           * asked not to leave. The figures stay at the top and the program
           * line goes to the bottom edge, so the height is used rather than
           * left blank. */
          mainAxisAlignment:
              roomForChart ? MainAxisAlignment.start : MainAxisAlignment.spaceBetween,
          children: <Widget>[
            if (meterStopped && stoppedLabel.isNotEmpty) _notice(stoppedLabel, compact),
            if (!meterStopped && recordBehind && behindLabel.isNotEmpty)
              _notice(behindLabel, compact),
            /* Whether the row can give each block what it needs.
             *
             * An equal third of the row drew the download figure at 76 percent
             * of its own type size while a corner note kept the same share; a
             * 4-to-3 split with the note capped draws both figures at their own
             * size. That arrangement needs room, so the condition is on what the
             * card has to work with - the width and the text scale - and not on
             * a named layout, so the next size does not need a third branch. */
            Builder(builder: (BuildContext context) {
              final bool byNeed = !compact &&
                  MediaQuery.sizeOf(context).width >= 300 &&
                  MediaQuery.textScalerOf(context).scale(1) <= 1.01;
              return Row(
              crossAxisAlignment: CrossAxisAlignment.end,
              mainAxisAlignment: MainAxisAlignment.spaceBetween,
              children: <Widget>[
                if (hasHeadline)
                  /* No FittedBox here. Scaling the block to fit made the whole
                   * headline shrink when the sentence under it got longer: the
                   * same label came out three pixels narrower and five pixels
                   * higher, so the two states of one card did not share a
                   * baseline. The note wraps to a second line instead.
                   *
                   * The headline gets more of the row than each figure does. At
                   * the smallest window, three equal thirds left the month's
                   * figure "49 GB" about fifty pixels in a row of a hundred and
                   * fifty-six, and the row overflowed by forty-two: the one
                   * number the mode exists for was the one clipped. It is also
                   * the rule the mode carries - in «الباقي» the remaining
                   * figure never gives way - so it is given the room rather
                   * than the same share as the two speeds. */
                  Flexible(flex: compact ? 4 : 1, child: _headline(compact, downColour))
                else ...<Widget>[
                  Flexible(
                    flex: byNeed ? 4 : 1,
                    child: FittedBox(
                      fit: BoxFit.scaleDown,
                      alignment: AlignmentDirectional.centerStart,
                      child: _live(down, downColour, compact, downLabel,
                          todayDownBytes, rtl),
                    ),
                  ),
                  SizedBox(width: compact ? 6 : 10),
                  Flexible(
                    flex: byNeed ? 3 : 1,
                    child: FittedBox(
                      fit: BoxFit.scaleDown,
                      alignment: AlignmentDirectional.centerStart,
                      child: _live(up, upColour, compact, upLabel,
                          todayUpBytes, rtl),
                    ),
                  ),
                ],
                /* The peak note is not on the card face when the row is giving
                 * the two figures their own size.
                 *
                 * Measured at 320 px, the block has 64 px: the figure alone
                 * wants 108 and the figure with any word that says which window
                 * it belongs to wants 168 («10.3 Kbps أعلى» and "10.3 Kbps peak"
                 * both), and a word that names the window - «أعلى 30 دقيقة» -
                 * wants 276. So the number would either be squeezed to a smudge
                 * or stand bare, and a bare number is a figure nobody can name.
                 * The peak belongs in the detail view; the card shows the two
                 * figures and the chart. Nothing else was shrunk to make room.
                 *
                 * A dashed line at the peak's height was the other candidate and
                 * it cannot work on this chart: the scale IS the busiest minute,
                 * so the tallest column already touches the top and the line
                 * lands on the edge. Headroom would shorten every column. */
                if (!byNeed) ...<Widget>[
                SizedBox(width: compact ? 6 : 10),
                Flexible(
                  child: ConstrainedBox(
                    constraints: BoxConstraints(maxWidth: byNeed ? 64 : double.infinity),
                    child: FittedBox(
                    fit: BoxFit.scaleDown,
                    alignment: AlignmentDirectional.centerEnd,
                    child: Column(
                      mainAxisSize: MainAxisSize.min,
                      crossAxisAlignment: CrossAxisAlignment.end,
                      children: <Widget>[
                        if (peakVisible && peakBps > 0)
                          Row(
                            mainAxisSize: MainAxisSize.min,
                            textDirection: rtl ? TextDirection.rtl : TextDirection.ltr,
                            children: <Widget>[
                              Text(
                                // The formatted value already carries its unit;
                                // adding the axis unit again printed "0 bps bps".
                                '${formatBitsPerSecond(peakBps).value} '
                                '${formatBitsPerSecond(peakBps).unit}',
                                textDirection: TextDirection.ltr,
                                style: TextStyle(
                                  color: GexoColors.secondaryText,
                                  fontSize: compact ? 10 : 12,
                                ),
                              ),
                              /* When the row is giving the figures their own
                               * size, the note's words go: at 320 px they left
                               * the figure 34 pixels and the words came out a
                               * smudge, which is a note nobody can read rather
                               * than a note that gives way. The figure stays,
                               * and the window the note used to explain lives
                               * in the detail view. */
                              if (peakLabel.isNotEmpty && !byNeed) ...<Widget>[
                                const SizedBox(width: 4),
                                Text(
                                  peakWindowLabel.isEmpty ? peakLabel : peakWindowLabel,
                                  style: TextStyle(
                                    color: GexoColors.secondaryText,
                                    fontSize: compact ? 10 : 12,
                                  ),
                                ),
                              ],
                            ],
                          ),
                      ],
                    ),
                  ),
                  ),
                ),
                ],
              ],
              );
            }),
            /* A flat row of zero columns is a picture of a chart, not of a
             * measurement: with nothing recorded the space carries words
             * instead, so the strip never draws a figure nobody can read. */
            if (roomForChart && (measuredNothing || collecting)) ...<Widget>[
              Expanded(
                child: Center(
                  child: Text(measuredNothing ? nothingYetLabel : collectingLabel,
                      style: TextStyle(
                        color: GexoColors.secondaryText,
                        fontSize: compact ? 10 : 12,
                      )),
                ),
              ),
            ] else if (roomForChart) ...<Widget>[
              SizedBox(height: compact ? 6 : 10),
              if (meterStopped && chartBeforeStopLabel.isNotEmpty)
                Padding(
                  padding: const EdgeInsets.only(bottom: 2),
                  child: Text(
                    chartBeforeStopLabel,
                    style: TextStyle(
                      color: GexoColors.secondaryText,
                      fontSize: compact ? 9 : 10,
                    ),
                  ),
                ),
              /* Dimmed while counting is stopped: the columns are real data
               * from before the stop, so they stay, but a full-brightness chart
               * under a header saying nothing is being counted reads as current
               * activity. The opacity is on the painter's box, which is what is
               * actually drawn. */
              if (bounded)
                Expanded(
                  child: Opacity(
                    opacity: meterStopped ? 0.35 : 1.0,
                    child: CustomPaint(
                      painter: TrafficColumnPainter(
                          buckets: ordered,
                          maxTotal: peak,
                          bars: appearance.bars,
                          downColour: downColour,
                          upColour: upColour),
                      size: Size.infinite,
                    ),
                  ),
                )
              else
                SizedBox(
                  height: fixedChartHeight,
                  child: Opacity(
                    opacity: meterStopped ? 0.35 : 1.0,
                    child: CustomPaint(
                      painter: TrafficColumnPainter(
                          buckets: ordered,
                          maxTotal: peak,
                          bars: appearance.bars,
                          downColour: downColour,
                          upColour: upColour),
                      size: Size.infinite,
                    ),
                  ),
                ),
            ],
            /* One line: the last program to use the connection and what it is
             * doing. Not a list, not a truncated list, not "and four more".
             * Nothing here is a control: the strip displays, it does not take
             * clicks, and the body of the window passes the mouse through.
             *
             * Drawn only when the chosen view has it AND there is a program to
             * name. With no name the line would be a dash where the subject
             * should be and a zero where its rate should be, under a header
             * that may say 42.5 Mbps: a figure that contradicts the one above
             * it. */
            if (showProgram && snapshot.lastAppName.isNotEmpty)
              SizedBox(height: compact ? 6 : 8),
            if (showProgram && snapshot.lastAppName.isNotEmpty)
              Row(
                children: <Widget>[
                  Flexible(
                    child: Text(
                      snapshot.lastAppName,
                      overflow: TextOverflow.ellipsis,
                      style: TextStyle(
                        color: textColour,
                        fontSize: compact ? 11 : 13,
                      ),
                    ),
                  ),
                  const SizedBox(width: 8),
                  Flexible(
                    child: Text(
                      formatBitsPerSecond(snapshot.lastAppBps).toString(),
                      textDirection: TextDirection.ltr,
                      overflow: TextOverflow.ellipsis,
                      /* The figure stays in the app's secondary colour rather
                       * than a shade of his chosen text colour: choosing
                       * nothing has to look exactly like today, and this line
                       * is the one place the two palettes disagreed. */
                      style: TextStyle(
                        color: GexoColors.secondaryText,
                        fontSize: compact ? 11 : 13,
                      ),
                    ),
                  ),
                ],
              ),
          ],
          );
        }),
      ),
      ),
    );
  }

  /// One line saying the figures are not the whole truth, above them rather
  /// than beside them: a note under a figure reads as a footnote to it, and
  /// this is not a footnote.
  Widget _notice(String text, bool compact) {
    return Padding(
      padding: EdgeInsets.only(bottom: compact ? 4 : 6),
      child: Text(
        text,
        textDirection: TextDirection.ltr,
        style: TextStyle(
          color: GexoColors.primaryText,
          fontSize: compact ? 10 : 12,
        ),
      ),
    );
  }

  Widget _headline(bool compact, Color colour) {
    final bool isDash = headlineValue == '—';
    /* The block is anchored to the reading start: right in Arabic, left in
     * English. The column inherits the card's direction so the label and the
     * note line up with the figure instead of hugging the opposite edge, and
     * only the figure's own row is pinned to LTR, because a number and its unit
     * are one Latin run in both languages.
     *
     * The dash is drawn in the same widget and the same size as a figure, with
     * a line height the two share and a width where a figure would be. Drawn at
     * body size it was a 20 by 2 stray rule, 54 pixels from where the number
     * sits: "no number here" has to occupy the number's box, not whisper beside
     * it. */
    return Column(
      mainAxisSize: MainAxisSize.min,
      crossAxisAlignment: CrossAxisAlignment.start,
      children: <Widget>[
        if (headlineLabel.isNotEmpty)
          Text(headlineLabel,
              style: TextStyle(
                  color: GexoColors.secondaryText, fontSize: compact ? 9 : 11)),
        Directionality(
          textDirection: TextDirection.ltr,
          child: Row(
            mainAxisSize: MainAxisSize.min,
            /* Baseline alignment puts the dash higher than the figure it
             * replaces, because a dash has no baseline worth aligning to. End
             * alignment seats both boxes on the same bottom edge, so the two
             * states share one optical centre. */
            crossAxisAlignment:
                isDash ? CrossAxisAlignment.end : CrossAxisAlignment.baseline,
            textBaseline: TextBaseline.alphabetic,
            children: <Widget>[
              SizedBox(
                width: isDash ? (compact ? 40 : 56) : null,
                /* The dash keeps the figure's box even though its own glyph is
                 * shorter: centred in a box the height of a line of figures, it
                 * sits where the number sits. */
                height: isDash ? (compact ? 24 : 34) * 1.15 : null,
                child: isDash
                    ? Center(
                        child: Text(
                          headlineValue,
                          textDirection: TextDirection.ltr,
                          style: TextStyle(
                            color: colour,
                            fontSize: compact ? 24 : 34,
                            fontWeight: FontWeight.w600,
                          ),
                        ),
                      )
                    : Text(
                  headlineValue,
                  textDirection: TextDirection.ltr,
                  /* A forced strut, so the dash's box is the figure's box: a
                   * dash has no ascender or descender of its own, and without
                   * this it sat three pixels high in a shorter box. */
                  strutStyle: StrutStyle(
                    fontSize: compact ? 24 : 34,
                    height: 1.15,
                    forceStrutHeight: true,
                  ),
                  style: TextStyle(
                    color: colour,
                    fontSize: compact ? 24 : 34,
                    height: 1.15,
                    fontWeight: FontWeight.w600,
                    fontFeatures: const <FontFeature>[FontFeature.tabularFigures()],
                  ),
                ),
              ),
              if (headlineUnit.isNotEmpty) ...<Widget>[
                const SizedBox(width: 3),
                Text(headlineUnit,
                    textDirection: TextDirection.ltr,
                    style: TextStyle(color: colour, fontSize: compact ? 10 : 12)),
              ],
            ],
          ),
        ),
        if (headlineNote.isNotEmpty)
          /* One line at the smallest sizes. The figure is what this mode exists
           * for and it never gives way; the sentence under it can be cut, and a
           * cut sentence is better than a card that overflows its window. */
          Text(headlineNote,
              maxLines: compact ? 1 : 2,
              overflow: TextOverflow.ellipsis,
              style: TextStyle(
                  color: GexoColors.secondaryText, fontSize: compact ? 9 : 11)),
      ],
    );
  }

  Widget _live(Formatted value, Color colour, bool compact, String label,
      int todayBytes, bool rtl) {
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
      if (todayLabel.isNotEmpty) ...<Widget>[
        const SizedBox(height: 1),
        /* The day's total for this direction, under the figure it belongs to.
         * Position and colour already say which direction it is, so the word
         * only has to say "today". */
        Row(
          mainAxisSize: MainAxisSize.min,
          textDirection: rtl ? TextDirection.rtl : TextDirection.ltr,
          children: <Widget>[
            Text(
              formatBytes(todayBytes).toString(),
              textDirection: TextDirection.ltr,
              style: TextStyle(
                color: GexoColors.secondaryText,
                fontSize: compact ? 9 : 10,
                fontFeatures: const <FontFeature>[FontFeature.tabularFigures()],
              ),
            ),
            const SizedBox(width: 4),
            Text(
              todayLabel,
              style: TextStyle(
                color: GexoColors.secondaryText,
                fontSize: compact ? 9 : 10,
              ),
            ),
          ],
        ),
      ],
      ],
      ),
    );
  }
}
