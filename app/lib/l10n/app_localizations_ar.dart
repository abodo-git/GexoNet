// ignore: unused_import
import 'package:intl/intl.dart' as intl;

import 'app_localizations.dart';

// ignore_for_file: type=lint

/// The translations for Arabic (`ar`).
class AppLocalizationsAr extends AppLocalizations {
  AppLocalizationsAr([String locale = 'ar']) : super(locale);

  @override
  String get appTitle => 'GexoNet';

  @override
  String get liveDown => 'تنزيل';

  @override
  String get liveUp => 'رفع';

  @override
  String get topProgram => 'أكثر برنامج الآن';

  @override
  String get today => 'اليوم';

  @override
  String get thisMonth => 'هذا الشهر';

  @override
  String get peak => 'أسرع';

  @override
  String get noData => 'لا يوجد استهلاك مسجّل بعد';

  @override
  String degraded(int lost, int failed, int late) {
    return 'تعذّر عدّ بعض البيانات: $lost حدثًا مفقودًا، و$failed غير مقروءة، و$late متأخرة.';
  }

  @override
  String get blocked => 'محجوب';

  @override
  String get allowed => 'مسموح';

  @override
  String get limitReached => 'تم بلوغ حدٍّ حددته.';

  @override
  String todayBytes(String bytes) {
    return 'اليوم $bytes';
  }

  @override
  String monthBytes(String bytes) {
    return 'هذا الشهر $bytes';
  }

  @override
  String get programsToday => 'البرامج اليوم';

  @override
  String get noPrograms => 'لم تُرصد برامج بعد';

  @override
  String get limits => 'الحدود';

  @override
  String get addLimit => 'إضافة حد';

  @override
  String get limitRefused =>
      'لم يُحفظ الحد، ولم تذكر الأداة السبب. لم يتغيّر شيء.';

  @override
  String get newLimit => 'حد جديد';

  @override
  String get noLimits => 'لا توجد حدود بعد';

  @override
  String get daily => 'يومي';

  @override
  String get monthly => 'شهري';

  @override
  String get budgetGb => 'الحد، غيغابايت';

  @override
  String get warnPercent => 'التحذير، بالنسبة المئوية';

  @override
  String get alert => 'تنبيه';

  @override
  String get block => 'حجب';

  @override
  String get cancel => 'إلغاء';

  @override
  String get save => 'حفظ';

  @override
  String get remove => 'إزالة';

  @override
  String limitSummary(String period, String bytes) {
    return '$period $bytes';
  }

  @override
  String limitDetail(String percent, String action) {
    return 'تحذير عند $percent بالمئة - $action';
  }

  @override
  String get actionNone => 'بلا إجراء';

  @override
  String get actionAlert => 'تنبيه عند الوصول';

  @override
  String get actionBlock => 'حجب عند الوصول';

  @override
  String billingDay(String day) {
    return 'يوم الفوترة $day';
  }

  @override
  String get networkAccess => 'الوصول إلى الشبكة';

  @override
  String get blockingNote =>
      'الحجب يحتاج صلاحيات المدير. GexoNet يطلب من Windows حجب البرنامج الذي تختاره، على اتصالاته الصادرة وحدها، وWindows هو الذي يحجب.';

  @override
  String get removeAllRules => 'إزالة كل قواعد GexoNet';

  @override
  String appToday(String bytes, String state) {
    return '$bytes اليوم - $state';
  }

  @override
  String get usage => 'البرامج';

  @override
  String get access => 'حجب البرامج';

  @override
  String get language => 'اللغة';

  @override
  String get notElevated => 'GexoNet يعمل بدون الصلاحيات التي يحتاجها';

  @override
  String get notElevatedBody =>
      'لا يسمح Windows إلا للمدير ببدء قياس الاستهلاك، لذلك لا يجري عدّ أي بيانات الآن. ابدأه بالطريقة الصحيحة وسيُغلق هذه النافذة.';

  @override
  String get relaunchElevated => 'ابدأه بالصلاحيات التي يحتاجها';

  @override
  String get notElevatedNoTask =>
      'المهمة المجدولة التي يفترض أن تبدأ GexoNet غير موجودة، لذلك سيطلب الصلاحية من Windows مباشرة.';

