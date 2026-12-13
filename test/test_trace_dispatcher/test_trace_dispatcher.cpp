#include <gtest/gtest.h>
#include <Dispatcher.h>
#include <helpers/StaticPoolPacketManager.h>
struct Clock:mesh::MillisecondClock { unsigned long now=100;unsigned long getMillis() override{return now;} };
struct Radio:mesh::Radio {
  bool busy=false,complete=false,reject=false;
  unsigned sends=0;
  int recvRaw(uint8_t*,int) override{return 0;}
  uint32_t getEstAirtimeFor(int) override{return 100;}
  float packetScore(float,int) override{return 1;}
  bool startSendRaw(const uint8_t*,int) override{++sends;return !reject;}
  bool isSendComplete() override{return complete;}
  void onSendFinished() override{complete=false;}
  bool isInRecvMode() const override{return true;}
  bool isReceiving() override{return busy;}
};
struct Dispatch:mesh::Dispatcher {
  unsigned starts=0,completed=0,failed=0;uint32_t started_at=0;mesh::Packet* started=nullptr;
  Dispatch(Radio& radio,Clock& clock,StaticPoolPacketManager& pool):Dispatcher(radio,clock,pool){}
  mesh::DispatcherAction onRecvPacket(mesh::Packet*) override{return ACTION_RELEASE;}
  void onTxStarted(mesh::Packet* p,uint32_t now) override{++starts;started_at=now;started=p;}
  void logTx(mesh::Packet*,int) override{++completed;}
  void logTxFail(mesh::Packet*,int) override{++failed;}
  bool queued(mesh::Packet* p) const{return isQueuedPacket(p);}
  bool cancel(mesh::Packet* p){return cancelQueuedPacket(p);}
  mesh::Packet* submit(uint32_t delay=0) {
    auto p=obtainNewPacket();p->header=ROUTE_TYPE_DIRECT|(PAYLOAD_TYPE_ACK<<PH_TYPE_SHIFT);
    p->payload_len=4;p->path_len=0;memset(p->payload,0,4);sendPacket(p,0,delay);return p;
  }
};
TEST(TraceDispatcher, TxHookUsesActualStartAndExcludesScheduledWait) {
  Radio radio;Clock clock;StaticPoolPacketManager pool(4);Dispatch mesh(radio,clock,pool);mesh.begin();
  auto packet=mesh.submit(500);clock.now=599;mesh.loop();EXPECT_EQ(mesh.starts,0u);
  clock.now=601;mesh.loop();EXPECT_EQ(mesh.starts,1u);EXPECT_EQ(mesh.started_at,601u);EXPECT_EQ(mesh.started,packet);
  EXPECT_FALSE(mesh.queued(packet));EXPECT_FALSE(mesh.cancel(packet)); // in-flight ownership stays with Dispatcher
  radio.complete=true;clock.now=650;mesh.loop();EXPECT_EQ(mesh.completed,1u);EXPECT_EQ(pool.getFreeCount(),4);
}
TEST(TraceDispatcher, CancellationOnlyRemovesRequestedQueuedPacket) {
  Radio radio;Clock clock;StaticPoolPacketManager pool(4);Dispatch mesh(radio,clock,pool);mesh.begin();
  auto a=mesh.submit(1000),b=mesh.submit(1000);
  ASSERT_TRUE(mesh.cancel(a));EXPECT_FALSE(mesh.cancel(a));EXPECT_TRUE(mesh.queued(b));
  EXPECT_EQ(pool.getFreeCount(),3);EXPECT_EQ(pool.getOutboundTotal(),1);
  clock.now=1101;mesh.loop();EXPECT_EQ(mesh.started,b);EXPECT_EQ(mesh.starts,1u);
}
TEST(TraceDispatcher, FailedRadioStartDoesNotCallStartedAndReleasesExactlyOnce) {
  Radio radio;radio.reject=true;Clock clock;StaticPoolPacketManager pool(4);Dispatch mesh(radio,clock,pool);mesh.begin();
  mesh.submit();clock.now=101;mesh.loop();EXPECT_EQ(mesh.starts,0u);EXPECT_EQ(mesh.failed,1u);EXPECT_EQ(pool.getFreeCount(),4);
}
TEST(TraceDispatcher, BusyChannelDoesNotStartTxClockEarly) {
  Radio radio;radio.busy=true;Clock clock;StaticPoolPacketManager pool(4);Dispatch mesh(radio,clock,pool);mesh.begin();
  mesh.submit();clock.now=200;mesh.loop();EXPECT_EQ(mesh.starts,0u);
  radio.busy=false;clock.now=1000;mesh.loop();EXPECT_EQ(mesh.starts,1u);EXPECT_EQ(mesh.started_at,1000u);
}
TEST(TraceDispatcher, StandardConsumerWithoutTxOverrideRetainsBaselineLifecycle) {
  struct Standard:mesh::Dispatcher {
    unsigned completed=0;
    Standard(Radio& r,Clock& c,StaticPoolPacketManager& p):Dispatcher(r,c,p){}
    mesh::DispatcherAction onRecvPacket(mesh::Packet*) override{return ACTION_RELEASE;}
    void logTx(mesh::Packet*,int) override{++completed;}
  };
  Radio radio;Clock clock;StaticPoolPacketManager pool(2);Standard mesh(radio,clock,pool);mesh.begin();
  auto p=mesh.obtainNewPacket();p->header=ROUTE_TYPE_DIRECT|(PAYLOAD_TYPE_ACK<<PH_TYPE_SHIFT);
  p->path_len=0;p->payload_len=4;memset(p->payload,0,4);mesh.sendPacket(p,0);
  clock.now=101;mesh.loop();EXPECT_EQ(radio.sends,1u);
  radio.complete=true;clock.now=150;mesh.loop();EXPECT_EQ(mesh.completed,1u);EXPECT_EQ(pool.getFreeCount(),2);
}
int main(int argc,char** argv){::testing::InitGoogleTest(&argc,argv);return RUN_ALL_TESTS();}

