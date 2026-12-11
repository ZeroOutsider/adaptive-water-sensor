import 'package:firebase_core/firebase_core.dart';
import 'package:firebase_database/firebase_database.dart';
import 'package:flutter/material.dart';

const useFirebase = bool.fromEnvironment('USE_FIREBASE', defaultValue: true);
const firebaseDatabaseUrl =
    'https://adaptivewatersensor-default-rtdb.asia-southeast1.firebasedatabase.app';
const deviceId = 'AWS-ESP32-01';
const devicePath = 'devices/$deviceId';
const teal = Color(0xFF087E83),
    navy = Color(0xFF103341),
    ink = Color(0xFF142A36);
const muted = Color(0xFF71838C),
    line = Color(0xFFE5EDF0),
    canvas = Color(0xFFF3F7F8);
FirebaseDatabase? aquaDatabase;

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  String? error;
  if (useFirebase) {
    try {
      // Android reads the Firebase project options from android/app/google-services.json.
      await Firebase.initializeApp();
      aquaDatabase = FirebaseDatabase.instanceFor(
        app: Firebase.app(),
        databaseURL: firebaseDatabaseUrl,
      );
    } catch (e) {
      error = e.toString();
    }
  }
  runApp(AquaSenseApp(firebaseReady: useFirebase && error == null));
}

class AquaSenseApp extends StatefulWidget {
  const AquaSenseApp({super.key, required this.firebaseReady});
  final bool firebaseReady;

  @override
  State<AquaSenseApp> createState() => _AquaSenseAppState();
}

class _AquaSenseAppState extends State<AquaSenseApp> {
  bool loggedIn = false;

  @override
  Widget build(BuildContext context) => MaterialApp(
    title: 'AquaSense',
    debugShowCheckedModeBanner: false,
    theme: ThemeData(
      useMaterial3: true,
      scaffoldBackgroundColor: canvas,
      colorScheme: ColorScheme.fromSeed(seedColor: teal, primary: teal),
      appBarTheme: const AppBarTheme(
        backgroundColor: canvas,
        foregroundColor: ink,
        elevation: 0,
      ),
    ),
    home: loggedIn
        ? HomePage(
            firebaseReady: widget.firebaseReady,
            onLogout: () => setState(() => loggedIn = false),
          )
        : LoginPage(onLogin: () => setState(() => loggedIn = true)),
  );
}

class LoginPage extends StatelessWidget {
  const LoginPage({super.key, required this.onLogin});
  final VoidCallback onLogin;

  @override
  Widget build(BuildContext context) => Scaffold(
    body: SafeArea(
      child: Center(
        child: ConstrainedBox(
          constraints: const BoxConstraints(maxWidth: 380),
          child: Padding(
            padding: const EdgeInsets.all(28),
            child: Column(
              mainAxisAlignment: MainAxisAlignment.center,
              children: [
                Container(
                  width: 76,
                  height: 76,
                  decoration: BoxDecoration(
                    color: const Color(0xFFDFF3EF),
                    borderRadius: BorderRadius.circular(24),
                  ),
                  child: const Icon(
                    Icons.water_drop_outlined,
                    color: teal,
                    size: 42,
                  ),
                ),
                const SizedBox(height: 20),
                const Text(
                  'AquaSense',
                  style: TextStyle(
                    color: ink,
                    fontSize: 27,
                    fontWeight: FontWeight.w800,
                  ),
                ),
                const SizedBox(height: 6),
                const Text(
                  'Pemantauan kualitas air',
                  style: TextStyle(color: muted, fontSize: 14),
                ),
                const SizedBox(height: 30),
                SizedBox(
                  width: double.infinity,
                  height: 52,
                  child: FilledButton.icon(
                    onPressed: onLogin,
                    icon: const Icon(Icons.login),
                    label: const Text('Login'),
                  ),
                ),
              ],
            ),
          ),
        ),
      ),
    ),
  );
}

class HomePage extends StatefulWidget {
  const HomePage({super.key, required this.firebaseReady, required this.onLogout});
  final bool firebaseReady;
  final VoidCallback onLogout;
  @override
  State<HomePage> createState() => _HomePageState();
}

class _HomePageState extends State<HomePage> {
  int page = 0;
  bool sending = false;
  DatabaseReference get root => aquaDatabase!.ref(devicePath);

  void toast(String text) {
    ScaffoldMessenger.of(context)
      ..hideCurrentSnackBar()
      ..showSnackBar(
        SnackBar(content: Text(text), behavior: SnackBarBehavior.floating),
      );
  }

  Future<void> sendMode(
    String mode,
    bool online, {
    bool confirm = true,
    bool returnToAuto = false,
  }) async {
    if (!widget.firebaseReady) {
      toast('Firebase belum terhubung. Periksa koneksi aplikasi.');
      return;
    }
    if (!online) {
      toast('ESP32 offline; perintah belum dikirim.');
      return;
    }
    final title = {
      'STORE': 'Simpan air',
      'REJECT': 'Buang air',
      'DELAY': 'Tahan aliran',
      'MANUAL': 'Mode manual',
      'AUTO': 'Mode otomatis',
    }[mode]!;
    final confirmed =
        !confirm ||
        (await showDialog<bool>(
              context: context,
              builder: (context) => AlertDialog(
                shape: RoundedRectangleBorder(
                  borderRadius: BorderRadius.circular(18),
                ),
                title: Text('$title?'),
                content: Text(
                  mode == 'DELAY'
                      ? 'Perintah akan menutup kedua katup.'
                      : mode == 'AUTO'
                      ? 'ESP32 kembali memilih keputusan berdasarkan pembacaan sensor.'
                      : mode == 'MANUAL'
                      ? 'Kamu dapat memilih keputusan katup secara manual.'
                      : 'Perintah akan dikirim ke ESP32. Hanya satu katup yang boleh terbuka.',
                ),
                actions: [
                  TextButton(
                    onPressed: () => Navigator.pop(context, false),
                    child: const Text('Batal'),
                  ),
                  FilledButton(
                    onPressed: () => Navigator.pop(context, true),
                    child: const Text('Kirim perintah'),
                  ),
                ],
              ),
            ) ??
            false);
    if (confirmed != true || !mounted) return;
    setState(() => sending = true);
    try {
      await root.child('commands/valveMode').set({
        'mode': mode,
        'requestedAt': ServerValue.timestamp,
        'returnToAuto': returnToAuto,
      });
      toast('Perintah $mode terkirim ke Firebase.');
    } on FirebaseException catch (e) {
      toast('Gagal mengirim perintah: ${e.message ?? e.code}');
    } finally {
      if (mounted) setState(() => sending = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    final titles = ['Beranda', 'Riwayat sensor', 'Pengaturan'];
    return Scaffold(
      appBar: AppBar(
        titleSpacing: 18,
        actions: page == 0
            ? [
                Padding(
                  padding: const EdgeInsets.only(right: 8),
                  child: TextButton.icon(
                    onPressed: widget.onLogout,
                    icon: const Icon(Icons.logout, size: 17),
                    label: const Text('Logout'),
                  ),
                ),
              ]
            : null,
        title: Row(
          children: [
            Container(
              width: 37,
              height: 37,
              decoration: BoxDecoration(
                color: const Color(0xFFDFF3EF),
                borderRadius: BorderRadius.circular(12),
              ),
              child: const Icon(Icons.water_drop_outlined, color: teal),
            ),
            const SizedBox(width: 10),
            Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                const Text(
                  'AquaSense',
                  style: TextStyle(
                    fontSize: 16,
                    color: ink,
                    fontWeight: FontWeight.w800,
                  ),
                ),
                Text(
                  titles[page].toUpperCase(),
                  style: const TextStyle(
                    fontSize: 8,
                    letterSpacing: 1,
                    color: teal,
                    fontWeight: FontWeight.w700,
                  ),
                ),
              ],
            ),
          ],
        ),
      ),
      body: IndexedStack(
        index: page,
        children: [
          DashboardPage(
            firebaseReady: widget.firebaseReady,
            root: widget.firebaseReady ? root : null,
            onNavigate: (i) => setState(() => page = i),
            onCommand: (mode, online, {bool confirm = true}) =>
                sendMode(mode, online, confirm: confirm),
            onDecision: (mode, online, oneShot) =>
                sendMode(mode, online, returnToAuto: oneShot),
            sending: sending,
          ),
          HistoryPage(
            firebaseReady: widget.firebaseReady,
            history: widget.firebaseReady
                ? root.child('telemetry/history')
                : null,
          ),
          SettingsPage(
            firebaseReady: widget.firebaseReady,
            root: widget.firebaseReady ? root : null,
          ),
        ],
      ),
      bottomNavigationBar: NavigationBar(
        selectedIndex: page <= 1 ? page : 0,
        onDestinationSelected: (i) => setState(() => page = i),
        destinations: const [
          NavigationDestination(
            icon: Icon(Icons.space_dashboard_outlined),
            selectedIcon: Icon(Icons.space_dashboard),
            label: 'Beranda',
          ),
          NavigationDestination(icon: Icon(Icons.show_chart), label: 'Riwayat'),
        ],
      ),
    );
  }
}

