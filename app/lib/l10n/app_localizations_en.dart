// ignore: unused_import
import 'package:intl/intl.dart' as intl;

import 'app_localizations.dart';

// ignore_for_file: type=lint

/// The translations for English (`en`).
class AppLocalizationsEn extends AppLocalizations {
  AppLocalizationsEn([String locale = 'en']) : super(locale);

  @override
  String get appTitle => 'GexoNet';

  @override
  String get liveDown => 'Down';

  @override
  String get liveUp => 'Up';

  @override
  String get topProgram => 'Top program right now';

  @override
  String get today => 'Today';

  @override
  String get thisMonth => 'This month';

  @override
  String get peak => 'Peak';

  @override
  String get noData => 'No traffic recorded yet';

  @override
  String get degraded => 'Some traffic could not be attributed';

  @override
  String get blocked => 'Blocked';

  @override
  String get allowed => 'Allowed';

  @override
  String get limitReached => 'Limit reached';
}
