#include <ESP8266WiFi.h>
#include <WiFiManager.h>
#include <U8g2lib.h>
#include <time.h>
#include <DHT.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <ArduinoJson.h>

// ===== OLED (I2C SW): SDA=GPIO5(D1), SCL=GPIO4(D2)
#define PIN_SDA 5
#define PIN_SCL 4
U8G2_SSD1306_128X64_NONAME_F_SW_I2C u8g2(U8G2_R0, PIN_SCL, PIN_SDA, U8X8_PIN_NONE);

// ===== DHT11
#define DHTPIN 2  // D4 = GPIO2
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// ===== Time (VN)
const long GMT_OFFSET = 7 * 3600;
const int  DST_OFFSET = 0;
time_t   epochAtSync = 0;
uint32_t msAtSync    = 0;
int      lastSecond  = -1;

// ===== Weather (OpenWeatherMap)
const char* OPENWEATHER_KEY = "7228850b3794cc91f88182d08536c5d4"; // đổi key của bạn
float gLat = NAN, gLon = NAN;
String gCity = "—";
String gWxDesc = "—";
float  gWxTemp = NAN;
uint32_t nextWeatherRefreshMs = 0;

// ===== Luân phiên màn hình
enum Screen { SCREEN_CLOCK, SCREEN_WEATHER };
Screen currentScreen = SCREEN_CLOCK;
uint32_t nextSwitchMs = 0;
const uint32_t CLOCK_MS   = 10000;                  // 10s màn giờ
const uint32_t WEATHER_MS = 5000;                   // 5s màn thời tiết

// Refresh thời tiết mỗi 30 phút
const uint32_t WEATHER_REFRESH_MS = 30UL * 60UL * 1000UL;

// --- Bỏ dấu tiếng Việt (UTF-8 -> ASCII) ---
static void repl(String& s, const char* from, const char* to) { s.replace(from, to); }
String vnAscii(String s) {
  // a/A
  repl(s,"á","a"); repl(s,"à","a"); repl(s,"ả","a"); repl(s,"ã","a"); repl(s,"ạ","a");
  repl(s,"ă","a"); repl(s,"ắ","a"); repl(s,"ằ","a"); repl(s,"ẳ","a"); repl(s,"ẵ","a"); repl(s,"ặ","a");
  repl(s,"â","a"); repl(s,"ấ","a"); repl(s,"ầ","a"); repl(s,"ẩ","a"); repl(s,"ẫ","a"); repl(s,"ậ","a");
  repl(s,"Á","A"); repl(s,"À","A"); repl(s,"Ả","A"); repl(s,"Ã","A"); repl(s,"Ạ","A");
  repl(s,"Ă","A"); repl(s,"Ắ","A"); repl(s,"Ằ","A"); repl(s,"Ẳ","A"); repl(s,"Ẵ","A"); repl(s,"Ặ","A");
  repl(s,"Â","A"); repl(s,"Ấ","A"); repl(s,"Ầ","A"); repl(s,"Ẩ","A"); repl(s,"Ẫ","A"); repl(s,"Ậ","A");
  // e/E
  repl(s,"é","e"); repl(s,"è","e"); repl(s,"ẻ","e"); repl(s,"ẽ","e"); repl(s,"ẹ","e");
  repl(s,"ê","e"); repl(s,"ế","e"); repl(s,"ề","e"); repl(s,"ể","e"); repl(s,"ễ","e"); repl(s,"ệ","e");
  repl(s,"É","E"); repl(s,"È","E"); repl(s,"Ẻ","E"); repl(s,"Ẽ","E"); repl(s,"Ẹ","E");
  repl(s,"Ê","E"); repl(s,"Ế","E"); repl(s,"Ề","E"); repl(s,"Ể","E"); repl(s,"Ễ","E"); repl(s,"Ệ","E");
  // i/I
  repl(s,"í","i"); repl(s,"ì","i"); repl(s,"ỉ","i"); repl(s,"ĩ","i"); repl(s,"ị","i");
  repl(s,"Í","I"); repl(s,"Ì","I"); repl(s,"Ỉ","I"); repl(s,"Ĩ","I"); repl(s,"Ị","I");
  // o/O
  repl(s,"ó","o"); repl(s,"ò","o"); repl(s,"ỏ","o"); repl(s,"õ","o"); repl(s,"ọ","o");
  repl(s,"ô","o"); repl(s,"ố","o"); repl(s,"ồ","o"); repl(s,"ổ","o"); repl(s,"ỗ","o"); repl(s,"ộ","o");
  repl(s,"ơ","o"); repl(s,"ớ","o"); repl(s,"ờ","o"); repl(s,"ở","o"); repl(s,"ỡ","o"); repl(s,"ợ","o");
  repl(s,"Ó","O"); repl(s,"Ò","O"); repl(s,"Ỏ","O"); repl(s,"Õ","O"); repl(s,"Ọ","O");
  repl(s,"Ô","O"); repl(s,"Ố","O"); repl(s,"Ồ","O"); repl(s,"Ổ","O"); repl(s,"Ỗ","O"); repl(s,"Ộ","O");
  repl(s,"Ơ","O"); repl(s,"Ớ","O"); repl(s,"Ờ","O"); repl(s,"Ở","O"); repl(s,"Ỡ","O"); repl(s,"Ợ","O");
  // u/U
  repl(s,"ú","u"); repl(s,"ù","u"); repl(s,"ủ","u"); repl(s,"ũ","u"); repl(s,"ụ","u");
  repl(s,"ư","u"); repl(s,"ứ","u"); repl(s,"ừ","u"); repl(s,"ử","u"); repl(s,"ữ","u"); repl(s,"ự","u");
  repl(s,"Ú","U"); repl(s,"Ù","U"); repl(s,"Ủ","U"); repl(s,"Ũ","U"); repl(s,"Ụ","U");
  repl(s,"Ư","U"); repl(s,"Ứ","U"); repl(s,"Ừ","U"); repl(s,"Ử","U"); repl(s,"Ữ","U"); repl(s,"Ự","U");
  // y/Y
  repl(s,"ý","y"); repl(s,"ỳ","y"); repl(s,"ỷ","y"); repl(s,"ỹ","y"); repl(s,"ỵ","y");
  repl(s,"Ý","Y"); repl(s,"Ỳ","Y"); repl(s,"Ỷ","Y"); repl(s,"Ỹ","Y"); repl(s,"Ỵ","Y");
  // đ/Đ
  repl(s,"đ","d"); repl(s,"Đ","D");
  return s;
}

