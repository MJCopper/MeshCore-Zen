#pragma once
#include <stdint.h>
#include <ctime>
#include <cstdio>
#include <cstring>
// Host replacement for the RTC hardware library. GPS parsing and range checks
// under test are the production MicroNMEA and MeshCore implementations.
class DateTime {
  uint32_t epoch=0;
public:
  DateTime(uint16_t y,uint8_t m,uint8_t d,uint8_t h,uint8_t n,uint8_t s) {
    std::tm t{};t.tm_year=y-1900;t.tm_mon=m-1;t.tm_mday=d;
    t.tm_hour=h;t.tm_min=n;t.tm_sec=s;epoch=timegm(&t);
  }
  DateTime(const char*,const char*) { epoch=1797120000; }
  uint32_t unixtime() const { return epoch; }
};
