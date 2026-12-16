# The rectangle's card: the decisions and the numbers behind them

These are measurements, not preferences. They were taken while the card lived in
Flutter; the card is drawn natively now (`app/windows/runner/native_card.cpp`), and
the numbers are kept here so that whoever draws it next - on this platform or another
- inherits the evidence rather than rediscovering it. Nothing here is a layout
instruction: each entry says what was measured and what followed from it.

## The card face carries no peak figure

The row at the top of the card holds the two speeds. A peak note beside them was
measured at the width where the row gives each figure its own size, against the space
the note would be given: **64 px**.

| what the note would say | width it wants |
| --- | --- |
| the figure alone (`10.3 Kbps`) | 108 px |
| figure plus a word (`10.3 Kbps peak`, `10.3 Kbps أعلى`) | 168 px |
| figure plus the window (`أعلى 30 دقيقة`) | 276 px |

The figure alone is already 108 px against 64 px of room, so no wording fits. The
figure would be squeezed to a smudge or stand bare, and a bare number is a figure
nobody can name. **The card face keeps nothing; the peak lives in the detail view.**
Nothing else on the card was shrunk to make room for it.

The rule behind the number: measure at the cap in both languages before a block lands,
and if it does not fit, the card face keeps nothing.

## There is no line at the peak's height on the chart

The chart's scale is the busiest minute of the window. A line drawn at the peak's
height therefore coincides with the top edge of the tallest column - measured twice, as
the axis maximum and as the peak total, the same number. It is invisible by
construction. Headroom would shorten every column to make room for a line that says
nothing. The marker is not drawn, in either language, at any size.

## The two figures share the row by need, not equally

Measured with an equal third each: the download figure was drawn at **76 percent** of
its own type size while a corner note kept its share. With the figure block taking
four shares of five and the note capped at 64 px, the three blocks measure
**138.0 / 103.5 / 34.5 px** and each is drawn at its own size.

The condition is on what the card has to work with - the available width and the text
scale (`width >= 300` and text scale `<= 1.01`) - and not on a named layout, so the
next size does not need a third branch.

## At the smallest window the leading figure gets the room

At 180 px, three equal shares left the month's figure `49 GB` about **50 px** and the
row **overflowed by 42 px**: the one number the mode exists for was the thing clipped.
The leading figure now takes four shares of five at the compact size. That is also the
rule the modes carry: in «الباقي» the remaining figure never gives way.

## A window that is not full yet says so

On the first day of an install the chart's window holds two minutes, so it drew two
bars at one edge of a wide empty box. That reads as a broken chart, not a young one.

The chart says **"Still collecting" / «ما زال يجمع»** until counting has been running
for a whole window, then draws the columns. The test is the clock - how long counting
has run - and not a count of bars: a quiet half hour is a full window with nothing in
it, and it draws its columns like any other.

## The chart is dropped rather than smeared

Below **24 px** of height the chart is not drawn at all, and the figures keep the
space. A chart squeezed under that floor is a smear that says nothing and takes the
room the figures need.

## The card face shows no chart in two of the three modes

«سبب البطء» shows the speed now and the program using it, and never totals or history.
«الباقي» shows what is left, the package, today and the renewal day, and never the
speed. «حساب الشهر» is the one mode with a chart. A stored preference for "with chart"
is not read: the mode decides, at the point of drawing, and there is no second copy of
that answer anywhere.

## An old figure stays, marked old; a missing one says so

The card draws the figures the dashboard publishes. Three states, three different
things on the face, because one of them used to stand for all three:

| the record | what the card shows |
| --- | --- |
| published 5 seconds ago or less | the figure, at full contrast |
| older than 5 seconds, still there | the same figure, dimmed, with its age beside it ("30 s", "4 min", "2 h" / «30ث», «4د», «2س») |
| never published | "No data yet" / «لا بيانات بعد» in the figure's box |

A dash for a record thirty seconds old reads as a failure when the truth is a pause,
and the card went blank every time publishing hiccuped. The figure that was last known
is still the last thing known, so it stays and carries its age.

Widths at the smallest window, where the figure box is 156 px: "120 GB" at 34 px is
about 90 px and the age at 10 px about 30 px, so they fit side by side; the sentences
measure about 100 px at 14 px type. The age is set at the far end of the line from the
figure, so it never pushes the number.

The five-second threshold is the same one the publishing side uses: the dashboard
publishes every five seconds, so a record five seconds old is one publish behind and a
record older than that is a pause.

## The Flutter card is gone; these numbers are not

The rectangle is drawn by `app/windows/runner/native_card.cpp`. `app/lib/widget_view.dart`
and `app/lib/widgets/traffic_card.dart` drew a second card on the `--widget` path, which
nothing launched: the app's runner starts the native window and the Dart entrypoint never
built that view. Both files, their tests and their goldens were deleted on 16 Dec 2026,
along with the `--widget` flag in `app/windows/runner/main.cpp` (`--no-widget` stays: the
build check uses it to prove the rectangle appears).

The measurements below were made against that Flutter card and are kept because they are
decisions about the card, not about the toolkit that drew it. Where the native card now
implements them, this file is the record of the figure that was decided.

## The centred block, measured (16 Dec 2026)

Both faces centre the block and keep the text left-aligned inside it. The width is
measured with the shaper (`gx::text::TextWidth`), not estimated from character counts, so a
font change cannot move the block off centre.

| face | block x | centre (card centre 160) | rows | height fraction | width of 320 |
| --- | --- | --- | --- | --- | --- |
| «الباقي» with a limit | 102-215 | 158.5 | 22-176 | 155/190 = 82 % | 113 = 35 % |
| «الباقي» with no limit | 96-222 | 159.0 | 45-145 | 100/190 = 53 % | 126 = 39 % |
| «الباقي» with a limit, Arabic | 103-216 | 159.5 | 21-179 | 83 % | 113 = 35 % |

Before this the two faces sat at one margin, x12, and the limit face left the right 60
percent of the card empty: a block pinned to one edge reads as unfinished, and two faces
aligned differently read as two programs.

## The renewal line is a date, not a day number

The limits table stores an anchor day and nothing else, so the card works out the next
occurrence: this month when the day has not passed, otherwise next month, clamped to that
month's length. It draws the date in the card's own language - "Renews on 3 Jan",
«يتجدد في 3 يناير». "Renews on 3" was a fragment that made the reader work out what the 3
was for.

## A query that answers with no rows is an answer

The card reads the monthly limit from `limits.list` and keeps the copy in the dashboard's
published record as a fallback. That fallback used to apply whenever the table had no row,
which is also what a deleted row looks like, so deleting the limit could not produce a
limit-free card: the frames of 16 Dec still drew "120 GB Left" two seconds after the row
was gone. A successful query with no rows now means no package, no renewal day and no
remaining figure; the copy is a fallback only when the query itself fails.

## The still-collecting face is decided by the clock

Day one of an install: counting began two minutes ago, so half an hour on the chart is two
bars at one edge of a wide empty box. That reads as a broken chart rather than a young one.
The card says "Still collecting" / «ما زال يجمع» in the chart's place until counting has
been running for a whole window (1800 seconds, from `counting_since` in the settings
table), and draws the columns after that. The rule is the clock and not the number of bars:
a quiet half hour is a full window with nothing in it, and it draws. The card's trace line
carries `collecting=0|1`, so a frame can be tied to the rule that drew it.