  @override
  String get startFailed => 'تعذّر على GexoNet بدء القياس.';

  @override
  String get startFailedHint =>
      'لا يجري عدّ أي بيانات. التفاصيل في الملف gexonet.log داخل مجلد بيانات GexoNet.';

  @override
  String get relaunchFailed =>
      'لم يبدأه Windows بالصلاحيات التي يحتاجها. اضغط بزر الفأرة الأيمن على اختصار GexoNet واختر التشغيل كمسؤول.';

  @override
  String get quit => 'إنهاء';

  @override
  String get waitingForTraffic =>
      'القياس يعمل. لم يُسجَّل أي استهلاك بعد، لذلك ستبقى هذه الأرقام صفرًا حتى يستخدم شيء الشبكة.';

  @override
  String get lastHalfHour => 'آخر 30 دقيقة';

  @override
  String get limitWarn => 'أنت قريب من حدٍّ حددته.';

  @override
  String limitBlocked(String program) {
    return 'Windows يحجب «$program» الآن، بعد أن بلغ الحد الذي حددته.';
  }

  @override
  String limitBlockFailed(String program) {
    return 'تم بلوغ الحد، لكن Windows لم يقبل حجب «$program». الحجب يحتاج صلاحيات المدير.';
  }

  @override
  String get history => 'السجل';

  @override
  String get last24Hours => 'آخر 24 ساعة';

  @override
  String get last7Days => 'آخر 7 أيام';

  @override
  String get yesterday => 'أمس';

  @override
  String totalYesterday(String bytes) {
    return 'أمس $bytes';
  }

  @override
  String get rectangle => 'الاستهلاك';

  @override
  String get rectangleTitle => 'الاستهلاك المباشر';

  @override
  String get alwaysOnTop => 'دائمًا في المقدمة';

  @override
  String get alwaysOnTopBody => 'يبقى «الاستهلاك المباشر» فوق النوافذ الأخرى.';

  @override
  String get onDesktop => 'على سطح المكتب';

  @override
  String get onDesktopBody =>
      'يجلس «الاستهلاك المباشر» خلف نوافذك مع أيقونات سطح المكتب.';

  @override
  String get clickThrough => 'تجاهل الفأرة';

  @override
  String get clickThroughBody =>
      'تمر النقرات من خلاله فلا يعترض طريقك. ما دام هذا الخيار مفعّلًا، اضغط Ctrl+Alt+L لتعيد إليه الفأرة.';

  @override
  String get hideInFullscreen => 'الإخفاء في وضع ملء الشاشة';

  @override
  String get hideInFullscreenBody =>
      'يختفي «الاستهلاك المباشر» عند تشغيل لعبة أو فيديو بملء الشاشة ويعود بعدها. القياس يستمر في الحالتين.';

  @override
  String get rectangleHotkeys =>
      'Ctrl+Alt+L يعيد الفأرة إلى «الاستهلاك المباشر»، وCtrl+Alt+G يعيد هذه النافذة بعد إغلاقها.';

  @override
  String get clickThroughTaken =>
      'المفتاح Ctrl+Alt+L مستخدم من برنامج آخر، استخدم هذا الخيار لتعيد الفأرة إلى «الاستهلاك المباشر».';

  @override
  String get rectangleHotkeysTaken =>
      'المفتاح Ctrl+Alt+G مستخدم من برنامج آخر، افتح GexoNet من قائمة ابدأ لإعادة هذه النافذة.';

  @override
  String get perProgramByHour => 'البرامج ساعة بساعة (آخر 24 ساعة)';

  @override
  String totalYesterdayOn(String date, String bytes) {
    return 'أمس، $date: $bytes';
  }

  @override
  String agoMinutes(int n) {
    String _temp0 = intl.Intl.pluralLogic(
      n,
      locale: localeName,
      other: 'قبل $n دقيقة',
      few: 'قبل $n دقائق',
      two: 'قبل دقيقتين',
      one: 'قبل دقيقة',
    );
    return '$_temp0';
  }

