/// One numeral system on the whole screen.
///
/// Arabic locales format numbers with Arabic-Indic digits (٠١٢٣). Next to them
/// sit "MB" and "GB", which are Latin, so a screen that keeps both systems in one
/// line reads as two systems stitched together: "٦٥١ MB". Everything numeric here
/// is Latin, and this is the one place that makes it so.
library;

const String _arabicIndic = '٠١٢٣٤٥٦٧٨٩';
const String _easternArabicIndic = '۰۱۲۳۴۵۶۷۸۹';

String latinDigits(String input) {
  final StringBuffer out = StringBuffer();
  for (final int rune in input.runes) {
    final String ch = String.fromCharCode(rune);
    final int arabic = _arabicIndic.indexOf(ch);
    if (arabic >= 0) {
      out.write(arabic);
      continue;
    }
    final int eastern = _easternArabicIndic.indexOf(ch);
    out.write(eastern >= 0 ? eastern : ch);
  }
  return out.toString();
}
