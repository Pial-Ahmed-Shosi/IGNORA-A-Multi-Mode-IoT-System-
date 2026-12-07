#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>

// =====================================================
// 📶 WI-FI NETWORK CONFIGURATION
// =====================================================
const char* ssid     = "moto g85";     // Wi-Fi Access Point Name
const char* password = "123Shosi";     // Wi-Fi Password
const unsigned long WIFI_TIMEOUT_MS = 30000; // Restart if Wi-Fi is not found in 30s

// =====================================================
// 📌 MASTER HARDWARE PIN MAP
// =====================================================
#define FLAME_PIN        18   // IR Flame Sensor Digital Output (DO)
#define RED_LED_PIN      21   // Fire Emergency Red LED
#define BUZZER_PIN       22   // Active Alarm Siren Buzzer
#define FAN_RELAY_PIN    23   // Signal Line to 5V Relay IN Terminal
#define BLUE_LED_PIN     13   // Smart Home Blue Mood Light
#define SERVO_DOOR_PIN   4    // Shared Door Servo Motor
#define SERVO_WINDOW_PIN 33   // Shared Window Servo Motor
#define SERVO_GAME_PIN   26   // Game Mode Servo Motor
#define TRIG_PIN         12   // Ultrasonic Sensor Trigger Pin
#define ECHO_PIN         14   // Ultrasonic Sensor Echo Pin

// -----------------------------------------------------
// 🔥 FLAME SENSOR & DEMO TIMING SETTINGS
// -----------------------------------------------------
#define FLAME_ACTIVE_LEVEL LOW

const unsigned long FIRE_ARM_DELAY_MS = 1000;  // 1-second warm-up after arming
const unsigned long FIRE_CONFIRM_MS   = 100;   // 100ms flame verification trigger

unsigned long fireArmedAt    = 0;
unsigned long flameSeenSince = 0;
unsigned long lastFlameDebug = 0;

// -----------------------------------------------------
// 🚪 SERVO ANGLES - Smart Home & Safety
// -----------------------------------------------------
const int DOOR_CLOSED   = 80;
const int DOOR_OPEN     = 180;
const int WINDOW_CLOSED = 80;
const int WINDOW_OPEN   = 180;

// -----------------------------------------------------
// 🎮 SERVO ANGLES - Game Mode (Front Semi-Circle)
// -----------------------------------------------------
const int GAME_ROCK     = 30;   // Rotates Rock to center (30°)
const int GAME_BASE     = 90;   // Center Neutral / Standby (90°)
const int GAME_PAPER    = 150;  // Rotates Paper to center (150°)
const int GAME_SCISSORS = 165;  // Rotates Scissors to center (165°)

const int GAME_MIN_US   = 500;  // Microsecond pulse for 0 degrees
const int GAME_MAX_US   = 2500; // Microsecond pulse for 180 degrees

// System Operational Modes
enum SystemMode { MODE_SMART_HOME = 0, MODE_FIRE = 1, MODE_GAME = 2, MODE_IDLE = 3 };
SystemMode currentMode = MODE_SMART_HOME;

// Current Physical Appliance States
bool lightState  = false;
bool fanState    = false;
bool doorState   = false;  // false = CLOSED (80°), true = OPEN (180°)
bool windowState = false;  // false = CLOSED (80°), true = OPEN (180°)

// Smart Home State Memory
bool homeLight  = false;
bool homeFan    = false;
bool homeDoor   = false;
bool homeWindow = false;

// Emergency Fire Alarm Flags & Timers
bool fireDetectedBySensor = false;
unsigned long lastBlinkTime = 0;
bool redLedToggle = false;

// Game State Parameters (Rock-Paper-Scissors)
enum GameState { GAME_IDLE, GAME_SHOW_GESTURE, GAME_RETURN_BASE };
GameState currentGameStage = GAME_IDLE;
unsigned long gameTimer = 0;
String lastGestureName = "GAME MODE OFF";
unsigned long lastHandDetectionTime = 0;
const unsigned long HAND_DEBOUNCE_MS = 3000;

// Timing Constants for Game Mode
const unsigned long GESTURE_HOLD_TIME = 1900; // Hold gesture for 1.9 seconds
const unsigned long BASE_RETURN_TIME  = 1600; // Hold at 90° base for 1.6 seconds

unsigned long lastWifiCheck = 0;

// Global Hardware Objects
WebServer server(80);
Servo doorServo;
Servo windowServo;
Servo gameServo;

// =====================================================
// 🛠️ HELPER CONTROL FUNCTIONS
// =====================================================
void setLight(bool enable) {
  lightState = enable;
  digitalWrite(BLUE_LED_PIN, enable ? HIGH : LOW);
  Serial.print("Light: "); Serial.println(enable ? "ON" : "OFF");
}