  @override
  String agoHours(int n) {
    String _temp0 = intl.Intl.pluralLogic(
      n,
      locale: localeName,
      other: 'قبل $n ساعة',
      few: 'قبل $n ساعات',
      two: 'قبل ساعتين',
      one: 'قبل ساعة',
    );
    return '$_temp0';
  }

  @override
  String agoDays(int n) {
    String _temp0 = intl.Intl.pluralLogic(
      n,
      locale: localeName,
      other: 'قبل $n يوم',
      few: 'قبل $n أيام',
      two: 'قبل يومين',
      one: 'قبل يوم',
    );
    return '$_temp0';
  }

  @override
  String get historyFailed =>
      'تعذّرت قراءة الأرقام الآن. ما تراه هو آخر قراءة ناجحة.';

  @override
  String get settingsFailed => 'تعذّر حفظ هذا الإعداد.';

  @override
  String get ruleGone =>
      'Windows لم يعد يحجب هذا البرنامج: القاعدة التي كانت تحجبه اختفت. أطفئ هذا الخيار ثم أعد تشغيله ليكتب GexoNet القاعدة من جديد.';

  @override
  String get ruleCheckFailed =>
      'لم يستطع GexoNet أن يسأل Windows الآن، فلا يعرف إن كانت هذه القواعد سارية.';

  @override
  String get ruleRefused =>
      'لم يقبل Windows التغيير، لذا لم يُحجب البرنامج. التفاصيل في gexonet.log.';

  @override
  String get measurementStopped =>
      'توقف القياس: أغلق Windows الجلسة التي يقرأ منها GexoNet. أعد تشغيل GexoNet للقياس مرة أخرى.';

  @override
  String get showAll => 'عرض الكل';

  @override
  String get stayAfterExit => '«إنهاء» يُبقي «الاستهلاك المباشر» يعمل';

  @override
  String get stayAfterExitBody =>
      'يخصّ «إنهاء» في قائمة شريط المهام. مغلق: يوقف القياس ويُغلق «الاستهلاك المباشر». مفتوح: يتركهما يعملان، و«إيقاف المراقبة والإنهاء» هو المخرج. زر «إنهاء» في هذه النافذة يوقف كل شيء دائمًا.';

  @override
  String get rectangleHotkeysNoStay =>
      'Ctrl+Alt+L يعيد الفأرة إلى «الاستهلاك المباشر». و«إنهاء» يوقف القياس ويُغلقه.';

  @override
  String get showRectangle => 'إظهار الاستهلاك المباشر';

  @override
  String get showRectangleBody =>
      'مغلق: يختفي «الاستهلاك المباشر». العدّاد يستمر في الحالتين، وهذا المفتاح يعيده.';

  @override
  String get hideRectangle => 'إخفاء الاستهلاك المباشر';

  @override
  String get quitStopsMeter =>
      '«إنهاء» يوقف القياس ويُغلق «الاستهلاك المباشر»، مهما كان إعداد «إنهاء» في شريط المهام.';

  @override
  String notSaved(Object bytes) {
    return 'لم يستطع GexoNet حفظ ما عَدّه: $bytes في انتظار الحفظ. سيظل يحاول، والسجل متأخر حتى تنجح الكتابة.';
  }

  @override
  String get stripStopped => 'توقّف القياس';

  @override
  String get stripBehind => 'لسه ما اتسجلش';

  @override
  String get chartBeforeStop => 'آخر 30 دقيقة قبل توقّف القياس';

  @override
  String get peakWindow => 'أسرع في آخر 30 دقيقة';

  @override
  String get appearanceSection => 'المظهر';

  @override
  String get stripShows => 'ما يعرضه الشريط';

  @override
  String get stripShowsFigures => 'الأرقام';

  @override
  String get stripShowsFiguresProgram => 'الأرقام والبرنامج';

  @override
  String get stripShowsAll => 'الأرقام والبرنامج والرسم';

  @override
  String get stripBars => 'الأعمدة';

  @override
  String get barsColumns => 'أعمدة';

  @override
  String get barsSlim => 'أعمدة رفيعة';

  @override
  String get barsDots => 'نقاط';