// ===== Helpers
void oledMsg(const char* a="", const char* b="", const char* c="", const char* d="") {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x12_tf);
  if (*a) u8g2.drawStr(0, 12, a);
  if (*b) u8g2.drawStr(0, 28, b);
  if (*c) u8g2.drawStr(0, 44, c);
  if (*d) u8g2.drawStr(0, 60, d);
  u8g2.sendBuffer();
}

bool fetchGeo(float& lat, float& lon, String& city) {
  WiFiClient client; HTTPClient http;
  if (!http.begin(client, "http://ip-api.com/json")) return false;
  int code = http.GET();
  if (code != 200) { http.end(); return false; }
  DynamicJsonDocument doc(1024);
  DeserializationError err = deserializeJson(doc, http.getString());
  http.end();
  if (err) return false;
  if (doc["status"] != "success") return false;
  lat  = doc["lat"].as<float>();
  lon  = doc["lon"].as<float>();
  city = doc["city"].as<String>();
  return true;
}

bool fetchWeather(float lat, float lon, String& city, String& desc, float& tempC) {
  WiFiClient client; HTTPClient http;
  String url = "http://api.openweathermap.org/data/2.5/weather?lat=" + String(lat,6) +
               "&lon=" + String(lon,6) + "&appid=" + OPENWEATHER_KEY +
               "&units=metric&lang=vi";
  if (!http.begin(client, url)) return false;
  int code = http.GET();
  if (code != 200) { http.end(); return false; }
  DynamicJsonDocument doc(4096);
  DeserializationError err = deserializeJson(doc, http.getString());
  http.end();
  if (err) return false;

  if (doc.containsKey("name")) city = doc["name"].as<String>();
  if (doc["weather"][0].containsKey("description"))
    desc = doc["weather"][0]["description"].as<String>();
  if (doc["main"].containsKey("temp"))
    tempC = doc["main"]["temp"].as<float>();
  return true;
}

void setup() {
  Serial.begin(115200);
  u8g2.begin();
  dht.begin();

  // WiFi provisioning
  WiFi.mode(WIFI_STA);
  oledMsg("Open AP:", "ESP8266_Setup", "Nhap WiFi", "trong portal");
  WiFiManager wm; wm.setConfigPortalTimeout(180);
  if (!wm.autoConnect("ESP8266_Setup")) {
    oledMsg("WiFi FAIL!", "Reboot..."); delay(2000); ESP.restart();
  }

  oledMsg("WiFi OK", (String("SSID: ") + WiFi.SSID()).c_str(),
          (String("IP: ")   + WiFi.localIP().toString()).c_str());
  delay(800);

  // NTP 1 lần
  oledMsg("Sync NTP...", "GMT+7");
  configTime(GMT_OFFSET, DST_OFFSET, "pool.ntp.org", "time.nist.gov");
  time_t now = time(nullptr);
  for (int i=0; i<60 && now < 1700000000; ++i) { delay(250); now = time(nullptr); }
  epochAtSync = now; msAtSync = millis(); lastSecond = -1;

  // Geo by IP
  oledMsg("Lay vi tri", "theo IP...");
  if (fetchGeo(gLat, gLon, gCity)) {
    oledMsg("Vi tri OK", (String("City: ") + gCity).c_str());
  } else {
    oledMsg("Vi tri FAIL");
  }
  delay(600);

  // Weather lần đầu
  if (!isnan(gLat) && !isnan(gLon)) {
    oledMsg("Lay thoi tiet...");
    if (fetchWeather(gLat, gLon, gCity, gWxDesc, gWxTemp)) {
      oledMsg("Thoi tiet OK", gCity.c_str(), gWxDesc.c_str());
    } else {
      oledMsg("Thoi tiet FAIL");
    }
  }

  // Khởi tạo lịch
  nextSwitchMs = millis() + CLOCK_MS;               // bắt đầu 10s màn giờ
  nextWeatherRefreshMs = millis() + WEATHER_REFRESH_MS; // 30 phút gọi lại API
}

