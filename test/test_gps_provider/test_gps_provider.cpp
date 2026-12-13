#include <gtest/gtest.h>
#include <string>
#include "../../examples/companion_radio/zen-overlay/src/helpers/sensors/MicroNMEALocationProvider.h"
#include "../../examples/companion_radio/zen-overlay/app/zen/GpsCommandAdapter.h"
#include <helpers/CompanionNodePrefs.h>

// The abstract upstream base declares this hardware hook out of line.
void LocationProvider::sendSentence(const char*) {}

class GpsStream:public Stream {
  std::string data;
  size_t at=0;
public:
  void sentence(const char* body) {
    unsigned crc=0;for(auto p=body;*p;++p)crc^=uint8_t(*p);
    char suffix[8];snprintf(suffix,sizeof(suffix),"*%02X\r\n",crc);
    data+="$";data+=body;data+=suffix;
  }
  void raw(const char* text) { data+=text; }
  int available() override { return data.size()-at; }
  int read() override { return at<data.size()?uint8_t(data[at++]):-1; }
  int peek() override { return at<data.size()?uint8_t(data[at]):-1; }
};
class GpsClock:public mesh::RTCClock {
public:
  uint32_t now=0;unsigned writes=0;
  uint32_t getCurrentTime() override { return now; }
  void setCurrentTime(uint32_t t) override { now=t;++writes; }
};
TEST(GpsProvider, FirstRealSentenceCreatesFreshFixAndCachedFixExpires) {
  g_mock_millis=1000;GpsStream stream;MicroNMEALocationProvider gps(stream);
  gps.begin();gps.reset();
  EXPECT_FALSE(gps.isValid());
  stream.sentence("GPGGA,123519.00,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,");
  gps.loop();char diag[180];gps.formatDiagnostics(diag,sizeof(diag));ASSERT_TRUE(gps.isValid())<<diag;EXPECT_EQ(1u,gps.fixSequence());
  EXPECT_EQ(1000u,gps.fixReceivedMs());EXPECT_EQ(8,gps.satellitesCount());
  g_mock_millis+=5000;gps.loop();EXPECT_FALSE(gps.isValid());
  EXPECT_TRUE(gps.hasValidFix());EXPECT_EQ(5u,gps.getLastFixAge());
  gps.reset();EXPECT_FALSE(gps.isValid());
}
TEST(GpsProvider, MalformedDateCannotSetClockAndValidDateSyncs) {
  g_mock_millis=1000;GpsStream stream;GpsClock clock;MicroNMEALocationProvider gps(stream,&clock);
  gps.begin();gps.reset();
  for(unsigned i=0;i<5;++i) {
    stream.sentence("GPRMC,123519.00,A,4807.038,N,01131.000,E,022.4,084.4,139926,003.1,W");
    gps.loop();g_mock_millis+=1100;
  }
  EXPECT_EQ(0u,clock.writes);EXPECT_EQ(0,gps.getTimestamp());
  for(unsigned i=0;i<5;++i) {
    stream.sentence("GPRMC,123519.00,A,4807.038,N,01131.000,E,022.4,084.4,131226,003.1,W");
    gps.loop();g_mock_millis+=1100;
  }
  EXPECT_GT(clock.writes,0u);EXPECT_GT(clock.now,1797000000u);
}
TEST(GpsProvider, TruncatedLongAndBadChecksumSentencesDoNotCreateFix) {
  g_mock_millis=1000;GpsStream stream;MicroNMEALocationProvider gps(stream);gps.begin();gps.reset();
  stream.raw("$GPGGA,123519.00,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*00\r\n");
  stream.sentence("GPGGA,");stream.sentence(std::string(120,'X').c_str());gps.loop();
  EXPECT_FALSE(gps.isValid());EXPECT_EQ(0u,gps.fixSequence());
  gps.stop();EXPECT_FALSE(gps.isActive());EXPECT_FALSE(gps.isGpsOn());
}
class Policy:public zen::GpsService {
public:
  Status status;unsigned changes=0;
  void onUserDisplayWake() override {}
  bool getAdaptiveRetry(uint32_t&) const override { return false; }
  bool applyConfiguration(const Configuration&) override { ++changes;return true; }
  bool setPowerClaim(bool,Purpose) override { ++changes;return true; }
  Status runtimeStatus() const override { return status; }
  bool takeEvent(Event&) override { return false; }
};
TEST(GpsCommands, UpstreamCommandsChangeIntentWithoutPoweringGpsOutsideCoordinator) {
  GpsStream stream;MicroNMEALocationProvider gps(stream);Policy policy;NodePrefs prefs;
  zen::GpsCommandAdapter adapter(gps,policy);char reply[180]={};
  ASSERT_TRUE(prefs.getGpsPrefs()->handleCommand("gps on",adapter,reply));EXPECT_STREQ("OK",reply);
  EXPECT_TRUE(prefs.gps_enabled);EXPECT_FALSE(gps.isGpsOn());EXPECT_EQ(0u,policy.changes);
  ASSERT_TRUE(prefs.getGpsPrefs()->handleCommand("gps period 15m",adapter,reply));EXPECT_STREQ("OK",reply);
  EXPECT_EQ(900u,prefs.gps_period);EXPECT_FALSE(gps.isGpsOn());
  ASSERT_TRUE(prefs.getGpsPrefs()->handleCommand("gps off",adapter,reply));EXPECT_FALSE(prefs.gps_enabled);
  EXPECT_FALSE(gps.isGpsOn());EXPECT_EQ(0u,policy.changes);
  ASSERT_TRUE(prefs.getGpsPrefs()->handleCommand("gps once",adapter,reply));
  EXPECT_STREQ("Error, gps once not supported",reply);EXPECT_FALSE(gps.isGpsOn());
}
TEST(GpsCommands, ScheduledWaitingStatusReflectsZenPolicyAndQueriesNeverDirtyPreferences) {
  GpsStream stream;MicroNMEALocationProvider gps(stream);Policy policy;NodePrefs prefs;
  prefs.gps_enabled=1;prefs.gps_period=900;policy.status.configured=true;
  zen::GpsCommandAdapter adapter(gps,policy);char reply[180]={};prefs.clearDirty();
  ASSERT_TRUE(prefs.getGpsPrefs()->handleCommand("gps",adapter,reply));
  EXPECT_NE(nullptr,strstr(reply,"on, waiting"));EXPECT_NE(nullptr,strstr(reply,"periodic (900s)"));
  EXPECT_FALSE(prefs.isDirty());EXPECT_FALSE(gps.isGpsOn());EXPECT_EQ(0u,policy.changes);
}
int main(int argc,char**argv) { ::testing::InitGoogleTest(&argc,argv);return RUN_ALL_TESTS(); }
