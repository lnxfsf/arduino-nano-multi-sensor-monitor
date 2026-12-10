#include <TM1637Display.h>
#include <DHT.h>

// --- Raspored pinova ---
const uint8_t TRIG_PIN   = 2;
const uint8_t ECHO_PIN   = 3;
const uint8_t CLK_PIN    = 4;
const uint8_t DIO_PIN    = 5;
const uint8_t LED_GREEN  = 6;  // Zelena LED: status / normalan rad
const uint8_t DHT_PIN    = 7;
const uint8_t BUZZER_PIN = 8;
const uint8_t VIB_PIN    = 9;  // Senzor vibracija na D9
const uint8_t LED_WHITE  = 11; // Bijela LED: vibracije / upozorenje / scan
const uint8_t BTN_PIN    = A2; // Jedno dugme na GND (INPUT_PULLUP)

#define DHTTYPE DHT11
TM1637Display display(CLK_PIN, DIO_PIN);
DHT dht(DHT_PIN, DHTTYPE);

// --- Stanja i pragovi ---
// 0: Klima (Temp C), 1: Blizina (mm), 2: Vibracije, 3: Auto-scan, 4: Stoperica (s), 5: Sat (MM:SS)
enum SystemMode : uint8_t {
  MODE_CLIMATE   = 0,
  MODE_DISTANCE  = 1,
  MODE_VIB       = 2,
  MODE_AUTOSCAN  = 3,
  MODE_STOPWATCH = 4,
  MODE_CLOCK     = 5
};

SystemMode currentMode = MODE_CLIMATE;

const float TEMP_ALARM_C        = 28.0f;
const float DIST_ALARM_CM       = 15.0f;
const unsigned long VIB_LED_MS  = 200;
const unsigned long LONG_PRESS_MS = 800;
const unsigned long DEBOUNCE_MS = 35;

// --- Dugme (debounce + kratak/dugi pritisak) ---
bool lastReading = HIGH;
bool stableState = HIGH;
unsigned long lastDebounceMs = 0;
unsigned long pressStartMs = 0;
bool longPressHandled = false;

// --- Tajmeri (millis) ---
unsigned long lastSensorMs  = 0;
unsigned long lastDisplayMs = 0;
unsigned long lastBeepMs    = 0;
unsigned long lastBlinkMs   = 0;
unsigned long lastSecMs     = 0;
bool beepToggle             = false;
bool blinkToggle            = false;
bool alarmActive            = false;
bool alarmMuted             = false;

// --- Stoperica i demonstracioni sat ---
unsigned long stopwatchSec  = 0;
// Pocetno vreme demonstracionog sata (npr. 12 min i 00 sek)
unsigned long clockTotalSec = 12UL * 60UL + 0UL;

// --- Podaci senzora i filter ---
float lastTempC = NAN;
float lastHum   = NAN;

const uint8_t FILTER_N = 5;
float distBuf[FILTER_N] = {0};
uint8_t distIdx = 0;
uint8_t distCount = 0;
float filteredDistCm = -1.0f;

unsigned int vibCount = 0;
unsigned long lastVibMs = 0;
bool prevVibState = false;
uint8_t scanStep = 0;

float readDistanceCm() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long dur = pulseIn(ECHO_PIN, HIGH, 25000);
  if (dur == 0) return -1.0f;
  return (dur * 0.0343f) / 2.0f;
}

void pushDistanceSample(float cm) {
  if (cm <= 0.0f) return;
  distBuf[distIdx] = cm;
  distIdx = (distIdx + 1) % FILTER_N;
  if (distCount < FILTER_N) distCount++;

  float sum = 0.0f;
  for (uint8_t i = 0; i < distCount; i++) sum += distBuf[i];
  filteredDistCm = sum / distCount;
}

