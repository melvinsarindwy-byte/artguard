// ArtGuard – A3/A4: Wi-Fi web dashboard + visitor messages (ESP32-C6-DevKitC-1)
// Board: "ESP32C6 Dev Module" (esp32 by Espressif >= 3.0)
//
// How it works:
//   The ESP32-C6 creates its own Wi-Fi network "ArtGuard" (password: artguard123).
//   Connect a PC or phone to it and open  http://192.168.4.1  in a browser:
//   live values, state colour and real-time charts (no software to install).
//   Optional: fill HOTSPOT_SSID/PASS to join a phone hotspot instead (2.4 GHz only);
//   the IP address is then shown on the Serial Monitor and on the LCD.
//
// Wiring (same as A1 + A2):
//   HC-SR04: VCC -> 3V3 | GND -> GND | Trig -> GPIO18 | Echo -> GPIO19 (1 kOhm in series optional)
//   LDR:     3V3 -> LDR -> GPIO2 -> 10 kOhm -> GND
//   LEDs:    green -> GPIO0, yellow -> GPIO1, red -> GPIO3 (each through a resistor to GND)
//   Buzzer:  signal -> GPIO21 (module: VCC -> 3V3, GND -> GND)
//   LCD 16x2 (parallel, optional): RS -> 22, E -> 23, D4 -> 4, D5 -> 5, D6 -> 6, D7 -> 7, RW -> GND
//
// The USB serial port still prints one CSV line per reading: distance_cm,light_adc,state
//
// Visitor messages (LCD line 2 + web page), chosen by the sensor that caused the state:
//   SAFE                -> "Enjoy the art :)"
//   distance WARNING    -> "Please step back"
//   distance ALERT      -> "TOO CLOSE! BACK!"   (blinks)
//   light WARNING       -> "Light too strong"
//   light ALERT         -> "NO FLASH PHOTOS!"   (blinks)

#include <WiFi.h>
#include <WebServer.h>
#include <LiquidCrystal.h>

// ---------- Wi-Fi settings ----------
const char* HOTSPOT_SSID = "";            // leave "" to use Access Point mode (recommended)
const char* HOTSPOT_PASS = "";
const char* AP_SSID      = "ArtGuard";
const char* AP_PASS      = "artguard123"; // at least 8 characters

// ---------- Pins ----------
const int TRIG_PIN   = 18;
const int ECHO_PIN   = 19;
const int LDR_PIN    = 2;
const int LED_GREEN  = 0;
const int LED_YELLOW = 1;
const int LED_RED    = 3;
const int BUZZER_PIN = 21;
// Buzzer module type: if it beeps all the time while SAFE, change this to true
// (many 3-pin modules are "low-level trigger": they sound when the signal is LOW)
const bool BUZZER_ACTIVE_LOW = false;
const int LCD_RS = 22, LCD_E = 23, LCD_D4 = 4, LCD_D5 = 5, LCD_D6 = 6, LCD_D7 = 7;

// ---------- Thresholds (based on the A1 test log) ----------
const float DIST_WARNING  = 30.0;  // cm
const float DIST_ALERT    = 15.0;  // cm
const int   LIGHT_WARNING = 2000;  // ADC
const int   LIGHT_ALERT   = 2700;  // ADC

enum State { SAFE = 0, WARNING = 1, ALERT = 2 };
const char* STATE_NAMES[] = { "SAFE", "WARNING", "ALERT" };

LiquidCrystal lcd(LCD_RS, LCD_E, LCD_D4, LCD_D5, LCD_D6, LCD_D7);
WebServer server(80);

float lastDistance = -1;
int   lastLight    = 0;
State state        = SAFE;
String ipText      = "";
const char* message = "Enjoy the art :)";

// ---------- Visitor messages (max. 16 characters = one LCD line) ----------
const char* MSG_SAFE        = "Enjoy the art :)";
const char* MSG_DIST_WARN   = "Please step back";
const char* MSG_DIST_ALERT  = "TOO CLOSE! BACK!";
const char* MSG_LIGHT_WARN  = "Light too strong";
const char* MSG_LIGHT_ALERT = "NO FLASH PHOTOS!";