class Reading {
  const Reading({
    this.ph,
    this.tds,
    this.turbidity,
    this.temp,
    this.mode = 'DELAY',
    this.operationMode = 'UNKNOWN',
    this.hasValidDecision = false,
    this.hasValidOperationMode = false,
    this.message = '',
    this.storeOpen = false,
    this.drainOpen = false,
    this.time,
  });
  final double? ph, tds, turbidity, temp;
  final String mode, message;
  final String operationMode;
  final bool hasValidDecision, hasValidOperationMode;
  final bool storeOpen, drainOpen;
  final int? time;
  factory Reading.from(Object? value) {
    final map = value is Map ? value : const {};
    double? n(Object? v) => v is num ? v.toDouble() : double.tryParse('$v');
    final valves = map['valves'] is Map ? map['valves'] as Map : const {};
    bool open(Object? v) => v == true || '$v'.toLowerCase() == 'open';
    final rawTime = map['timestamp'] ?? map['updatedAt'];
    final rawDecision = map['decision'] ?? map['status'];
    final decision = normaliseMode(rawDecision);
    final rawOperationMode = (map['operationMode']?.toString() ?? '').toUpperCase();
    return Reading(
      ph: n(map['ph'] ?? map['pH']),
      tds: n(map['tds'] ?? map['tdsPpm']),
      // Old history includes the raw ADC too, so convert it with the active
      // calibration instead of presenting its former relative percentage as KAL.
      turbidity: n(map['turbidityKal']) ??
          (n(map['turbidityRaw']) == null
              ? null
              : (n(map['turbidityRaw'])! - 2717.6) / -18.189),
      temp: n(map['temperatureC'] ?? map['temperature'] ?? map['tempC']),
      mode: decision,
      hasValidDecision: const {'STORE', 'REJECT', 'DELAY'}.contains(
        rawDecision?.toString().toUpperCase() ?? '',
      ),
      operationMode: const {'AUTO', 'MANUAL'}.contains(rawOperationMode)
          ? rawOperationMode
          : 'UNKNOWN',
      hasValidOperationMode: const {'AUTO', 'MANUAL'}.contains(
        rawOperationMode,
      ),
      message: '${map['message'] ?? map['reason'] ?? ''}',
      storeOpen: open(valves['storage']),
      drainOpen: open(valves['drain']),
      time: rawTime is num ? rawTime.toInt() : int.tryParse('$rawTime'),
    );
  }
  static Reading get demo => Reading(
    ph: 6.42,
    tds: 186,
    turbidity: 39.6,
    temp: 27.1,
    mode: 'DELAY',
    operationMode: 'AUTO',
    hasValidDecision: true,
    hasValidOperationMode: true,
    message: 'pH di luar rentang target',
    time: DateTime.now().millisecondsSinceEpoch,
  );
}

String normaliseMode(Object? value) {
  final mode = '$value'.toUpperCase();
  return const {'STORE', 'REJECT', 'DELAY'}.contains(mode) ? mode : 'DELAY';
}

String fmt(double? value, [int digits = 1]) =>
    value == null ? '—' : value.toStringAsFixed(digits).replaceAll('.', ',');
String clock(int? millis) {
  if (millis == null) return '—';
  final d = DateTime.fromMillisecondsSinceEpoch(millis);
  return '${d.hour.toString().padLeft(2, '0')}:${d.minute.toString().padLeft(2, '0')}';
}

String dateTime(int? millis) {
  if (millis == null) return 'Waktu tidak tersedia';
  final d = DateTime.fromMillisecondsSinceEpoch(millis);
  return '${d.day.toString().padLeft(2, '0')}/${d.month.toString().padLeft(2, '0')} ${clock(millis)}';
}

String modeLabel(String mode) => switch (mode) {
  'STORE' => 'STORE — Air disimpan',
  'REJECT' => 'REJECT — Air dibuang',
  _ => 'DELAY — Air ditahan',
};
String activityLabel(String mode) => switch (mode) {
  'STORE' => 'Aliran ke penyimpanan',
  'REJECT' => 'Aliran ke pembuangan',
  _ => 'Air ditahan',
};
Color decisionColor(String mode) => switch (mode) {
  'STORE' => const Color(0xFF29865E),
  'REJECT' => const Color(0xFFC4514B),
  _ => const Color(0xFFD49A2E),
};

class DashboardPage extends StatefulWidget {
  const DashboardPage({
    super.key,
    required this.firebaseReady,
    required this.root,
    required this.onNavigate,
    required this.onCommand,
    required this.onDecision,
    required this.sending,
  });
  final bool firebaseReady, sending;

  final DatabaseReference? root;
  final ValueChanged<int> onNavigate;
  final Future<void> Function(String, bool, {bool confirm}) onCommand;
  final Future<void> Function(String, bool, bool) onDecision;

  @override
  State<DashboardPage> createState() => _DashboardPageState();
}

class _DashboardPageState extends State<DashboardPage> {
  static const _autoDelayConfirmMs = 7000;
  bool _autoDelayRequested = false;
  bool _autoDelayChoicePending = false;
  DateTime? _autoDelaySince;

  @override
  Widget build(BuildContext context) {
    if (!widget.firebaseReady || widget.root == null) {
      return _build(context, Reading.demo, false, demo: true);
    }
    return StreamBuilder<DatabaseEvent>(
      stream: widget.root!.child('status/lastSeen').onValue,
      builder: (context, status) {
        final last = status.data?.snapshot.value;
        final online =
            last is num &&
            DateTime.now().millisecondsSinceEpoch - last.toInt() < 15000;
        return StreamBuilder<DatabaseEvent>(
          stream: widget.root!.child('telemetry/latest').onValue,
          builder: (context, snapshot) {
            if (snapshot.hasError) {
              return _error(
                'Firebase menolak akses. Periksa aturan Realtime Database.',
              );
            }
            final value = snapshot.data?.snapshot.value;
            final data = value == null ? Reading.demo : Reading.from(value);
            if (value != null) _handleAutoDelay(data, online);
            return _build(context, data, online, demo: value == null);
          },
        );
      },
    );
  }