void applyLeds(unsigned long now) {
  bool vibPulseOn = (lastVibMs > 0) && ((now - lastVibMs) < VIB_LED_MS);

  if (alarmActive) {
    if ((now - lastBlinkMs) >= 250) {
      lastBlinkMs = now;
      blinkToggle = !blinkToggle;
    }
    digitalWrite(LED_WHITE, blinkToggle ? HIGH : LOW);
    digitalWrite(LED_GREEN, LOW);
    return;
  }

  if (currentMode == MODE_CLIMATE || currentMode == MODE_DISTANCE || currentMode == MODE_CLOCK) {
    digitalWrite(LED_GREEN, HIGH);
    digitalWrite(LED_WHITE, LOW);
  } else if (currentMode == MODE_VIB || currentMode == MODE_STOPWATCH) {
    digitalWrite(LED_GREEN, LOW);
    digitalWrite(LED_WHITE, vibPulseOn ? HIGH : LOW);
  } else { // MODE_AUTOSCAN
    digitalWrite(LED_GREEN, HIGH);
    digitalWrite(LED_WHITE, vibPulseOn ? HIGH : LOW);
  }
}

void nextMode() {
  currentMode = (SystemMode)((currentMode + 1) % 6);
  
  tone(BUZZER_PIN, 660 + (currentMode * 90), 70);
  Serial.print("[MODE] Rezim -> ");
  Serial.println((int)currentMode);
}

void onLongPress() {
  alarmMuted = true;
  noTone(BUZZER_PIN);

  if (currentMode == MODE_VIB) {
    vibCount = 0;
    Serial.println("[VIB] Brojac vibracija resetovan na 0.");
  } else if (currentMode == MODE_STOPWATCH) {
    stopwatchSec = 0;
    Serial.println("[STOPWATCH] Stoperica resetovana na 0 s.");
  } else {
    Serial.println("[ALARM] Alarm utisan.");
  }
  tone(BUZZER_PIN, 440, 120);
}

void handleButton(unsigned long now) {
  bool reading = digitalRead(BTN_PIN);
  if (reading != lastReading) {
    lastDebounceMs = now;
    lastReading = reading;
  }

  if ((now - lastDebounceMs) >= DEBOUNCE_MS) {
    if (reading != stableState) {
      stableState = reading;
      if (stableState == LOW) {
        pressStartMs = now;
        longPressHandled = false;
      } else {
        if (!longPressHandled) {
          nextMode();
        }
      }
    }
  }

  if (stableState == LOW && !longPressHandled && (now - pressStartMs >= LONG_PRESS_MS)) {
    longPressHandled = true;
    onLongPress();
  }
}

void handleVibration(unsigned long now) {
  bool vibNow = (digitalRead(VIB_PIN) == HIGH);

  if (vibNow && !prevVibState) {
    vibCount++;
    lastVibMs = now;
    alarmMuted = false;

    if (currentMode == MODE_VIB) {
      tone(BUZZER_PIN, 980, 50);
    }
    Serial.print("[VIB] Detektovana vibracija #");
    Serial.println(vibCount);
  }
  prevVibState = vibNow;
}

void evaluateAlarmAndBuzzer(unsigned long now) {
  bool tempTrig = (!isnan(lastTempC) && lastTempC >= TEMP_ALARM_C);
  bool distTrig = (filteredDistCm > 0.0f && filteredDistCm <= DIST_ALARM_CM);
  bool vibTrig  = (currentMode == MODE_VIB) && (lastVibMs > 0) && ((now - lastVibMs) < 1500);

  bool newAlarm = tempTrig || distTrig || vibTrig;
  if (!newAlarm) {
    alarmMuted = false;
  }
  alarmActive = newAlarm && !alarmMuted;

  if (!alarmActive) {
    beepToggle = false;
    return;
  }

  if ((now - lastBeepMs) >= 350) {
    lastBeepMs = now;
    beepToggle = !beepToggle;
    if (beepToggle) {
      tone(BUZZER_PIN, 1200, 110);
    }
  }
}

