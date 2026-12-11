// ignore: unused_import
import 'package:intl/intl.dart' as intl;

import 'app_localizations.dart';

// ignore_for_file: type=lint

/// The translations for Arabic (`ar`).
class AppLocalizationsAr extends AppLocalizations {
  AppLocalizationsAr([String locale = 'ar']) : super(locale);

  @override
  String get appTitle => 'جيكسو نت';

  @override
  String get liveDown => 'تنزيل';

  @override
  String get liveUp => 'رفع';

  @override
  String get topProgram => 'أكثر برنامج استهلاكًا الآن';

  @override
  String get today => 'اليوم';

  @override
  String get thisMonth => 'هذا الشهر';

  @override
  String get peak => 'الأعلى';

  @override
  String get noData => 'لا يوجد استخدام مسجل بعد';

  @override
  String get degraded => 'بعض البيانات لم يتم نسبها لبرنامج';

  @override
  String get blocked => 'محظور';

  @override
  String get allowed => 'مسموح';

  @override
  String get limitReached => 'تم الوصول إلى الحد';
}
