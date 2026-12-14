import 'package:flutter/material.dart';

import '../app_state.dart';
import '../core/models.dart';
import '../l10n/app_localizations.dart';
import '../format/digits.dart';
import '../format/units.dart';
import '../widgets/traffic_columns.dart';
import 'first_run_body.dart';
import '../theme/gexo_colors.dart';

/// Per-program consumption today, the month's total, and the live figures the
/// rectangle shows in miniature.
class DashboardScreen extends StatelessWidget {
  const DashboardScreen({super.key, required this.state});

  final AppState state;

  @override
  Widget build(BuildContext context) {
    final AppLocalizations l10n = AppLocalizations.of(context)!;
    /* Programs only. The bytes whose program was not identified are not a
     * program, and a list of programs cannot contain a row that is not one:
     * they are explained where they matter, on the total above, and only when
     * there are any. */
    final List<AppUsage> programs = state.apps
        .where((AppUsage a) => !a.isUnattributed)
        .toList(growable: false);
    final int peak = programs.isEmpty
        ? 0
        : programs.map((AppUsage a) => a.bytes).reduce((int a, int b) => a > b ? a : b);

    /* The first run replaces the dashboard's body rather than sitting over it
     * in a dialog: a dialog over a screen of zeros still leaves the zeros
     * behind it, and the rail has to be visible from the first second so the
     * person learns where things live.
     *
     * Only when the meter can run: a window without the rights is not a new
     * person, it is a window that cannot measure, and the first question a
     * person asks then is why. That notice wins. */
    if (!state.welcomed && state.elevated && state.started) {
      return FirstRunBody(state: state);
    }

    return ListView(
      padding: const EdgeInsets.all(16),
      children: <Widget>[
        if (state.elevated)
          Row(
            children: <Widget>[
              /* The two live figures reflow into a column when the window is
               * narrow or Windows' text size is large, instead of running off
               * the right edge: at 150 percent they did not fit beside the
               * totals and the row overflowed. The totals keep the right edge
               * they had, because the expanded area still takes what is left. */
              Expanded(
                flex: 3,
                child: Wrap(
                  spacing: 24,
                  runSpacing: 8,
                  crossAxisAlignment: WrapCrossAlignment.center,
                  children: <Widget>[
                    _figure(context, state.liveIsStale ? const Formatted('—', '') : formatBitsPerSecond(state.snapshot.downBps), l10n.liveDown,
                        GexoColors.down),
                    _figure(context, state.liveIsStale ? const Formatted('—', '') : formatBitsPerSecond(state.snapshot.upBps), l10n.liveUp,
                        GexoColors.up),
                  ],
                ),
              ),
              const SizedBox(width: 12),
              // The totals take a share of the row rather than whatever width
              // their text happens to want: at Windows' larger text sizes that
              // text was wide enough to squeeze the two figures beside it into
              // a strip too narrow to draw, and the row overflowed.
              Flexible(
                flex: 5,
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.end,
                  children: <Widget>[
                    /* The figure and its unit are one Latin run, and the
                     * Arabic word is its own run beside it. As one string the
                     * bidi algorithm reordered them: the dashboard drew
                     * «MB 738 اليوم», with the unit in front of the number it
                     * belongs to. The strip has done it this way since it was
                     * written, which is why its Arabic numbers never broke. */
                    _labelled(
                      formatBytes(state.todayFigure).toString(),
                      l10n.today,
                      const TextStyle(color: GexoColors.primaryText),
                      rtl: l10n.localeName == 'ar',
                    ),
                    _labelled(
                      formatBytes(state.monthBytes).toString(),
                      l10n.thisMonth,
                      const TextStyle(color: GexoColors.secondaryText),
                      rtl: l10n.localeName == 'ar',
                    ),
                    /* A zero today is only allowed with its reason beside it:
                     * the figure says 0 and the sentence says why it is 0. */
                    if (state.todayFigure == 0)
                      Padding(
                        padding: const EdgeInsets.only(top: 4),
                        child: Text(
                          l10n.todayNothingYet,
                          textAlign: TextAlign.end,
                          style: const TextStyle(
                              color: GexoColors.secondaryText, fontSize: 12),
                        ),
                      ),
                  ],
                ),
              ),
            ],
          ),
        /* Why the program list does not add up to the figure above it: the
         * bytes no program row carries are explained on the total they are part
         * of, and not as a row in a list of programs. Absent at zero, because a
         * line that says "0 unattributed" every day teaches people to stop
         * reading it. */
        if (state.todayUnattributedShown > 0)
          Padding(
            padding: const EdgeInsets.only(top: 6),
            child: Text(
              l10n.todayUnattributedNote(
                  formatBytes(state.todayUnattributedShown).toString()),
              style: const TextStyle(
                  color: GexoColors.secondaryText, fontSize: 12),
            ),
          ),
        if (state.elevated) ...<Widget>[
          const SizedBox(height: 12),
          Text(l10n.lastHalfHour,
              style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
          const SizedBox(height: 4),
          SizedBox(
            height: 64,
            width: double.infinity,
            /* Dimmed when counting has stopped, for the same reason the strip's
             * chart is: the columns are real data from before the stop, and a
             * full-brightness chart under a red line saying the meter stopped
             * still reads at a glance as current activity. */
            child: Opacity(
              opacity: state.snapshot.etwEnded ? 0.35 : 1.0,
              child: TrafficColumns(buckets: state.buckets, rtl: l10n.localeName == 'ar'),
            ),
          ),
          const SizedBox(height: 16),
        ],
        if (!state.elevated) ...<Widget>[
          Container(
            padding: const EdgeInsets.all(12),
            decoration: BoxDecoration(
              color: const Color(0x33E57373),
              borderRadius: BorderRadius.circular(6),
            ),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: <Widget>[
                Text(l10n.notElevated,
                    style: const TextStyle(
                        color: Color(0xFFFFB4A9), fontWeight: FontWeight.w600)),
                const SizedBox(height: 4),
                Text(l10n.notElevatedBody,
                    style: const TextStyle(
                        color: GexoColors.secondaryText, fontSize: 12)),
                if (!state.taskExists) ...<Widget>[
                  const SizedBox(height: 4),
                  Text(l10n.notElevatedNoTask,
                      style: const TextStyle(
                          color: GexoColors.secondaryText, fontSize: 12)),
                ],
                if (state.errorKey == 'relaunchFailed') ...<Widget>[
                  const SizedBox(height: 4),
                  Text(l10n.relaunchFailed,
                      style: const TextStyle(color: Color(0xFFFFB4A9), fontSize: 12)),
                ],
                const SizedBox(height: 8),
                FilledButton(
                  onPressed: () => state.relaunchElevated(),
                  child: Text(l10n.relaunchElevated),
                ),
              ],
            ),
          ),
          const SizedBox(height: 12),
        ],
        // Windows can end the session under us; the numbers then decay to zero
        // and an idle machine looks exactly the same as a stopped meter.
        if (state.snapshot.etwEnded) ...<Widget>[
          Padding(
            padding: const EdgeInsets.only(bottom: 12),
            child: Text(l10n.measurementStopped,
                style: const TextStyle(color: Color(0xFFE57373), fontSize: 12)),
          ),
        ],
        // The core counts what it could not read. Until now nothing showed it,
        // so a total that was low because events were dropped looked exactly
        // like a total that was low because the traffic was low.
        // The write failed and the bytes are still in memory. The live figures
        // keep counting, so without this line the saved total would be low
        // while the screen looked healthy.
        if (state.snapshot.persistFailures > 0) ...<Widget>[
          Padding(
            padding: const EdgeInsets.only(bottom: 12),
            child: Text(
                l10n.notSaved(formatBytes(state.snapshot.unsavedBytes)),
                style: const TextStyle(color: Color(0xFFFFD180), fontSize: 12)),
          ),
        ],
        if (state.snapshot.isDegraded) ...<Widget>[
          Padding(
            padding: const EdgeInsets.only(bottom: 12),
            child: Text(
                l10n.degraded(state.snapshot.lostEvents,
                    state.snapshot.decodeFailures, state.snapshot.lateEvents),
                style: const TextStyle(color: Color(0xFFFFD180), fontSize: 12)),
          ),
        ],
        if (state.elevated && state.lastLimitEvent != null) ...<Widget>[
          _LimitNotice(
            kind: state.lastLimitEvent!['kind'] as String? ?? '',
            program: state.lastLimitEvent!['app_name'] as String? ?? '',
            // When it happened, because "a budget has been reached" with no
            // time is true for a day and tells him nothing about now.
            firedAt: (state.lastLimitEvent!['fired_at'] as num?)?.toInt() ?? 0,
          ),
          const SizedBox(height: 12),
        ],
        if (!state.elevated) const SizedBox.shrink(),
        if (state.elevated)
        Text(l10n.programsToday,
            style: Theme.of(context)
                .textTheme
                .titleMedium
                ?.copyWith(color: GexoColors.primaryText)),
        const SizedBox(height: 8),
        if (!state.elevated)
          const SizedBox.shrink()
        else if (programs.isEmpty)
          Padding(
            padding: const EdgeInsets.symmetric(vertical: 24),
            /* Zero with a reason, never zero on its own: the session may be
             * running perfectly and simply have nothing to report yet, and
             * since when it has been running is the fact that makes the empty
             * list a measurement rather than a failure. */
            child: Text(
                state.started && state.countingSinceSecond > 0
                    ? l10n.programsNoneYet(_clockLabel(state.countingSinceSecond))
                    : (state.started ? l10n.waitingForTraffic : l10n.noData),
                style: const TextStyle(color: GexoColors.secondaryText)),
          )
        else
          ...programs.map((AppUsage app) => _AppRow(app: app, peak: peak)),
      ],
    );
  }

  /// A number with the word that says what it is, drawn as two runs so the
  /// order is the same in both languages: the Latin figure first, then the word
  /// in the reader's language. One string cannot do this, because the bidi
  /// algorithm decides the order and puts the unit on the wrong side in Arabic.
  /// The time of day, in Latin digits whatever the locale: it sits inside a
  /// sentence, and one screen does not use two numeral systems.
  String _clockLabel(int second) {
    final DateTime at = DateTime.fromMillisecondsSinceEpoch(second * 1000);
    return latinDigits('${at.hour.toString().padLeft(2, '0')}:${at.minute.toString().padLeft(2, '0')}');
  }

  Widget _labelled(String figure, String word, TextStyle style, {required bool rtl}) {
    /* The word on its own line above the figure, both flush to the same edge.
     * Side by side they fought for width and the word lost: «هذا الشهر» was
     * broken into «هذا» and «الشهر» with the number wedged between them, which
     * is a word that no longer says which period it means. The figure is still
     * one unbreakable Latin run, so the number and its unit never reorder. */
    return Column(
      mainAxisSize: MainAxisSize.min,
      crossAxisAlignment: CrossAxisAlignment.end,
      children: <Widget>[
        Text(word, style: style, textAlign: TextAlign.end),
        Text(
          figure,
          textDirection: TextDirection.ltr,
          maxLines: 1,
          softWrap: false,
          style: style,
        ),
      ],
    );
  }

  Widget _figure(BuildContext context, Formatted value, String label, Color colour) {
    return Row(
      crossAxisAlignment: CrossAxisAlignment.baseline,
      textBaseline: TextBaseline.alphabetic,
      children: <Widget>[
        /* The figure itself gives way before the row leaves the window: at 225
         * percent text in Arabic the number and its unit alone were wider than
         * the space the rail leaves, and the label under it was already the
         * flexible part. A number that is scaled down is still readable; a row
         * that overflows is not. */
        Flexible(
          child: FittedBox(
            fit: BoxFit.scaleDown,
            alignment: AlignmentDirectional.centerStart,
            child: Row(
              crossAxisAlignment: CrossAxisAlignment.baseline,
              textBaseline: TextBaseline.alphabetic,
              children: <Widget>[
                Text(value.value,
                    textDirection: TextDirection.ltr,
                    style: TextStyle(color: colour, fontSize: 26, fontWeight: FontWeight.w600)),
                const SizedBox(width: 4),
                Text(value.unit, style: TextStyle(color: colour, fontSize: 12)),
              ],
            ),
          ),
        ),
        const SizedBox(width: 6),
        /* The word under the figure is the only part of this row that can give:
         * it wraps onto a second line instead of pushing the row past the edge
         * of a narrow window at a large text size. */
        Flexible(
          child: Text(label,
              style: const TextStyle(color: GexoColors.secondaryText, fontSize: 12)),
        ),
      ],
    );
  }
}