void setFan(bool enable) {
  fanState = enable;
  if (enable) {
    pinMode(FAN_RELAY_PIN, OUTPUT);
    digitalWrite(FAN_RELAY_PIN, LOW);   // Active-LOW relay energize
    Serial.println("Fan: ON");
  } else {
    digitalWrite(FAN_RELAY_PIN, HIGH);
    pinMode(FAN_RELAY_PIN, INPUT);      // High-impedance OFF state
    Serial.println("Fan: OFF");
  }
}

void applyDoorState(bool openDoor) {
  doorState = openDoor;
  doorServo.write(doorState ? DOOR_OPEN : DOOR_CLOSED);
}

void applyWindowState(bool openWindow) {
  windowState = openWindow;
  windowServo.write(windowState ? WINDOW_OPEN : WINDOW_CLOSED);
}

float getDistanceCM() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH, 30000);
  if (duration == 0) return 999.0;
  return (duration * 0.0343) / 2.0;
}

void turnOffAlarms() {
  digitalWrite(RED_LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);
  redLedToggle = false;
}

void saveHomeState() {
  homeLight  = lightState;
  homeFan    = fanState;
  homeDoor   = doorState;
  homeWindow = windowState;
}

void restoreHomeState() {
  setLight(homeLight);
  setFan(homeFan);
  applyDoorState(homeDoor);
  applyWindowState(homeWindow);
}

// =====================================================
// 🔄 SYSTEM MODE MANAGER
// =====================================================
void enterMode(SystemMode newMode) {
  if (newMode == currentMode) return;

  if (currentMode == MODE_SMART_HOME) saveHomeState();

  turnOffAlarms();
  fireDetectedBySensor = false;
  flameSeenSince = 0;
  currentGameStage = GAME_IDLE;
  gameServo.write(GAME_BASE);

  if (newMode == MODE_SMART_HOME) {
    Serial.println("MODE: SMART HOME (ON)");
    lastGestureName = "GAME MODE OFF";
    restoreHomeState();
  }
  else if (newMode == MODE_FIRE) {
    Serial.println("MODE: FIRE SAFETY (ON - armed, waiting for flame)");
    lastGestureName = "GAME MODE OFF";
    setLight(false);
    setFan(false);
    applyDoorState(false);
    applyWindowState(false);
    fireArmedAt = millis();
  }
  else if (newMode == MODE_GAME) {
    Serial.println("MODE: GAME (ON)");
    setLight(false);
    setFan(false);
    lastGestureName = "READY! PLACE HAND...";
    lastHandDetectionTime = 0;
  }
  else {  // MODE_IDLE: All modes OFF
    Serial.println("MODE: ALL OFF (idle)");
    lastGestureName = "GAME MODE OFF";
    setLight(false);
    setFan(false);
    applyDoorState(false);
    applyWindowState(false);
    saveHomeState();
  }

  currentMode = newMode;
}

