#include <OneWire.h>
#include <DallasTemperature.h>
#include <U8g2lib.h>
#include <Wire.h>
#include <WiFi.h>          
#include <HTTPClient.h>    

// ================= PIN DEFINITIONS =================
#define PH_PIN        32
#define TURBIDITY_PIN 33
#define TDS_PIN       34
#define DS_PIN        4

// ================= DS18B20 =================
OneWire oneWire(DS_PIN);
DallasTemperature ds(&oneWire);

// ================= OLED =================
U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);

// ================= WIFI =================
const char* WIFI_SSID     = "POCO M6 Pro 5G";
const char* WIFI_PASSWORD = "nikitha12";

// ================= SUPABASE =================
String SUPABASE_URL = "https://vwhwsnlznkwpbpuvjgpo.supabase.co/rest/v1/water_quality";
String SUPABASE_KEY = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJpc3MiOiJzdXBhYmFzZSIsInJlZiI6InZ3aHdzbmx6bmt3cGJwdXZqZ3BvIiwicm9sZSI6ImFub24iLCJpYXQiOjE3NjUyOTkwNjAsImV4cCI6MjA4MDg3NTA2MH0.xD0QMW776SXt-99fOqWbPNWMK-0gebwvZF2LscO-fu0";

// ========== SMOOTH ANALOG READING ==========
int readADC(int pin) {
  long sum = 0;
  for (int i = 0; i < 15; i++) {
    sum += analogRead(pin);
    delay(2);
  }
  return sum / 15;
}

// ========== WATER QUALITY CLASSIFICATION ==========
String waterQuality(float pH, float turbidity, float tds) {

  if (pH < 5.5 || pH > 9.5 || tds > 1200 || turbidity < 40)
    return "UNFIT / CONTAMINATED";

  if (pH >= 5.5 && pH <= 9.5 && tds <= 1200 && turbidity >= 40) {
    if (pH >= 6.5 && pH <= 8.5 && tds < 300 && turbidity > 80)
      return "DRINKABLE";
    if (tds <= 600 && turbidity > 60)
      return "DOMESTIC USE";
    return "IRRIGATION SAFE";
  }

  return "UNDEFINED";
}

// ========== SEND DATA TO SUPABASE ==========
void sendToSupabase(float pH, float turbidity, float tds, float temperature, String status) {

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi Not Connected!");
    return;
  }

  HTTPClient http;
  http.begin(SUPABASE_URL);

  http.addHeader("Content-Type", "application/json");
  http.addHeader("apikey", SUPABASE_KEY);
  http.addHeader("Authorization", "Bearer " + SUPABASE_KEY);
  http.addHeader("Prefer", "return=minimal");

  String json = "{";
  json += "\"ph\":" + String(pH,2) + ",";
  json += "\"turbidity\":" + String(turbidity,1) + ",";
  json += "\"tds\":" + String(tds,0) + ",";
  json += "\"temperature\":" + String(temperature,1) + ",";
  json += "\"status\":\"" + status + "\"";
  json += "}";

  http.POST(json);
  http.end();
}

void setup() {
  Serial.begin(115200);
  ds.begin();
  oled.begin();
  oled.setFont(u8g2_font_6x12_tr);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
}

void loop() {

  // ---------- RAW ADC READINGS ----------
  int ph_raw   = readADC(PH_PIN);
  int turb_raw = readADC(TURBIDITY_PIN);
  int tds_raw  = readADC(TDS_PIN);

  // ---------- ADC TO VOLTAGE ----------
  float ph_voltage   = ph_raw   * 3.3 / 4095.0;
  float turb_voltage = turb_raw * 3.3 / 4095.0;
  float tds_voltage  = tds_raw  * 3.3 / 4095.0;

  // pH = 7 + (2.5 − Vout) / 0.18
  float pH = 7.0 + ((2.5 - ph_voltage) / 0.18);

  // T = 100 − (tbo / Vref) × Tbscale
  float Vref = 3.3;
  float Tbscale = 100.0;
  float turbidity = 100.0 - ((turb_voltage / Vref) * Tbscale);

  // TDS = Voltage × 500
  float tds = tds_voltage * 500.0;

  // ---------- TEMPERATURE ----------
  ds.requestTemperatures();
  float temperature = ds.getTempCByIndex(0);

  // ---------- WATER QUALITY ----------
  String quality = waterQuality(pH, turbidity, tds);

  // ---------- OLED DISPLAY ----------
  oled.clearBuffer();
  oled.setCursor(0, 12);  oled.print(" pH: ");   oled.print(pH, 2);
  oled.setCursor(0, 25);  oled.print(" Turb: "); oled.print(turbidity, 1);
  oled.setCursor(0, 38);  oled.print(" TDS: ");  oled.print(tds, 0);
  oled.setCursor(0, 51);  oled.print(" Temp: "); oled.print(temperature, 1);
  oled.setCursor(0, 64);  oled.print(" Status: "); oled.print(quality);
  oled.sendBuffer();

  // ---------- CLOUD UPLOAD ----------
  sendToSupabase(pH, turbidity, tds, temperature, quality);

  delay(3000);
}
