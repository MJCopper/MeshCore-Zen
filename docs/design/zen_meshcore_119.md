# MeshCore 1.19 integration

Zen v2.2.67 uses the official `companion-v1.19.0` release at
`a2921870ce519bc05db29e1a8aa6d717ba19624c`. Shared source, baseline preferences,
companion storage, hardware variants and RadioLib 7.8.1 come from that release.
The baseline checker reconstructs the previously reviewed transport and RTC
extensions against this release; their permitted scope has not expanded.

The application overlay follows the relocated `CompanionNodePrefs` header and
adapts the new `BaseChatMesh::savePrefs()` callback to Zen's result-returning
`saveAllPrefs()` method. New baseline fields participate in save change detection.
Existing Zen tagged settings and frozen legacy migrations retain their formats.
BLE naming, short channel-message validation and boot-safe contact notifications
follow the updated companion application. Zen retains its own UI and timezone
policy; stock `ui.*` commands are not exposed as ineffective Zen settings.
The manifest records upstream UI counterpart moves explicitly.

GPS commands use the upstream parser through an adapter that stages saved intent;
Zen's existing power coordinator applies it. Read-only queries do not power the
receiver or save settings. Acquisition windows remain controlled by Zen GPS mode:
`gps firstfix` reports that policy, edits return an explicit error, and the
provider reports upstream's unsupported response for `gps once`. Zen's existing
manual acquisitions and time-sync actions remain available through its UI.
The provider retains Zen freshness and scheduling, with padded parser storage,
checked UTC conversion, and complete fresh sentences required to update a fix.

The E-ink refresh hook services radio, interfaces and sensors during panel waits.
It has a recursion guard and does not run the UI loop from inside the renderer.

Automated validation includes both Zen display builds, the standard Wio companion
build, baseline drift checks, legacy and current settings round trips, existing
native suites, and real MicroNMEA parser tests with host GPIO/RTC boundaries.
Physical boot, BLE client, RF, GPS and panel acceptance still require devices.
