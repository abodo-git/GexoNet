# Accessibility: what was measured, and how

Everything here is measured by `app/test/accessibility_test.dart` unless it says
otherwise. A number in this file without a test behind it is a number that will
drift.

## Text size

Windows' text-size slider runs from 100 to 225 percent. Every screen is built at
100, 150, 175 and 225 percent, at 560 px and 900 px wide, in English and Arabic,
with content behind it: 80 screen builds, no layout error. A first-run state
(nothing measured, no budgets, not elevated) adds 40 more, also clean. The
rectangle is built at 180x100 and 360 px wide in both languages: 16 builds,
clean.

The overflows that sweep found, and what fixed each:

| Where | Overflow | Cause | Fix |
| --- | --- | --- | --- |
| History, Arabic | 115 px at 100%, 511 px at 175% | chart tick labels laid out with spaceBetween and no way to give | each tick takes an equal share and shrinks to fit |
| History, English | 20 px at 150%, 95 px at 175% | same | same |
| Dashboard headline | 39 px at 150% | two figures plus the totals wider than the window | figures wrap; totals take a fixed share |
| Dashboard figure row | 9.2 px at 175% | the word under the figure could not give | the word wraps |
| Limits header | 48 px at 225% | the Add button alone wider than the window | the button takes what is left |
| Rectangle at 180x100 | 14 px bottom, 16 px right | full layout drawn in the compact size | compact chosen by the room the window has |

## The window floor

The dashboard window cannot be made smaller than 360x440 client (the frame and
title bar are added for the DPI). That is measured, not chosen, and the height
is what binds rather than the width: at 100 percent text, 400 high overflows at
every width tried and 420 is the first that holds, because the rail's five
destinations and its two buttons need that much room; 300 wide is where the live
figure row breaks. 360x440 leaves a little air on both.
`accessibility_test.dart` builds every screen at the floor in both languages and
fails if the layout stops fitting. My first pass at this measured width against a
tall window and set 360x280, which failed as soon as the height was real: a floor
measured on one axis at a time is not a measurement of the floor.

The floor does not scale with the text. At 225 percent even 500 px wide
overflows and 560 is the smallest that holds; a floor that scaled would be 720
wide at 225 percent, which nobody would keep at the default size.

## The size the window opens at

The dashboard does not remember a size: the runner creates it at 1280x720 every
launch. That size is measured at every text size in both languages across all
five screens and holds, so there is no launch-broken case. If a remembered size
is ever added, that test has to grow with it.

## Contrast

Every text colour against every surface it is painted on, 28 pairs. The lowest
is the down colour on a card at 4.63:1, which clears the 4.5:1 body bar and is
used for a 26-point figure where 3:1 is the bar. Primary text 13.7 to 16.2:1,
secondary 5.75 to 6.8:1, error 5.08 to 6.01:1, warning 10.6 to 12.6:1.

## Screen reader

108 controls with a tap or long-press action across the five screens in both
languages, none unnamed. Two things the walk has to get right before that number
means anything:

- a merged node is announced as one thing with its children's words folded in,
  so its children are not separate controls and must not be judged;
- hidden nodes and nodes merged into a parent are not judged.

A tooltip is not a name. Quit's tooltip explains what the button does, and it is
excluded from semantics so the button announces the word it shows.

## Keyboard

Order, measured: the rail in reading order (Usage, Limits, Access, History,
Rectangle), then the language button, then Quit, then the body. The body is its
own traversal group; without it the reading-order policy interleaves the rail's
destinations with the body's controls by position (Usage, Add limit, Limits,
Access, Remove, History...), which reaches everything in an order nobody
expects.

Body controls reached: Add limit and every Remove on Limits, the firewall button
and every program toggle on Access, all six switches on Settings. The dashboard
has no control to reach, which is why it is the control case: every stop on it
belongs to the rail.

Using the keyboard switches Flutter into traditional highlight mode, which is
what draws focus indicators.

## Two lessons from this round

- The rectangle's compact layout had been hard-coded `false` since it was
  written. A layout existed and nothing ever asked for it, so the smallest
  rectangle drew the full one and overflowed.
- The card's chart height came from a fixed pixel estimate for three lines of
  type. That estimate stopped being true when the text grew, and the card was
  then taller than its own window. The chart takes what is left now.

Both are the same shape: a constant that was true when it was written and was
never tied to the thing it described.
