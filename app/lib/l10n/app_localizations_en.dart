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
  String get peak => 'Fastest';

  @override
  String get noData => 'No traffic recorded yet';

  @override
  String degraded(int lost, int failed, int late) {
    return 'Some traffic could not be counted: $lost events lost, $failed could not be read, $late arrived too late.';
  }

  @override
  String get blocked => 'Blocked';

  @override
  String get allowed => 'Allowed';

  @override
  String get limitReached => 'A budget you set has been reached.';

  @override
  String todayBytes(String bytes) {
    return 'Today $bytes';
  }

  @override
  String monthBytes(String bytes) {
    return 'This month $bytes';
  }

  @override
  String get programsToday => 'Programs today';

  @override
  String get noPrograms => 'No programs seen yet';

  @override
  String get limits => 'Limits';

  @override
  String get addLimit => 'Add limit';

  @override
  String get limitRefused =>
      'The limit was not saved, and the meter did not say why. Nothing was changed.';

  @override
  String get newLimit => 'New limit';

  @override
  String get noLimits => 'No limits yet';

  @override
  String get daily => 'Daily';

  @override
  String get monthly => 'Monthly';

  @override
  String get budgetGb => 'Limit, GB';

  @override
  String get warnPercent => 'Warn, percent';

  @override
  String get alert => 'Alert';

  @override
  String get block => 'Block';

  @override
  String get cancel => 'Cancel';

  @override
  String get save => 'Save';

  @override
  String get remove => 'Remove';

  @override
  String limitSummary(String period, String bytes) {
    return '$period $bytes';
  }

  @override
  String limitDetail(String percent, String action) {
    return 'Warn at $percent percent - $action';
  }

  @override
  String get actionNone => 'no action';

  @override
  String get actionAlert => 'alert when reached';

  @override
  String get actionBlock => 'block when reached';

  @override
  String billingDay(String day) {
    return 'billing day $day';
  }

  @override
  String get networkAccess => 'Network access';

  @override
  String get blockingNote =>
      'Blocking needs administrator rights. GexoNet asks Windows to block the program you choose, on its outgoing connections only, and Windows does the blocking.';

  @override
  String get removeAllRules => 'Remove all GexoNet rules';

  @override
  String appToday(String bytes, String state) {
    return '$bytes today - $state';
  }

  @override
  String get usage => 'Usage';

  @override
  String get access => 'Block programs';

  @override
  String get language => 'Language';

  @override
  String get notElevated => 'GexoNet is running without the rights it needs';

  @override
  String get notElevatedBody =>
      'Windows only lets an administrator start the traffic measurement, so nothing is being counted right now. Start it the proper way and this window closes.';

  @override
  String get relaunchElevated => 'Start it with the rights it needs';

  @override
  String get notElevatedNoTask =>
      'The logon task that should start GexoNet is missing, so it will ask Windows for permission instead.';

  @override
  String get startFailed => 'GexoNet could not start measuring.';

  @override
  String get startFailedHint =>
      'Nothing is being counted. The details are in gexonet.log in your GexoNet data folder.';

  @override
  String get relaunchFailed =>
      'Windows did not start it with the rights it needs. Right-click the GexoNet shortcut and choose Run as administrator.';

  @override
  String get quit => 'Quit';

  @override
  String get waitingForTraffic =>
      'Measuring. No traffic has been recorded yet, so these figures will stay at zero until something uses the network.';

  @override
  String get lastHalfHour => 'Last 30 minutes';

  @override
  String get limitWarn => 'You are close to a budget you set.';

  @override
  String limitBlocked(String program) {
    return 'Windows is blocking $program now, after it reached the limit you set.';
  }

  @override
  String limitBlockFailed(String program) {
    return 'The limit was reached, but Windows did not accept blocking $program. Blocking needs administrator rights.';
  }

  @override
  String get history => 'History';

  @override
  String get last24Hours => 'Last 24 hours';

  @override
  String get last7Days => 'Last 7 days';

  @override
  String get yesterday => 'Yesterday';

  @override
  String totalYesterday(String bytes) {
    return 'Yesterday $bytes';
  }

  @override
  String get rectangle => 'Live usage';

  @override
  String get rectangleTitle => 'Live usage';

  @override
  String get alwaysOnTop => 'Always on top';

  @override
  String get alwaysOnTopBody => 'Live usage stays above other windows.';

  @override
  String get onDesktop => 'On the desktop';

  @override
  String get onDesktopBody =>
      'Live usage sits behind your windows, with the desktop icons.';

  @override
  String get clickThrough => 'Ignore the mouse';

  @override
  String get clickThroughBody =>
      'Clicks pass through it, so it never gets in the way. While this is on, press Ctrl+Alt+L to give it its mouse back.';

  @override
  String get hideInFullscreen => 'Hide in fullscreen';

  @override
  String get hideInFullscreenBody =>
      'Live usage hides for a fullscreen game or video and comes back after. Measurement carries on either way.';

  @override
  String get rectangleHotkeys =>
      'Ctrl+Alt+L gives live usage its mouse back. Ctrl+Alt+G brings this window back after you close it.';

  @override
  String get clickThroughTaken =>
      'Ctrl+Alt+L is already taken by another program, so use this switch to give live usage its mouse back.';

  @override
  String get rectangleHotkeysTaken =>
      'Ctrl+Alt+G is already taken by another program; open GexoNet from the Start menu to bring this window back.';

  @override
  String get perProgramByHour => 'Programs, hour by hour (last 24 hours)';

  @override
  String totalYesterdayOn(String date, String bytes) {
    return 'Yesterday, $date: $bytes';
  }

  @override
  String agoMinutes(int n) {
    String _temp0 = intl.Intl.pluralLogic(
      n,
      locale: localeName,
      other: '$n min ago',
      one: '1 min ago',
    );
    return '$_temp0';
  }

  @override
  String agoHours(int n) {
    String _temp0 = intl.Intl.pluralLogic(
      n,
      locale: localeName,
      other: '$n h ago',
      one: '1 h ago',
    );
    return '$_temp0';
  }

  @override
  String agoDays(int n) {
    String _temp0 = intl.Intl.pluralLogic(
      n,
      locale: localeName,
      other: '$n d ago',
      one: '1 d ago',
    );
    return '$_temp0';
  }

  @override
  String get historyFailed =>
      'The numbers could not be read just now. What you see is the last reading that worked.';

  @override
  String get settingsFailed => 'That setting could not be saved.';

  @override
  String get ruleGone =>
      'Windows is no longer blocking this program: the rule that was blocking it is gone. Switch this off and on again and GexoNet will write the rule again.';

  @override
  String get ruleCheckFailed =>
      'GexoNet could not ask Windows just now, so it does not know whether these rules are in force.';

  @override
  String get ruleRefused =>
      'Windows did not accept the change, so the program is not blocked. The details are in gexonet.log.';

  @override
  String get measurementStopped =>
      'Measurement stopped: Windows closed the session GexoNet reads. Restart GexoNet to measure again.';

  @override
  String get showAll => 'Show all';

  @override
  String get stayAfterExit => 'Exit keeps live usage running';

  @override
  String get stayAfterExitBody =>
      'Applies to Exit in the tray menu. Off: Exit stops the meter and closes live usage. On: Exit leaves both running, and Stop monitoring and exit is the way out. Quit in this window always stops everything.';

  @override
  String get rectangleHotkeysNoStay =>
      'Ctrl+Alt+L gives live usage its mouse back. Quit stops the meter and closes live usage.';

  @override
  String get showRectangle => 'Show live usage';

  @override
  String get showRectangleBody =>
      'Off hides it. The meter keeps counting either way, and this switch brings it back.';

  @override
  String get hideRectangle => 'Hide live usage';

  @override
  String get quitStopsMeter =>
      'Quit stops measuring and closes live usage, whatever the Exit setting says.';

  @override
  String notSaved(Object bytes) {
    return 'GexoNet could not save what it counted: $bytes is waiting to be written. It keeps trying; the record is behind until the write succeeds.';
  }

  @override
  String get stripStopped => 'Measurement stopped';

  @override
  String get stripBehind => 'Not recorded yet';

  @override
  String get chartBeforeStop => 'The last 30 minutes before counting stopped';

  @override
  String get peakWindow => 'Fastest in the last 30 minutes';

  @override
  String get appearanceSection => 'Appearance';

  @override
  String get stripShows => 'What the strip shows';

  @override
  String get stripShowsFigures => 'The figures';

  @override
  String get stripShowsFiguresProgram => 'The figures and the program';

  @override
  String get stripShowsAll => 'The figures, the program and the chart';

  @override
  String get stripBars => 'The bars';

  @override
  String get barsColumns => 'Columns';

  @override
  String get barsSlim => 'Thin columns';

  @override
  String get barsDots => 'Dots';

  @override
  String get stripColours => 'The colours';

  @override
  String get colourBackground => 'Background';

  @override
  String get colourText => 'Text';

  @override
  String get colourDown => 'Download';

  @override
  String get colourUp => 'Upload';

  @override
  String get appearanceSave => 'Save';

  @override
  String get appearanceSaved => 'Saved.';

  @override
  String appearanceRefused(String reason) {
    return 'Not saved: $reason';
  }

  @override
  String get appearanceHint => '#RRGGBB';

  @override
  String get groupStrip => 'The strip';

  @override
  String get groupWhere => 'Where it sits';

  @override
  String get groupClosing => 'Closing the window';

  @override
  String get firstRunQuestion => 'What matters to you about your internet?';

  @override
  String get firstRunIntro =>
      'GexoNet measures what each program on this PC uses, and keeps the history here. It sends nothing anywhere.';

  @override
  String get modeSlowName => 'Why it\'s slow';

  @override
  String get modeSlowLine =>
      'If the internet feels slow or keeps cutting out and you want the reason.';

  @override
  String get modeSlowLeaves =>
      'It does not show how much you used or your history.';

  @override
  String get modeLeftName => 'What\'s left';

  @override
  String get modeLeftLine =>
      'If your package is capped and you want to know how much is left.';

  @override
  String get modeLeftLeaves => 'It does not show your speed now.';

  @override
  String get modeMonthName => 'The month\'s account';

  @override
  String get modeMonthLine =>
      'If you pay the bill and want to know what used it and how much.';

  @override
  String get modeMonthLeaves =>
      'It only counts this computer. Other devices on the same line are not counted.';

  @override
  String get firstRunWhere =>
      'Live usage is the small window on your desktop with the current figures. Drag it anywhere to move it, drag an edge to resize it.';

  @override
  String get firstRunClosing =>
      'Closing this window hides it and keeps measuring. Quit, in the rail, stops everything.';

  @override
  String get firstRunStart => 'Start';

  @override
  String get firstRunChangeLater =>
      'You can change this later on the Live usage screen.';

  @override
  String get firstRunPackageTitle =>
      'How many gigabytes are in your package, and what day does it renew?';

  @override
  String get firstRunPackageBody =>
      'We take what this computer used off the package and tell you what is left whenever you open the app. This is the package your provider sells you, not a limit you set for yourself.';

  @override
  String get packageGb => 'Package, GB';

  @override
  String get packageRenewsOn => 'Renews on day';

  @override
  String get packageRenewsHint =>
      'A day of the month. Leave it at 1 if your package starts with the month.';

  @override
  String get firstRunSkip => 'Skip for now';

  @override
  String get firstRunSkipNote =>
      'If you skip, What\'s left stays empty until you enter the package in Limits.';

  @override
  String appearanceRefusedContrast(String ratio, String need) {
    return 'Those two are too close to tell apart: $ratio to 1, and $need is the least this needs. Nothing was changed.';
  }

  @override
  String get firstRunReopen => 'How it works';

  @override
  String get todayNothingYet => 'Nothing today yet.';

  @override
  String get historyNone =>
      'No history yet. The record starts on the first day this PC uses the internet, and it stays on this PC.';

  @override
  String get yesterdayQuiet => 'This PC used no internet that day.';

  @override
  String get limitsNoneBody =>
      'No limits yet. A limit warns you or blocks at an amount you choose, 40 GB a month, say.';

  @override
  String programsNoneYet(String time) {
    return 'No traffic yet. Programs appear here after the first internet use, and counting has been on since $time.';
  }

  @override
  String get stripNothingYet => 'Nothing yet';

  @override
  String get stripScreenBody =>
      'This is the small window on your desktop. Everything here is about it, and measuring runs in every case.';

  @override
  String get groupWhereItIs => 'Where it is';

  @override
  String get groupOutOfWay => 'Out of your way';

  @override
  String get groupWhatItShows => 'What it shows';

  @override
  String get groupOnClose => 'When you close it';

  @override
  String get placementAbove => 'Above all windows';

  @override
  String get placementBehind => 'Behind';

  @override
  String get placementBody =>
      'Above all windows: it stays visible over anything you open. Behind: it hides when you open a window and shows with the desktop icons.';

  @override
  String get barsNoneInThisMode =>
      'No chart in this mode. The chart is in The month\'s account only.';

  @override
  String get stripDragLine =>
      'Drag it anywhere to move it, drag an edge to resize it. It comes back where you left it after a restart.';

  @override
  String get whereItSits => 'Where';

  @override
  String get stripRemaining => 'Left';

  @override
  String get stripNoLimit =>
      'No monthly limit yet. Set one in Limits to see what is left.';

  @override
  String stripPackageLine(String size, int day) {
    return 'Of $size, renews on day $day';
  }

  @override
  String get totalLimitWarnsOnly =>
      'A total limit only warns. Blocking is for one program, not for the whole line.';

  @override
  String get limitBlockMigrated =>
      'Your total limit was set to block, and a total limit does not block. GexoNet changed it to a warning, not you. To block a program, set a limit on one program in Limits.';

  @override
  String get limitScopeLine => 'The whole line';

  @override
  String get limitScopeProgram => 'One program';

  @override
  String get limitChooseProgram => 'Choose a program';

  @override
  String get limitNoPrograms =>
      'No program has been recorded yet, so there is none to choose.';

  @override
  String limitWarnOnly(Object percent) {
    return 'Warns at $percent percent';
  }

  @override
  String get limitThatProgram => 'that program';

  @override
  String todayUnattributedNote(String bytes) {
    return 'Of today\'s total, $bytes is traffic we could not name, so it is not in the list of programs.';
  }

  @override
  String yesterdayUnattributedNote(String bytes) {
    return 'Of yesterday\'s total, $bytes is traffic we could not name, so it is not in the list of programs.';
  }

  @override
  String get modeMonthChartSize =>
      'The chart needs 260 wide by 150 tall. Smaller than that, the strip keeps the numbers alone.';

  @override
  String get modeNoChartSize =>
      'No chart in this mode, and its smallest size is 180 wide by 100 tall.';

  @override
  String get servicesRow => 'Windows services';

  @override
  String get servicesRowTooltip =>
      'Windows services and its own system processes, together in one row.';
}
