import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_localizations/flutter_localizations.dart';

import 'app_state.dart';
import 'core/ffi_core.dart';
import 'core/network_core.dart';
import 'l10n/app_localizations.dart';
import 'layout/window_floor.dart';
import 'screens/dashboard_screen.dart';
import 'screens/history_screen.dart';
import 'screens/rectangle_screen.dart';
import 'screens/limits_screen.dart';
import 'screens/rules_screen.dart';
import 'theme/gexo_colors.dart';
import 'widget_view.dart';
import 'widgets/language_button.dart';

void main(List<String> arguments) {
  WidgetsFlutterBinding.ensureInitialized();
  final NetworkCore core = WindowsFfiCore();
  if (arguments.contains('--widget')) {
    // The rectangle: its own process, drawing what the dashboard publishes.
    runApp(WidgetApp(core: core));
    return;
  }
  final AppState state = AppState(core);
  // Starting is asynchronous; the shell shows what it has while it fills in.
  state.start();
  runApp(GexoNetApp(state: state));
}

class GexoNetApp extends StatelessWidget {
  const GexoNetApp({super.key, required this.state});

  final AppState state;

  @override
  Widget build(BuildContext context) {
    return ListenableBuilder(
      listenable: state,
      builder: (BuildContext context, Widget? _) => MaterialApp(
        onGenerateTitle: (BuildContext c) => AppLocalizations.of(c)!.appTitle,
        debugShowCheckedModeBanner: false,
        locale: Locale(state.localeCode),
        supportedLocales: AppLocalizations.supportedLocales,
        localizationsDelegates: const <LocalizationsDelegate<dynamic>>[
          AppLocalizations.delegate,
          GlobalMaterialLocalizations.delegate,
          GlobalWidgetsLocalizations.delegate,
          GlobalCupertinoLocalizations.delegate,
        ],
            theme: ThemeData(
            // Both faces are always available: the window's own face first, the
            // other one as a fallback. Without the fallback, the one Arabic
            // string in the English window (the language button) has no glyphs
            // to draw and comes out as empty boxes.
            fontFamily: state.localeCode == 'ar' ? 'GexoArabic' : 'GexoLatin',
            fontFamilyFallback: const <String>['GexoLatin', 'GexoArabic'],
            // The Arabic face sets a taller line box, which pushes the rail
            // label up into the selection pill. A fixed line height keeps the
            // label clear of it in both languages.
            navigationRailTheme: NavigationRailThemeData(
              selectedLabelTextStyle: _railLabel(state.localeCode),
              unselectedLabelTextStyle: _railLabel(state.localeCode),
            ),
            useMaterial3: true,
            brightness: Brightness.dark,
            scaffoldBackgroundColor: const Color(0xFF15171A),
          colorScheme: ColorScheme.fromSeed(
            seedColor: GexoColors.down,
            brightness: Brightness.dark,
          ),
        ),
        home: HomeShell(state: state),
      ),
    );
  }
}

/// The rail's label type, kept small with a fixed line height so the taller
/// Arabic line box does not push the label into the selection pill.
TextStyle _railLabel(String localeCode) => TextStyle(
      fontFamily: localeCode == 'ar' ? 'GexoArabic' : 'GexoLatin',
      fontFamilyFallback: const <String>['GexoLatin', 'GexoArabic'],
      fontSize: 11,
      height: 1.0,
    );

/// The window behind the rectangle: three screens and the numbers they share.
class HomeShell extends StatefulWidget {
  const HomeShell({super.key, required this.state});

  final AppState state;

  @override
  State<HomeShell> createState() => _HomeShellState();
}

class _HomeShellState extends State<HomeShell> {
  /// The floor last asked for, so the runner is told once per change rather
  /// than on every rebuild.
  static double? _floorAskedWidth;

  /// Ask the window for the minimum size the current text size needs.
  void _requestWindowFloor(BuildContext context, double textScale) {
    final ({double width, double height}) floor = windowFloorFor(textScale);
    if (_floorAskedWidth == floor.width) return;
    _floorAskedWidth = floor.width;
    final double dpr = MediaQuery.devicePixelRatioOf(context);
    /* In physical pixels, because that is what the window manager measures in:
     * a minimum in logical pixels would be a different window on every screen
     * scale. */
    WidgetsBinding.instance.addPostFrameCallback((Duration _) async {
      try {
        await _windowChannel.invokeMethod<void>('setMinSize', <String, double>{
          'width': floor.width * dpr,
          'height': floor.height * dpr,
        });
      } catch (_) {
        // A runner without the channel (tests, another platform) keeps the
        // layout it has; the floor is a guard, not a requirement.
      }
    });
  }


  int _index = 0;