  void _handleAutoDelay(Reading data, bool online) {
    const oneTimeMessage = 'One-time user choice from AUTO/DELAY';
    final ageMs = data.time == null
        ? null
        : DateTime.now().millisecondsSinceEpoch - data.time!;
    final telemetryFresh = ageMs != null && ageMs >= 0 && ageMs <= 10000;
    if (online &&
        telemetryFresh &&
        data.hasValidDecision &&
        data.hasValidOperationMode &&
        data.operationMode == 'AUTO' &&
        data.mode != 'DELAY' &&
        data.message != oneTimeMessage) {
      _autoDelayRequested = false;
      _autoDelayChoicePending = false;
      _autoDelaySince = null;
    }
    if (!online ||
        !telemetryFresh ||
        !data.hasValidDecision ||
        !data.hasValidOperationMode ||
        data.operationMode != 'AUTO' ||
        data.mode != 'DELAY' ||
        data.message == oneTimeMessage ||
        _autoDelayRequested) {
      if (data.mode != 'DELAY' || data.operationMode != 'AUTO' || !online) {
        _autoDelaySince = null;
      }
      return;
    }
    // Wait past transient adaptive stabilization windows before switching to MANUAL.
    _autoDelaySince ??= DateTime.now();
    if (DateTime.now().difference(_autoDelaySince!).inMilliseconds <
        _autoDelayConfirmMs) {
      return;
    }
    _autoDelayRequested = true;
    _autoDelayChoicePending = true;
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (mounted) widget.onCommand('MANUAL', online, confirm: false);
    });
  }

  void _sendValveDecision(String mode, bool online) {
    final oneShot = _autoDelayChoicePending;
    if (oneShot) {
      setState(() => _autoDelayChoicePending = false);
    }
    widget.onDecision(mode, online, oneShot);
  }

  Widget _error(String text) => Center(
    child: Padding(
      padding: const EdgeInsets.all(25),
      child: Text(
        text,
        textAlign: TextAlign.center,
        style: const TextStyle(color: muted),
      ),
    ),
  );
  Widget _build(
    BuildContext context,
    Reading data,
    bool online, {
    bool demo = false,
  }) => ListView(
    padding: const EdgeInsets.fromLTRB(16, 4, 16, 24),
    children: [
      ConnectionCard(
        title: demo
            ? 'Contoh tampilan'
            : online
            ? 'ESP32 terhubung'
            : 'Firebase aktif · ESP32 offline',
        detail: demo
            ? 'Hubungkan Firebase untuk melihat data sensor.'
            : online
            ? 'Data sensor aktif · $deviceId'
            : 'Menunggu data dari perangkat.',
        good: online,
        demo: demo,
      ),
      const SizedBox(height: 13),
      DecisionCard(data: data),
      const SizedBox(height: 21),
      const Text(
        'Pembacaan sensor',
        style: TextStyle(color: ink, fontSize: 14, fontWeight: FontWeight.w700),
      ),
      const SizedBox(height: 4),
      const Text(
        'Nilai terbaru diterima',
        style: TextStyle(color: muted, fontSize: 10),
      ),
      const SizedBox(height: 10),
      GridView.count(
        shrinkWrap: true,
        physics: const NeverScrollableScrollPhysics(),
        crossAxisCount: 2,
        crossAxisSpacing: 9,
        mainAxisSpacing: 9,
        childAspectRatio: 1.32,
        children: [
          SensorCard(
            title: 'pH air',
            value: fmt(data.ph, 2),
            unit: 'pH',
            icon: Icons.science_outlined,
            note: data.ph == null
                ? 'Batas aman 6,5–8,5'
                : data.ph! < 6.41 || data.ph! > 8.59
                ? 'Di luar batas + toleransi ±0,09'
                : data.ph! < 6.59 || data.ph! > 8.41
                ? 'Dekat batas · toleransi ±0,09'
                : 'Aman · toleransi ±0,09',
            alert: data.ph != null &&
                (data.ph! < 6.59 || data.ph! > 8.41),
          ),
          SensorCard(
            title: 'TDS',
            value: fmt(data.tds),
            unit: 'ppm',
            icon: Icons.grain,
            note: data.tds == null
                ? 'Batas sistem 500 ppm'
                : data.tds! > 512
                ? 'Di atas batas + toleransi 12 ppm'
                : data.tds! > 488
                ? 'Dekat batas · toleransi 12 ppm'
                : 'Aman · toleransi 12 ppm',
            alert: data.tds != null && data.tds! > 488,
          ),
          SensorCard(
            title: 'Kekeruhan',
            value: fmt(data.turbidity),
            unit: 'KAL',
            icon: Icons.blur_on,
            note: 'Dibanding acuan air jernih',
          ),
          SensorCard(
            title: 'Suhu air',
            value: fmt(data.temp),
            unit: '°C',
            icon: Icons.thermostat_outlined,
          ),
        ],
      ),
      const SizedBox(height: 14),
      Panel(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            PanelTitle(
              title: 'Kontrol katup',
              subtitle: 'Pilih satu status aliran',
              trailing: FilledButton.tonalIcon(
                onPressed: online &&
                        !widget.sending &&
                        data.hasValidOperationMode
                    ? () => widget.onCommand(
                        data.operationMode == 'MANUAL' ? 'AUTO' : 'MANUAL',
                        online,
                      )
                    : null,
                icon: Icon(
                  data.operationMode == 'MANUAL'
                      ? Icons.touch_app_outlined
                      : Icons.auto_mode,
                ),
                label: Text(
                  data.operationMode == 'UNKNOWN'
                      ? 'MENUNGGU'
                      : data.operationMode == 'MANUAL'
                      ? 'MANUAL'
                      : 'OTOMATIS',
                ),
                style: FilledButton.styleFrom(
                  foregroundColor: data.operationMode == 'MANUAL'
                      ? decisionColor(data.mode)
                      : muted,
                  backgroundColor: data.operationMode == 'MANUAL'
                      ? decisionColor(data.mode).withValues(alpha: .13)
                      : const Color(0xFFF0F3F4),
                  textStyle: const TextStyle(
                    fontSize: 9,
                    fontWeight: FontWeight.w800,
                  ),
                ),
              ),
            ),
            const SizedBox(height: 12),
            ValveChoices(
              selected: data.mode,
              enabled:
                  online && data.operationMode == 'MANUAL' && !widget.sending,
              disabledLabel: data.operationMode == 'MANUAL'
                  ? 'Offline'
                  : 'Otomatis',
              onTap: (mode) => _sendValveDecision(mode, online),
            ),
            const SizedBox(height: 10),
            const HelperNote(
              'Manual mengikuti perintah aplikasi sampai Otomatis dipilih. Sensor mengambil alih kembali di mode Otomatis; kedua katup tidak dibuka bersamaan.',
            ),
          ],
        ),
      ),
      const SizedBox(height: 12),
      Panel(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            PanelTitle(
              title: 'Aktivitas terbaru',
              subtitle: 'Status dari perangkat',
              trailing: TextButton(
                onPressed: () => widget.onNavigate(1),
                child: const Text('Lihat riwayat →'),
              ),
            ),
            ActivityRow(data: data),
          ],
        ),
      ),
    ],
  );
}

class ConnectionCard extends StatelessWidget {
  const ConnectionCard({
    super.key,
    required this.title,
    required this.detail,
    required this.good,
    this.demo = false,
  });
  final String title, detail;
  final bool good, demo;
  @override
  Widget build(BuildContext context) {
    final color = good
        ? const Color(0xFF2B9B68)
        : demo
        ? const Color(0xFFD29B3E)
        : const Color(0xFFC4514B);
    return Container(
      padding: const EdgeInsets.all(12),
      decoration: BoxDecoration(
        color: good
            ? const Color(0xFFF2FAF5)
            : demo
            ? const Color(0xFFFFFAF0)
            : const Color(0xFFFFF5F3),
        border: Border.all(
          color: good
              ? const Color(0xFFCFE7DC)
              : demo
              ? const Color(0xFFF0DFBD)
              : const Color(0xFFEFCECA),
        ),
        borderRadius: BorderRadius.circular(13),
      ),
      child: Row(
        children: [
          Container(
            width: 8,
            height: 8,
            decoration: BoxDecoration(color: color, shape: BoxShape.circle),
          ),
          const SizedBox(width: 9),
          Expanded(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  title,
                  style: TextStyle(
                    color: color,
                    fontWeight: FontWeight.w700,
                    fontSize: 11,
                  ),
                ),
                const SizedBox(height: 2),
                Text(detail, style: const TextStyle(color: muted, fontSize: 9)),
              ],
            ),
          ),
        ],
      ),
    );
  }
}

