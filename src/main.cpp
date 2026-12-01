#include <Arduino.h>
#include <M5Unified.h>

#include "T12Config.h"
#include <T12Iot.h>
#include <T12M5UI.h>

constexpr const char *APP_NAME = "T12M5App";

#ifndef FW_VERSION
#define FW_VERSION "1.0.0"
#endif

T12App app;
T12M5UI m5ui;

/* === Main Application Screen (inherits T12AppScreen) === */
class MyMonitorScreen : public T12AppScreen
{
public:
  MyMonitorScreen() : T12AppScreen(m5ui, "Dashboard") {}

  void onUpdate(T12App &a) override
  {
    uint32_t intervalMs = a.config.section("sensors").getUInt("sample_interval_sec", 5) * 1000UL;
    if (millis() - _lastSample >= intervalMs)
    {
      _lastSample = millis();

      // Simulated sensor readings (will be replaced by T12Sensors next)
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
  void drawBody(T12App &a, LovyanGFX &gfx) override
  {
    int w = gfx.width();
    int boxH = footerBtnY(gfx) - 14;

    gfx.drawRoundRect(10, 6, w - 20, boxH, 8, TFT_DARKGREY);

    gfx.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    gfx.setTextSize(1);
    gfx.setCursor(20, 16);
    gfx.printf("Device: %s | IP: %s",
               a.config.system().getString("device_name", "Core2").c_str(),
               a.net.ipString().c_str());

    gfx.setTextColor(TFT_CYAN, TFT_BLACK);
    gfx.setTextSize(titleTextSize(gfx));
    gfx.setCursor(20, 44);
    gfx.printf("Temp:     %.1f C", _lastTemp);

    gfx.setTextColor(TFT_GREEN, TFT_BLACK);
    gfx.setCursor(20, 76);
    gfx.printf("Humidity: %.1f %%", _lastHum);

    gfx.setTextColor(TFT_YELLOW, TFT_BLACK);
    gfx.setTextSize(1);
    gfx.setCursor(20, boxH - 14);
    gfx.printf("Interval: %us | SD Free: %llu MB",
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
  MySensorDetailScreen() : T12CustomScreen(m5ui, "Sensor Details", "app") {}

protected:
  void drawCustom(T12App &app, LovyanGFX &gfx) override
  {
    gfx.setTextColor(TFT_WHITE, TFT_BLACK);
    gfx.setTextSize(2);
    gfx.setCursor(16, 42);
    gfx.println("System & Sensor Info");

    gfx.setTextSize(1);
    gfx.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    gfx.setCursor(16, 78);
    gfx.printf("Wi-Fi RSSI: %d dBm", app.net.rssi());
    gfx.setCursor(16, 98);
    gfx.printf("Local Time: %s", app.net.nowString().c_str());
    gfx.setCursor(16, 118);
    gfx.printf("OTA Repo:   %s/%s",
               app.config.ota().getString("owner").c_str(),
               app.config.ota().getString("repo").c_str());
    gfx.setCursor(16, 138);
    gfx.printf("SD Mounted: %s", app.storage.isMounted() ? "Yes" : "No");
  }
};

T12OtaScreen otaScreen(m5ui, "title");
T12TitleScreen titleScreen(m5ui, APP_NAME, FW_VERSION, "M5Stack Core2 IoT Template");
T12SetupScreen setupScreen(m5ui, "app");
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
    m5ui.setScreen("ota", a); });

  // Wire up screen navigation targets
  titleScreen.setTargets("app", "setup");
  appScreen.setNavTargets("setup", "Setup", "custom", "Details");

  // Register all screens with T12M5UI
  m5ui.registerScreen("ota", &otaScreen);
  m5ui.registerScreen("title", &titleScreen);
  m5ui.registerScreen("setup", &setupScreen);
  m5ui.registerScreen("app", &appScreen);
  m5ui.registerScreen("custom", &customScreen);

  // Check GitHub Releases at boot if Wi-Fi is up and auto_check is enabled
  if (app.net.isConnected() && app.config.ota().getBool("auto_check", true))
  {
    T12ReleaseInfo rel = app.checkForUpdate();
    if (rel.checkSucceeded && rel.updateAvailable)
    {
      otaScreen.setNextScreen("title");
      otaScreen.setReleaseInfo(rel);
      m5ui.setScreen("ota", app);
      return;
    }
  }

  m5ui.setScreen("title", app);
}

void loop()
{
  app.update();
  m5ui.update(app);
}