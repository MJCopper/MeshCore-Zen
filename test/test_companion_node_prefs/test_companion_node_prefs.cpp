#include <gtest/gtest.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <Stream.h>

#include <helpers/CompanionNodePrefs.h>

class ReplayStream : public Stream {
  const char* _text;
  int _pos = 0;
  int _len;

public:
  explicit ReplayStream(const char* text) : _text(text), _len(strlen(text)) { }

  int available() override { return _len - _pos; }
  int read() override { return _pos < _len ? _text[_pos++] : -1; }
  int peek() override { return _pos < _len ? _text[_pos] : -1; }
};

class CaptureStream : public Stream {
  std::string _text;

  size_t emit(long long value) {
    char text[24];
    int length = snprintf(text, sizeof(text), "%lld", value);
    return write(reinterpret_cast<const uint8_t*>(text), length);
  }

public:
  size_t write(uint8_t value) override {
    _text.push_back(static_cast<char>(value));
    return 1;
  }

  size_t write(const uint8_t* buffer, size_t size) override {
    _text.append(reinterpret_cast<const char*>(buffer), size);
    return size;
  }

  size_t print(unsigned char value, int = DEC) override { return emit(value); }
  size_t print(int value, int = DEC) override { return emit(value); }
  size_t print(unsigned int value, int = DEC) override { return emit(value); }
  size_t print(long value, int = DEC) override { return emit(value); }
  size_t print(unsigned long value, int = DEC) override { return emit(value); }
  size_t print(long long value, int = DEC) override { return emit(value); }
  size_t print(unsigned long long value, int = DEC) override { return emit(value); }

  size_t print(double value,int precision=2) override {
    char text[48];int n=snprintf(text,sizeof(text),"%.*f",precision,value);
    return write(reinterpret_cast<const uint8_t*>(text),n);
  }
  const std::string& text() const { return _text; }
};

TEST(CompanionNodePrefs, RxGainSettingsRoundTripIndependently) {
  NodePrefs saved;
  saved.rx_boosted_gain = 0;
  saved.radio_fem_rxgain = 1;
  saved.radio_fem_txgain = 0;

  CaptureStream output;
  ASSERT_TRUE(saved.saveSerial(output));
  EXPECT_NE(std::string::npos, output.text().find("rxgain:0"));
  EXPECT_NE(std::string::npos, output.text().find("fem_rxgain:1"));
  EXPECT_NE(std::string::npos, output.text().find("fem_txgain:0"));

  ReplayStream input("{radio:{rxgain:1,fem_rxgain:0,fem_txgain:1}}");
  NodePrefs loaded;
  loaded.rx_boosted_gain = 0;
  loaded.radio_fem_rxgain = 1;
  loaded.radio_fem_txgain = 0;

  ASSERT_TRUE(loaded.loadSerial(input));
  EXPECT_EQ(1, loaded.rx_boosted_gain);
  EXPECT_EQ(0, loaded.radio_fem_rxgain);
  EXPECT_EQ(1, loaded.radio_fem_txgain);
}


TEST(CompanionNodePrefs119, LegacyGpsAndTimezoneLoadWithSafeNewDefaults) {
  ReplayStream input("{name:\"Existing\",gps:{en:1,int:900,adv_loc:1},comp:{tz_offset:10}}");
  NodePrefs prefs;ASSERT_TRUE(prefs.loadSerial(input));
  EXPECT_EQ(1,prefs.gps_enabled);EXPECT_EQ(900u,prefs.gps_interval);
  EXPECT_FLOAT_EQ(10.0f,prefs.tz_offset);EXPECT_EQ(0u,prefs.gps_period);
  EXPECT_EQ(-1,prefs.gps_first_fix);EXPECT_EQ(-1,prefs.gps_fence);
  EXPECT_EQ(1,prefs.gps_guard);EXPECT_STREQ("",prefs.ble_name);EXPECT_FLOAT_EQ(0,prefs.adc_multiplier);
}
TEST(CompanionNodePrefs119, NewBaselineSettingsRoundTripIncludingFractionalTimezone) {
  NodePrefs saved;strcpy(saved.node_name,"Zen");strcpy(saved.ble_name,"Zen BLE");
  saved.tz_offset=10.75f;saved.adc_multiplier=1.234f;saved.gps_enabled=1;
  saved.gps_period=900;saved.gps_first_fix=3600;saved.gps_fence=1500;saved.gps_guard=0;
  CaptureStream output;ASSERT_TRUE(saved.saveSerial(output));
  ReplayStream input(output.text().c_str());NodePrefs loaded;ASSERT_TRUE(loaded.loadSerial(input));
  EXPECT_STREQ("Zen BLE",loaded.ble_name);EXPECT_FLOAT_EQ(10.75f,loaded.tz_offset);
  EXPECT_FLOAT_EQ(1.234f,loaded.adc_multiplier);EXPECT_EQ(900u,loaded.gps_period);
  EXPECT_EQ(3600,loaded.gps_first_fix);
#ifdef GPS_GUARD
  EXPECT_EQ(1500,loaded.gps_fence);EXPECT_EQ(0,loaded.gps_guard);
#else
  EXPECT_EQ(-1,loaded.gps_fence);EXPECT_EQ(1,loaded.gps_guard);
#endif
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
