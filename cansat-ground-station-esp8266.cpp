#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_BMP280.h>

// --- Configuration ---
const char* ssid = "ECE_CANSAT_STATION";
const char* password = "password123";

// Onboard LED is typically GPIO 2 (D4 on NodeMCU)
#define BEACON_LED 2 

ESP8266WebServer server(80);
Adafruit_MPU6050 mpu;
Adafruit_BMP280 bmp;

float baselinePressure;

void handleData() {
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  
  float currentP = bmp.readPressure() / 100.0F;
  float temperature = bmp.readTemperature();
  
  // Altitude calculation
  float altitude = 44330.0 * (1.0 - pow(currentP / baselinePressure, 0.1903));

  // Convert Gyro to Degrees
  float gx_deg = g.gyro.x * 57.2958;
  float gy_deg = g.gyro.y * 57.2958;
  float gz_deg = g.gyro.z * 57.2958;

  String json = "{";
  json += "\"ax\":" + String(a.acceleration.x) + ",\"ay\":" + String(a.acceleration.y) + ",\"az\":" + String(a.acceleration.z) + ",";
  json += "\"gx\":" + String(gx_deg) + ",\"gy\":" + String(gy_deg) + ",\"gz\":" + String(gz_deg) + ",";
  json += "\"t\":" + String(temperature) + ",";
  json += "\"p\":" + String(currentP) + ",";
  json += "\"alt\":" + String(altitude);
  json += "}";
  server.send(200, "application/json", json);
}

void handleRoot() {
  String html = "<html><head><title>CANSAT GROUND STATION</title>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
  html += "<style>body{font-family:sans-serif; background:#0a0a0a; color:#00e676; text-align:center; padding:10px;}";
  html += ".grid{display:grid; grid-template-columns:1fr 1fr; gap:10px;}";
  html += ".card{background:#161616; padding:15px; border-radius:12px; border:1px solid #333; margin-top:10px;}";
  html += ".val{font-size:1.8em; font-weight:bold; color:white; margin:5px 0;}";
  html += ".label{font-size:0.7em; color:#00e676; text-transform:uppercase;}";
  html += "h1{font-size:1.1em; border-bottom:1px solid #00e676; padding-bottom:10px; color:white;}</style></head><body>";
  
  html += "<h1>ID: 210624106038 | GROUND STATION</h1>";
  
  html += "<div class='grid'>";
  html += "<div class='card'><div class='label'>Altitude</div><div class='val' id='alt'>0.00</div><div class='label'>Meters</div></div>";
  html += "<div class='card'><div class='label'>Pressure</div><div class='val' id='press'>--</div><div class='label'>hPa</div></div>";
  html += "</div>";

  html += "<div class='card'><div class='label'>Temperature</div><div class='val' id='temp'>--</div><div class='label'>&deg; Celsius</div></div>";
  html += "<div class='card'><div class='label'>Accelerometer (m/s&sup2;)</div><div class='val' id='accel' style='font-size:1.4em;'>X:0 Y:0 Z:0</div></div>";
  html += "<div class='card'><div class='label'>Gyroscope (deg/s)</div><div class='val' id='gyro' style='font-size:1.4em;'>X:0 Y:0 Z:0</div></div>";

  html += "<script>setInterval(()=>{fetch('/data').then(r=>r.json()).then(d=>{";
  html += "document.getElementById('alt').innerText=d.alt.toFixed(2);";
  html += "document.getElementById('press').innerText=d.p.toFixed(1);";
  html += "document.getElementById('temp').innerText=d.t.toFixed(1);";
  html += "document.getElementById('accel').innerHTML=`X:${d.ax.toFixed(1)} Y:${d.ay.toFixed(1)} Z:${d.az.toFixed(1)}`;";
  html += "document.getElementById('gyro').innerHTML=`X:${d.gx.toFixed(0)} Y:${d.gy.toFixed(0)} Z:${d.gz.toFixed(0)}`;";
  html += "});},200);</script></body></html>";
  server.send(200, "text/html", html);
}

void setup() {
  Serial.begin(115200);
  Wire.begin(4, 5); // SDA=D2, SCL=D1
  
  pinMode(BEACON_LED, OUTPUT);
  digitalWrite(BEACON_LED, HIGH); // Inbuilt LED OFF (Active LOW)
  
  if(!mpu.begin()) Serial.println("MPU Error");
  if(!bmp.begin(0x76)) Serial.println("BMP Error");

  // Initial calibration
  delay(1000);
  baselinePressure = bmp.readPressure() / 100.0F;

  WiFi.softAP(ssid, password);
  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.begin();
}

void loop() {
  server.handleClient();

  sensors_event_t a, g, t;
  mpu.getEvent(&a, &g, &t);
  float currP = bmp.readPressure() / 100.0F;

  // RECOVERY STROBE LOGIC
  // If sensor is flat (Z ~ 9.8) and at ground pressure (+/- 3 hPa)
  if (abs(a.acceleration.z) > 9.0 && abs(currP - baselinePressure) < 3.0) {
    digitalWrite(BEACON_LED, LOW);  // Inbuilt LED ON
    delay(40);
    digitalWrite(BEACON_LED, HIGH); // Inbuilt LED OFF
    delay(40);
  } else {
    digitalWrite(BEACON_LED, HIGH); // Ensure LED stays OFF in flight
  }
}