  @override
  String get stripColours => 'الألوان';

  @override
  String get colourBackground => 'الخلفية';

  @override
  String get colourText => 'النص';

  @override
  String get colourDown => 'التنزيل';

  @override
  String get colourUp => 'الرفع';

  @override
  String get appearanceSave => 'حفظ';

  @override
  String get appearanceSaved => 'تم الحفظ.';

  @override
  String appearanceRefused(String reason) {
    return 'لم يُحفظ: $reason';
  }

  @override
  String get appearanceHint => '#RRGGBB';

  @override
  String get groupStrip => 'الشريط';

  @override
  String get groupWhere => 'أين يجلس';

  @override
  String get groupClosing => 'إغلاق النافذة';

  @override
  String get firstRunQuestion => 'ما الذي يهمك في الإنترنت؟';

  @override
  String get firstRunIntro =>
      'يقيس GexoNet ما يستهلكه كل برنامج على هذا الجهاز، ويحفظ السجل هنا. لا يرسل شيئًا إلى أي مكان.';

  @override
  String get modeSlowName => 'سبب البطء';

  @override
  String get modeSlowLine =>
      'إذا كان النت بطيئًا أو ينقطع، وتريد أن تعرف السبب.';

  @override
  String get modeSlowLeaves => 'لا يعرض استهلاكك ولا سجلك.';

  @override
  String get modeLeftName => 'الباقي';

  @override
  String get modeLeftLine =>
      'إذا كانت باقتك محدودة، وتريد أن تعرف ما بقي منها.';

  @override
  String get modeLeftLeaves => 'لا يعرض سرعة النت الآن.';

  @override
  String get modeMonthName => 'حساب الشهر';

  @override
  String get modeMonthLine =>
      'إذا كنت أنت من يدفع الفاتورة، وتريد أن تعرف من استهلكها وكم.';

  @override
  String get modeMonthLeaves =>
      'يحسب هذا الجهاز وحده. الأجهزة الأخرى على الخط نفسه غير محسوبة.';

  @override
  String get firstRunWhere =>
      '«الاستهلاك المباشر» نافذة صغيرة على سطح المكتب فيها الأرقام الآن. اسحبها من أي مكان لتغيير مكانها، ومن حافتها لتغيير حجمها.';

  @override
  String get firstRunClosing =>
      'إغلاق هذه النافذة يخفيها ويترك القياس يعمل. «إنهاء» في الشريط الجانبي يوقف كل شيء.';

  @override
  String get firstRunStart => 'ابدأ';

  @override
  String get firstRunChangeLater =>
      'يمكن تغيير هذا لاحقًا من «الاستهلاك المباشر».';

  @override
  String get firstRunPackageTitle => 'كم غيغابايت في باقتك، وفي أي يوم تتجدد؟';

  @override
  String get firstRunPackageBody =>
      'نطرح ما استهلكه هذا الجهاز من الباقة، ونقول لك الباقي كلما فتحت البرنامج. الباقة التي تدفعها لشركتك، وليست حدًّا تضعه لنفسك.';

  @override
  String get packageGb => 'الباقة، غيغابايت';

  @override
  String get packageRenewsOn => 'تتجدد يوم';

  @override
  String get packageRenewsHint =>
      'يوم من الشهر. اتركه 1 إن كانت باقتك تبدأ مع الشهر.';

  @override
  String get firstRunSkip => 'تخطّي الآن';

  @override
  String get firstRunSkipNote =>
      'إن تخطّيت، يبقى «الباقي» فارغًا حتى تدخل الباقة من «الحدود».';

  @override
  String appearanceRefusedContrast(String ratio, String need) {
    return 'اللونان متقاربان أكثر من اللازم: $ratio إلى 1، وأقل ما يحتاجه هذا $need. لم يتغيّر شيء.';
  }

  @override
  String get firstRunReopen => 'كيف يعمل';

  @override
  String get todayNothingYet => 'لم يمرّ شيء اليوم بعد.';

  @override
  String get historyNone =>
      'لا يوجد سجل بعد. يبدأ السجل من أول يوم يستخدم فيه الجهاز الإنترنت، ويبقى على هذا الجهاز.';