class _AppRow extends StatelessWidget {
  const _AppRow({required this.app, required this.peak});

  final AppUsage app;
  final int peak;

  @override
  Widget build(BuildContext context) {
    final AppLocalizations l10n = AppLocalizations.of(context)!;
    final double share = peak <= 0 ? 0 : app.bytes / peak;
    return Padding(
      padding: const EdgeInsets.symmetric(vertical: 5),
      child: Row(
        children: <Widget>[
          Expanded(
            flex: 3,
            child: app.isService
                /* Every service on the machine shares one executable, so this
                 * row is all of them together and not one program a person
                 * started. The name the system gave it stays one hover away
                 * rather than being thrown away. */
                ? Tooltip(
                    message: '${app.name}\n${l10n.servicesRowTooltip}',
                    child: Text(l10n.servicesRow,
                        overflow: TextOverflow.ellipsis,
                        style: const TextStyle(color: GexoColors.primaryText)),
                  )
                : Text(app.name,
                    overflow: TextOverflow.ellipsis,
                    style: const TextStyle(color: GexoColors.primaryText)),
          ),
          Expanded(
            flex: 4,
            child: Padding(
              padding: const EdgeInsets.symmetric(horizontal: 12),
              child: ClipRRect(
                borderRadius: const BorderRadius.all(Radius.circular(3)),
                child: LinearProgressIndicator(
                  value: share.clamp(0.0, 1.0),
                  minHeight: 6,
                  backgroundColor: const Color(0x22FFFFFF),
                  valueColor: const AlwaysStoppedAnimation<Color>(GexoColors.down),
                ),
              ),
            ),
          ),
          /* The amount, as one unbreakable Latin run. In a fixed ninety pixels
           * at 225 percent text it wrapped to "936" on one line and "MB" on the
           * next, which reads as two numbers. It gives way by scaling down
           * instead, the way the figures above it do. */
          Flexible(
            flex: 2,
            child: Align(
              alignment: AlignmentDirectional.centerEnd,
              child: FittedBox(
                fit: BoxFit.scaleDown,
                child: Text(
                  formatBytes(app.bytes).toString(),
                  textDirection: TextDirection.ltr,
                  maxLines: 1,
                  softWrap: false,
                  style: const TextStyle(color: GexoColors.secondaryText),
                ),
              ),
            ),
          ),
        ],
      ),
    );
  }
}