class DecisionCard extends StatelessWidget {
  const DecisionCard({super.key, required this.data});
  final Reading data;
  @override
  Widget build(BuildContext context) => Container(
    padding: const EdgeInsets.all(16),
    decoration: BoxDecoration(
      gradient: const LinearGradient(colors: [navy, Color(0xFF175260)]),
      borderRadius: BorderRadius.circular(17),
    ),
    child: Row(
      children: [
        Container(
          width: 43,
          height: 43,
          decoration: BoxDecoration(
            color: Colors.white.withValues(alpha: .1),
            borderRadius: BorderRadius.circular(13),
            border: Border.all(color: Colors.white24),
          ),
          child: const Icon(Icons.water_drop_outlined, color: Colors.white),
        ),
        const SizedBox(width: 11),
        Expanded(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              const Text(
                'STATUS KEPUTUSAN',
                style: TextStyle(
                  color: Color(0xFFB2CED1),
                  fontSize: 8,
                  letterSpacing: 1,
                  fontWeight: FontWeight.w800,
                ),
              ),
              const SizedBox(height: 4),
              Text(
                modeLabel(data.mode),
                style: const TextStyle(
                  color: Colors.white,
                  fontWeight: FontWeight.w700,
                  fontSize: 13,
                ),
              ),
              const SizedBox(height: 3),
              Text(
                data.message.isEmpty
                    ? 'Status otomatis dari ESP32'
                    : data.message,
                maxLines: 2,
                overflow: TextOverflow.ellipsis,
                style: const TextStyle(color: Color(0xFFC4D9DA), fontSize: 9),
              ),
            ],
          ),
        ),
        if (data.storeOpen || data.drainOpen)
          Text(
            'Simpan ${data.storeOpen ? 'buka' : 'tutup'}\nBuang ${data.drainOpen ? 'buka' : 'tutup'}',
            textAlign: TextAlign.right,
            style: const TextStyle(
              color: Color(0xFFC9DDDE),
              fontSize: 8,
              height: 1.5,
            ),
          ),
      ],
    ),
  );
}

class SensorCard extends StatelessWidget {
  const SensorCard({
    super.key,
    required this.title,
    required this.value,
    required this.unit,
    required this.icon,
    this.note,
    this.alert = false,
  });
  final String title, value, unit;
  final IconData icon;
  final String? note;
  final bool alert;
  @override
  Widget build(BuildContext context) => Container(
    padding: const EdgeInsets.all(12),
    decoration: BoxDecoration(
      color: Colors.white,
      border: Border.all(color: line),
      borderRadius: BorderRadius.circular(15),
      boxShadow: const [
        BoxShadow(
          color: Color(0x08173945),
          blurRadius: 16,
          offset: Offset(0, 4),
        ),
      ],
    ),
    child: Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Row(
          children: [
            Expanded(
              child: Text(
                title,
                maxLines: 1,
                overflow: TextOverflow.ellipsis,
                style: const TextStyle(color: muted, fontSize: 10),
              ),
            ),
            Container(
              width: 26,
              height: 26,
              decoration: BoxDecoration(
                color: const Color(0xFFEDF6F5),
                borderRadius: BorderRadius.circular(8),
              ),
              child: Icon(icon, color: teal, size: 15),
            ),
          ],
        ),
        const Spacer(),
        Row(
          crossAxisAlignment: CrossAxisAlignment.baseline,
          textBaseline: TextBaseline.alphabetic,
          children: [
            Flexible(
              child: FittedBox(
                fit: BoxFit.scaleDown,
                child: Text(
                  value,
                  style: const TextStyle(
                    color: ink,
                    fontSize: 23,
                    fontWeight: FontWeight.w700,
                    letterSpacing: -.5,
                  ),
                ),
              ),
            ),
            const SizedBox(width: 5),
            Text(unit, style: const TextStyle(color: muted, fontSize: 10)),
          ],
        ),
        if (note != null) ...[
          const SizedBox(height: 3),
          Text(
            note!,
            maxLines: 1,
            overflow: TextOverflow.ellipsis,
            style: TextStyle(
              color: alert ? const Color(0xFFBD514C) : muted,
              fontSize: 8,
              fontWeight: alert ? FontWeight.w700 : FontWeight.normal,
            ),
          ),
        ],
      ],
    ),
  );
}

class Panel extends StatelessWidget {
  const Panel({super.key, required this.child});
  final Widget child;
  @override
  Widget build(BuildContext context) => Container(
    width: double.infinity,
    padding: const EdgeInsets.all(14),
    decoration: BoxDecoration(
      color: Colors.white,
      border: Border.all(color: line),
      borderRadius: BorderRadius.circular(15),
      boxShadow: const [
        BoxShadow(
          color: Color(0x08173945),
          blurRadius: 16,
          offset: Offset(0, 4),
        ),
      ],
    ),
    child: child,
  );
}

class PanelTitle extends StatelessWidget {
  const PanelTitle({
    super.key,
    required this.title,
    required this.subtitle,
    this.trailing,
  });
  final String title, subtitle;
  final Widget? trailing;
  @override
  Widget build(BuildContext context) => Row(
    children: [
      Expanded(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text(
              title,
              style: const TextStyle(
                color: ink,
                fontSize: 12,
                fontWeight: FontWeight.w700,
              ),
            ),
            const SizedBox(height: 3),
            Text(subtitle, style: const TextStyle(color: muted, fontSize: 9)),
          ],
        ),
      ),
      ?trailing,
    ],
  );
}

class ModeBadge extends StatelessWidget {
  const ModeBadge({super.key, required this.label, this.active = false});
  final String label;
  final bool active;
  @override
  Widget build(BuildContext context) => Container(
    padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 5),
    decoration: BoxDecoration(
      color: active ? const Color(0xFFE8F5EF) : const Color(0xFFF1F4F4),
      borderRadius: BorderRadius.circular(20),
    ),
    child: Text(
      label,
      style: TextStyle(
        color: active ? const Color(0xFF26724B) : muted,
        fontSize: 8,
        fontWeight: FontWeight.w800,
      ),
    ),
  );
}

class ValveChoices extends StatelessWidget {
  const ValveChoices({
    super.key,
    required this.selected,
    required this.enabled,
    required this.onTap,
    this.large = false,
    this.disabledLabel = 'Offline',
  });
  final String selected;
  final bool enabled, large;
  final String disabledLabel;
  final ValueChanged<String> onTap;
  @override
  Widget build(BuildContext context) {
    const choices = [
      (
        'STORE',
        'Simpan',
        'Ke wadah penyimpanan',
        Icons.north_east,
        Color(0xFF29865E),
      ),
      ('REJECT', 'Buang', 'Ke pembuangan', Icons.south_east, Color(0xFFBE5A50)),
      ('DELAY', 'Tahan', 'Tutup kedua katup', Icons.pause, Color(0xFFAA792B)),
    ];
    return Row(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        for (final c in choices)
          Expanded(
            child: Padding(
              padding: EdgeInsets.only(right: c.$1 == 'DELAY' ? 0 : 6),
              child: InkWell(
                onTap: enabled ? () => onTap(c.$1) : null,
                borderRadius: BorderRadius.circular(12),
                child: AnimatedContainer(
                  duration: const Duration(milliseconds: 150),
                  height: large ? 128 : 100,
                  padding: EdgeInsets.all(large ? 12 : 9),
                  curve: Curves.easeOut,
                  decoration: BoxDecoration(
                    color: selected == c.$1
                        ? c.$5.withValues(alpha: .14)
                        : enabled
                        ? Colors.white
                        : const Color(0xFFF0F2F3),
                    border: Border.all(
                      color: selected == c.$1 ? c.$5 : line,
                      width: selected == c.$1 ? 1.4 : 1,
                    ),
                    borderRadius: BorderRadius.circular(12),
                  ),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Icon(
                        c.$4,
                        color: selected == c.$1 ? c.$5 : muted,
                        size: large ? 20 : 16,
                      ),
                      const Spacer(),
                      Text(
                        large ? '${c.$2} air' : c.$2,
                        style: TextStyle(
                          color: selected == c.$1 ? c.$5 : muted,
                          fontWeight: FontWeight.w700,
                          fontSize: large ? 11 : 10,
                        ),
                      ),
                      const SizedBox(height: 3),
                      Text(
                        c.$3,
                        style: const TextStyle(
                          color: muted,
                          fontSize: 8,
                          height: 1.4,
                        ),
                      ),
                      if (!enabled)
                        Padding(
                          padding: EdgeInsets.only(top: 5),
                          child: Text(
                            disabledLabel,
                            style: const TextStyle(color: muted, fontSize: 8),
                          ),
                        ),
                    ],
                  ),
                ),
              ),
            ),
          ),
      ],
    );
  }
}

