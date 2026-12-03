#include <Arduino.h>
#include <M5Unified.h>

#include "T12Config.h"
#include <T12Iot.h>
#include <T12M5UI.h>

#include <T12Sensors.h>

constexpr const char *APP_NAME = "T12M5App";

#ifndef FW_VERSION
#define FW_VERSION "1.0.0"
#endif

T12App app;
T12M5UI m5ui;
T12SensorManager sensors;
T12SimSensor simSensor;

/* === Main Application Screen (inherits T12AppScreen) === */
class MyMonitorScreen : public T12AppScreen
{
public:
  MyMonitorScreen() : T12AppScreen(m5ui, "Dashboard") {}

  void onUpdate(T12App &a) override
  {
    if (sensors.update(a))
    {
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

    const T12Channel *ch4 = sensors.findChannel("ch4_pct");
    const T12Channel *vol = sensors.findChannel("gas_vol_ml");

    gfx.setTextColor((ch4 && ch4->isAlert()) ? TFT_RED : TFT_CYAN, TFT_BLACK);
    gfx.setTextSize(titleTextSize(gfx));
    gfx.setCursor(20, 44);
    if (ch4 && ch4->valid)
    {
      gfx.printf("CH4:  %.1f %%", ch4->value);
    }
    else
    {
      gfx.print("CH4:  --");
    }

    gfx.setTextColor(TFT_GREEN, TFT_BLACK);
    gfx.setCursor(20, 76);
    if (vol && vol->valid)
    {
      gfx.printf("Gas:  %.0f mL", vol->value);
    }
    else
    {
      gfx.print("Gas:  --");
    }

    gfx.setTextColor(TFT_YELLOW, TFT_BLACK);
    gfx.setTextSize(1);
    gfx.setCursor(20, boxH - 14);
    gfx.printf("Interval: %us | SD Free: %llu MB",
               a.config.section("sensors").getUInt("sample_interval_sec", 5),
               a.storage.freeMB());
  }
};

T12OtaScreen otaScreen(m5ui, "title");
T12TitleScreen titleScreen(m5ui, APP_NAME, FW_VERSION, "M5Stack Core2 IoT Template");
T12SetupScreen setupScreen(m5ui, "app");
MyMonitorScreen appScreen;
T12SensorScreen sensorScreen(m5ui, sensors, "app");

void setup()
{
  app.begin(APP_NAME, FW_VERSION);

  // Register simulated sensor (swap/add real Winsen + Hall drivers next)
  sensors.addSensor(&simSensor);
  sensors.begin(app);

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
  appScreen.setNavTargets("setup", "Setup", "sensors", "sensors");

  // Register all screens with T12M5UI
  m5ui.registerScreen("ota", &otaScreen);
  m5ui.registerScreen("title", &titleScreen);
  m5ui.registerScreen("setup", &setupScreen);
  m5ui.registerScreen("app", &appScreen);
  m5ui.registerScreen("sensors", &sensorScreen);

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