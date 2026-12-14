import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:flutter/widgets.dart';
import 'package:material_ui/material_ui.dart' show GlobalMaterialLocalizations;
import 'package:intl/intl.dart' as intl;

import 'app_localizations_ar.dart';
import 'app_localizations_en.dart';

// ignore_for_file: type=lint

/// Callers can lookup localized strings with an instance of AppLocalizations
/// returned by `AppLocalizations.of(context)`.
///
/// Applications need to include `AppLocalizations.delegate()` in their app's
/// `localizationDelegates` list, and the locales they support in the app's
/// `supportedLocales` list. For example:
///
/// ```dart
/// import 'l10n/app_localizations.dart';
///
/// return MaterialApp(
///   localizationsDelegates: AppLocalizations.localizationsDelegates,
///   supportedLocales: AppLocalizations.supportedLocales,
///   home: MyApplicationHome(),
/// );
/// ```
///
/// ## Update pubspec.yaml
///
/// Please make sure to update your pubspec.yaml to include the following
/// packages:
///
/// ```yaml
/// dependencies:
///   # Internationalization support.
///   flutter_localizations:
///     sdk: flutter
///   intl: any # Use the pinned version from flutter_localizations
///
///   # Rest of dependencies
/// ```
///
/// ## iOS Applications
///
/// iOS applications define key application metadata, including supported
/// locales, in an Info.plist file that is built into the application bundle.
/// To configure the locales supported by your app, you’ll need to edit this
/// file.
///
/// First, open your project’s ios/Runner.xcworkspace Xcode workspace file.
/// Then, in the Project Navigator, open the Info.plist file under the Runner
/// project’s Runner folder.
///
/// Next, select the Information Property List item, select Add Item from the
/// Editor menu, then select Localizations from the pop-up menu.
///
/// Select and expand the newly-created Localizations item then, for each
/// locale your application supports, add a new item and select the locale
/// you wish to add from the pop-up menu in the Value field. This list should
/// be consistent with the languages listed in the AppLocalizations.supportedLocales
/// property.
abstract class AppLocalizations {
  AppLocalizations(String locale)
    : localeName = intl.Intl.canonicalizedLocale(locale.toString());

  final String localeName;

  static AppLocalizations? of(BuildContext context) {
    return Localizations.of<AppLocalizations>(context, AppLocalizations);
  }

  static const LocalizationsDelegate<AppLocalizations> delegate =
      _AppLocalizationsDelegate();

  /// A list of this localizations delegate along with the default localizations
  /// delegates.
  ///
  /// Returns a list of localizations delegates containing this delegate along with
  /// GlobalMaterialLocalizations.delegates.
  ///
  /// Additional delegates can be added by appending to this list in
  /// MaterialApp. This list does not have to be used at all if a custom list
  /// of delegates is preferred or required.
  static const List<LocalizationsDelegate<dynamic>> localizationsDelegates =
      <LocalizationsDelegate<dynamic>>[
        delegate,
        ...GlobalMaterialLocalizations.delegates,
      ];

  /// A list of this localizations delegate's supported locales.
  static const List<Locale> supportedLocales = <Locale>[
    Locale('ar'),
    Locale('en'),
  ];

  /// No description provided for @appTitle.
  ///
  /// In en, this message translates to:
  /// **'GexoNet'**
  String get appTitle;

  /// No description provided for @liveDown.
  ///
  /// In en, this message translates to:
  /// **'Down'**
  String get liveDown;

  /// No description provided for @liveUp.
  ///
  /// In en, this message translates to:
  /// **'Up'**
  String get liveUp;

  /// No description provided for @topProgram.
  ///
  /// In en, this message translates to:
  /// **'Top program right now'**
  String get topProgram;

  /// No description provided for @today.
  ///
  /// In en, this message translates to:
  /// **'Today'**
  String get today;

  /// No description provided for @thisMonth.
  ///
  /// In en, this message translates to:
  /// **'This month'**
  String get thisMonth;

  /// No description provided for @peak.
  ///
  /// In en, this message translates to:
  /// **'Fastest'**
  String get peak;

  /// No description provided for @noData.
  ///
  /// In en, this message translates to:
  /// **'No traffic recorded yet'**
  String get noData;

