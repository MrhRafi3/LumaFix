import 'package:material_ui/material_ui.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:lumafix/widgets/app_exit_scope.dart';

void main() {
  group('AppExitScope Back Navigation & Exit Confirmation', () {
    Widget buildTestApp({required VoidCallback onConfirmExit}) {
      return MaterialApp(
        home: AppExitScope(
          onConfirmExit: onConfirmExit,
          child: Builder(
            builder: (context) => Scaffold(
              body: Center(
                child: Column(
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    const Text('Home Screen'),
                    ElevatedButton(
                      onPressed: () {
                        Navigator.of(context).push(
                          MaterialPageRoute(
                            builder: (_) => const _NestedPage(level: 1),
                          ),
                        );
                      },
                      child: const Text('Open Level 1'),
                    ),
                    ElevatedButton(
                      onPressed: () {
                        showDialog<void>(
                          context: context,
                          builder: (dCtx) => AlertDialog(
                            title: const Text('In-App Dialog'),
                            actions: [
                              TextButton(
                                onPressed: () => Navigator.of(dCtx).pop(),
                                child: const Text('Close'),
                              ),
                            ],
                          ),
                        );
                      },
                      child: const Text('Open Dialog'),
                    ),
                  ],
                ),
              ),
            ),
          ),
        ),
      );
    }

    testWidgets('1 & 2. Back from deeply nested screens returns step-by-step to Home without exiting', (tester) async {
      int exitCount = 0;
      await tester.pumpWidget(buildTestApp(onConfirmExit: () => exitCount++));

      // Navigate Home -> Level 1 -> Level 2 -> Level 3
      await tester.tap(find.text('Open Level 1'));
      await tester.pumpAndSettle();
      expect(find.text('Level 1'), findsOneWidget);

      await tester.tap(find.text('Open Next'));
      await tester.pumpAndSettle();
      expect(find.text('Level 2'), findsOneWidget);

      await tester.tap(find.text('Open Next'));
      await tester.pumpAndSettle();
      expect(find.text('Level 3'), findsOneWidget);

      // System Back 3 -> 2 -> 1 -> Home
      await tester.binding.handlePopRoute();
      await tester.pumpAndSettle();
      expect(find.text('Level 2'), findsOneWidget);
      expect(exitCount, equals(0));

      await tester.binding.handlePopRoute();
      await tester.pumpAndSettle();
      expect(find.text('Level 1'), findsOneWidget);
      expect(exitCount, equals(0));

      await tester.binding.handlePopRoute();
      await tester.pumpAndSettle();
      expect(find.text('Home Screen'), findsOneWidget);
      expect(find.text('Exit LumaFix?'), findsNothing);
      expect(exitCount, equals(0));
    });

    testWidgets('3 & 4. Back on Home displays exit confirmation dialog and Cancel keeps app open', (tester) async {
      int exitCount = 0;
      await tester.pumpWidget(buildTestApp(onConfirmExit: () => exitCount++));

      await tester.binding.handlePopRoute();
      await tester.pumpAndSettle();

      expect(find.text('Exit LumaFix?'), findsOneWidget);
      expect(find.text('Cancel'), findsOneWidget);
      expect(find.text('Exit'), findsOneWidget);

      await tester.tap(find.text('Cancel'));
      await tester.pumpAndSettle();

      expect(find.text('Exit LumaFix?'), findsNothing);
      expect(find.text('Home Screen'), findsOneWidget);
      expect(exitCount, equals(0));
    });

    testWidgets('5. Confirming Exit in dialog invokes platform exit callback', (tester) async {
      int exitCount = 0;
      await tester.pumpWidget(buildTestApp(onConfirmExit: () => exitCount++));

      await tester.binding.handlePopRoute();
      await tester.pumpAndSettle();
      expect(find.text('Exit LumaFix?'), findsOneWidget);

      await tester.tap(find.text('Exit'));
      await tester.pumpAndSettle();

      expect(exitCount, equals(1));
    });

    testWidgets('6. Back while an in-app dialog is open dismisses that dialog first', (tester) async {
      int exitCount = 0;
      await tester.pumpWidget(buildTestApp(onConfirmExit: () => exitCount++));

      await tester.tap(find.text('Open Dialog'));
      await tester.pumpAndSettle();
      expect(find.text('In-App Dialog'), findsOneWidget);

      await tester.binding.handlePopRoute();
      await tester.pumpAndSettle();

      expect(find.text('In-App Dialog'), findsNothing);
      expect(find.text('Exit LumaFix?'), findsNothing);
      expect(find.text('Home Screen'), findsOneWidget);
      expect(exitCount, equals(0));
    });

    testWidgets('7. Tab navigation with nested navigator pops nested stack before showing exit dialog', (tester) async {
      int exitCount = 0;
      final tab0Key = GlobalKey<NavigatorState>();
      final tab1Key = GlobalKey<NavigatorState>();
      int currentTab = 1;

      await tester.pumpWidget(
        MaterialApp(
          home: StatefulBuilder(
            builder: (context, setState) {
              if (currentTab == 0) {
                return AppExitScope(
                  onConfirmExit: () => exitCount++,
                  child: NavigatorPopHandler(
                    onPopWithResult: (_) => tab0Key.currentState?.maybePop(),
                    child: Navigator(
                      key: tab0Key,
                      onGenerateRoute: (_) => MaterialPageRoute(
                        builder: (_) => const Scaffold(
                          body: Center(child: Text('Home Tab')),
                        ),
                      ),
                    ),
                  ),
                );
              }
              return PopScope(
                canPop: false,
                onPopInvokedWithResult: (didPop, _) {
                  if (didPop) return;
                  final nav = tab1Key.currentState;
                  if (nav != null && nav.canPop()) {
                    nav.pop();
                  } else {
                    setState(() => currentTab = 0);
                  }
                },
                child: Navigator(
                  key: tab1Key,
                  onGenerateRoute: (_) => MaterialPageRoute(
                    builder: (ctx) => Scaffold(
                      body: Center(
                        child: ElevatedButton(
                          onPressed: () {
                            Navigator.of(ctx).push(
                              MaterialPageRoute(
                                builder: (_) => const Scaffold(
                                  body: Center(child: Text('Tab 1 Detail')),
                                ),
                              ),
                            );
                          },
                          child: const Text('Push Tab 1 Detail'),
                        ),
                      ),
                    ),
                  ),
                ),
              );
            },
          ),
        ),
      );

      // Push detail inside Tab 1
      await tester.tap(find.text('Push Tab 1 Detail'));
      await tester.pumpAndSettle();
      expect(find.text('Tab 1 Detail'), findsOneWidget);

      // Back 1: pops Tab 1 Detail
      await tester.binding.handlePopRoute();
      await tester.pumpAndSettle();
      expect(find.text('Push Tab 1 Detail'), findsOneWidget);
      expect(exitCount, equals(0));

      // Back 2: switches from Tab 1 to Home Tab (0)
      await tester.binding.handlePopRoute();
      await tester.pumpAndSettle();
      expect(find.text('Home Tab'), findsOneWidget);
      expect(exitCount, equals(0));

      // Back 3: on Home Tab root, triggers exit confirmation
      await tester.binding.handlePopRoute();
      await tester.pumpAndSettle();
      expect(find.text('Exit LumaFix?'), findsOneWidget);
      expect(exitCount, equals(0));
    });

    testWidgets('8 & 9. Repeated system/predictive Back presses do not create duplicate dialogs', (tester) async {
      int exitCount = 0;
      await tester.pumpWidget(buildTestApp(onConfirmExit: () => exitCount++));

      // First system Back opens exit dialog
      await tester.binding.handlePopRoute();
      await tester.pump();
      await tester.pump(const Duration(milliseconds: 50));
      expect(find.text('Exit LumaFix?'), findsOneWidget);

      // Second system Back while dialog is open dismisses the dialog (never stacks a second one)
      await tester.binding.handlePopRoute();
      await tester.pumpAndSettle();
      expect(find.text('Exit LumaFix?'), findsNothing);
      expect(exitCount, equals(0));

      // Pressing Back again re-opens a single dialog cleanly
      await tester.binding.handlePopRoute();
      await tester.pumpAndSettle();
      expect(find.text('Exit LumaFix?'), findsOneWidget);
    });
  });
}

class _NestedPage extends StatelessWidget {
  final int level;
  const _NestedPage({required this.level});

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      body: Center(
        child: Column(
          mainAxisSize: MainAxisSize.min,
          children: [
            Text('Level $level'),
            ElevatedButton(
              onPressed: () {
                Navigator.of(context).push(
                  MaterialPageRoute(
                    builder: (_) => _NestedPage(level: level + 1),
                  ),
                );
              },
              child: const Text('Open Next'),
            ),
          ],
        ),
      ),
    );
  }
}
