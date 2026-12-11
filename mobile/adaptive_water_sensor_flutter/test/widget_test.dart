// This is a basic Flutter widget test.
//
// To perform an interaction with a widget in your test, use the WidgetTester
// utility in the flutter_test package. For example, you can send tap and scroll
// gestures. You can also use WidgetTester to find child widgets in the widget
// tree, read text, and verify that the values of widget properties are correct.

import 'package:flutter_test/flutter_test.dart';

import 'package:adaptive_water_sensor/main.dart';

void main() {
  testWidgets('AquaSense demo login smoke test', (WidgetTester tester) async {
    await tester.pumpWidget(const AquaSenseApp(firebaseReady: false));

    expect(find.text('AquaSense'), findsOneWidget);
    expect(find.text('Login'), findsOneWidget);

    await tester.tap(find.text('Login'));
    await tester.pumpAndSettle();

    expect(find.text('Pembacaan sensor'), findsOneWidget);
    expect(find.text('Contoh tampilan'), findsOneWidget);
  });
}