  /// No description provided for @degraded.
  ///
  /// In en, this message translates to:
  /// **'Some traffic could not be counted: {lost} events lost, {failed} could not be read, {late} arrived too late.'**
  String degraded(int lost, int failed, int late);

  /// No description provided for @blocked.
  ///
  /// In en, this message translates to:
  /// **'Blocked'**
  String get blocked;

  /// No description provided for @allowed.
  ///
  /// In en, this message translates to:
  /// **'Allowed'**
  String get allowed;

  /// No description provided for @limitReached.
  ///
  /// In en, this message translates to:
  /// **'A budget you set has been reached.'**
  String get limitReached;

  /// No description provided for @todayBytes.
  ///
  /// In en, this message translates to:
  /// **'Today {bytes}'**
  String todayBytes(String bytes);

  /// No description provided for @monthBytes.
  ///
  /// In en, this message translates to:
  /// **'This month {bytes}'**
  String monthBytes(String bytes);

  /// No description provided for @programsToday.
  ///
  /// In en, this message translates to:
  /// **'Programs today'**
  String get programsToday;

  /// No description provided for @noPrograms.
  ///
  /// In en, this message translates to:
  /// **'No programs seen yet'**
  String get noPrograms;

  /// No description provided for @limits.
  ///
  /// In en, this message translates to:
  /// **'Limits'**
  String get limits;

  /// No description provided for @addLimit.
  ///
  /// In en, this message translates to:
  /// **'Add limit'**
  String get addLimit;

  /// No description provided for @limitRefused.
  ///
  /// In en, this message translates to:
  /// **'The limit was not saved, and the meter did not say why. Nothing was changed.'**
  String get limitRefused;

  /// No description provided for @newLimit.
  ///
  /// In en, this message translates to:
  /// **'New limit'**
  String get newLimit;

  /// No description provided for @noLimits.
  ///
  /// In en, this message translates to:
  /// **'No limits yet'**
  String get noLimits;

  /// No description provided for @daily.
  ///
  /// In en, this message translates to:
  /// **'Daily'**
  String get daily;

  /// No description provided for @monthly.
  ///
  /// In en, this message translates to:
  /// **'Monthly'**
  String get monthly;

  /// No description provided for @budgetGb.
  ///
  /// In en, this message translates to:
  /// **'Limit, GB'**
  String get budgetGb;

  /// No description provided for @warnPercent.
  ///
  /// In en, this message translates to:
  /// **'Warn, percent'**
  String get warnPercent;

  /// No description provided for @alert.
  ///
  /// In en, this message translates to:
  /// **'Alert'**
  String get alert;

  /// No description provided for @block.
  ///
  /// In en, this message translates to:
  /// **'Block'**
  String get block;

  /// No description provided for @cancel.
  ///
  /// In en, this message translates to:
  /// **'Cancel'**
  String get cancel;

  /// No description provided for @save.
  ///
  /// In en, this message translates to:
  /// **'Save'**
  String get save;

  /// No description provided for @remove.
  ///
  /// In en, this message translates to:
  /// **'Remove'**
  String get remove;

  /// No description provided for @limitSummary.
  ///
  /// In en, this message translates to:
  /// **'{period} {bytes}'**
  String limitSummary(String period, String bytes);

  /// No description provided for @limitDetail.
  ///
  /// In en, this message translates to:
  /// **'Warn at {percent} percent - {action}'**
  String limitDetail(String percent, String action);

  /// No description provided for @actionNone.
  ///
  /// In en, this message translates to:
  /// **'no action'**
  String get actionNone;

  /// No description provided for @actionAlert.
  ///
  /// In en, this message translates to:
  /// **'alert when reached'**
  String get actionAlert;

  /// No description provided for @actionBlock.
  ///
  /// In en, this message translates to:
  /// **'block when reached'**
  String get actionBlock;

  /// No description provided for @billingDay.
  ///
  /// In en, this message translates to:
  /// **'billing day {day}'**
  String billingDay(String day);

  /// No description provided for @networkAccess.
  ///
  /// In en, this message translates to:
  /// **'Network access'**
  String get networkAccess;

  /// No description provided for @blockingNote.
  ///
  /// In en, this message translates to:
  /// **'Blocking needs administrator rights. GexoNet asks Windows to block the program you choose, on its outgoing connections only, and Windows does the blocking.'**
  String get blockingNote;

