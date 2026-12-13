# Zen feature and build boundaries

[Back to documentation](../index.md)

Zen extends the MeshCore companion firmware without making Zen the default for
every Wio Tracker build. Only `WioTrackerL1_Zen_OLED` and
`WioTrackerL1_Zen_E-INK` define `FIRMWARE_ZEN_BUILD`.

`zen/ZenFeatures.h` owns product feature selection. `zen/ZenCapabilities.h`
derives hardware availability from the board configuration. A hardware macro
can expose a capability, but it cannot enable a Zen feature in a baseline
MeshCore target.

All reusable Zen policy, persistence, messaging, notification, power,
text-entry, remote-operation and time/location modules live under
`examples/companion_radio/zen-overlay/app/zen` and use the `zen` namespace. Hardware-specific
pin, display, bus and peripheral integration remains in the Wio variant and UI
integration layers.

The Zen companion entry point and UI live under
`examples/companion_radio/zen-overlay/app`. Reviewed Wio integration code lives
beside it under `zen-overlay/src` and `zen-overlay/variants`. Zen build include
paths select explicitly named `Zen*` extensions; there are no global forwarding
headers and every other target resolves the unmodified MeshCore implementation.

`ZenUIScreen` derives from MeshCore `UIScreen` and adds Zen's screen lifecycle.
`ZenDisplayDriver` derives from MeshCore `DisplayDriver`; `ZenSH1106Display` and
`ZenGxEPDDisplay` provide the two product renderers. Input and ringtone services
are likewise named `ZenMomentaryButton` and `ZenBuzzer`, so these features do not
masquerade as replacements for baseline classes. `ZenWioTrackerL1Board` derives
from the baseline Wio board and owns only the stable battery-divider behaviour.

Packet dispatch, mesh forwarding, radio drivers, BLE transport, USB transport,
MeshCore `DataStore`, MeshCore `NodePrefs`, the generic sensor contract, RTC discovery and the Wio Arduino variant are
compiled directly from the MeshCore baseline, with the narrowly pinned sensor
Dispatcher extension described below. Zen observes connection state
through the registered baseline interfaces, tracks RTC writes with a decorator,
and applies GPS policy through `zen::GpsService`. None of these services replace
the baseline RF or companion-protocol lifecycle.

The remaining same-path integration files are intentionally limited and listed in
`zen-overlay/build/shadow_manifest.json`, together with the hash of the upstream
file reviewed for that integration. They comprise the companion application
entry points, the GPS provider/manager and Wio target composition. MeshCore does
not currently expose narrower extension seams for these responsibilities.
Adding an unlisted same-path file, restoring a forbidden core shadow, or changing
an upstream counterpart without review fails the boundary check.

`tools/check_zen_baseline.py` verifies the complete shared core, public include
tree, official Wio variants and complete official companion application against
the pinned MeshCore 1.19.0 commit, except the exact reviewed core extensions listed in `tools/zen_baseline_extensions.json`. It also enforces the reviewed integration
manifest and requires Zen to compile baseline `DataStore` directly. Run it
whenever the overlay boundary changes. Update the pinned commit and reviewed
hashes only as part of an intentional upstream baseline update.

Navigation, Remote Bot, Clock Tools, general-purpose GPIO and the removed
location-sharing tools have no feature switches or runtime entry points. Their
old preference fields remain reserved only where required to preserve the
established binary preference layout.

Earlier Zen/Solo preference layouts are intentionally not imported. MeshCore
backup/restore remains responsible for baseline data, while `ZenPrefsCodec`
stores a new independent Zen-only record on external flash.

Changes to these boundaries must verify the native suite, the standard Wio
companion boundary where dependencies are available, and both Zen display
targets. Release artifacts remain scoped to the two Zen environments.

## Reviewed trace transport extension

Repeater Trace deliberately imports the sensor branch's TX-start observer and
queue-only lookup/cancellation capabilities into `src/Dispatcher.h/.cpp`.
Those two files are reconstructed from the pinned MeshCore 1.19.0 release plus
an exact SHA-256-pinned patch that preserves the reviewed transport hooks. They are not broadly
exempted from review. Their default callback is empty and queue cancellation cannot
remove the in-flight packet. A separately pinned one-keyword RTC extension makes `getCurrentTimeUnique()`
virtual; its default implementation is unchanged. Zen supplies a durable
sequencer through its overlay, sharing request ordering with companion traffic
while retaining physical wall time. The checker permits only that exact change
to `src/MeshCore.h`, reconstructed from the pinned baseline. All other baseline invariants and the forbidden
core-shadow list remain enforced. See [trace verification](zen_repeater_trace.md).

The [MeshCore 1.19 integration](zen_meshcore_119.md) records the current release
pin and the reviewed application and hardware adaptations.
