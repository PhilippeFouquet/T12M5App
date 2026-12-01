#include <Arduino.h>
#include <M5Unified.h>

#include "T12Config.h"
#include <T12Iot.h>

constexpr const char *APP_NAME = "T12M5App";

#ifndef FW_VERSION
#define FW_VERSION "1.0.0"
#endif

T12App app;

/* === Main Application Screen (inherits T12AppScreen) === */
class MyMonitorScreen : public T12AppScreen
{
public:
  MyMonitorScreen() : T12AppScreen("Dashboard") {}

  void onUpdate(T12App &a) override
  {
    uint32_t intervalMs = a.config.section("sensors").getUInt("sample_interval_sec", 5) * 1000UL;
    if (millis() - _lastSample >= intervalMs)
    {
      _lastSample = millis();

      // Simulated sensor readings (replace with real I2C/GPIO sensors)
      _lastTemp = 22.5f + (random(-20, 20) / 10.0f);
      _lastHum = 55.0f + (random(-50, 50) / 10.0f);

      if (a.config.system().getBool("logging_enabled", true))
      {
        String row = a.net.nowString() + "," + String(_lastTemp, 1) + "," + String(_lastHum, 1);
        a.storage.appendCsv("/data/readings.csv", "timestamp,temp_c,humidity_pct", row);
      }
      requestRedraw();
    }
  }

protected:
  void drawBody(T12App &a, M5GFX &lcd) override
  {
    lcd.drawRoundRect(12, 34, 296, 152, 8, TFT_DARKGREY);

    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(24, 46);
    lcd.printf("Device: %s | IP: %s",
               a.config.system().getString("device_name", "Core2").c_str(),
               a.net.ipString().c_str());

    lcd.setTextColor(TFT_CYAN, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(24, 76);
    lcd.printf("Temp:     %.1f C", _lastTemp);

    lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    lcd.setCursor(24, 110);
    lcd.printf("Humidity: %.1f %%", _lastHum);

    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setTextSize(1);
    lcd.setCursor(24, 152);
    lcd.printf("Interval: %us | SD Free: %llu MB",
               a.config.section("sensors").getUInt("sample_interval_sec", 5),
               a.storage.freeMB());
  }

private:
  unsigned long _lastSample = 0;
  float _lastTemp = 22.5f;
  float _lastHum = 55.0f;
};

/* === Custom Sensor Detail Screen (inherits T12CustomScreen) === */
class MySensorDetailScreen : public T12CustomScreen
{
public:
  MySensorDetailScreen() : T12CustomScreen("Sensor Details", "app") {}

protected:
  void drawCustom(T12App &a, M5GFX &lcd) override
  {
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.setTextSize(2);
    lcd.setCursor(16, 42);
    lcd.println("System & Sensor Info");

    lcd.setTextSize(1);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    lcd.setCursor(16, 78);
    lcd.printf("Wi-Fi RSSI: %d dBm", a.net.rssi());
    lcd.setCursor(16, 98);
    lcd.printf("Local Time: %s", a.net.nowString().c_str());
    lcd.setCursor(16, 118);
    lcd.printf("OTA Repo:   %s/%s",
               a.config.ota().getString("owner").c_str(),
               a.config.ota().getString("repo").c_str());
    lcd.setCursor(16, 138);
    lcd.printf("SD Mounted: %s", a.storage.isMounted() ? "Yes" : "No");
  }
};

T12OtaScreen otaScreen("title");
T12TitleScreen titleScreen(APP_NAME, FW_VERSION, "M5Stack Core2 IoT Template");
T12SetupScreen setupScreen("app");
MyMonitorScreen appScreen;
MySensorDetailScreen customScreen;

void setup()
{
  app.begin(APP_NAME, FW_VERSION);

  // One-time seed if SSID isn't saved yet (writes straight to Core2's SD card & NVS)
  if (app.config.network().getString("ssid").isEmpty())
  {
    app.storage.wipeAll();
    app.config.network().setString("ssid", "T12CH4");
    app.config.network().setString("password", "warner123");
    app.config.ota().setString("owner", "PhilippeFouquet");
    app.config.ota().setString("repo", "T12M5App");
    app.config.save();
    ESP.restart(); // Reboot so app.begin() connects Wi-Fi immediately
  }

  // Configure Setup Screen items (bound to grouped config.json sections)
  setupScreen.addToggle("SD CSV Logging", "system", "logging_enabled");
  setupScreen.addToggle("Auto OTA Check", "ota", "auto_check");
  setupScreen.addStepper("Sample Sec", "sensors", "sample_interval_sec", 5, 5, 300);
  setupScreen.addAction("Check OTA Now", [](T12App &a)
                        {
    T12ReleaseInfo rel = a.checkForUpdate();
    otaScreen.setNextScreen("setup");
    otaScreen.setReleaseInfo(rel);
    a.ui.setScreen("ota", a); });

  // Wire up screen navigation targets
  titleScreen.setTargets("app", "setup");
  appScreen.setNavTargets("setup", "Setup", "custom", "Details");

  // Register all screens with T12M5UI
  app.ui.registerScreen("ota", &otaScreen);
  app.ui.registerScreen("title", &titleScreen);
  app.ui.registerScreen("setup", &setupScreen);
  app.ui.registerScreen("app", &appScreen);
  app.ui.registerScreen("custom", &customScreen);

  // Check GitHub Releases at boot if Wi-Fi is up and auto_check is enabled
  if (app.net.isConnected() && app.config.ota().getBool("auto_check", true))
  {
    T12ReleaseInfo rel = app.checkForUpdate();
    if (rel.checkSucceeded && rel.updateAvailable)
    {
      otaScreen.setNextScreen("title");
      otaScreen.setReleaseInfo(rel);
      app.ui.setScreen("ota", app);
      return;
    }
  }

  app.ui.setScreen("title", app);
}

void loop()
{
  app.update();
}