  /// No description provided for @removeAllRules.
  ///
  /// In en, this message translates to:
  /// **'Remove all GexoNet rules'**
  String get removeAllRules;

  /// No description provided for @appToday.
  ///
  /// In en, this message translates to:
  /// **'{bytes} today - {state}'**
  String appToday(String bytes, String state);

  /// No description provided for @usage.
  ///
  /// In en, this message translates to:
  /// **'Usage'**
  String get usage;

  /// No description provided for @access.
  ///
  /// In en, this message translates to:
  /// **'Block programs'**
  String get access;

  /// No description provided for @language.
  ///
  /// In en, this message translates to:
  /// **'Language'**
  String get language;

  /// No description provided for @notElevated.
  ///
  /// In en, this message translates to:
  /// **'GexoNet is running without the rights it needs'**
  String get notElevated;

  /// No description provided for @notElevatedBody.
  ///
  /// In en, this message translates to:
  /// **'Windows only lets an administrator start the traffic measurement, so nothing is being counted right now. Start it the proper way and this window closes.'**
  String get notElevatedBody;

  /// No description provided for @relaunchElevated.
  ///
  /// In en, this message translates to:
  /// **'Start it with the rights it needs'**
  String get relaunchElevated;

  /// No description provided for @notElevatedNoTask.
  ///
  /// In en, this message translates to:
  /// **'The logon task that should start GexoNet is missing, so it will ask Windows for permission instead.'**
  String get notElevatedNoTask;

  /// No description provided for @startFailed.
  ///
  /// In en, this message translates to:
  /// **'GexoNet could not start measuring.'**
  String get startFailed;

  /// No description provided for @startFailedHint.
  ///
  /// In en, this message translates to:
  /// **'Nothing is being counted. The details are in gexonet.log in your GexoNet data folder.'**
  String get startFailedHint;

  /// No description provided for @relaunchFailed.
  ///
  /// In en, this message translates to:
  /// **'Windows did not start it with the rights it needs. Right-click the GexoNet shortcut and choose Run as administrator.'**
  String get relaunchFailed;

  /// No description provided for @quit.
  ///
  /// In en, this message translates to:
  /// **'Quit'**
  String get quit;

  /// No description provided for @waitingForTraffic.
  ///
  /// In en, this message translates to:
  /// **'Measuring. No traffic has been recorded yet, so these figures will stay at zero until something uses the network.'**
  String get waitingForTraffic;

  /// No description provided for @lastHalfHour.
  ///
  /// In en, this message translates to:
  /// **'Last 30 minutes'**
  String get lastHalfHour;

  /// No description provided for @limitWarn.
  ///
  /// In en, this message translates to:
  /// **'You are close to a budget you set.'**
  String get limitWarn;

  /// No description provided for @limitBlocked.
  ///
  /// In en, this message translates to:
  /// **'Windows is blocking {program} now, after it reached the limit you set.'**
  String limitBlocked(String program);

  /// No description provided for @limitBlockFailed.
  ///
  /// In en, this message translates to:
  /// **'The limit was reached, but Windows did not accept blocking {program}. Blocking needs administrator rights.'**
  String limitBlockFailed(String program);

  /// No description provided for @history.
  ///
  /// In en, this message translates to:
  /// **'History'**
  String get history;

  /// No description provided for @last24Hours.
  ///
  /// In en, this message translates to:
  /// **'Last 24 hours'**
  String get last24Hours;

  /// No description provided for @last7Days.
  ///
  /// In en, this message translates to:
  /// **'Last 7 days'**
  String get last7Days;

  /// No description provided for @yesterday.
  ///
  /// In en, this message translates to:
  /// **'Yesterday'**
  String get yesterday;

  /// No description provided for @totalYesterday.
  ///
  /// In en, this message translates to:
  /// **'Yesterday {bytes}'**
  String totalYesterday(String bytes);

  /// No description provided for @rectangle.
  ///
  /// In en, this message translates to:
  /// **'Live usage'**
  String get rectangle;

  /// No description provided for @rectangleTitle.
  ///
  /// In en, this message translates to:
  /// **'Live usage'**
  String get rectangleTitle;

  /// No description provided for @alwaysOnTop.
  ///
  /// In en, this message translates to:
  /// **'Always on top'**
  String get alwaysOnTop;

