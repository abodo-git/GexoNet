import 'package:flutter/material.dart';

import 'app_state.dart';
import 'core/ffi_core.dart';
import 'screens/dashboard_screen.dart';
import 'screens/limits_screen.dart';
import 'screens/rules_screen.dart';
import 'theme/gexo_colors.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  final AppState state = AppState(WindowsFfiCore());
  // Starting is asynchronous; the shell shows what it has while it fills in.
  state.start();
  runApp(GexoNetApp(state: state));
}

class GexoNetApp extends StatelessWidget {
  const GexoNetApp({super.key, required this.state});

  final AppState state;

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'GexoNet',
      debugShowCheckedModeBanner: false,
      theme: ThemeData(
        useMaterial3: true,
        brightness: Brightness.dark,
        scaffoldBackgroundColor: const Color(0xFF15171A),
        colorScheme: ColorScheme.fromSeed(
          seedColor: GexoColors.down,
          brightness: Brightness.dark,
        ),
      ),
      home: HomeShell(state: state),
    );
  }
}

/// The window behind the rectangle: three screens and the numbers they share.
class HomeShell extends StatefulWidget {
  const HomeShell({super.key, required this.state});

  final AppState state;

  @override
  State<HomeShell> createState() => _HomeShellState();
}

class _HomeShellState extends State<HomeShell> {
  int _index = 0;

  @override
  Widget build(BuildContext context) {
    final List<Widget> screens = <Widget>[
      DashboardScreen(state: widget.state),
      LimitsScreen(state: widget.state),
      RulesScreen(state: widget.state),
    ];

    return ListenableBuilder(
      listenable: widget.state,
      builder: (BuildContext context, Widget? _) => Scaffold(
        body: Row(
          children: <Widget>[
            NavigationRail(
              selectedIndex: _index,
              onDestinationSelected: (int i) => setState(() => _index = i),
              labelType: NavigationRailLabelType.all,
              backgroundColor: const Color(0xFF1B1E22),
              destinations: const <NavigationRailDestination>[
                NavigationRailDestination(
                    icon: Icon(Icons.speed), label: Text('Usage')),
                NavigationRailDestination(
                    icon: Icon(Icons.data_usage), label: Text('Limits')),
                NavigationRailDestination(
                    icon: Icon(Icons.shield_outlined), label: Text('Access')),
              ],
            ),
            const VerticalDivider(width: 1),
            Expanded(child: screens[_index]),
          ],
        ),
      ),
    );
  }
}
