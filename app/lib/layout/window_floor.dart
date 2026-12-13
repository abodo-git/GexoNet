/// The smallest the window may be dragged to, and why it moves with the text.
///
/// The rail carries words, and words grow with Windows' text size: at 100
/// percent the Arabic name for the live screen needs about 104 pixels, at 225
/// about 234. A rail pinned at 132 cut the name at large text, and widening the
/// rail alone squeezed the screens past their own limits. So the window's
/// minimum follows the text: the rail gets what its label needs, the body keeps
/// the width the screens are laid out for, and a window that cannot be dragged
/// narrower is a smaller cost than a word that is cut.
///
/// The floor, in logical pixels, at the sizes the matrices check:
///   100 percent: 382 by 440
///   150 percent: 519 by 440
///   175 percent: 588 by 440
///   225 percent: 725 by 440
/// The height does not follow the text: every screen scrolls, so the height
/// only has to fit the rail and one row.
library;

/// The rail at 100 percent text.
const double kRailWidthAt100 = 132;

/// The body at 100 percent: what is left of a 382-pixel window once the rail
/// has its 132. 372 rather than 360 because the Arabic labels grew with the
/// rename («الاستهلاك المباشر» in the settings screen, «البرامج» in the rail)
/// and the Limits header was ten pixels short at the old width. Measured by
/// the matrix, not chosen.
const double kBodyWidthAt100 = 250;

/// The body at 225 percent text, measured by the matrix: 560 minus the rail.
const double kBodyWidthAt225 = 428;

/// The window's height floor. It does not follow the text size.
const double kHeightFloor = 440;

/// The rail's width at a given text scale: the label grows with the text.
double railWidthFor(double scale) => kRailWidthAt100 * scale;

/// The body's width at a given text scale.
///
/// Two measurements, one line between them: the layout needs 250 at 100 percent
/// and 428 at 225, and text sizes in between are interpolated rather than
/// guessed one at a time. Over-estimating here costs a slightly wider minimum
/// window; under-estimating costs a clipped word, so the line is drawn through
/// the two sizes that were actually measured.
double bodyWidthFor(double scale) {
  if (scale <= 1.0) return kBodyWidthAt100;
  if (scale >= 2.25) return kBodyWidthAt225;
  final double t = (scale - 1.0) / 1.25;
  return kBodyWidthAt100 + t * (kBodyWidthAt225 - kBodyWidthAt100);
}

/// The window's minimum size at a given text scale.
({double width, double height}) windowFloorFor(double scale) => (
      width: railWidthFor(scale) + bodyWidthFor(scale),
      height: kHeightFloor,
    );
