import 'package:flutter/material.dart';

/// One colour per direction, used by the widget, the dashboard and every
/// chart. The plan's rule: the same download colour everywhere, so a glance at
/// the rectangle means the same thing as a glance at the full window.
class GexoColors {
  const GexoColors._();

  static const Color down = Color(0xFF2F9E8F);
  static const Color up = Color(0xFFD98324);
  static const Color grid = Color(0x22FFFFFF);
  static const Color cardBackground = Color(0xF21B1D21);
  static const Color primaryText = Color(0xFFF2F3F5);
  static const Color secondaryText = Color(0xFF9AA0A6);
}
