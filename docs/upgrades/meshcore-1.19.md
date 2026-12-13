# MeshCore 1.19 archiver integration

Upstream baseline: `a2921870ce519bc05db29e1a8aa6d717ba19624c`, shared by
the official `companion-v1.19.0`, `repeater-v1.19.0` and
`room-server-v1.19.0` release tags. Integration date: 13 December 2026
(Australia/Sydney).

This update applies only to `meshcore/archiver`. The previous branch state is
retained locally as `backup/pre-1.19-archiver`. The archive firmware and README
both report MeshCore `v1.19.0`; Zen firmware and display targets are outside
this branch's scope.

## Integration

The complete upstream release is merged, including RadioLib 7.8.1, updated
radio and GPS preferences, UTF-8 validation of room commands, CLI reply echo
protection, separate request replay timestamps, and safer ACL allocation when
all available entries are administrators.

The archive retains its Public-channel decoder, volatile 256-message RAM ring,
login-time snapshot boundary, direct/one-hop full history and multi-hop
20-message limit. Guest access remains read-only, all direct room posts remain
disabled, and newly received Public messages do not trigger client pushes.
Startup still forces forwarding off and permits read-only logins.

The native radio-preference test now imports the upstream preference header
from `src/helpers/CompanionNodePrefs.h`. The forced native target mock is
guarded for C++ so the new upstream contact-slot tests can compile the C
Ed25519 implementation without injecting C++ declarations or libc conflicts.
The contact-slot suite uses the already-linked production `StrHelper::strncpy`
instead of defining a duplicate test implementation.

## Validation

| Check | Result |
| --- | --- |
| Native and KISS tests | 102/102 passed across 11 suites |
| `Xiao_nrf52_archiver` release build | Passed; RAM 77,028/235,520 bytes (32.7%), flash 358,536/811,008 bytes (44.2%) |
| `Xiao_nrf52_room_server` boundary build | Passed |
| Archive UF2 | Passed; 1,401 blocks, nRF52840 family `0xADA52840`, embedded `v1.19.0` |
| Archive DFU ZIP | Integrity and application manifest passed |
| Documentation | Strict MkDocs build passed |
| Shared production sources under `src/` | Identical to the upstream 1.19.0 release |

The [artifact record](meshcore-1.19-artifacts.json) contains SHA-256 checksums
for the archive ELF, HEX, DFU ZIP and UF2, plus UF2 validation details.
Validation output is retained in the [test log](validation/meshcore-1.19-tests.log),
[build log](validation/meshcore-1.19-build.log) and
[documentation log](validation/meshcore-1.19-docs.log).

Hardware flashing, RF interoperability, saved-device preference migration,
and extended operation on a physical XIAO have not been tested.

The timestamp-overflow and ACL/session-index issues identified in the earlier
archiver review remain existing limitations; this baseline update preserves
archive behavior and does not resolve those independent issues.

## Building

```sh
pio test -e native -e native_kiss_modem
pio run -e Xiao_nrf52_archiver
pio run -e Xiao_nrf52_archiver -t create_uf2
pio run -e Xiao_nrf52_room_server
```

The flashable archive is `.pio/build/Xiao_nrf52_archiver/firmware.uf2`.
History is cleared when the archive reboots after flashing.