void updateDisplay() {
  uint8_t view = (currentMode == MODE_AUTOSCAN) ? (scanStep % 3) : (uint8_t)currentMode;
  if (currentMode == MODE_AUTOSCAN) {
    scanStep = (scanStep + 1) % 3;
  }

  if (view == MODE_CLIMATE) {
    if (!isnan(lastTempC)) {
      display.showNumberDec((int)(lastTempC + 0.5f), false);
    } else {
      display.clear();
    }
  } else if (view == MODE_DISTANCE) {
    // Prikaz blizine u milimetrima (npr. 6.7 cm -> 67 mm)
    if (filteredDistCm > 0.0f) {
      long distMm = lroundf(filteredDistCm * 10.0f);
      if (distMm < 0) distMm = 0;
      if (distMm > 9999) distMm = 9999;
      display.showNumberDec((int)distMm, false);
    } else {
      display.clear();
    }
  } else if (view == MODE_VIB) {
    display.showNumberDec((int)(vibCount % 10000), false);
  } else if (view == MODE_STOPWATCH) {
    // Stoperica u sekundama (0..9999)
    display.showNumberDec((int)(stopwatchSec % 10000UL), false);
  } else if (view == MODE_CLOCK) {
    // Demonstracioni sat MM:SS sa dvotackom u sredini
    unsigned long mins = (clockTotalSec / 60UL) % 100UL;
    unsigned long secs = clockTotalSec % 60UL;
    int mmss = (int)(mins * 100UL + secs);
    display.showNumberDecEx(mmss, 0x40, true);
  }
}

void setup() {
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(DHT_PIN, INPUT);
  pinMode(VIB_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_WHITE, OUTPUT);
  pinMode(BTN_PIN, INPUT_PULLUP);

  Serial.begin(115200);
  dht.begin();

  display.setBrightness(0x0a);
  display.showNumberDec(8888, false);
  tone(BUZZER_PIN, 1000, 120);
  delay(250);
  display.clear();

  Serial.println("=== Smart Environmental & Vibration Sentinel (6 rezima) spreman ===");
}

void loop() {
  unsigned long now = millis();

  handleButton(now);
  handleVibration(now);
  evaluateAlarmAndBuzzer(now);
  applyLeds(now);

  // Brojac sekundi za stopericu i demonstracioni sat (svakih 1000 ms)
  if ((now - lastSecMs) >= 1000) {
    lastSecMs += 1000;
    stopwatchSec++;
    clockTotalSec = (clockTotalSec + 1UL) % (100UL * 60UL);
  }

  if ((now - lastSensorMs) >= 500) {
    lastSensorMs = now;

    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t)) lastTempC = t;
    if (!isnan(h)) lastHum = h;

    pushDistanceSample(readDistanceCm());

    unsigned long mins = (clockTotalSec / 60UL) % 100UL;
    unsigned long secs = clockTotalSec % 60UL;

    Serial.print("Mode:"); Serial.print((int)currentMode);
    Serial.print(" | T:");
    if (isnan(lastTempC)) Serial.print("ERR"); else Serial.print(lastTempC, 1);
    Serial.print("C | H:");
    if (isnan(lastHum)) Serial.print("ERR"); else Serial.print(lastHum, 0);
    Serial.print("% | DistMm:");
    if (filteredDistCm > 0.0f) Serial.print(lroundf(filteredDistCm * 10.0f)); else Serial.print("ERR");
    Serial.print("mm | Vib:"); Serial.print(vibCount);
    Serial.print(" | Stop:"); Serial.print(stopwatchSec);
    Serial.print("s | Clk:");
    if (mins < 10) Serial.print("0"); Serial.print(mins);
    Serial.print(":");
    if (secs < 10) Serial.print("0"); Serial.print(secs);
    Serial.print(" | Alarm:"); Serial.println(alarmActive ? "ON" : "OFF");
  }

  if ((now - lastDisplayMs) >= 400) {
    lastDisplayMs = now;
    updateDisplay();
  }
}