class HelperNote extends StatelessWidget {
  const HelperNote(this.text, {super.key});
  final String text;
  @override
  Widget build(BuildContext context) => Container(
    width: double.infinity,
    padding: const EdgeInsets.all(10),
    decoration: BoxDecoration(
      color: const Color(0xFFF5F8F8),
      borderRadius: BorderRadius.circular(9),
    ),
    child: Row(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        const Icon(Icons.info_outline, size: 13, color: muted),
        const SizedBox(width: 7),
        Expanded(
          child: Text(
            text,
            style: const TextStyle(color: muted, fontSize: 9, height: 1.45),
          ),
        ),
      ],
    ),
  );
}

class ActivityRow extends StatelessWidget {
  const ActivityRow({super.key, required this.data});
  final Reading data;
  @override
  Widget build(BuildContext context) {
    final color = data.mode == 'STORE'
        ? const Color(0xFF57A37D)
        : data.mode == 'REJECT'
        ? const Color(0xFFC65F58)
        : const Color(0xFFD6A44C);
    return Padding(
      padding: const EdgeInsets.only(top: 9),
      child: Row(
        children: [
          Icon(Icons.circle, size: 8, color: color),
          const SizedBox(width: 8),
          Text(
            data.mode,
            style: const TextStyle(
              color: ink,
              fontSize: 9,
              fontWeight: FontWeight.w800,
            ),
          ),
          const SizedBox(width: 6),
          Expanded(
            child: Text(
              activityLabel(data.mode),
              style: const TextStyle(color: muted, fontSize: 9),
            ),
          ),
          Text(
            clock(data.time),
            style: const TextStyle(color: muted, fontSize: 9),
          ),
        ],
      ),
    );
  }
}

class HistoryPage extends StatefulWidget {
  const HistoryPage({
    super.key,
    required this.firebaseReady,
    required this.history,
  });
  final bool firebaseReady;
  final DatabaseReference? history;
  @override
  State<HistoryPage> createState() => _HistoryPageState();
}

class _HistoryPageState extends State<HistoryPage> {
  static const options = <(String, Duration)>[
    ('1 menit', Duration(minutes: 1)),
    ('5 menit', Duration(minutes: 5)),
    ('30 menit', Duration(minutes: 30)),
    ('1 jam', Duration(hours: 1)),
    ('1 hari', Duration(days: 1)),
  ];
  int selected = 2;
  @override
  Widget build(BuildContext context) {
    if (!widget.firebaseReady || widget.history == null) {
      return const _EmptyPage(
        text:
            'Firebase belum terhubung. Riwayat akan tampil saat koneksi aktif.',
      );
    }
    final cutoff = DateTime.now()
        .subtract(options[selected].$2)
        .millisecondsSinceEpoch;
    return StreamBuilder<DatabaseEvent>(
      stream: widget.history!
          .orderByChild('timestamp')
          .startAt(cutoff)
          .limitToLast(500)
          .onValue,
      builder: (context, snapshot) {
        if (snapshot.hasError) {
          return _HistoryError(message: snapshot.error.toString());
        }
        final raw = snapshot.data?.snapshot.value;
        final readings = raw is Map
            ? raw.values
                  .map(Reading.from)
                  .where((r) => r.time != null && r.time! >= cutoff)
                  .toList()
            : <Reading>[];
        readings.sort((a, b) => (b.time ?? 0).compareTo(a.time ?? 0));
        return ListView(
          padding: const EdgeInsets.fromLTRB(16, 8, 16, 24),
          children: [
            const PageTitle(
              title: 'Riwayat sensor',
              subtitle: 'Semua hasil pembacaan sensor',
            ),
            const SizedBox(height: 10),
            SingleChildScrollView(
              scrollDirection: Axis.horizontal,
              child: Row(
                children: [
                  for (var i = 0; i < options.length; i++) ...[
                    ChoiceChip(
                      label: Text(options[i].$1),
                      selected: selected == i,
                      onSelected: (_) => setState(() => selected = i),
                    ),
                    const SizedBox(width: 6),
                  ],
                ],
              ),
            ),
            const SizedBox(height: 10),
            if (!snapshot.hasData)
              const Padding(
                padding: EdgeInsets.all(20),
                child: Center(child: CircularProgressIndicator(color: teal)),
              )
            else if (readings.isEmpty)
              const Panel(
                child: Text(
                  'Belum ada data pada rentang waktu ini.',
                  style: TextStyle(color: muted, fontSize: 11),
                ),
              )
            else ...[
              _HistoryAverage(readings: readings),
              const SizedBox(height: 8),
              _CombinedSensorChart(readings: readings),
              const SizedBox(height: 8),
              for (final r in readings) ...[
                Panel(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Row(
                        children: [
                          Expanded(
                            child: Text(
                              dateTime(r.time),
                              style: const TextStyle(color: muted, fontSize: 9),
                            ),
                          ),
                          DecisionPill(mode: r.mode),
                        ],
                      ),
                      const SizedBox(height: 9),
                      Row(
                        children: [
                          _HistoryMetric('pH', fmt(r.ph, 2)),
                          _HistoryMetric('TDS', '${fmt(r.tds)} ppm'),
                        ],
                      ),
                      const SizedBox(height: 8),
                      Row(
                        children: [
                          _HistoryMetric(
                            'Kekeruhan',
                            '${fmt(r.turbidity)} KAL',
                          ),
                          _HistoryMetric('Suhu air', '${fmt(r.temp)} °C'),
                        ],
                      ),
                    ],
                  ),
                ),
                const SizedBox(height: 8),
              ],
            ],
          ],
        );
      },
    );
  }
}

class _HistoryMetric extends StatelessWidget {
  const _HistoryMetric(this.label, this.value);
  final String label, value;
  @override
  Widget build(BuildContext context) => Expanded(
    child: Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        Text(label, style: const TextStyle(color: muted, fontSize: 9)),
        const SizedBox(height: 3),
        Text(
          value,
          style: const TextStyle(
            color: ink,
            fontSize: 12,
            fontWeight: FontWeight.w700,
          ),
        ),
      ],
    ),
  );
}

class _HistoryAverage extends StatelessWidget {
  const _HistoryAverage({required this.readings});
  final List<Reading> readings;
  String avg(double? Function(Reading) field, [int decimals = 1]) {
    final values = readings.map(field).whereType<double>().toList();
    return values.isEmpty
        ? '—'
        : fmt(values.reduce((a, b) => a + b) / values.length, decimals);
  }