  /// No description provided for @alwaysOnTopBody.
  ///
  /// In en, this message translates to:
  /// **'Live usage stays above other windows.'**
  String get alwaysOnTopBody;

  /// No description provided for @onDesktop.
  ///
  /// In en, this message translates to:
  /// **'On the desktop'**
  String get onDesktop;

  /// No description provided for @onDesktopBody.
  ///
  /// In en, this message translates to:
  /// **'Live usage sits behind your windows, with the desktop icons.'**
  String get onDesktopBody;

  /// No description provided for @clickThrough.
  ///
  /// In en, this message translates to:
  /// **'Ignore the mouse'**
  String get clickThrough;

  /// No description provided for @clickThroughBody.
  ///
  /// In en, this message translates to:
  /// **'Clicks pass through it, so it never gets in the way. While this is on, press Ctrl+Alt+L to give it its mouse back.'**
  String get clickThroughBody;

  /// No description provided for @hideInFullscreen.
  ///
  /// In en, this message translates to:
  /// **'Hide in fullscreen'**
  String get hideInFullscreen;

  /// No description provided for @hideInFullscreenBody.
  ///
  /// In en, this message translates to:
  /// **'Live usage hides for a fullscreen game or video and comes back after. Measurement carries on either way.'**
  String get hideInFullscreenBody;

  /// The two keys that undo the two ways this screen can leave him stuck.
  ///
  /// In en, this message translates to:
  /// **'Ctrl+Alt+L gives live usage its mouse back. Ctrl+Alt+G brings this window back after you close it.'**
  String get rectangleHotkeys;

  /// No description provided for @clickThroughTaken.
  ///
  /// In en, this message translates to:
  /// **'Ctrl+Alt+L is already taken by another program, so use this switch to give live usage its mouse back.'**
  String get clickThroughTaken;

  /// No description provided for @rectangleHotkeysTaken.
  ///
  /// In en, this message translates to:
  /// **'Ctrl+Alt+G is already taken by another program; open GexoNet from the Start menu to bring this window back.'**
  String get rectangleHotkeysTaken;

  /// No description provided for @perProgramByHour.
  ///
  /// In en, this message translates to:
  /// **'Programs, hour by hour (last 24 hours)'**
  String get perProgramByHour;

  /// No description provided for @totalYesterdayOn.
  ///
  /// In en, this message translates to:
  /// **'Yesterday, {date}: {bytes}'**
  String totalYesterdayOn(String date, String bytes);

  /// No description provided for @agoMinutes.
  ///
  /// In en, this message translates to:
  /// **'{n, plural, =1{1 min ago} other{{n} min ago}}'**
  String agoMinutes(int n);

  /// No description provided for @agoHours.
  ///
  /// In en, this message translates to:
  /// **'{n, plural, =1{1 h ago} other{{n} h ago}}'**
  String agoHours(int n);

  /// No description provided for @agoDays.
  ///
  /// In en, this message translates to:
  /// **'{n, plural, =1{1 d ago} other{{n} d ago}}'**
  String agoDays(int n);

  /// No description provided for @historyFailed.
  ///
  /// In en, this message translates to:
  /// **'The numbers could not be read just now. What you see is the last reading that worked.'**
  String get historyFailed;

  /// No description provided for @settingsFailed.
  ///
  /// In en, this message translates to:
  /// **'That setting could not be saved.'**
  String get settingsFailed;

  /// No description provided for @ruleGone.
  ///
  /// In en, this message translates to:
  /// **'Windows is no longer blocking this program: the rule that was blocking it is gone. Switch this off and on again and GexoNet will write the rule again.'**
  String get ruleGone;

  /// No description provided for @ruleCheckFailed.
  ///
  /// In en, this message translates to:
  /// **'GexoNet could not ask Windows just now, so it does not know whether these rules are in force.'**
  String get ruleCheckFailed;

  /// No description provided for @ruleRefused.
  ///
  /// In en, this message translates to:
  /// **'Windows did not accept the change, so the program is not blocked. The details are in gexonet.log.'**
  String get ruleRefused;

  /// No description provided for @measurementStopped.
  ///
  /// In en, this message translates to:
  /// **'Measurement stopped: Windows closed the session GexoNet reads. Restart GexoNet to measure again.'**
  String get measurementStopped;

