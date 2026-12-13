#pragma once
#include <stdint.h>

namespace zen {
// Tracks hardware readiness separately from the requested power mode. The
// baseline dispatcher retains its queue, budget, statistics and active packet.
class RadioPowerRecovery {
  uint32_t retry_at=0;
  bool ready_=true,waiting_=false;
public:
  static constexpr uint32_t RETRY_MS=1000;
  bool ready() const { return ready_; }
  template<class Stop,class Start>
  bool setEnabled(bool enabled,uint32_t now,Stop stop,Start start) {
    if(!enabled) {
      if(ready_ || waiting_)stop();
      ready_=false;waiting_=false;return true;
    }
    if(ready_)return true;
    if(waiting_ && int32_t(now-retry_at)<0)return false;
    waiting_=true;retry_at=now+RETRY_MS;
    if(!start())return false;
    ready_=true;waiting_=false;return true;
  }
  template<class Initialize,class Driver,class Configure>
  static bool restore(Initialize initialize,Driver& driver,bool boosted,Configure configure) {
    // powerOff() uses SX1262 cold sleep. Wrapper::begin() only resets software
    // state; std_init() restores the chip's CRC, sync word, TCXO, regulator,
    // current limit and board RF-switch settings, exactly as at boot.
    if(!initialize())return false;
    driver.begin();
    configure(); // saved RF parameters followed by saved TX power
    return driver.setRxBoostedGainMode(boosted);
  }

};
static_assert(sizeof(RadioPowerRecovery)<=8,"Radio recovery exceeded its RAM budget");
} // namespace zen