#include "../../examples/companion_radio/zen-overlay/app/zen/RepeaterTraceSession.h"
struct SessionDispatch:mesh::Dispatcher,zen::RepeaterTraceTransport {
  Clock& clock;zen::RepeaterTraceSession trace{*this};uint32_t tags=100;
  mesh::Packet* control=nullptr;
  SessionDispatch(Radio& r,Clock& c,StaticPoolPacketManager& p):Dispatcher(r,c,p),clock(c){}
  uint32_t traceNow()const override{return clock.now;}
  uint32_t traceRandom()override{return ++tags;}
  uint32_t traceDiscoveryTag()override{return ++tags;}
  uint32_t traceAirtime(unsigned)const override{return 100;}
  mesh::Packet* traceQueueDiscovery(const uint8_t*,uint32_t tag)override {
    control=obtainNewPacket();if(!control)return nullptr;
    control->header=ROUTE_TYPE_FLOOD|(PAYLOAD_TYPE_REQ<<PH_TYPE_SHIFT);control->payload_len=20;control->path_len=0;
    memset(control->payload,0,20);memcpy(control->payload,&tag,4);sendPacket(control,0,0);return control;
  }
  mesh::Packet* traceQueueLoop(const zen::TraceRoute&,uint32_t,uint32_t)override{return nullptr;}
  bool traceCancelQueued(mesh::Packet* packet)override{return cancelQueuedPacket(packet);}
  mesh::DispatcherAction onRecvPacket(mesh::Packet*)override{return ACTION_RELEASE;}
  void onTxStarted(mesh::Packet* packet,uint32_t now)override{trace.txStarted(packet,now);}
  void logTx(mesh::Packet* packet,int)override{trace.txComplete(packet);}
  void logTxFail(mesh::Packet* packet,int)override{trace.txFailed(packet,clock.now);}
};
TEST(TraceDispatcher, RealSessionReceivesFullDiscoveryWindowAfterBusyQueueAndTxCompletion) {
  Radio radio;Clock clock;StaticPoolPacketManager pool(4);SessionDispatch d(radio,clock,pool);d.begin();
  const uint8_t target[32]={1};ASSERT_TRUE(d.trace.start(target,true,1));d.trace.tick();
  uint32_t tag;memcpy(&tag,d.control->payload,4);radio.busy=true;clock.now=1000;d.trace.tick();d.loop();
  EXPECT_EQ(radio.sends,0u);radio.busy=false;clock.now=2000;d.trace.tick();d.loop();
  EXPECT_EQ(d.trace.phase(),zen::RepeaterTraceSession::DISCOVERY_TX);
  radio.complete=true;clock.now=2500;d.trace.tick();d.loop();
  EXPECT_EQ(d.trace.phase(),zen::RepeaterTraceSession::DISCOVERY_WAIT);
  clock.now=5599;d.trace.tick();EXPECT_TRUE(d.trace.pathResponse(target,tag,nullptr,0));
  EXPECT_EQ(d.trace.phase(),zen::RepeaterTraceSession::SETTLING);EXPECT_EQ(pool.getFreeCount(),4);
}
TEST(TraceDispatcher, ExhaustedSharedQueueBudgetCancelsBeforeDispatcherCanStartExpiredWork) {
  Radio radio;Clock clock;StaticPoolPacketManager pool(4);SessionDispatch d(radio,clock,pool);d.begin();
  const uint8_t target[32]={1};ASSERT_TRUE(d.trace.start(target,true,1));d.trace.tick();
  clock.now+=8000;d.trace.tick();d.loop();EXPECT_FALSE(d.trace.active());
  EXPECT_EQ(radio.sends,0u);EXPECT_EQ(pool.getFreeCount(),4);
}