/// The one sentence a budget owes the user when it does something.
class _LimitNotice extends StatelessWidget {
  const _LimitNotice({required this.kind, this.program = '', this.firedAt = 0});

  final String kind;

  /// The program the event recorded when it happened. Empty for an event from
  /// before the record carried a name, and for a limit on the whole line.
  final String program;
  final int firedAt;

  /// How long ago, in the coarsest unit that still says something: the
  /// difference between "a minute ago" and "yesterday" is the whole point of
  /// showing it.
  String _ago(AppLocalizations l10n, DateTime now) {
    if (firedAt <= 0) return '';
    final Duration since =
        now.difference(DateTime.fromMillisecondsSinceEpoch(firedAt * 1000));
    if (since.inMinutes < 60) {
      return l10n.agoMinutes(since.inMinutes < 1 ? 1 : since.inMinutes);
    }
    if (since.inHours < 24) return l10n.agoHours(since.inHours);
    return l10n.agoDays(since.inDays);
  }

  @override
  Widget build(BuildContext context) {
    final AppLocalizations l10n = AppLocalizations.of(context)!;
    final String named = program.isEmpty ? l10n.limitThatProgram : program;
    final String? sentence = switch (kind) {
      'warn' => l10n.limitWarn,
      'reached' => l10n.limitReached,
      'blocked' => '${l10n.limitReached} ${l10n.limitBlocked(named)}',
      'block_failed' => '${l10n.limitReached} ${l10n.limitBlockFailed(named)}',
      _ => null,
    };
    if (sentence == null) return const SizedBox.shrink();
    return Container(
      padding: const EdgeInsets.all(10),
      decoration: BoxDecoration(
        color: const Color(0x33FFB74D),
        borderRadius: BorderRadius.circular(6),
      ),
      // The time sits inside the sentence rather than after a full stop: "…
      // reached. 3 h ago." leaves the time dangling as a fragment.
      child: Text('$sentence (${_ago(l10n, DateTime.now())})'.trim(),
          style: const TextStyle(color: Color(0xFFFFD180), fontSize: 12)),
    );
  }
}
