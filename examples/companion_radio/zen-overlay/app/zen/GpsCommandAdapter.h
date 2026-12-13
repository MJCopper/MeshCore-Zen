#pragma once
#include <helpers/SensorManager.h>
#include "GpsService.h"

namespace zen {
// Upstream GPS commands edit saved intent. Zen's power coordinator applies it;
// a remote command must never start hardware outside that coordinator.
class GpsCommandAdapter : public SensorManager {
  class Provider : public LocationProvider {
    LocationProvider& source;
    GpsService& service;
  public:
    Provider(LocationProvider& p,GpsService& s):source(p),service(s){}
    void setGpsOn(bool) override {}
    void setGpsPeriod(uint32_t) override {}
    bool isGpsOn() const override { auto s=service.runtimeStatus();return s.configured||s.receiver_active; }
    bool isActive() override { return service.runtimeStatus().receiver_active; }
    long getLatitude() override { return source.getLatitude(); }
    long getLongitude() override { return source.getLongitude(); }
    long getAltitude() override { return source.getAltitude(); }
    long satellitesCount() override { return source.satellitesCount(); }
    bool isValid() override { return source.isValid(); }
    bool hasValidFix() override { return source.hasValidFix(); }
    LastFix getLastFix() const override { return source.getLastFix(); }
    FixStats getFixStats() const override { return source.getFixStats(); }
    long getTimestamp() override { return source.getTimestamp(); }
    void sendSentence(const char* s) override { source.sendSentence(s); }
    void syncTime() override { source.syncTime(); }
    void reset() override {}
    void begin() override {}
    void stop() override {}
    void loop() override {}
    void formatDiagnostics(char* out,size_t size) override { source.formatDiagnostics(out,size); }
  } provider;
public:
  GpsCommandAdapter(LocationProvider& p,GpsService& s):provider(p,s){}
  LocationProvider* getLocationProvider() override { return &provider; }
};
} // namespace zen