void loop() {
  const uint32_t msNow = millis();

  // Luân phiên màn hình
  if (msNow >= nextSwitchMs) {
    if (currentScreen == SCREEN_CLOCK) {
      currentScreen = SCREEN_WEATHER;
      nextSwitchMs = msNow + WEATHER_MS;
    } else {
      currentScreen = SCREEN_CLOCK;
      nextSwitchMs = msNow + CLOCK_MS;
    }
  }

  // Màn thời tiết (text)
  if (currentScreen == SCREEN_WEATHER) {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x12_tf);
    String line1 = gCity.length() ? gCity : String("Vi tri: —");
    String line2 = (gWxDesc.length()? gWxDesc : String("—"));
    line1 = vnAscii(line1);
    line2 = vnAscii(line2);
    char line3[24];
    if (isnan(gWxTemp)) snprintf(line3, sizeof(line3), "Nhiet do: —");
    else                snprintf(line3, sizeof(line3), "Nhiet do: %.1fC", gWxTemp);

    uint16_t w1 = u8g2.getStrWidth(line1.c_str());
    uint16_t w2 = u8g2.getStrWidth(line2.c_str());
    uint16_t w3 = u8g2.getStrWidth(line3);
    u8g2.drawStr((128 - w1)/2, 24, line1.c_str());
    u8g2.drawStr((128 - w2)/2, 40, line2.c_str());
    u8g2.drawStr((128 - w3)/2, 56, line3);
    u8g2.sendBuffer();
    delay(20);
    // không return; vẫn cho phép refresh API ở cuối loop
  } else {
    // Đồng hồ + DHT (mỗi giây)
    uint32_t elapsed = (uint32_t)(msNow - msAtSync);
    time_t now = epochAtSync + (elapsed / 1000);
    tm tinfo; localtime_r(&now, &tinfo);

    if (tinfo.tm_sec != lastSecond) {
      lastSecond = tinfo.tm_sec;

      char hhmmss[16], dmy[16];
      snprintf(hhmmss, sizeof(hhmmss), "%02d:%02d:%02d", tinfo.tm_hour, tinfo.tm_min, tinfo.tm_sec);
      snprintf(dmy,    sizeof(dmy),    "%02d/%02d/%04d", tinfo.tm_mday, tinfo.tm_mon+1, tinfo.tm_year+1900);

      float h = dht.readHumidity();
      float t = dht.readTemperature();
      char tempHum[24];
      if (isnan(h) || isnan(t)) snprintf(tempHum, sizeof(tempHum), "DHT11 loi");
      else snprintf(tempHum, sizeof(tempHum), "Nhiet: %.1fC  %d%%", t, (int)h);

      u8g2.clearBuffer();
      u8g2.setFont(u8g2_font_logisoso28_tf);
      uint16_t w = u8g2.getStrWidth(hhmmss);
      u8g2.drawStr((128 - w)/2, 36, hhmmss);
      u8g2.setFont(u8g2_font_6x12_tf);
      uint16_t w2 = u8g2.getStrWidth(dmy);
      u8g2.drawStr((128 - w2)/2, 50, dmy);
      u8g2.drawStr(0, 64, tempHum);
      u8g2.sendBuffer();
    }
  }

  // Refresh thời tiết mỗi 30 phút
  if (msNow >= nextWeatherRefreshMs && !isnan(gLat) && !isnan(gLon) && strlen(OPENWEATHER_KEY) > 0) {
    String city = gCity, desc = gWxDesc; float temp = gWxTemp;
    if (fetchWeather(gLat, gLon, city, desc, temp)) { gCity = city; gWxDesc = desc; gWxTemp = temp; }
    nextWeatherRefreshMs = msNow + WEATHER_REFRESH_MS;
  }

  delay(20);
}