// ---------- Web page (stored in flash) ----------
const char INDEX_HTML[] = R"rawliteral(
<!DOCTYPE html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ArtGuard Monitor</title>
<style>
:root{--bg:#f4f1ea;--card:#fff;--ink:#1b325c;--muted:#6b7280}
*{box-sizing:border-box}
body{margin:0;font-family:system-ui,"Segoe UI",Arial,sans-serif;background:var(--bg);color:var(--ink)}
header{padding:16px;background:var(--ink);color:#fff}
h1{margin:0;font-size:22px}
header p{margin:4px 0 0;font-size:13px;opacity:.8}
main{max-width:900px;margin:auto;padding:16px;display:grid;gap:12px}
.row{display:grid;grid-template-columns:repeat(3,1fr);gap:12px}
@media(max-width:600px){.row{grid-template-columns:1fr}}
.card{background:var(--card);border-radius:12px;padding:14px;box-shadow:0 1px 3px rgba(0,0,0,.08)}
.label{font-size:13px;color:var(--muted)}
.value{font-size:30px;font-weight:700;margin-top:4px}
#stateCard{color:#fff;background:var(--muted);transition:background .3s}
#stateCard .label{color:rgba(255,255,255,.85)}
canvas{width:100%;height:180px;display:block}
#conn{font-size:13px;color:var(--muted)}
#msgCard{font-size:24px;font-weight:700;text-align:center;padding:18px;border:3px solid var(--muted);transition:all .3s}
.blink{animation:bl 0.6s steps(2) infinite}
@keyframes bl{50%{opacity:.35}}
</style></head><body>
<header><h1>ArtGuard Monitor</h1><p>Intelligent artwork protection &ndash; live data</p></header>
<main>
<div class="row">
<div class="card"><div class="label">Distance</div><div class="value" id="dist">--</div></div>
<div class="card"><div class="label">Light (ADC 0&ndash;4095)</div><div class="value" id="light">--</div></div>
<div class="card" id="stateCard"><div class="label">State</div><div class="value" id="state">--</div></div>
</div>
<div class="card" id="msgCard">--</div>
<div class="card"><div class="label">Distance (cm) &ndash; last 60 readings &middot; dashed lines = WARNING / ALERT limits</div><canvas id="cDist"></canvas></div>
<div class="card"><div class="label">Light level (ADC) &ndash; last 60 readings &middot; dashed lines = WARNING / ALERT limits</div><canvas id="cLight"></canvas></div>
<div id="conn">Connecting&hellip;</div>
</main>
<script>
const N=60,dist=[],light=[];
const colors={SAFE:'#2e9d57',WARNING:'#d4a017',ALERT:'#d64541'};
function draw(id,data,maxY,limits,color){
  const c=document.getElementById(id),r=window.devicePixelRatio||1,w=c.clientWidth,h=c.clientHeight;
  c.width=w*r;c.height=h*r;const g=c.getContext('2d');g.scale(r,r);g.clearRect(0,0,w,h);
  const pad=34,y=v=>h-10-(Math.min(Math.max(v,0),maxY)/maxY)*(h-20);
  g.font='11px sans-serif';g.lineWidth=1;
  for(let i=0;i<=4;i++){const v=maxY*i/4,yy=y(v);g.strokeStyle='#e5e7eb';g.beginPath();g.moveTo(pad,yy);g.lineTo(w,yy);g.stroke();g.fillStyle='#6b7280';g.fillText(Math.round(v),0,yy+4);}
  limits.forEach(([v,col])=>{g.strokeStyle=col;g.setLineDash([5,4]);g.beginPath();g.moveTo(pad,y(v));g.lineTo(w,y(v));g.stroke();});
  g.setLineDash([]);g.strokeStyle=color;g.lineWidth=2;g.beginPath();
  let started=false;
  data.forEach((v,i)=>{if(v===null){started=false;return;}const x=pad+(w-pad)*i/(N-1);if(!started){g.moveTo(x,y(v));started=true;}else g.lineTo(x,y(v));});
  g.stroke();
}
async function update(){
  try{
    const r=await fetch('/data',{cache:'no-store'});const d=await r.json();
    document.getElementById('dist').textContent=d.distance<0?'no object':d.distance.toFixed(1)+' cm';
    document.getElementById('light').textContent=d.light;
    document.getElementById('state').textContent=d.state;
    document.getElementById('stateCard').style.background=colors[d.state]||'#6b7280';
    const m=document.getElementById('msgCard');m.textContent=d.message;
    m.style.borderColor=m.style.color=colors[d.state]||'#6b7280';
    m.classList.toggle('blink',d.state==='ALERT');
    dist.push(d.distance<0?null:d.distance);light.push(d.light);
    if(dist.length>N){dist.shift();light.shift();}
    draw('cDist',dist,150,[[d.distWarning,colors.WARNING],[d.distAlert,colors.ALERT]],'#1f6fb2');
    draw('cLight',light,4095,[[d.lightWarning,colors.WARNING],[d.lightAlert,colors.ALERT]],'#e8a13a');
    document.getElementById('conn').textContent='Connected – updated '+new Date().toLocaleTimeString();
  }catch(e){document.getElementById('conn').textContent='Connection lost – retrying…';}
}
setInterval(update,500);update();
</script></body></html>
)rawliteral";

// ---------- Sensors ----------
float readDistanceOnce() {
  digitalWrite(TRIG_PIN, LOW);  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  unsigned long d = pulseIn(ECHO_PIN, HIGH, 30000);
  if (d == 0) return -1;
  return d * 0.0343 / 2.0;
}

// Median of 3 valid readings: removes occasional spikes
float readDistance() {
  float v[3]; int n = 0;
  for (int i = 0; i < 5 && n < 3; i++) {
    float d = readDistanceOnce();
    if (d > 0) v[n++] = d;
    delay(15);
  }
  if (n == 0) return -1;
  if (n < 3) return v[0];
  if (v[0] > v[1]) { float t = v[0]; v[0] = v[1]; v[1] = t; }
  if (v[1] > v[2]) { float t = v[1]; v[1] = v[2]; v[2] = t; }
  if (v[0] > v[1]) { float t = v[0]; v[0] = v[1]; v[1] = t; }
  return v[1];
}

int readLight() {
  long sum = 0;
  for (int i = 0; i < 5; i++) { sum += analogRead(LDR_PIN); delay(2); }
  return sum / 5;
}

// ---------- Logic ----------
State distanceState(float d) {
  if (d < 0) return SAFE;
  if (d < DIST_ALERT) return ALERT;
  if (d < DIST_WARNING) return WARNING;
  return SAFE;
}

State lightState(int l) {
  if (l > LIGHT_ALERT) return ALERT;
  if (l > LIGHT_WARNING) return WARNING;
  return SAFE;
}

// The sensor with the more critical state decides the message (distance wins a tie)
const char* chooseMessage(State sd, State sl) {
  if (sd == SAFE && sl == SAFE) return MSG_SAFE;
  if (sd >= sl) return (sd == ALERT) ? MSG_DIST_ALERT : MSG_DIST_WARN;
  return (sl == ALERT) ? MSG_LIGHT_ALERT : MSG_LIGHT_WARN;
}

// ---------- Outputs ----------
void showState(State s) {
  digitalWrite(LED_GREEN,  s == SAFE);
  digitalWrite(LED_YELLOW, s == WARNING);
  digitalWrite(LED_RED,    s == ALERT);
#ifdef RGB_BUILTIN
  if (s == SAFE)         rgbLedWrite(RGB_BUILTIN, 0, 40, 0);
  else if (s == WARNING) rgbLedWrite(RGB_BUILTIN, 40, 25, 0);
  else                   rgbLedWrite(RGB_BUILTIN, 60, 0, 0);
#endif
}

void showLcd(float d, int l, State s) {
  char line1[17], line2[17];
  if (d < 0) snprintf(line1, sizeof(line1), "D:---     L:%4d", l);
  else       snprintf(line1, sizeof(line1), "D:%5.1fcm L:%4d", d, l);
  // Line 2 = visitor message; in ALERT it blinks (toggles every refresh = 300 ms)
  static bool blinkOff = false;
  blinkOff = (s == ALERT) ? !blinkOff : false;
  if (blinkOff) snprintf(line2, sizeof(line2), "%-16s", "");
  else          snprintf(line2, sizeof(line2), "%-16s", message);
  lcd.setCursor(0, 0); lcd.print(line1);
  lcd.setCursor(0, 1); lcd.print(line2);
}

// WARNING = short beep every second, ALERT = fast beeping
void updateBuzzer(State s) {
  unsigned long t = millis();
  bool on = false;
  if (s == WARNING) on = (t % 1000) < 100;
  else if (s == ALERT) on = (t % 250) < 125;
  digitalWrite(BUZZER_PIN, BUZZER_ACTIVE_LOW ? !on : on);
}

// ---------- Wi-Fi + web server ----------
void handleRoot() {
  server.send(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handleData() {
  char json[260];
  snprintf(json, sizeof(json),
           "{\"distance\":%.1f,\"light\":%d,\"state\":\"%s\","
           "\"message\":\"%s\","
           "\"distWarning\":%.0f,\"distAlert\":%.0f,\"lightWarning\":%d,\"lightAlert\":%d}",
           lastDistance, lastLight, STATE_NAMES[state], message,
           DIST_WARNING, DIST_ALERT, LIGHT_WARNING, LIGHT_ALERT);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

void setupWifi() {
  if (strlen(HOTSPOT_SSID) > 0) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(HOTSPOT_SSID, HOTSPOT_PASS);
    Serial.print("Connecting to hotspot ");
    Serial.print(HOTSPOT_SSID);
    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) {
      delay(250);
      Serial.print(".");
    }
    Serial.println();
    if (WiFi.status() == WL_CONNECTED) {
      ipText = WiFi.localIP().toString();
      Serial.print("Connected! Open http://");
      Serial.println(ipText);
      return;
    }
    Serial.println("Hotspot not found - starting Access Point instead");
  }
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  ipText = WiFi.softAPIP().toString();
  Serial.print("Wi-Fi network: ");
  Serial.print(AP_SSID);
  Serial.print("  password: ");
  Serial.println(AP_PASS);
  Serial.print("Open http://");
  Serial.println(ipText);
}

// ---------- Main ----------
unsigned long lastRead = 0;

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  // Wait for the LCD to power up (some USB ports / power banks are slower),
  // then initialise it twice: fixes "black blocks" / garbage after power-on
  delay(500);
  lcd.begin(16, 2);
  delay(50);
  lcd.begin(16, 2);
  lcd.clear();
  lcd.print("ArtGuard  Wi-Fi");
  delay(1000);
  Serial.println("ArtGuard - Wi-Fi dashboard");

  setupWifi();
  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.begin();

  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("Open in browser:");
  lcd.setCursor(0, 1); lcd.print(ipText);
  delay(3000);
  lcd.clear();
  Serial.println("distance_cm,light_adc,state");
}

void loop() {
  server.handleClient();

  if (millis() - lastRead >= 300) {
    lastRead = millis();
    lastDistance = readDistance();
    lastLight = readLight();
    State sd = distanceState(lastDistance);
    State sl = lightState(lastLight);
    state = (sd > sl) ? sd : sl;
    message = chooseMessage(sd, sl);
    showState(state);
    // Re-initialise the LCD every 5 s: if a loose wire or electrical noise
    // made it show garbage, it recovers by itself
    static unsigned long lastLcdInit = 0;
    if (millis() - lastLcdInit >= 5000) {
      lastLcdInit = millis();
      lcd.begin(16, 2);
    }
    showLcd(lastDistance, lastLight, state);

    Serial.print(lastDistance, 1);
    Serial.print(",");
    Serial.print(lastLight);
    Serial.print(",");
    Serial.print(STATE_NAMES[state]);
    Serial.print("  ");
    Serial.println(message);
  }
  updateBuzzer(state);
}