// =====================================================
// 🌐 WEB SERVER INTERFACE (HTML & JAVASCRIPT)
// =====================================================
const char HTML_INTERFACE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>IGNORA Control Center</title>
  <style>
    body {
      font-family: Arial, sans-serif;
      background: #121212;
      color: #fff;
      text-align: center;
      margin: 0;
      padding: 15px;
    }
    h1 { color: #00E676; margin-bottom: 5px; }
    .subtitle { color: #888; font-size: 12px; }
    .card {
      background: #1E1E1E;
      border-radius: 12px;
      padding: 15px;
      margin: 15px auto;
      max-width: 400px;
      box-shadow: 0 4px 10px rgba(0,0,0,0.5);
    }
    .btn {
      background: #333;
      color: white;
      border: none;
      padding: 12px 20px;
      font-size: 16px;
      margin: 5px;
      border-radius: 8px;
      cursor: pointer;
      transition: 0.2s;
    }
    .btn:hover { background: #555; }
    .btn-active { background: #00E676; color: #121212; font-weight: bold; }
    .btn-danger { background: #FF1744; color: white; font-weight: bold; }
    .btn-danger:hover { background: #D32F2F; }
    .btn-blue { background: #29B6F6; color: white; }
    .btn-blue:hover { background: #0288D1; }
    .btn-off { background: #B71C1C; color: white; font-weight: bold; margin-top: 12px; }
    .btn-off:hover { background: #D32F2F; }
    .status { font-size: 14px; color: #AAA; margin-top: 10px; }
    .game-box { font-size: 24px; color: #FFD54F; font-weight: bold; margin-top: 10px; }
    .fire-armed { color: #FF9800; font-weight: bold; }
    .fire-alarm { color: #FF1744; font-weight: bold; animation: pulse 0.5s infinite; }
    @keyframes pulse { 0%, 100% { opacity: 1; } 50% { opacity: 0.5; } }
  </style>
</head>
<body>
  <h1>⚡ IGNORA CONTROLLER</h1>
  <p class="subtitle">Multi-Mode IoT Smart Home, Emergency Response &amp; Interactive Gaming</p>

  <!-- MODE SELECTION -->
  <div class="card">
    <h3>SELECT SYSTEM MODE</h3>
    <button class="btn" id="m0" onclick="setMode(0)">🏠 Smart Home</button>
    <button class="btn" id="m1" onclick="setMode(1)">🔥 Fire Safety</button>
    <button class="btn" id="m2" onclick="setMode(2)">🎮 Game Mode</button>
  </div>

  <!-- ALL MODES OFF -->
  <div class="card" id="idleControls" style="display:none;">
    <h3>ALL MODES ARE OFF</h3>
    <p>Select Smart Home, Fire Safety or Game Mode above to turn it ON.</p>
  </div>

  <!-- SMART HOME CONTROLS -->
  <div class="card" id="smartHomeControls">
    <h3>SMART HOME CONTROLS</h3>
    <button class="btn btn-blue" onclick="toggleDevice('light')">💡 Toggle Light</button>
    <button class="btn btn-blue" onclick="toggleDevice('fan')">🌀 Toggle Fan</button>
    <br><br>
    <button class="btn btn-blue" onclick="toggleDevice('door')">🚪 Toggle Door</button>
    <button class="btn btn-blue" onclick="toggleDevice('window')">🪟 Toggle Window</button>
    <br>
    <button class="btn btn-off" onclick="setMode(3)">⏁ TURN OFF SMART HOME</button>
  </div>

  <!-- FIRE MODE CONTROL & STATUS -->
  <div class="card" id="fireControls" style="display:none;">
    <h3 style="color:#FF1744;">🔥 FIRE SAFETY MODE</h3>
    <p>Flame sensor armed &amp; ready. Buzzer, red LED, door and window react only when fire is detected.</p>
    <div id="fireStatusBox" style="margin-top:15px;"></div>
    <button class="btn btn-off" onclick="setMode(3)">⏁ TURN OFF FIRE MODE</button>
  </div>

  <!-- GAME MODE STATUS -->
  <div class="card" id="gameStatus" style="display:none;">
    <h3 style="color:#FFD54F;">🎮 ROCK-PAPER-SCISSORS GAME</h3>
    <p>Place hand near Ultrasonic Sensor (within 15 cm) to play!</p>
    <div class="game-box" id="gestureVal">WAITING FOR HAND...</div>
    <button class="btn btn-off" onclick="setMode(3)">⏁ TURN OFF GAME MODE</button>
  </div>

  <!-- SYSTEM STATUS -->
  <div class="card status">
    <p><strong>Device States:</strong></p>
    <p id="systemState">Updating system state...</p>
  </div>

<script>
function updateUI() {
  fetch('/status').then(res => res.json()).then(data => {
    document.getElementById('m0').className = data.mode == 0 ? 'btn btn-active' : 'btn';
    document.getElementById('m1').className = data.mode == 1 ? 'btn btn-danger' : 'btn';
    document.getElementById('m2').className = data.mode == 2 ? 'btn btn-active' : 'btn';

    document.getElementById('smartHomeControls').style.display = data.mode == 0 ? 'block' : 'none';
    document.getElementById('fireControls').style.display = data.mode == 1 ? 'block' : 'none';
    document.getElementById('gameStatus').style.display = data.mode == 2 ? 'block' : 'none';
    document.getElementById('idleControls').style.display = data.mode == 3 ? 'block' : 'none';

    const fireBox = document.getElementById('fireStatusBox');
    if (data.mode == 1) {
      if (data.fireDetected) {
        fireBox.innerHTML = "<p class='fire-alarm'>🚨 EMERGENCY: FIRE DETECTED! DOOR/WINDOW OPENED!</p>";
      } else {
        fireBox.innerHTML = "<p class='fire-armed'>🛡️ FLAME SENSOR ARMED - NO FIRE DETECTED</p>";
      }
    }

    document.getElementById('gestureVal').innerText = data.gesture;

    document.getElementById('systemState').innerHTML =
      "💡 Light: " + (data.light ? "<span style='color:#FFD54F;'>ON</span>" : "OFF") +
      " | 🌀 Fan: " + (data.fan ? "<span style='color:#FFD54F;'>ON</span>" : "OFF") +
      "<br>🚪 Door: " + (data.door ? "<span style='color:#FF9800;'>OPEN</span>" : "CLOSED") +
      " | 🪟 Window: " + (data.window ? "<span style='color:#FF9800;'>OPEN</span>" : "CLOSED");
  });
}

function setMode(m) {
  fetch('/setMode?val=' + m).then(() => updateUI());
}

function toggleDevice(dev) {
  fetch('/toggle?device=' + dev).then(() => updateUI());
}

setInterval(updateUI, 500);
updateUI();
</script>
</body>
</html>
)rawliteral";

// =====================================================
// 🌐 WEB SERVER HTTP ROUTE HANDLERS
// =====================================================
void handleRoot() {
  server.send(200, "text/html; charset=utf-8", HTML_INTERFACE);
}

void handleSetMode() {
  if (server.hasArg("val")) {
    int val = server.arg("val").toInt();
    if (val >= MODE_SMART_HOME && val <= MODE_IDLE) {
      enterMode((SystemMode)val);
    }
  }
  server.send(200, "text/plain", "OK");
}

void handleToggle() {
  if (server.hasArg("device")) {
    String dev = server.arg("device");

    if (currentMode != MODE_SMART_HOME) enterMode(MODE_SMART_HOME);

    if (dev == "light") {
      setLight(!lightState);
    }
    else if (dev == "fan") {
      setFan(!fanState);
    }
    else if (dev == "door") {
      applyDoorState(!doorState);
      Serial.print("Door: "); Serial.println(doorState ? "OPEN" : "CLOSED");
    }
    else if (dev == "window") {
      applyWindowState(!windowState);
      Serial.print("Window: "); Serial.println(windowState ? "OPEN" : "CLOSED");
    }
  }
  server.send(200, "text/plain", "OK");
}

void handleToggleFireMode() {
  if (currentMode == MODE_FIRE) enterMode(MODE_IDLE);
  else enterMode(MODE_FIRE);
  server.send(200, "text/plain", "OK");
}

void handleStatus() {
  String json = "{";
  json += "\"mode\":" + String((int)currentMode) + ",";
  json += "\"light\":" + String(lightState ? 1 : 0) + ",";
  json += "\"fan\":" + String(fanState ? 1 : 0) + ",";
  json += "\"door\":" + String(doorState ? 1 : 0) + ",";
  json += "\"window\":" + String(windowState ? 1 : 0) + ",";
  json += "\"fireDetected\":" + String(fireDetectedBySensor ? 1 : 0) + ",";
  json += "\"gesture\":\"" + lastGestureName + "\"";
  json += "}";
  server.send(200, "application/json", json);
}

// =====================================================
// ⚙️ INITIALIZATION (SETUP)
// =====================================================
void setup() {
  Serial.begin(115200);
  delay(1000);
  randomSeed(analogRead(34) + micros());

  pinMode(FLAME_PIN, INPUT);
  pinMode(RED_LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(BLUE_LED_PIN, OUTPUT);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  turnOffAlarms();
  digitalWrite(BLUE_LED_PIN, LOW);
  setFan(false);

  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);

  doorServo.setPeriodHertz(50);
  windowServo.setPeriodHertz(50);
  gameServo.setPeriodHertz(50);

  doorServo.attach(SERVO_DOOR_PIN, 500, 2400);
  windowServo.attach(SERVO_WINDOW_PIN, 500, 2400);
  gameServo.attach(SERVO_GAME_PIN, GAME_MIN_US, GAME_MAX_US);
  Serial.setTimeout(20);

  applyDoorState(false);
  applyWindowState(false);
  gameServo.write(GAME_BASE);

  Serial.print("Connecting to Wi-Fi: ");
  Serial.println(ssid);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, password);
  unsigned long wifiStart = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    if (millis() - wifiStart > WIFI_TIMEOUT_MS) {
      Serial.println("\nWi-Fi not found. Check hotspot, restarting...");
      ESP.restart();
    }
  }

  Serial.println("\n✓ Wi-Fi Connected!");
  Serial.print("🌐 IGNORA Dashboard URL: http://");
  Serial.println(WiFi.localIP());

  server.on("/", handleRoot);
  server.on("/setMode", handleSetMode);
  server.on("/toggle", handleToggle);
  server.on("/toggleFireMode", handleToggleFireMode);
  server.on("/status", handleStatus);
  server.begin();
}

// =====================================================
// 🔄 MAIN LOOP & EXECUTION ENGINES
// =====================================================
void loop() {
  server.handleClient();

  unsigned long now = millis();

  // Serial Calibration Tool for Game Servo Tuning
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.length() > 0) {
      int a = cmd.toInt();
      if (a >= 0 && a <= 180) {
        gameServo.write(a);
        Serial.print("TEST: Game Servo -> "); Serial.print(a); Serial.println(" deg");
      }
    }
  }

  // Automatic Wi-Fi Reconnection Engine
  if (now - lastWifiCheck >= 10000) {
    lastWifiCheck = now;
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("Wi-Fi connection lost, reconnecting...");
      WiFi.reconnect();
    }
  }

  // -------------------------------------------------------------
  // 1. FIRE SAFETY MODE ENGINE (Armed Silent Standby)
  // -------------------------------------------------------------
  if (currentMode == MODE_FIRE) {
    int raw = digitalRead(FLAME_PIN);
    bool flameNow = (raw == FLAME_ACTIVE_LEVEL);

    if (now - fireArmedAt < FIRE_ARM_DELAY_MS) {
      flameNow = false;
    }

    if (now - lastFlameDebug >= 500) {
      lastFlameDebug = now;
      Serial.print("Flame Pin Raw = ");
      Serial.print(raw);
      Serial.print(" | Fire Triggered = ");
      Serial.println(fireDetectedBySensor ? "YES" : "NO");
    }

    if (flameNow) {
      if (flameSeenSince == 0) flameSeenSince = now;

      if (!fireDetectedBySensor && (now - flameSeenSince >= FIRE_CONFIRM_MS)) {
        fireDetectedBySensor = true;
        Serial.println("🔥 EMERGENCY: Flame Sensor Sensed Fire!");
        applyDoorState(true);   // Force Door Open to 180°
        applyWindowState(true); // Force Window Open to 180°
      }
    } else {
      flameSeenSince = 0;

      if (fireDetectedBySensor) {
        fireDetectedBySensor = false;
        turnOffAlarms();
        applyDoorState(false);   // Close Door to 80°
        applyWindowState(false); // Close Window to 80°
        Serial.println("✓ Flame Extinguished: Returning to Silent Armed Standby.");
      } else {
        turnOffAlarms();
      }
    }

    if (fireDetectedBySensor && (now - lastBlinkTime >= 200)) {
      lastBlinkTime = now;
      redLedToggle = !redLedToggle;
      digitalWrite(RED_LED_PIN, redLedToggle ? HIGH : LOW);
      digitalWrite(BUZZER_PIN, redLedToggle ? HIGH : LOW);
    }
  }

  // -------------------------------------------------------------
  // 2. GAME MODE ENGINE (Rock-Paper-Scissors)
  // -------------------------------------------------------------
  if (currentMode == MODE_GAME) {
    if (currentGameStage == GAME_IDLE) {
      float distance = getDistanceCM();

      if (distance > 0.0 && distance <= 15.0) {
        if (now - lastHandDetectionTime >= HAND_DEBOUNCE_MS) {
          lastHandDetectionTime = now;
          Serial.print("🎮 Obstacle Detected! Distance: ");
          Serial.print(distance);
          Serial.println(" cm");

          int choice = random(1, 4); // 1 = Rock, 2 = Paper, 3 = Scissors
          if (choice == 1) {
            gameServo.write(GAME_ROCK);
            lastGestureName = String("ROCK (") + GAME_ROCK + " deg)";
          } else if (choice == 2) {
            gameServo.write(GAME_PAPER);
            lastGestureName = String("PAPER (") + GAME_PAPER + " deg)";
          } else {
            gameServo.write(GAME_SCISSORS);
            lastGestureName = String("SCISSORS (") + GAME_SCISSORS + " deg)";
          }
          Serial.print("--> Gesture Thrown: "); Serial.println(lastGestureName);

          gameTimer = now;
          currentGameStage = GAME_SHOW_GESTURE;
        }
      }
    }
    else if (currentGameStage == GAME_SHOW_GESTURE) {
      if (now - gameTimer >= GESTURE_HOLD_TIME) {
        gameServo.write(GAME_BASE);
        lastGestureName = String("RETURNING TO BASE (") + GAME_BASE + " deg)...";
        Serial.println("--> Returning to 90° Base");
        gameTimer = now;
        currentGameStage = GAME_RETURN_BASE;
      }
    }
    else if (currentGameStage == GAME_RETURN_BASE) {
      if (now - gameTimer >= BASE_RETURN_TIME) {
        lastGestureName = "READY! PLACE HAND...";
        Serial.println("--> Ready for next gesture!");
        currentGameStage = GAME_IDLE;
      }
    }
  }

  delay(10);
}