#include "../../examples/companion_radio/zen-overlay/app/zen/RadioPowerRecovery.h"
struct ResumableRadio:Radio {
  bool chip_ready=true,listening=false,incoming=false,fail_init=false;
  unsigned initializations=0,reads=0;
  bool std_init(int*) { ++initializations;chip_ready=!fail_init;return chip_ready; }
  void begin() override { listening=false; }
  void powerOff() { chip_ready=false;listening=false;complete=false; }
  void setParams(float,float,uint8_t,uint8_t) {}
  void setTxPower(int8_t) {}
  bool setRxBoostedGainMode(bool) { return chip_ready; }
  bool startSendRaw(const uint8_t* b,int len) override { return chip_ready && Radio::startSendRaw(b,len); }
  bool isInRecvMode() const override { return listening; }
  int recvRaw(uint8_t* bytes,int len) override {
    if(!chip_ready)return 0;
    listening=true;
    if(!incoming || len<6)return 0;
    incoming=false;++reads;bytes[0]=ROUTE_TYPE_DIRECT|(PAYLOAD_TYPE_ACK<<PH_TYPE_SHIFT);
    bytes[1]=0;memset(bytes+2,0,4);return 6;
  }
};
TEST(TraceDispatcher, ResumeRestoresTransmitReceiveAndPreservesPoolQueueAndStatistics) {
  ResumableRadio radio;Clock clock;StaticPoolPacketManager pool(4);Dispatch d(radio,clock,pool);d.begin();
  d.submit();clock.now=101;d.loop();radio.complete=true;clock.now=151;d.loop();
  ASSERT_EQ(1u,d.completed);ASSERT_EQ(4,pool.getFreeCount());
  auto queued=d.submit();auto budget=d.getRemainingTxBudget();
  zen::RadioPowerRecovery power;
  auto stop=[&](){radio.powerOff();};
  auto start=[&](){return zen::RadioPowerRecovery::restore([&](){return radio.std_init(nullptr);},radio,true,[&](){radio.setParams(916.575f,62.5f,7,7);radio.setTxPower(22);});};
  power.setEnabled(false,clock.now,stop,start);clock.now=5000;
  ASSERT_FALSE(power.ready());EXPECT_TRUE(d.queued(queued));EXPECT_EQ(3,pool.getFreeCount());
  ASSERT_TRUE(power.setEnabled(true,clock.now,stop,start));
  EXPECT_EQ(1u,d.getNumSentDirect());EXPECT_EQ(budget,d.getRemainingTxBudget());
  EXPECT_TRUE(d.queued(queued));d.loop();EXPECT_EQ(2u,radio.sends);
  radio.complete=true;clock.now+=50;d.loop();EXPECT_EQ(4,pool.getFreeCount());
  radio.incoming=true;++clock.now;d.loop();EXPECT_EQ(1u,radio.reads);EXPECT_TRUE(radio.listening);
  EXPECT_EQ(2u,d.getNumSentDirect());EXPECT_EQ(1u,d.getNumRecvDirect());
}
TEST(TraceDispatcher, ColdSleepDuringTransmitTimesOutOriginalThenAllowsFreshTraffic) {
  ResumableRadio radio;Clock clock;StaticPoolPacketManager pool(4);Dispatch d(radio,clock,pool);d.begin();
  d.submit();clock.now=101;d.loop();ASSERT_EQ(1u,radio.sends);
  zen::RadioPowerRecovery power;auto stop=[&](){radio.powerOff();};
  auto start=[&](){return zen::RadioPowerRecovery::restore([&](){return radio.std_init(nullptr);},radio,false,[](){});};
  power.setEnabled(false,102,stop,start);clock.now=5000;
  ASSERT_TRUE(power.setEnabled(true,clock.now,stop,start));d.loop();EXPECT_EQ(1u,d.failed);
  EXPECT_EQ(4,pool.getFreeCount());d.submit();++clock.now;d.loop();EXPECT_EQ(2u,radio.sends);
  radio.complete=true;clock.now+=50;d.loop();EXPECT_EQ(4,pool.getFreeCount());EXPECT_EQ(1u,d.completed);
}