  @override
  Widget build(BuildContext context) => Panel(
    child: Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        PanelTitle(
          title: 'Rata-rata sensor',
          subtitle: '${readings.length} sampel pada rentang terpilih',
        ),
        const SizedBox(height: 10),
        Row(
          children: [
            _HistoryMetric('pH', avg((r) => r.ph, 2)),
            _HistoryMetric('TDS', '${avg((r) => r.tds)} ppm'),
          ],
        ),
        const SizedBox(height: 8),
        Row(
          children: [
            _HistoryMetric('Kekeruhan', '${avg((r) => r.turbidity)} KAL'),
            _HistoryMetric('Suhu air', '${avg((r) => r.temp)} °C'),
          ],
        ),
      ],
    ),
  );
}

class _CombinedSensorChart extends StatefulWidget {
  const _CombinedSensorChart({required this.readings});
  final List<Reading> readings;
  @override
  State<_CombinedSensorChart> createState() => _CombinedSensorChartState();
}

class _CombinedSensorChartState extends State<_CombinedSensorChart> {
  String highlighted = 'ph';
  int? selectedTime;
  static const series = <(String, String, Color)>[
    ('ph', 'pH', Color(0xFF168A8A)),
    ('tds', 'TDS', Color(0xFF4779D0)),
    ('turbidity', 'Kekeruhan', Color(0xFFE19A37)),
    ('temp', 'Suhu', Color(0xFF9A63C7)),
  ];

  @override
  Widget build(BuildContext context) => Panel(
    child: Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        PanelTitle(
          title: 'Tren ${series.firstWhere((s) => s.$1 == highlighted).$2}',
          subtitle: 'Nilai sensor · sentuh grafik untuk detail',
        ),
        const SizedBox(height: 10),
        LayoutBuilder(
          builder: (context, constraints) => GestureDetector(
            behavior: HitTestBehavior.opaque,
            onTapDown: (details) =>
                _selectAt(details.localPosition.dx, constraints.maxWidth),
            onHorizontalDragUpdate: (details) =>
                _selectAt(details.localPosition.dx, constraints.maxWidth),
            child: SizedBox(
              height: 160,
              width: double.infinity,
              child: CustomPaint(
                painter: _CombinedSensorPainter(
                  readings: widget.readings,
                  highlighted: highlighted,
                  selectedTime: selectedTime,
                  series: series,
                ),
              ),
            ),
          ),
        ),
        const SizedBox(height: 8),
        SingleChildScrollView(
          scrollDirection: Axis.horizontal,
          child: Row(
            children: [
              for (final item in series)
                Padding(
                  padding: const EdgeInsets.only(right: 7),
                  child: ChoiceChip(
                    avatar: CircleAvatar(backgroundColor: item.$3, radius: 5),
                    label: Text(item.$2),
                    selected: highlighted == item.$1,
                    selectedColor: item.$3.withValues(alpha: .15),
                    checkmarkColor: item.$3,
                    labelStyle: TextStyle(
                      color: highlighted == item.$1 ? item.$3 : ink,
                      fontSize: 10,
                    ),
                    onSelected: (_) => setState(() => highlighted = item.$1),
                  ),
                ),
            ],
          ),
        ),
        if (_selectedReading != null) ...[
          const SizedBox(height: 8),
          _SelectedReadout(
            reading: _selectedReading!,
            highlighted: highlighted,
            series: series,
          ),
        ],
      ],
    ),
  );

  Reading? get _selectedReading {
    if (selectedTime == null) return null;
    for (final reading in widget.readings) {
      if (reading.time == selectedTime) return reading;
    }
    return null;
  }

  void _selectAt(double x, double width) {
    final ordered = widget.readings.where((r) => r.time != null).toList()
      ..sort((a, b) => a.time!.compareTo(b.time!));
    if (ordered.isEmpty) return;
    const plotLeft = 48.0, plotRight = 5.0;
    final fraction = ((x - plotLeft) / (width - plotLeft - plotRight)).clamp(
      0.0,
      1.0,
    );
    final first = ordered.first.time!, last = ordered.last.time!;
    final target = first + ((last - first) * fraction).round();
    final nearest = ordered.reduce(
      (a, b) => (a.time! - target).abs() <= (b.time! - target).abs() ? a : b,
    );
    setState(() => selectedTime = nearest.time);
  }
}

class _SelectedReadout extends StatelessWidget {
  const _SelectedReadout({
    required this.reading,
    required this.highlighted,
    required this.series,
  });
  final Reading reading;
  final String highlighted;
  final List<(String, String, Color)> series;
  @override
  Widget build(BuildContext context) {
    final values = <String, (String, String)>{
      'ph': ('pH', '${fmt(reading.ph, 2)} pH'),
      'tds': ('TDS', '${fmt(reading.tds)} ppm'),
      'turbidity': ('Kekeruhan', '${fmt(reading.turbidity)} KAL'),
      'temp': ('Suhu', '${fmt(reading.temp)} °C'),
    };
    final shown = [highlighted];
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.all(10),
      decoration: BoxDecoration(
        color: const Color(0xFFF4F8F8),
        borderRadius: BorderRadius.circular(10),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Text(
            dateTime(reading.time),
            style: const TextStyle(
              color: ink,
              fontSize: 10,
              fontWeight: FontWeight.w700,
            ),
          ),
          const SizedBox(height: 7),
          Wrap(
            spacing: 12,
            runSpacing: 7,
            children: [
              for (final key in shown)
                Row(
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    Container(
                      width: 7,
                      height: 7,
                      decoration: BoxDecoration(
                        color: series.firstWhere((s) => s.$1 == key).$3,
                        shape: BoxShape.circle,
                      ),
                    ),
                    const SizedBox(width: 5),
                    Text(
                      '${values[key]!.$1}: ${values[key]!.$2}',
                      style: const TextStyle(
                        color: ink,
                        fontSize: 10,
                        fontWeight: FontWeight.w600,
                      ),
                    ),
                  ],
                ),
            ],
          ),
        ],
      ),
    );
  }
}

class _CombinedSensorPainter extends CustomPainter {
  const _CombinedSensorPainter({
    required this.readings,
    required this.highlighted,
    required this.selectedTime,
    required this.series,
  });
  final List<Reading> readings;
  final String highlighted;
  final int? selectedTime;
  final List<(String, String, Color)> series;

  double? value(Reading r, String key) => switch (key) {
    'ph' => r.ph,
    'tds' => r.tds,
    'turbidity' => r.turbidity,
    _ => r.temp,
  };

