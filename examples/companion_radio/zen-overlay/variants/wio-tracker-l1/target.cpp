#include <Arduino.h>
#include "target.h"
#include <helpers/ArduinoHelpers.h>
#include <helpers/sensors/MicroNMEALocationProvider.h>

ZenWioTrackerL1Board board;

RADIO_CLASS radio = new Module(P_LORA_NSS, P_LORA_DIO_1, P_LORA_RESET, P_LORA_BUSY, SPI);

WRAPPER_CLASS radio_driver(radio, board);

VolatileRTCClock fallback_clock;
zen::TrackingRTCClock rtc_clock(fallback_clock);

#ifdef ENV_INCLUDE_GPS
MicroNMEALocationProvider nmea = MicroNMEALocationProvider(Serial1, &rtc_clock);
EnvironmentSensorManager sensors = EnvironmentSensorManager(nmea, nmea);
#else
EnvironmentSensorManager sensors = EnvironmentSensorManager();
#endif

#ifdef DISPLAY_CLASS
  DISPLAY_CLASS display;
  ZenMomentaryButton user_btn(PIN_USER_BTN, 1000, true, false, false);
  ZenMomentaryButton joystick_left(JOYSTICK_LEFT, 1000, true, false, false);
  ZenMomentaryButton joystick_right(JOYSTICK_RIGHT, 1000, true, false, false);
  ZenMomentaryButton back_btn(PIN_BACK_BTN, 1000, true, false, true);
  #ifdef UI_HAS_JOYSTICK_UPDOWN
    ZenMomentaryButton joystick_up(JOYSTICK_UP, 1000, true, false, false);
    ZenMomentaryButton joystick_down(JOYSTICK_DOWN, 1000, true, false, false);
  #endif
#endif

// Recovery restores only the radio. Reprobing the RTC here could alter the
// wall clock and request sequencing during an ordinary charging transition.
bool radio_reinitialize() {
  return radio.std_init(&SPI);
}

bool radio_init() {
  rtc_clock.begin(Wire);

  return radio.std_init(&SPI);
}

mesh::LocalIdentity radio_new_identity() {
  RadioNoiseListener rng(radio);
  return mesh::LocalIdentity(&rng);  // create new random identity
}