  /// No description provided for @showAll.
  ///
  /// In en, this message translates to:
  /// **'Show all'**
  String get showAll;

  /// No description provided for @stayAfterExit.
  ///
  /// In en, this message translates to:
  /// **'Exit keeps live usage running'**
  String get stayAfterExit;

  /// No description provided for @stayAfterExitBody.
  ///
  /// In en, this message translates to:
  /// **'Applies to Exit in the tray menu. Off: Exit stops the meter and closes live usage. On: Exit leaves both running, and Stop monitoring and exit is the way out. Quit in this window always stops everything.'**
  String get stayAfterExitBody;

  /// No description provided for @rectangleHotkeysNoStay.
  ///
  /// In en, this message translates to:
  /// **'Ctrl+Alt+L gives live usage its mouse back. Quit stops the meter and closes live usage.'**
  String get rectangleHotkeysNoStay;

  /// No description provided for @showRectangle.
  ///
  /// In en, this message translates to:
  /// **'Show live usage'**
  String get showRectangle;

  /// No description provided for @showRectangleBody.
  ///
  /// In en, this message translates to:
  /// **'Off hides it. The meter keeps counting either way, and this switch brings it back.'**
  String get showRectangleBody;

  /// No description provided for @hideRectangle.
  ///
  /// In en, this message translates to:
  /// **'Hide live usage'**
  String get hideRectangle;

  /// No description provided for @quitStopsMeter.
  ///
  /// In en, this message translates to:
  /// **'Quit stops measuring and closes live usage, whatever the Exit setting says.'**
  String get quitStopsMeter;

  /// No description provided for @notSaved.
  ///
  /// In en, this message translates to:
  /// **'GexoNet could not save what it counted: {bytes} is waiting to be written. It keeps trying; the record is behind until the write succeeds.'**
  String notSaved(Object bytes);

  /// No description provided for @stripStopped.
  ///
  /// In en, this message translates to:
  /// **'Measurement stopped'**
  String get stripStopped;

  /// No description provided for @stripBehind.
  ///
  /// In en, this message translates to:
  /// **'Not recorded yet'**
  String get stripBehind;

  /// No description provided for @chartBeforeStop.
  ///
  /// In en, this message translates to:
  /// **'The last 30 minutes before counting stopped'**
  String get chartBeforeStop;

  /// No description provided for @peakWindow.
  ///
  /// In en, this message translates to:
  /// **'Fastest in the last 30 minutes'**
  String get peakWindow;

  /// No description provided for @appearanceSection.
  ///
  /// In en, this message translates to:
  /// **'Appearance'**
  String get appearanceSection;

  /// No description provided for @stripShows.
  ///
  /// In en, this message translates to:
  /// **'What the strip shows'**
  String get stripShows;

  /// No description provided for @stripShowsFigures.
  ///
  /// In en, this message translates to:
  /// **'The figures'**
  String get stripShowsFigures;

  /// No description provided for @stripShowsFiguresProgram.
  ///
  /// In en, this message translates to:
  /// **'The figures and the program'**
  String get stripShowsFiguresProgram;

  /// No description provided for @stripShowsAll.
  ///
  /// In en, this message translates to:
  /// **'The figures, the program and the chart'**
  String get stripShowsAll;

  /// No description provided for @stripBars.
  ///
  /// In en, this message translates to:
  /// **'The bars'**
  String get stripBars;

  /// No description provided for @barsColumns.
  ///
  /// In en, this message translates to:
  /// **'Columns'**
  String get barsColumns;

  /// No description provided for @barsSlim.
  ///
  /// In en, this message translates to:
  /// **'Thin columns'**
  String get barsSlim;

  /// No description provided for @barsDots.
  ///
  /// In en, this message translates to:
  /// **'Dots'**
  String get barsDots;

  /// No description provided for @stripColours.
  ///
  /// In en, this message translates to:
  /// **'The colours'**
  String get stripColours;

  /// No description provided for @colourBackground.
  ///
  /// In en, this message translates to:
  /// **'Background'**
  String get colourBackground;

  /// No description provided for @colourText.
  ///
  /// In en, this message translates to:
  /// **'Text'**
  String get colourText;

  /// No description provided for @colourDown.
  ///
  /// In en, this message translates to:
  /// **'Download'**
  String get colourDown;

