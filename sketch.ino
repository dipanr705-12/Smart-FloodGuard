/*
 * ============================================================
 *  Smart FloodGuard – ESP32-Based IoT Flood Early Warning System
 *  Wokwi Simulation Version
 * ============================================================
 *
 *  Hardware (simulated on Wokwi):
 *    - ESP32 DevKit v1
 *    - HC-SR04 Ultrasonic sensor (simulates JSN-SR04T)
 *    - SSD1306 0.96" OLED (I2C, addr 0x3C)
 *    - Green LED  → GPIO 25
 *    - Yellow LED → GPIO 26
 *    - Red LED    → GPIO 27
 *    - Active Buzzer → GPIO 14
 *    - DHT22 Temperature/Humidity sensor → GPIO 15
 *
 *  Ultrasonic sensor wiring:
 *    TRIG → GPIO 5
 *    ECHO → GPIO 18
 *
 *  OLED (I2C):
 *    SDA → GPIO 21
 *    SCL → GPIO 22
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHTesp.h>

// ─── Pin Definitions ────────────────────────────────────────
#define TRIG_PIN   5
#define ECHO_PIN   18
#define LED_GREEN  25
#define LED_YELLOW 26
#define LED_RED    27
#define BUZZER_PIN 14
#define DHT_PIN    15

// ─── OLED Configuration ────────────────────────────────────
#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT  64
#define OLED_RESET     -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ─── DHT Sensor ────────────────────────────────────────────
DHTesp dht;

// ─── Water Level Configuration ─────────────────────────────
// H = distance (cm) from sensor face to the bottom of the tank
// (the "empty" reading). Adjust for your physical setup.
// NOTE: Wokwi HC-SR04 slider range is ~2–400 cm, default ~50 cm.
//       Set SENSOR_HEIGHT to match so the slider produces real changes.
const float SENSOR_HEIGHT_CM = 50.0;   // Distance sensor → tank bottom
const float MAX_WATER_DEPTH  = 45.0;   // Usable water depth for 100%

// ─── Alert Thresholds (percentage) ─────────────────────────
const float THRESHOLD_WARNING = 40.0;  // ≥40% → WARNING
const float THRESHOLD_DANGER  = 70.0;  // ≥70% → DANGER

// ─── Rapid Rise Detection ──────────────────────────────────
const float  RAPID_RISE_LIMIT_CM   = 3.0;   // cm rise within interval
const unsigned long RAPID_RISE_INTERVAL_MS = 10000; // 10 seconds

// ─── Measurement Filtering ─────────────────────────────────
#define NUM_SAMPLES 5
float samples[NUM_SAMPLES];
int   sampleIndex = 0;
bool  samplesReady = false;

// ─── State Tracking ────────────────────────────────────────
enum FloodState { SAFE, WARNING, DANGER };
FloodState currentState    = SAFE;
bool       rapidRiseActive = false;
bool       sensorFault     = false;

// ─── History for Rapid Rise ────────────────────────────────
float         previousLevel     = 0.0;
unsigned long previousLevelTime = 0;

// ─── Timing ────────────────────────────────────────────────
unsigned long lastMeasurement = 0;
const unsigned long MEASURE_INTERVAL = 1000; // 1 second

unsigned long lastDHTRead = 0;
const unsigned long DHT_INTERVAL = 2000; // 2 seconds
float lastTemp     = 0.0;
float lastHumidity = 0.0;

// ─── Buzzer Pattern ────────────────────────────────────────
unsigned long lastBuzzerToggle = 0;
bool buzzerOn = false;
const unsigned long BUZZER_ON_MS  = 200;
const unsigned long BUZZER_OFF_MS = 300;

// ─── Forward Declarations ──────────────────────────────────
float   measureDistance();
float   getFilteredDistance();
float   calcWaterLevel(float dist);
float   calcPercentage(float level);
FloodState classifyState(float pct);
void    checkRapidRise(float level);
void    setAlertOutputs(FloodState state, bool rapidRise, bool fault);
void    updateDisplay(float level, float pct, FloodState state,
                      bool rapidRise, bool fault, float temp, float hum);
void    printSerial(float dist, float level, float pct, FloodState state,
                    bool rapidRise, bool fault, float temp, float hum);
const char* stateToString(FloodState s);

// ─────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  Serial.println();
  Serial.println("╔══════════════════════════════════════╗");
  Serial.println("║   Smart FloodGuard – Starting...     ║");
  Serial.println("╚══════════════════════════════════════╝");

  // Pin modes
  pinMode(TRIG_PIN,   OUTPUT);
  pinMode(ECHO_PIN,   INPUT);
  pinMode(LED_GREEN,  OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_RED,    OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  // Start with all LEDs off, buzzer off
  digitalWrite(LED_GREEN,  LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_RED,    LOW);
  digitalWrite(BUZZER_PIN, LOW);

  // Initialize OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("[ERROR] OLED allocation failed!");
  }
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("Smart FloodGuard");
  display.println("Initializing...");
  display.display();

  // Initialize DHT22
  dht.setup(DHT_PIN, DHTesp::DHT22);

  // Initialize sample buffer
  for (int i = 0; i < NUM_SAMPLES; i++) {
    samples[i] = SENSOR_HEIGHT_CM; // assume empty
  }

  delay(2000);
  Serial.println("[OK] System ready.\n");
}

// ─────────────────────────────────────────────────────────────
void loop() {
  unsigned long now = millis();

  // ── Read DHT every DHT_INTERVAL ──
  if (now - lastDHTRead >= DHT_INTERVAL) {
    lastDHTRead = now;
    TempAndHumidity data = dht.getTempAndHumidity();
    if (!isnan(data.temperature) && !isnan(data.humidity)) {
      lastTemp     = data.temperature;
      lastHumidity = data.humidity;
    }
  }

  // ── Measure water level every MEASURE_INTERVAL ──
  if (now - lastMeasurement >= MEASURE_INTERVAL) {
    lastMeasurement = now;

    float rawDist = measureDistance();

    // Sensor fault detection: out-of-range or zero
    if (rawDist <= 0 || rawDist > 400) {
      sensorFault = true;
    } else {
      sensorFault = false;
      // Store sample
      samples[sampleIndex] = rawDist;
      sampleIndex = (sampleIndex + 1) % NUM_SAMPLES;
      if (!samplesReady && sampleIndex == 0) samplesReady = true;
    }

    float filteredDist = getFilteredDistance();
    float waterLevel   = calcWaterLevel(filteredDist);
    float percentage   = calcPercentage(waterLevel);

    // Classify state
    if (!sensorFault) {
      currentState = classifyState(percentage);
      checkRapidRise(waterLevel);
    }
    // If sensor fault, keep last state but flag it

    // Update outputs
    setAlertOutputs(currentState, rapidRiseActive, sensorFault);
    updateDisplay(waterLevel, percentage, currentState,
                  rapidRiseActive, sensorFault, lastTemp, lastHumidity);
    printSerial(filteredDist, waterLevel, percentage, currentState,
                rapidRiseActive, sensorFault, lastTemp, lastHumidity);
  }

  // ── Buzzer pattern (non-blocking) ──
  if (currentState == DANGER || rapidRiseActive) {
    if (buzzerOn && (now - lastBuzzerToggle >= BUZZER_ON_MS)) {
      digitalWrite(BUZZER_PIN, LOW);
      buzzerOn = false;
      lastBuzzerToggle = now;
    } else if (!buzzerOn && (now - lastBuzzerToggle >= BUZZER_OFF_MS)) {
      digitalWrite(BUZZER_PIN, HIGH);
      buzzerOn = true;
      lastBuzzerToggle = now;
    }
  } else {
    if (buzzerOn) {
      digitalWrite(BUZZER_PIN, LOW);
      buzzerOn = false;
    }
  }
}

// ─── Ultrasonic Distance Measurement ───────────────────────
float measureDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH, 30000); // 30ms timeout
  if (duration == 0) return -1; // timeout → fault

  float distance = (duration * 0.0343) / 2.0;
  return distance;
}

// ─── Median Filter ─────────────────────────────────────────
float getFilteredDistance() {
  float sorted[NUM_SAMPLES];
  int count = samplesReady ? NUM_SAMPLES : sampleIndex;
  if (count == 0) return SENSOR_HEIGHT_CM;

  for (int i = 0; i < count; i++) sorted[i] = samples[i];

  // Simple insertion sort
  for (int i = 1; i < count; i++) {
    float key = sorted[i];
    int j = i - 1;
    while (j >= 0 && sorted[j] > key) {
      sorted[j + 1] = sorted[j];
      j--;
    }
    sorted[j + 1] = key;
  }
  return sorted[count / 2]; // median
}

// ─── Water Level Calculations ──────────────────────────────
float calcWaterLevel(float dist) {
  float level = SENSOR_HEIGHT_CM - dist;
  if (level < 0) level = 0;
  return level;
}

float calcPercentage(float level) {
  float pct = (level / MAX_WATER_DEPTH) * 100.0;
  if (pct < 0)   pct = 0;
  if (pct > 100)  pct = 100;
  return pct;
}

// ─── State Classification ──────────────────────────────────
FloodState classifyState(float pct) {
  if (pct >= THRESHOLD_DANGER)  return DANGER;
  if (pct >= THRESHOLD_WARNING) return WARNING;
  return SAFE;
}

// ─── Rapid Rise Detection ──────────────────────────────────
void checkRapidRise(float level) {
  unsigned long now = millis();

  if (previousLevelTime == 0) {
    previousLevel     = level;
    previousLevelTime = now;
    return;
  }

  if (now - previousLevelTime >= RAPID_RISE_INTERVAL_MS) {
    float rise = level - previousLevel;
    if (rise >= RAPID_RISE_LIMIT_CM) {
      rapidRiseActive = true;
      Serial.println("⚠ RAPID RISE DETECTED!");
    } else {
      rapidRiseActive = false;
    }
    previousLevel     = level;
    previousLevelTime = now;
  }
}

// ─── LED + Buzzer Control ──────────────────────────────────
void setAlertOutputs(FloodState state, bool rapidRise, bool fault) {
  // Turn all LEDs off first
  digitalWrite(LED_GREEN,  LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_RED,    LOW);

  if (fault) {
    // Blink all LEDs if sensor fault (handled via display message)
    // For simplicity, turn on red to indicate error
    digitalWrite(LED_RED, HIGH);
    return;
  }

  switch (state) {
    case SAFE:
      digitalWrite(LED_GREEN, HIGH);
      break;
    case WARNING:
      digitalWrite(LED_YELLOW, HIGH);
      break;
    case DANGER:
      digitalWrite(LED_RED, HIGH);
      break;
  }

  // If rapid rise, also light yellow alongside current state
  if (rapidRise && state != DANGER) {
    digitalWrite(LED_YELLOW, HIGH);
  }
}

// ─── OLED Display Update ───────────────────────────────────
void updateDisplay(float level, float pct, FloodState state,
                   bool rapidRise, bool fault,
                   float temp, float hum) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  // ── Title Bar ──
  display.setCursor(0, 0);
  display.println("=== FLOODGUARD ===");

  if (fault) {
    display.setTextSize(2);
    display.setCursor(0, 18);
    display.println("SENSOR");
    display.println("FAULT!");
    display.setTextSize(1);
    display.setCursor(0, 54);
    display.println("Check wiring");
    display.display();
    return;
  }

  // ── Water Level ──
  display.setCursor(0, 12);
  display.print("Level: ");
  display.print(level, 1);
  display.print("cm  ");
  display.print(pct, 0);
  display.println("%");

  // ── State ──
  display.setCursor(0, 24);
  display.print("State: ");
  display.setTextSize(2);
  display.println(stateToString(state));
  display.setTextSize(1);

  // ── Rapid Rise ──
  if (rapidRise) {
    display.setCursor(0, 42);
    display.println("!! RAPID RISE !!");
  }

  // ── Temperature & Humidity ──
  display.setCursor(0, 52);
  display.print("T:");
  display.print(temp, 1);
  display.print("C  H:");
  display.print(hum, 0);
  display.println("%");

  // ── Progress Bar ──
  int barWidth = (int)(pct * 1.24); // 124 px max bar
  display.drawRect(2, 62, 124, 2, SSD1306_WHITE);
  display.fillRect(2, 62, barWidth, 2, SSD1306_WHITE);

  display.display();
}

// ─── Serial Output ─────────────────────────────────────────
void printSerial(float dist, float level, float pct, FloodState state,
                 bool rapidRise, bool fault,
                 float temp, float hum) {
  Serial.println("────────────────────────────────");
  Serial.print("Distance:    ");
  Serial.print(dist, 1);
  Serial.println(" cm");
  Serial.print("Water Level: ");
  Serial.print(level, 1);
  Serial.println(" cm");
  Serial.print("Percentage:  ");
  Serial.print(pct, 1);
  Serial.println(" %");
  Serial.print("State:       ");
  Serial.println(stateToString(state));
  Serial.print("Temp:        ");
  Serial.print(temp, 1);
  Serial.print(" °C  Humidity: ");
  Serial.print(hum, 0);
  Serial.println(" %");
  if (rapidRise) Serial.println("⚠ RAPID RISE WARNING");
  if (fault)     Serial.println("⚠ SENSOR FAULT");
  Serial.println();
}

// ─── Helper ────────────────────────────────────────────────
const char* stateToString(FloodState s) {
  switch (s) {
    case SAFE:    return "SAFE";
    case WARNING: return "WARN";
    case DANGER:  return "DANGER";
    default:      return "???";
  }
}