  @override
  Widget build(BuildContext context) {
    final List<Widget> screens = <Widget>[
      DashboardScreen(state: widget.state),
      LimitsScreen(state: widget.state),
      RulesScreen(state: widget.state),
      HistoryScreen(state: widget.state),
      RectangleScreen(state: widget.state),
    ];

    return ListenableBuilder(
      listenable: widget.state,
      builder: (BuildContext context, Widget? _) {
        final AppLocalizations l10n = AppLocalizations.of(context)!;
        /* The floor the window may be dragged to, from the text size. Sent to
         * the runner, which enforces it in the window's own minimum-size
         * message: a layout that is only correct at a size the user cannot go
         * below is a layout with a promise behind it. */
        final double textScale = MediaQuery.textScalerOf(context).scale(1.0);
        _requestWindowFloor(context, textScale);
        /* The rectangle's "show all" asks for the usage list. Honour it in the
         * build rather than in a listener, so the window cannot paint the old
         * screen and then jump. */
        if (widget.state.requestedScreen == 'usage' && _index != 0) {
          _index = 0;
          widget.state.requestedScreen = null;
        }
        return Scaffold(
        body: Row(
          children: <Widget>[
            NavigationRail(
              /* Wide enough for the longest label at the text size in force.
               * A fixed width was right at 100 percent and wrong at 225, where
               * «الاستهلاك» ran past the rail's edge and was cut. The rail
               * measures its own labels and widens for them, so a longer name
               * costs the body a few pixels instead of losing its last letters.
               * Capped at two fifths of the window, because past that the
               * screen it navigates to is the thing being clipped. */
              /* As wide as the longest label needs at the text size in force.
               * A fixed 132 was right at 100 percent and cut «الاستهلاك
               * المباشر» at 225, where it needs about 234. The window's
               * minimum follows this width (see window_floor.dart), so the
               * rail can take what it needs without squeezing the body. */
              minWidth: railWidthFor(textScale),
              selectedIndex: _index,
              onDestinationSelected: (int i) => setState(() => _index = i),
              labelType: NavigationRailLabelType.all,
              backgroundColor: const Color(0xFF1B1E22),
              trailing: Expanded(
                child: Align(
                  alignment: Alignment.bottomCenter,
                  child: Padding(
                    padding: const EdgeInsets.only(bottom: 16),
                    child: Column(
                      mainAxisSize: MainAxisSize.min,
                      children: <Widget>[
                        LanguageButton(
                          localeCode: l10n.localeName,
                          onChanged: widget.state.setLocale,
                        ),
                        // It stops everything even when the tray's Exit is set
                        // to leave the app running, so it says so.
                        TextButton(
                          onPressed: widget.state.quit,
                          /* The button says Quit and does more than quit, so
                           * the tooltip explains it on hover. The explanation
                           * is not the button's name: a screen reader announcing
                           * a whole sentence for a control whose visible word is
                           * Quit is a label from the wrong source. The name is
                           * the word, the explanation stays a tooltip. */
                          child: Tooltip(
                            message: l10n.quitStopsMeter,
                            excludeFromSemantics: true,
                            child: Text(l10n.quit),
                          ),
                        ),
                      ],
                    ),
                  ),
                ),
              ),
              destinations: <NavigationRailDestination>[
                NavigationRailDestination(
                    icon: const Icon(Icons.speed), label: Text(l10n.usage)),
                NavigationRailDestination(
                    icon: const Icon(Icons.data_usage), label: Text(l10n.limits)),
                NavigationRailDestination(
                    icon: const Icon(Icons.shield_outlined), label: Text(l10n.access)),
                NavigationRailDestination(
                    icon: const Icon(Icons.bar_chart), label: Text(l10n.history)),
                NavigationRailDestination(
                    icon: const Icon(Icons.crop_square), label: Text(l10n.rectangleTitle)),
              ],
            ),
            const VerticalDivider(width: 1),
            /* The body is its own traversal group. Without it the reading-order
             * policy interleaves the rail's destinations with the body's
             * controls by position, so Tab goes Usage, Add limit, Limits,
             * Access, Remove, History... With it, Tab walks the rail and then
             * the body: Usage, Limits, Access, History, Rectangle, the language
             * button, Quit, then Add limit and Remove. Both reach everything;
             * this one is the order a person expects. */
            Expanded(
              child: FocusTraversalGroup(
                policy: ReadingOrderTraversalPolicy(),
                /* The line that says a reading failed lives here, not on the
                 * dashboard, because the failure is not about the dashboard:
                 * a history read that fails while he is looking at History or
                 * Access left those screens showing the last good numbers with
                 * nothing saying they were old. */
                child: Column(
                  children: <Widget>[
                    if (widget.state.errorKey != null)
                      Padding(
                        padding: const EdgeInsets.fromLTRB(16, 12, 16, 0),
                        child: Align(
                          alignment: AlignmentDirectional.centerStart,
                          child: Text(
                            switch (widget.state.errorKey) {
                              'historyFailed' => l10n.historyFailed,
                              'settingsFailed' => l10n.settingsFailed,
                              _ => '${l10n.startFailed} ${l10n.startFailedHint}',
                            },
                            style: const TextStyle(
                                color: Color(0xFFE57373), fontSize: 12),
                          ),
                        ),
                      ),
                    Expanded(child: screens[_index]),
                  ],
                ),
              ),
            ),
          ],
        ),
        );
      },
    );
  }
}

/// The runner's own window messages: the minimum size the app may be dragged to.
const MethodChannel _windowChannel = MethodChannel('gexonet/window');