  /// No description provided for @colourUp.
  ///
  /// In en, this message translates to:
  /// **'Upload'**
  String get colourUp;

  /// No description provided for @appearanceSave.
  ///
  /// In en, this message translates to:
  /// **'Save'**
  String get appearanceSave;

  /// No description provided for @appearanceSaved.
  ///
  /// In en, this message translates to:
  /// **'Saved.'**
  String get appearanceSaved;

  /// No description provided for @appearanceRefused.
  ///
  /// In en, this message translates to:
  /// **'Not saved: {reason}'**
  String appearanceRefused(String reason);

  /// No description provided for @appearanceHint.
  ///
  /// In en, this message translates to:
  /// **'#RRGGBB'**
  String get appearanceHint;

  /// No description provided for @groupStrip.
  ///
  /// In en, this message translates to:
  /// **'The strip'**
  String get groupStrip;

  /// No description provided for @groupWhere.
  ///
  /// In en, this message translates to:
  /// **'Where it sits'**
  String get groupWhere;

  /// No description provided for @groupClosing.
  ///
  /// In en, this message translates to:
  /// **'Closing the window'**
  String get groupClosing;

  /// No description provided for @firstRunQuestion.
  ///
  /// In en, this message translates to:
  /// **'What matters to you about your internet?'**
  String get firstRunQuestion;

  /// No description provided for @firstRunIntro.
  ///
  /// In en, this message translates to:
  /// **'GexoNet measures what each program on this PC uses, and keeps the history here. It sends nothing anywhere.'**
  String get firstRunIntro;

  /// No description provided for @modeSlowName.
  ///
  /// In en, this message translates to:
  /// **'Why it\'s slow'**
  String get modeSlowName;

  /// No description provided for @modeSlowLine.
  ///
  /// In en, this message translates to:
  /// **'If the internet feels slow or keeps cutting out and you want the reason.'**
  String get modeSlowLine;

  /// No description provided for @modeSlowLeaves.
  ///
  /// In en, this message translates to:
  /// **'It does not show how much you used or your history.'**
  String get modeSlowLeaves;

  /// No description provided for @modeLeftName.
  ///
  /// In en, this message translates to:
  /// **'What\'s left'**
  String get modeLeftName;

  /// No description provided for @modeLeftLine.
  ///
  /// In en, this message translates to:
  /// **'If your package is capped and you want to know how much is left.'**
  String get modeLeftLine;

  /// No description provided for @modeLeftLeaves.
  ///
  /// In en, this message translates to:
  /// **'It does not show your speed now.'**
  String get modeLeftLeaves;

  /// No description provided for @modeMonthName.
  ///
  /// In en, this message translates to:
  /// **'The month\'s account'**
  String get modeMonthName;

  /// No description provided for @modeMonthLine.
  ///
  /// In en, this message translates to:
  /// **'If you pay the bill and want to know what used it and how much.'**
  String get modeMonthLine;

  /// No description provided for @modeMonthLeaves.
  ///
  /// In en, this message translates to:
  /// **'It only counts this computer. Other devices on the same line are not counted.'**
  String get modeMonthLeaves;

  /// No description provided for @firstRunWhere.
  ///
  /// In en, this message translates to:
  /// **'Live usage is the small window on your desktop with the current figures. Drag it anywhere to move it, drag an edge to resize it.'**
  String get firstRunWhere;

  /// No description provided for @firstRunClosing.
  ///
  /// In en, this message translates to:
  /// **'Closing this window hides it and keeps measuring. Quit, in the rail, stops everything.'**
  String get firstRunClosing;

  /// No description provided for @firstRunStart.
  ///
  /// In en, this message translates to:
  /// **'Start'**
  String get firstRunStart;

  /// No description provided for @firstRunChangeLater.
  ///
  /// In en, this message translates to:
  /// **'You can change this later on the Live usage screen.'**
  String get firstRunChangeLater;

  /// No description provided for @firstRunPackageTitle.
  ///
  /// In en, this message translates to:
  /// **'How many gigabytes are in your package, and what day does it renew?'**
  String get firstRunPackageTitle;

  /// No description provided for @firstRunPackageBody.
  ///
  /// In en, this message translates to:
  /// **'We take what this computer used off the package and tell you what is left whenever you open the app. This is the package your provider sells you, not a limit you set for yourself.'**
  String get firstRunPackageBody;

