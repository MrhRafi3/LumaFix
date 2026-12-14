import 'package:material_ui/material_ui.dart';
import 'package:flutter/services.dart';

/// Root back-navigation guard for the Home screen.
///
/// Ensures Android system Back / predictive back:
/// - Pops any active nested route before considering app exit.
/// - Shows a single exit confirmation dialog when on the root Home route.
/// - Prevents duplicate exit dialogs on rapid repeated Back presses.
/// - Preserves standard iOS swipe-back and child-route back navigation because
///   [PopScope] is scoped exclusively to the root Home widget.
class AppExitScope extends StatefulWidget {
  final Widget child;
  final VoidCallback? onConfirmExit;
  final String dialogTitle;
  final String dialogContent;

  const AppExitScope({
    super.key,
    required this.child,
    this.onConfirmExit,
    this.dialogTitle = 'Exit LumaFix?',
    this.dialogContent = 'Are you sure you want to exit LumaFix?',
  });

  @override
  State<AppExitScope> createState() => _AppExitScopeState();
}

class _AppExitScopeState extends State<AppExitScope> {
  bool _isDialogOpen = false;

  Future<void> _handleBackAtHome() async {
    if (!mounted) return;

    // If a higher-level navigator can pop (e.g., nested route or dialog), pop it first.
    final navigator = Navigator.of(context);
    if (navigator.canPop()) {
      navigator.pop();
      return;
    }

    // Prevent duplicate exit confirmation dialogs on rapid repeated Back presses.
    if (_isDialogOpen) return;
    _isDialogOpen = true;

    bool shouldExit = false;
    try {
      final result = await showDialog<bool>(
        context: context,
        barrierDismissible: true,
        builder: (dialogContext) => AlertDialog(
          backgroundColor: const Color(0xFF1A1A1F),
          title: Text(
            widget.dialogTitle,
            style: const TextStyle(color: Colors.white),
          ),
          content: Text(
            widget.dialogContent,
            style: const TextStyle(color: Colors.white70),
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.of(dialogContext).pop(false),
              child: const Text(
                'Cancel',
                style: TextStyle(color: Colors.white70),
              ),
            ),
            TextButton(
              onPressed: () => Navigator.of(dialogContext).pop(true),
              child: const Text(
                'Exit',
                style: TextStyle(color: Color(0xFFFF6B6B)),
              ),
            ),
          ],
        ),
      );
      shouldExit = result ?? false;
    } finally {
      _isDialogOpen = false;
    }

    if (shouldExit && mounted) {
      (widget.onConfirmExit ?? SystemNavigator.pop)();
    }
  }

  @override
  Widget build(BuildContext context) {
    return PopScope(
      canPop: false,
      onPopInvokedWithResult: (didPop, _) {
        if (didPop) return;
        _handleBackAtHome();
      },
      child: widget.child,
    );
  }
}
