#include <gtest/gtest.h>
#include "../../examples/companion_radio/zen-overlay/app/zen/RadioPowerRecovery.h"
#include "../../examples/companion_radio/zen-overlay/app/zen/PeripheralPowerCoordinator.h"
using zen::RadioPowerRecovery;

struct ColdRadio {
  bool chip_configured=true,irq=false,boost=false,cad=false,fail_init=false,fail_gain=false;
  unsigned inits=0,begins=0,stops=0;
  float freq=0,bw=0;uint8_t sf=0,cr=0;int tx=0;
  void powerOff() { ++stops;chip_configured=false;irq=false;freq=bw=0;sf=cr=0;tx=0; }
  bool std_init(int*) { ++inits;chip_configured=!fail_init;return chip_configured; }
  void begin() { ++begins;irq=true;cad=false; }
  void setParams(float f,float b,uint8_t s,uint8_t c) { EXPECT_TRUE(chip_configured);EXPECT_TRUE(irq);freq=f;bw=b;sf=s;cr=c; }
  void setTxPower(int t) { EXPECT_NE(0,sf);tx=t; }
  bool setRxBoostedGainMode(bool v) { boost=v;return !fail_gain; }
  bool restore() {
    return RadioPowerRecovery::restore([&](){return std_init(nullptr);},*this,true,[&]() {
      setParams(916.575f,62.5f,7,7);setTxPower(22);cad=true;
    });
  }
};
TEST(RadioRecovery, ColdSleepNeedsChipInitializationNotOnlyWrapperBegin) {
  ColdRadio r;r.powerOff();r.begin();EXPECT_FALSE(r.chip_configured);
  RadioPowerRecovery recovery;
  recovery.setEnabled(false,0,[&](){r.powerOff();},[&](){return r.restore();});
  EXPECT_FALSE(recovery.ready());
  ASSERT_TRUE(recovery.setEnabled(true,1,[&](){r.powerOff();},[&](){return r.restore();}));
  EXPECT_TRUE(recovery.ready());EXPECT_TRUE(r.chip_configured);EXPECT_TRUE(r.irq);
  EXPECT_TRUE(r.boost);EXPECT_TRUE(r.cad);EXPECT_FLOAT_EQ(916.575f,r.freq);
  EXPECT_FLOAT_EQ(62.5f,r.bw);EXPECT_EQ(7,r.sf);EXPECT_EQ(7,r.cr);EXPECT_EQ(22,r.tx);
}
TEST(RadioRecovery, InitFailureBlocksRadioAndRetriesAtOneSecondWithoutUiEvent) {
  ColdRadio r;RadioPowerRecovery p;
  auto stop=[&](){r.powerOff();};auto start=[&](){return r.restore();};
  p.setEnabled(false,0,stop,start);r.fail_init=true;
  EXPECT_FALSE(p.setEnabled(true,10,stop,start));EXPECT_FALSE(p.ready());EXPECT_EQ(0u,r.begins);
  for(uint32_t now=11;now<1010;++now)EXPECT_FALSE(p.setEnabled(true,now,stop,start));
  EXPECT_EQ(1u,r.inits);r.fail_init=false;
  EXPECT_TRUE(p.setEnabled(true,1010,stop,start));EXPECT_TRUE(p.ready());EXPECT_EQ(2u,r.inits);
}
TEST(RadioRecovery, GainFailureAlsoKeepsRadioUnavailableUntilCompleteRecovery) {
  ColdRadio r;RadioPowerRecovery p;
  auto stop=[&](){r.powerOff();};auto start=[&](){return r.restore();};
  p.setEnabled(false,0,stop,start);r.fail_gain=true;
  EXPECT_FALSE(p.setEnabled(true,0,stop,start));EXPECT_FALSE(p.ready());
  r.fail_gain=false;EXPECT_TRUE(p.setEnabled(true,1000,stop,start));EXPECT_TRUE(p.ready());
}
TEST(RadioRecovery, RepeatedReconciliationDoesNotResetAnAlreadyWorkingRadio) {
  ColdRadio r;RadioPowerRecovery p;
  auto stop=[&](){r.powerOff();};auto start=[&](){return r.restore();};
  for(unsigned i=0;i<10;++i)EXPECT_TRUE(p.setEnabled(true,i,stop,start));
  EXPECT_EQ(0u,r.inits);EXPECT_EQ(0u,r.stops);
  for(unsigned cycle=0;cycle<5;++cycle) {
    p.setEnabled(false,cycle*2000,stop,start);p.setEnabled(false,cycle*2000+1,stop,start);
    EXPECT_FALSE(p.ready());p.setEnabled(true,cycle*2000+2,stop,start);
    p.setEnabled(true,cycle*2000+3,stop,start);EXPECT_TRUE(p.ready());
  }
  EXPECT_EQ(5u,r.inits);EXPECT_EQ(5u,r.stops);
}
TEST(RadioRecovery, ReturningToLowPowerCancelsFailedResumeAndRetryState) {
  ColdRadio r;RadioPowerRecovery p;
  auto stop=[&](){r.powerOff();};auto start=[&](){return r.restore();};
  p.setEnabled(false,0,stop,start);r.fail_init=true;p.setEnabled(true,1,stop,start);
  p.setEnabled(false,2,stop,start);EXPECT_FALSE(p.ready());EXPECT_EQ(2u,r.stops);
  r.fail_init=false;EXPECT_TRUE(p.setEnabled(true,3,stop,start));EXPECT_TRUE(p.ready());
}
TEST(RadioRecovery, RetryDeadlineSurvivesMillisRollover) {
  RadioPowerRecovery p;unsigned attempts=0;
  auto stop=[](){};auto start=[&](){return ++attempts>1;};
  p.setEnabled(false,0,stop,start);EXPECT_FALSE(p.setEnabled(true,0xffffff00u,stop,start));
  EXPECT_FALSE(p.setEnabled(true,743,stop,start));EXPECT_EQ(1u,attempts);
  EXPECT_TRUE(p.setEnabled(true,744,stop,start));EXPECT_EQ(2u,attempts);
}
TEST(RadioRecovery, ChargerExitAndEmergencyUseSameRecoveryWithoutChangingSavedPolicy) {
  using Coordinator=zen::PeripheralPowerCoordinator;
  Coordinator c;ColdRadio r;RadioPowerRecovery p;
  c.requests().radio_on=true;
  auto apply=[&](uint32_t now){auto t=c.transition();p.setEnabled(t.target.radio_on,now,[&](){r.powerOff();},[&](){return r.restore();});c.markApplied(t.target);};
  c.restrictions().low_power=true;apply(0);EXPECT_FALSE(p.ready());
  c.restrictions().emergency=true;apply(1);EXPECT_TRUE(p.ready());
  c.restrictions().emergency=false;apply(2);EXPECT_FALSE(p.ready());
  c.restrictions().low_power=false;apply(3);EXPECT_TRUE(p.ready());
  EXPECT_TRUE(c.requests().radio_on);EXPECT_EQ(2u,r.inits);
}
int main(int argc,char**argv) {::testing::InitGoogleTest(&argc,argv);return RUN_ALL_TESTS();}
