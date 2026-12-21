#pragma once
#ifdef ARDUINO_ARCH_ESP32
#include <esp_sleep.h>
#include <driver/rtc_io.h>
#include <driver/gpio.h>
#if CONFIG_TINYUSB_ENABLED && !ARDUINO_USB_MODE
#include <tusb.h>
#endif

namespace dot::power {
constexpr auto g0=GPIO_NUM_0, backlight=GPIO_NUM_38;
// Only the former link state survives here. Credentials stay in existing NVS.
RTC_DATA_ATTR static bool wifiWasUp=false;
inline bool resume(){
  if(esp_sleep_get_wakeup_cause()!=ESP_SLEEP_WAKEUP_EXT0)return false;
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis(backlight);
  rtc_gpio_deinit(g0); // restore digital BtnA before M5Cardputer.begin
  return true;
}
inline bool arm(){
  // G0 is active low. Never power down without a usable wake source.
  if(!gpio_get_level(g0))return false;
  if(rtc_gpio_pullup_en(g0)==ESP_OK && rtc_gpio_pulldown_dis(g0)==ESP_OK &&
     esp_sleep_enable_ext0_wakeup(g0,0)==ESP_OK)return true;
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_EXT0);
  return false;
}
inline void sleep(){
  NimBLEDevice::stopAdvertising();
  NimBLEDevice::deinit(false);
#if CONFIG_TINYUSB_ENABLED && !ARDUINO_USB_MODE
  tud_disconnect();
#endif
  M5Cardputer.Display.sleep();
  gpio_reset_pin(backlight);
  gpio_set_level(backlight,0);
  gpio_set_direction(backlight,GPIO_MODE_OUTPUT);
  gpio_hold_en(backlight);
  gpio_deep_sleep_hold_en();
  esp_deep_sleep_start();
}
}
#else
// Controller harness supplies wake and sleep edges without touching GPIO.
namespace dot::power {
inline bool mockWake=false,mockArm=true;
inline unsigned sleepRequests=0;
inline bool resume(){return mockWake;}
inline bool arm(){return mockArm;}
inline void sleep(){++sleepRequests;}
}
#endif