  @override
  String get yesterdayQuiet => 'لم يستخدم الجهاز الإنترنت في هذا اليوم.';

  @override
  String get limitsNoneBody =>
      'لا توجد حدود بعد. الحد ينبّهك أو يمنع عند مقدار تحدده، مثل 40 غيغابايت في الشهر.';

  @override
  String programsNoneYet(String time) {
    return 'لم يمرّ استهلاك بعد. تظهر البرامج هنا بعد أول استخدام للإنترنت، والقياس يعمل منذ $time.';
  }

  @override
  String get stripNothingYet => 'لا شيء بعد';

  @override
  String get stripScreenBody =>
      'هذه النافذة الصغيرة على سطح المكتب. كل ما هنا يخصّها وحدها، والقياس يعمل في كل الحالات.';

  @override
  String get groupWhereItIs => 'أين تكون';

  @override
  String get groupOutOfWay => 'لا تعترض طريقك';

  @override
  String get groupWhatItShows => 'ماذا تعرض';

  @override
  String get groupOnClose => 'عند الإغلاق';

  @override
  String get placementAbove => 'فوق كل النوافذ';

  @override
  String get placementBehind => 'خلف النوافذ';

  @override
  String get placementBody =>
      'فوق كل النوافذ: تبقى ظاهرة فوق أي نافذة تفتحها. خلف النوافذ: تختفي حين تفتح نافذة، وتظهر مع أيقونات سطح المكتب.';

  @override
  String get barsNoneInThisMode =>
      'لا رسم في هذا الوضع. الرسم موجود في «حساب الشهر» وحده.';

  @override
  String get stripDragLine =>
      'اسحبها من أي مكان لتغيير مكانها، ومن حافتها لتغيير حجمها. تعود كما تركتها بعد إعادة التشغيل.';

  @override
  String get whereItSits => 'مكانها';

  @override
  String get stripRemaining => 'الباقي';

  @override
  String get stripNoLimit => 'لا حد شهري بعد. حدِّده في «الحدود» لترى الباقي.';

  @override
  String stripPackageLine(String size, int day) {
    return 'من $size، يتجدد يوم $day';
  }

  @override
  String get totalLimitWarnsOnly =>
      'الحد الكلي ينبّه فقط. الحجب يكون لبرنامج بعينه، لا للخط كله.';

  @override
  String get limitBlockMigrated =>
      'حدّك الكلي كان مضبوطًا على الحجب، والحد الكلي لا يحجب. غيّره GexoNet إلى تنبيه، لا أنت. لحجب برنامج، اضبط حدًّا على برنامج بعينه في «الحدود».';

  @override
  String get limitScopeLine => 'الخط كله';

  @override
  String get limitScopeProgram => 'برنامج بعينه';

  @override
  String get limitChooseProgram => 'اختر برنامجًا';

  @override
  String get limitNoPrograms =>
      'لم يُسجَّل أي برنامج بعد، فلا برنامج تختاره الآن.';

  @override
  String limitWarnOnly(Object percent) {
    return 'ينبّه عند $percent بالمئة';
  }

  @override
  String get limitThatProgram => 'ذلك البرنامج';

  @override
  String todayUnattributedNote(String bytes) {
    return 'من مجموع اليوم $bytes حركة لم نعرف مصدرها، فهي ليست في قائمة البرامج.';
  }

  @override
  String yesterdayUnattributedNote(String bytes) {
    return 'من مجموع أمس $bytes حركة لم نعرف مصدرها، فهي ليست في قائمة البرامج.';
  }

  @override
  String get modeMonthChartSize =>
      'الرسم يحتاج 260 عرض في 150 ارتفاع. أصغر من ذلك، يبقى الشريط بالأرقام وحدها.';

  @override
  String get modeNoChartSize =>
      'لا رسم في هذا الوضع، وأصغر حجم له 180 عرض في 100 ارتفاع.';

  @override
  String get servicesRow => 'خدمات ويندوز';

  @override
  String get servicesRowTooltip =>
      'خدمات ويندوز وعملياته النظامية، مجتمعة في صف واحد.';
}