  /// No description provided for @packageGb.
  ///
  /// In en, this message translates to:
  /// **'Package, GB'**
  String get packageGb;

  /// No description provided for @packageRenewsOn.
  ///
  /// In en, this message translates to:
  /// **'Renews on day'**
  String get packageRenewsOn;

  /// No description provided for @packageRenewsHint.
  ///
  /// In en, this message translates to:
  /// **'A day of the month. Leave it at 1 if your package starts with the month.'**
  String get packageRenewsHint;

  /// No description provided for @firstRunSkip.
  ///
  /// In en, this message translates to:
  /// **'Skip for now'**
  String get firstRunSkip;

  /// No description provided for @firstRunSkipNote.
  ///
  /// In en, this message translates to:
  /// **'If you skip, What\'s left stays empty until you enter the package in Limits.'**
  String get firstRunSkipNote;

  /// No description provided for @appearanceRefusedContrast.
  ///
  /// In en, this message translates to:
  /// **'Those two are too close to tell apart: {ratio} to 1, and {need} is the least this needs. Nothing was changed.'**
  String appearanceRefusedContrast(String ratio, String need);

  /// No description provided for @firstRunReopen.
  ///
  /// In en, this message translates to:
  /// **'How it works'**
  String get firstRunReopen;

  /// No description provided for @todayNothingYet.
  ///
  /// In en, this message translates to:
  /// **'Nothing today yet.'**
  String get todayNothingYet;

  /// No description provided for @historyNone.
  ///
  /// In en, this message translates to:
  /// **'No history yet. The record starts on the first day this PC uses the internet, and it stays on this PC.'**
  String get historyNone;

  /// No description provided for @yesterdayQuiet.
  ///
  /// In en, this message translates to:
  /// **'This PC used no internet that day.'**
  String get yesterdayQuiet;

  /// No description provided for @limitsNoneBody.
  ///
  /// In en, this message translates to:
  /// **'No limits yet. A limit warns you or blocks at an amount you choose, 40 GB a month, say.'**
  String get limitsNoneBody;

  /// No description provided for @programsNoneYet.
  ///
  /// In en, this message translates to:
  /// **'No traffic yet. Programs appear here after the first internet use, and counting has been on since {time}.'**
  String programsNoneYet(String time);

  /// No description provided for @stripNothingYet.
  ///
  /// In en, this message translates to:
  /// **'Nothing yet'**
  String get stripNothingYet;

  /// No description provided for @stripScreenBody.
  ///
  /// In en, this message translates to:
  /// **'This is the small window on your desktop. Everything here is about it, and measuring runs in every case.'**
  String get stripScreenBody;

  /// No description provided for @groupWhereItIs.
  ///
  /// In en, this message translates to:
  /// **'Where it is'**
  String get groupWhereItIs;

  /// No description provided for @groupOutOfWay.
  ///
  /// In en, this message translates to:
  /// **'Out of your way'**
  String get groupOutOfWay;

  /// No description provided for @groupWhatItShows.
  ///
  /// In en, this message translates to:
  /// **'What it shows'**
  String get groupWhatItShows;

  /// No description provided for @groupOnClose.
  ///
  /// In en, this message translates to:
  /// **'When you close it'**
  String get groupOnClose;

  /// No description provided for @placementAbove.
  ///
  /// In en, this message translates to:
  /// **'Above all windows'**
  String get placementAbove;

  /// No description provided for @placementBehind.
  ///
  /// In en, this message translates to:
  /// **'Behind'**
  String get placementBehind;

  /// No description provided for @placementBody.
  ///
  /// In en, this message translates to:
  /// **'Above all windows: it stays visible over anything you open. Behind: it hides when you open a window and shows with the desktop icons.'**
  String get placementBody;

  /// No description provided for @barsNoneInThisMode.
  ///
  /// In en, this message translates to:
  /// **'No chart in this mode. The chart is in The month\'s account only.'**
  String get barsNoneInThisMode;

  /// No description provided for @stripDragLine.
  ///
  /// In en, this message translates to:
  /// **'Drag it anywhere to move it, drag an edge to resize it. It comes back where you left it after a restart.'**
  String get stripDragLine;

  /// No description provided for @whereItSits.
  ///
  /// In en, this message translates to:
  /// **'Where'**
  String get whereItSits;