  @override
  void paint(Canvas canvas, Size size) {
    const left = 48.0, right = 5.0, top = 8.0, bottom = 8.0;
    final width = size.width - left - right;
    final height = size.height - top - bottom;
    final gridPaint = Paint()
      ..color = line
      ..strokeWidth = 1;
    for (var i = 0; i < 3; i++) {
      final y = top + height * i / 2;
      canvas.drawLine(
        Offset(left, y),
        Offset(size.width - right, y),
        gridPaint,
      );
    }
    final ordered = readings.where((r) => r.time != null).toList()
      ..sort((a, b) => a.time!.compareTo(b.time!));
    if (ordered.isEmpty) return;
    final firstTime = ordered.first.time!, lastTime = ordered.last.time!;
    if (selectedTime != null && lastTime > firstTime) {
      final selectedX =
          left + (selectedTime! - firstTime) / (lastTime - firstTime) * width;
      canvas.drawLine(
        Offset(selectedX, top),
        Offset(selectedX, size.height - bottom),
        Paint()
          ..color = muted.withValues(alpha: .45)
          ..strokeWidth = 1,
      );
    }
    for (final item in [series.firstWhere((s) => s.$1 == highlighted)]) {
      final points = <Offset>[];
      final values = ordered.map((r) => value(r, item.$1)).toList();
      final numeric = values.whereType<double>().toList();
      if (numeric.isEmpty) continue;
      final min = numeric.reduce((a, b) => a < b ? a : b);
      final max = numeric.reduce((a, b) => a > b ? a : b);
      final valueRange = max - min;
      if (highlighted == item.$1) {
        for (var i = 0; i < 3; i++) {
          final tickValue = max - valueRange * i / 2;
          final label = TextPainter(
            text: TextSpan(
              text: _axisValue(tickValue, item.$1),
              style: TextStyle(
                color: item.$3,
                fontSize: 8,
                fontWeight: FontWeight.w600,
              ),
            ),
            textDirection: TextDirection.ltr,
          )..layout(maxWidth: left - 4);
          final y = top + height * i / 2;
          label.paint(
            canvas,
            Offset(left - label.width - 4, y - label.height / 2),
          );
        }
      }
      for (var i = 0; i < ordered.length; i++) {
        final v = values[i];
        if (v == null) continue;
        final elapsed = lastTime == firstTime
            ? 0.5
            : (ordered[i].time! - firstTime) / (lastTime - firstTime);
        final normalized = valueRange == 0 ? 0.5 : (v - min) / valueRange;
        points.add(
          Offset(left + elapsed * width, top + (1 - normalized) * height),
        );
      }
      if (points.isEmpty) continue;
      const opacity = 1.0;
      final paint = Paint()
        ..color = item.$3.withValues(alpha: opacity)
        ..strokeWidth = highlighted == item.$1 ? 3 : 2
        ..style = PaintingStyle.stroke
        ..strokeCap = StrokeCap.round
        ..strokeJoin = StrokeJoin.round;
      if (points.length == 1) {
        canvas.drawCircle(
          points.single,
          3.5,
          Paint()..color = item.$3.withValues(alpha: opacity),
        );
      } else {
        final path = Path()..moveTo(points.first.dx, points.first.dy);
        for (final point in points.skip(1)) {
          path.lineTo(point.dx, point.dy);
        }
        canvas.drawPath(path, paint);
      }
      for (var i = 0; i < ordered.length; i++) {
        if (ordered[i].time != selectedTime || values[i] == null) continue;
        final elapsed = lastTime == firstTime
            ? 0.5
            : (ordered[i].time! - firstTime) / (lastTime - firstTime);
        final normalized = valueRange == 0
            ? 0.5
            : (values[i]! - min) / valueRange;
        final point = Offset(
          left + elapsed * width,
          top + (1 - normalized) * height,
        );
        canvas.drawCircle(
          point,
          highlighted == item.$1 ? 5 : 4,
          Paint()..color = Colors.white,
        );
        canvas.drawCircle(
          point,
          highlighted == item.$1 ? 3.5 : 2.8,
          Paint()..color = item.$3,
        );
      }
    }
  }

  @override
  bool shouldRepaint(covariant _CombinedSensorPainter oldDelegate) =>
      oldDelegate.readings != readings ||
      oldDelegate.highlighted != highlighted ||
      oldDelegate.selectedTime != selectedTime;

  String _axisValue(double value, String key) => switch (key) {
    'ph' => value.toStringAsFixed(2),
    'tds' => '${value.toStringAsFixed(0)} ppm',
    'turbidity' => '${value.toStringAsFixed(1)} KAL',
    _ => '${value.toStringAsFixed(1)}°C',
  };
}

class _HistoryError extends StatelessWidget {
  const _HistoryError({required this.message});
  final String message;
  @override
  Widget build(BuildContext context) => Center(
    child: Padding(
      padding: const EdgeInsets.all(24),
      child: Column(
        mainAxisSize: MainAxisSize.min,
        children: [
          const Icon(Icons.cloud_off_outlined, color: muted, size: 34),
          const SizedBox(height: 10),
          const Text(
            'Riwayat Firebase tidak dapat dibaca.',
            style: TextStyle(color: ink, fontWeight: FontWeight.w700),
          ),
          const SizedBox(height: 5),
          Text(
            message,
            textAlign: TextAlign.center,
            style: const TextStyle(color: muted, fontSize: 10),
          ),
        ],
      ),
    ),
  );
}

class TdsChartPainter extends CustomPainter {
  const TdsChartPainter(this.readings);
  final List<Reading> readings;
  @override
  void paint(Canvas canvas, Size size) {
    final values = readings.map((r) => r.tds).whereType<double>().toList();
    final grid = Paint()
      ..color = line
      ..strokeWidth = 1;
    for (var i = 0; i < 3; i++) {
      final y = 12 + i * (size.height - 24) / 2;
      canvas.drawLine(Offset(0, y), Offset(size.width, y), grid);
    }
    if (values.length < 2) {
      final label = TextPainter(
        text: const TextSpan(
          text: 'Belum cukup data',
          style: TextStyle(color: muted, fontSize: 10),
        ),
        textDirection: TextDirection.ltr,
      )..layout();
      label.paint(
        canvas,
        Offset((size.width - label.width) / 2, size.height / 2),
      );
      return;
    }
    final min = values.reduce((a, b) => a < b ? a : b),
        max = values.reduce((a, b) => a > b ? a : b);
    final range = (max - min).abs() < 1 ? 1.0 : max - min;
    final path = Path();
    for (var i = 0; i < values.length; i++) {
      final x = i * size.width / (values.length - 1);
      final y =
          size.height - 12 - (values[i] - min) / range * (size.height - 28);
      if (i == 0) {
        path.moveTo(x, y);
      } else {
        path.lineTo(x, y);
      }
    }
    final fill = Path.from(path)
      ..lineTo(size.width, size.height)
      ..lineTo(0, size.height)
      ..close();
    canvas.drawPath(
      fill,
      Paint()
        ..shader = const LinearGradient(
          colors: [Color(0x4459AFA8), Color(0x0059AFA8)],
          begin: Alignment.topCenter,
          end: Alignment.bottomCenter,
        ).createShader(Offset.zero & size),
    );
    canvas.drawPath(
      path,
      Paint()
        ..color = teal
        ..strokeWidth = 2.4
        ..style = PaintingStyle.stroke
        ..strokeCap = StrokeCap.round
        ..strokeJoin = StrokeJoin.round,
    );
  }

  @override
  bool shouldRepaint(covariant TdsChartPainter oldDelegate) =>
      oldDelegate.readings != readings;
}

class ControlPage extends StatelessWidget {
  const ControlPage({
    super.key,
    required this.firebaseReady,
    required this.root,
    required this.onCommand,
    required this.sending,
  });
  final bool firebaseReady, sending;
  final DatabaseReference? root;
  final Future<void> Function(String, bool) onCommand;
  @override
  Widget build(BuildContext context) {
    if (!firebaseReady || root == null) {
      return const _EmptyPage(
        text: 'Hubungkan aplikasi ke Firebase dan ESP32 untuk mengaktifkan kontrol.',
      );
    }
    return StreamBuilder<DatabaseEvent>(
      stream: root!.child('status/lastSeen').onValue,
      builder: (context, status) {
        final stamp = status.data?.snapshot.value;
        final online =
            stamp is num &&
            DateTime.now().millisecondsSinceEpoch - stamp.toInt() < 15000;
        return StreamBuilder<DatabaseEvent>(
          stream: root!.child('telemetry/latest').onValue,
          builder: (context, latest) {
            final data = latest.data?.snapshot.value == null
                ? Reading.demo
                : Reading.from(latest.data!.snapshot.value);
            return ListView(
              padding: const EdgeInsets.fromLTRB(16, 4, 16, 24),
              children: [
                const PageTitle(
                  title: 'Kontrol aliran air',
                  subtitle: 'Pilih satu tindakan untuk perangkat',
                ),
                const SizedBox(height: 12),
                Panel(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      PanelTitle(
                        title: 'Status katup',
                        subtitle: 'Perintah dikirim melalui Firebase',
                        trailing: ModeBadge(
                          label: online ? 'ESP32 ONLINE' : 'OFFLINE',
                          active: online,
                        ),
                      ),
                      const SizedBox(height: 14),
                      ValveChoices(
                        selected: data.mode,
                        enabled: online && !sending,
                        large: true,
                        onTap: (mode) => onCommand(mode, online),
                      ),
                      const SizedBox(height: 12),
                      HelperNote(
                        online
                            ? 'Perintah meminta konfirmasi sebelum dikirim.'
                            : 'Menunggu heartbeat ESP32. Perintah tidak dikirim saat offline.',
                      ),
                    ],
                  ),
                ),
                const SizedBox(height: 12),
                Panel(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      const PanelTitle(
                        title: 'Kondisi katup saat ini',
                        subtitle: 'Dilaporkan oleh ESP32',
                      ),
                      const SizedBox(height: 7),
                      ValveStateRow(
                        label: 'Katup penyimpanan',
                        open: data.storeOpen,
                      ),
                      ValveStateRow(
                        label: 'Katup pembuangan',
                        open: data.drainOpen,
                      ),
                    ],
                  ),
                ),
              ],
            );
          },
        );
      },
    );
  }
}

