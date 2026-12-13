# Sensor upgrade to MeshCore 1.19

Validated 13 December 2026 (Australia/Sydney). Sensor release:
`v1.19.0-sensor.1`.

## Baseline and recovery

Merged official release commit `a2921870ce519bc05db29e1a8aa6d717ba19624c`.
The official `companion-v1.19.0`, `repeater-v1.19.0` and
`room-server-v1.19.0` tags all resolve to that commit. This deliberately uses the
released baseline rather than later upstream development commits.

The original sensor tip is retained as `backup/sensor-pre-1.19-2026-12-13`
(`dcc51533`). Only `meshcore/sensor` is upgraded. Other product branches are
unchanged. No remote push or hardware flashing was performed.

## Integration and feature preservation

- Retained the BME680 sampling/cache, air-quality calibration and warm-up,
  altitude adjustment, public/#hillvue bot, rate limits, multipart delivery,
  management policy and fixed leaf operation.
- Retained targeted and requester traces, averaged link SNR, frozen destination
  acknowledgements, bounded timing/retries, guest discovery, advert fallback,
  scoped route history/cache, cancellation and late-response ownership.
- Retained optional locally originated multi-flood, its default-off setting,
  independent persistent configuration, exact-packet copies, packet-pool limits,
  radio/scope invalidation and trace deadline/cancellation hooks.
- Integrated 1.19 transient shared-login ACL handling. Custom sensor guests are
  transient, while authenticated admins explicitly clear the transient flag so
  their existing persistence continues to work. Shared sessions cannot evict
  saved clients. The ACL's on-disk contact format remains unchanged.
- Updated the production repeater authentication helper and network simulation
  to 1.19 shared roles, optional read-only password and independent request/login
  replay clocks. Trace request timestamps continue to use monotonic RTC values.
- Integrated GPS movement subscriptions and shared-login location restrictions,
  retaining complete-record bounds checks and one-byte half-percent humidity.
  GPS thresholds require a complete nine-byte slot containing the four-byte
  distance threshold expected by upstream.
- Adopted upstream UI file moves and signatures, CompanionNodePrefs relocation,
  CLI fixes, reply echo/UTF-8 checks, GPS preferences and RadioLib 7.8.1.
  LocationProvider explicitly includes Arduino.h for its new millis() use.
- Updated the pinned sensor boundary contract and current release documentation.
  Standard sensor entry point and environmental driver match upstream exactly.

## Validation

| Check | Result |
| --- | --- |
| Native, native_sensor and native_kiss_modem | 834/834 passed |
| Sensor AddressSanitizer | 598/598 passed |
| Sensor boundary contract | Passed against 1.19 release |
| Five firmware targets, buildprog and create_uf2 | All passed |
| Default sensor build/size check | Passed |
| Strict MkDocs build | Passed; existing FAQ anchor INFO notice |
| AST-only graphify update | Passed; 10,301 nodes and 19,517 edges |
| All five UF2 and application-only Nordic DFU ZIPs | Version, board, CRC and structure verified |

Firmware targets: `Xiao_nrf52_bme680_sensor`, `Xiao_nrf52_sensor_baseline`,
`Xiao_nrf52_companion_radio_usb`, `Xiao_nrf52_repeater`,
`Xiao_nrf52_room_server`.

Sensor resources: **47,692 / 235,520 bytes RAM (20.2%)**;
**423,572 / 811,008 bytes flash (52.2%)**. Compared with the previous recorded
multi-flood release: +240 bytes RAM and +12,776 bytes flash.

Regression additions cover shared-login eviction protection, independent login
and request replay clocks, and complete GPS movement threshold records. Upstream
empty-contact security tests use the native environment's compiled Dispatcher
and string helper rather than defining duplicate copies. The host target header
now guards C++ declarations when compiling the newly exercised C crypto library.

The initial runs exposed moved-header/test-helper integration issues and the
host's missing AddressSanitizer runtime. These were corrected before the clean
runs above. A matching Fedora runtime was extracted under `/tmp` without changing
system packages; leak detection was disabled, as in the existing project CI.
AddressSanitizer error detection remained enabled.

Clean logs: `/tmp/sensor-1.19-regression.log`,
`/tmp/sensor-1.19-asan-final.log`, `/tmp/sensor-1.19-builds-final.log`,
`/tmp/sensor-1.19-size.log`, `/tmp/sensor-1.19-docs.log`,
`/tmp/sensor-1.19-graphify.log`.

## Firmware and hardware acceptance

OTA ZIP:
`.pio/build/Xiao_nrf52_bme680_sensor/MeshCore_BME680_Sensor_1.19_OTA_2026-12-13.zip`

SHA-256: `136978a39298d0a3c7a362315c203fb0d8f90e57a72f5ad90ee4db4570892993`.

All artifact checksums and verification results are in
[sensor-1.19-artifacts.json](sensor-1.19-artifacts.json).

Physical acceptance remains pending: upgrade with retained settings/identity,
BME680 readings and warm-up, companion guest/admin access, public/#hillvue bot,
targeted discovery/trace under Australia Narrow SF7, repeater-advert fallback,
late replies/cancellation, multi-flood modes under congestion and reboot, and
radio/region changes. Automated results do not establish over-air reliability.
