# Radio recovery after Low Power

Zen v2.2.68 restores the SX1262 using the same `std_init(&SPI)` hardware setup
used at boot. The baseline wrapper's `powerOff()` enters cold sleep, which loses
chip configuration; its `begin()` only resets wrapper software and interrupts.
Reapplying frequency, bandwidth, SF, CR and TX power alone was insufficient.

On exit from Low Power, or entry to Emergency mode, Zen restores hardware,
wrapper interrupts, saved RF parameters, TX power, CAD and RX gain in that order.
The baseline dispatcher then resumes its receive/transmit loop. Its pool, queued
packets, statistics and airtime budget are preserved. A transmission interrupted
by power-down follows the dispatcher's existing timeout/release path.

Hardware readiness is independent of the requested power mode. Failed chip
initialization or RX-gain restoration keeps radio operations unavailable. The
application loop retries at most once per second without requiring another UI
event. Returning to Low Power cancels pending recovery. Readiness and retry state
use eight bytes of RAM, with no allocation or flash persistence.

Native tests cover cold-sleep register loss, saved settings, initialization and
RX-gain failures, retry boundaries and clock rollover, repeated cycles, Emergency
transitions, and real dispatcher queue/pool/statistics ownership and TX/RX after
recovery. Physical charger-triggered recovery still requires testing on a device.