class ValveStateRow extends StatelessWidget {
  const ValveStateRow({super.key, required this.label, required this.open});
  final String label;
  final bool open;
  @override
  Widget build(BuildContext context) => Padding(
    padding: const EdgeInsets.symmetric(vertical: 10),
    child: Row(
      children: [
        Expanded(
          child: Text(label, style: const TextStyle(color: ink, fontSize: 10)),
        ),
        Icon(
          open ? Icons.lock_open : Icons.lock_outline,
          size: 15,
          color: open ? const Color(0xFF258056) : muted,
        ),
        const SizedBox(width: 6),
        Text(
          open ? 'Terbuka' : 'Tertutup',
          style: TextStyle(
            color: open ? const Color(0xFF258056) : muted,
            fontSize: 9,
            fontWeight: FontWeight.w700,
          ),
        ),
      ],
    ),
  );
}

class DecisionPill extends StatelessWidget {
  const DecisionPill({super.key, required this.mode});
  final String mode;
  @override
  Widget build(BuildContext context) {
    final color = mode == 'STORE'
        ? const Color(0xFF26724B)
        : mode == 'REJECT'
        ? const Color(0xFFA94D44)
        : const Color(0xFF9A6B21);
    final bg = mode == 'STORE'
        ? const Color(0xFFE7F4EB)
        : mode == 'REJECT'
        ? const Color(0xFFFFF0ED)
        : const Color(0xFFFFF5E7);
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 5),
      decoration: BoxDecoration(
        color: bg,
        borderRadius: BorderRadius.circular(18),
      ),
      child: Text(
        mode,
        style: TextStyle(
          color: color,
          fontSize: 8,
          fontWeight: FontWeight.w800,
        ),
      ),
    );
  }
}

class PageTitle extends StatelessWidget {
  const PageTitle({super.key, required this.title, required this.subtitle});
  final String title, subtitle;
  @override
  Widget build(BuildContext context) => Column(
    crossAxisAlignment: CrossAxisAlignment.start,
    children: [
      Text(
        title,
        style: const TextStyle(
          color: ink,
          fontSize: 14,
          fontWeight: FontWeight.w700,
        ),
      ),
      const SizedBox(height: 3),
      Text(subtitle, style: const TextStyle(color: muted, fontSize: 10)),
    ],
  );
}

class _EmptyPage extends StatelessWidget {
  const _EmptyPage({required this.text});
  final String text;
  @override
  Widget build(BuildContext context) => Center(
    child: Padding(
      padding: const EdgeInsets.all(28),
      child: Column(
        mainAxisSize: MainAxisSize.min,
        children: [
          const Icon(
            Icons.sensors_outlined,
            color: Color(0xFF9AADB2),
            size: 38,
          ),
          const SizedBox(height: 10),
          Text(
            text,
            textAlign: TextAlign.center,
            style: const TextStyle(color: muted, fontSize: 11, height: 1.5),
          ),
        ],
      ),
    ),
  );
}

class SettingsPage extends StatelessWidget {
  const SettingsPage({
    super.key,
    required this.firebaseReady,
    required this.root,
  });
  final bool firebaseReady;
  final DatabaseReference? root;
  @override
  Widget build(BuildContext context) => ListView(
    padding: const EdgeInsets.fromLTRB(16, 12, 16, 24),
    children: [
      const PageTitle(
        title: 'Pengaturan',
        subtitle: 'Informasi perangkat AquaSense',
      ),
      const SizedBox(height: 12),
      Panel(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            const PanelTitle(
              title: 'Perangkat',
              subtitle: 'Koneksi dan identitas sensor',
            ),
            const SizedBox(height: 8),
            _SettingRow(
              icon: Icons.memory_outlined,
              label: 'Nama perangkat',
              value: deviceId,
            ),
            _SettingRow(
              icon: Icons.cloud_outlined,
              label: 'Firebase',
              value: firebaseReady ? 'Terhubung' : 'Belum terhubung',
              good: firebaseReady,
            ),
            if (firebaseReady && root != null)
              StreamBuilder<DatabaseEvent>(
                stream: root!.child('status/lastSeen').onValue,
                builder: (context, s) {
                  final stamp = s.data?.snapshot.value;
                  final online =
                      stamp is num &&
                      DateTime.now().millisecondsSinceEpoch - stamp.toInt() <
                          15000;
                  return _SettingRow(
                    icon: Icons.sensors_outlined,
                    label: 'ESP32',
                    value: online ? 'Online' : 'Offline',
                    good: online,
                  );
                },
              ),
          ],
        ),
      ),
      const SizedBox(height: 12),
      Panel(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            const PanelTitle(
              title: 'Sensor',
              subtitle: 'Data kalibrasi pada perangkat',
            ),
            const SizedBox(height: 8),
            const _SettingRow(
              icon: Icons.science_outlined,
              label: 'pH air',
              value: 'Sensor pH',
            ),
            const _SettingRow(
              icon: Icons.grain,
              label: 'TDS',
              value: 'Satuan ppm',
            ),
            const _SettingRow(
              icon: Icons.blur_on,
              label: 'Kekeruhan',
              value: 'Relatif',
            ),
            const _SettingRow(
              icon: Icons.thermostat_outlined,
              label: 'Suhu',
              value: '°C',
            ),
            const SizedBox(height: 6),
            const HelperNote(
              'Pengaturan kalibrasi mengikuti kode dan sensor pada ESP32.',
            ),
          ],
        ),
      ),
      const SizedBox(height: 12),
      const Panel(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            PanelTitle(
              title: 'Tentang AquaSense',
              subtitle: 'Pemantauan kualitas air',
            ),
            SizedBox(height: 8),
            Text(
              'Login dan Logout hanya mengatur sesi tampilan di HP ini. Semua HP tetap memakai data dan kontrol Firebase yang sama.',
              style: TextStyle(color: muted, fontSize: 10, height: 1.5),
            ),
          ],
        ),
      ),
    ],
  );
}

class _SettingRow extends StatelessWidget {
  const _SettingRow({
    required this.icon,
    required this.label,
    required this.value,
    this.good,
  });
  final IconData icon;
  final String label, value;
  final bool? good;
  @override
  Widget build(BuildContext context) => Padding(
    padding: const EdgeInsets.symmetric(vertical: 8),
    child: Row(
      children: [
        Icon(icon, size: 16, color: teal),
        const SizedBox(width: 9),
        Expanded(
          child: Text(label, style: const TextStyle(color: ink, fontSize: 10)),
        ),
        Text(
          value,
          style: TextStyle(
            color: good == null
                ? muted
                : good!
                ? const Color(0xFF26724B)
                : const Color(0xFFAA5147),
            fontSize: 10,
            fontWeight: FontWeight.w700,
          ),
        ),
      ],
    ),
  );
}