  /// No description provided for @stripRemaining.
  ///
  /// In en, this message translates to:
  /// **'Left'**
  String get stripRemaining;

  /// No description provided for @stripNoLimit.
  ///
  /// In en, this message translates to:
  /// **'No monthly limit yet. Set one in Limits to see what is left.'**
  String get stripNoLimit;

  /// No description provided for @stripPackageLine.
  ///
  /// In en, this message translates to:
  /// **'Of {size}, renews on day {day}'**
  String stripPackageLine(String size, int day);

  /// No description provided for @totalLimitWarnsOnly.
  ///
  /// In en, this message translates to:
  /// **'A total limit only warns. Blocking is for one program, not for the whole line.'**
  String get totalLimitWarnsOnly;

  /// No description provided for @limitBlockMigrated.
  ///
  /// In en, this message translates to:
  /// **'Your total limit was set to block, and a total limit does not block. GexoNet changed it to a warning, not you. To block a program, set a limit on one program in Limits.'**
  String get limitBlockMigrated;

  /// No description provided for @limitScopeLine.
  ///
  /// In en, this message translates to:
  /// **'The whole line'**
  String get limitScopeLine;

  /// No description provided for @limitScopeProgram.
  ///
  /// In en, this message translates to:
  /// **'One program'**
  String get limitScopeProgram;

  /// No description provided for @limitChooseProgram.
  ///
  /// In en, this message translates to:
  /// **'Choose a program'**
  String get limitChooseProgram;

  /// No description provided for @limitNoPrograms.
  ///
  /// In en, this message translates to:
  /// **'No program has been recorded yet, so there is none to choose.'**
  String get limitNoPrograms;

  /// No description provided for @limitWarnOnly.
  ///
  /// In en, this message translates to:
  /// **'Warns at {percent} percent'**
  String limitWarnOnly(Object percent);

  /// No description provided for @limitThatProgram.
  ///
  /// In en, this message translates to:
  /// **'that program'**
  String get limitThatProgram;

  /// No description provided for @todayUnattributedNote.
  ///
  /// In en, this message translates to:
  /// **'Of today\'s total, {bytes} is traffic we could not name, so it is not in the list of programs.'**
  String todayUnattributedNote(String bytes);

  /// No description provided for @yesterdayUnattributedNote.
  ///
  /// In en, this message translates to:
  /// **'Of yesterday\'s total, {bytes} is traffic we could not name, so it is not in the list of programs.'**
  String yesterdayUnattributedNote(String bytes);

  /// No description provided for @modeMonthChartSize.
  ///
  /// In en, this message translates to:
  /// **'The chart needs 260 wide by 150 tall. Smaller than that, the strip keeps the numbers alone.'**
  String get modeMonthChartSize;

  /// No description provided for @modeNoChartSize.
  ///
  /// In en, this message translates to:
  /// **'No chart in this mode, and its smallest size is 180 wide by 100 tall.'**
  String get modeNoChartSize;

  /// No description provided for @servicesRow.
  ///
  /// In en, this message translates to:
  /// **'Windows services'**
  String get servicesRow;

  /// No description provided for @servicesRowTooltip.
  ///
  /// In en, this message translates to:
  /// **'Windows services and its own system processes, together in one row.'**
  String get servicesRowTooltip;
}

class _AppLocalizationsDelegate
    extends LocalizationsDelegate<AppLocalizations> {
  const _AppLocalizationsDelegate();

  @override
  Future<AppLocalizations> load(Locale locale) {
    return SynchronousFuture<AppLocalizations>(lookupAppLocalizations(locale));
  }

  @override
  bool isSupported(Locale locale) =>
      <String>['ar', 'en'].contains(locale.languageCode);

  @override
  bool shouldReload(_AppLocalizationsDelegate old) => false;
}

AppLocalizations lookupAppLocalizations(Locale locale) {
  // Lookup logic when only language code is specified.
  switch (locale.languageCode) {
    case 'ar':
      return AppLocalizationsAr();
    case 'en':
      return AppLocalizationsEn();
  }

  throw FlutterError(
    'AppLocalizations.delegate failed to load unsupported locale "$locale". This is likely '
    'an issue with the localizations generation tool. Please file an issue '
    'on GitHub with a reproducible sample app and the gen-l10n configuration '
    'that was used.',
  );
}
