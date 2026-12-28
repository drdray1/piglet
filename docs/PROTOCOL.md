# JCMK ESP-Now mesh protocol — message types

Piglet's mesh is wire-compatible with the JCMK / Biscuit Pro coordinator family.
All frames begin with the 4-byte magic `ENOW` followed by a 1-byte type. Nodes
forward observations to a single Core, which GPS-stamps and logs them.

## Message types

| Type | Name | Direction | Size | Purpose |
|---|---|---|---|---|
| 1 | `CORE_REQUEST` | Node → Core | 212 | Node looking for a Core |
| 2 | `CORE_REPLY` | Core → Node | 212 | Core acknowledges, pairs |
| 3 | `HEARTBEAT` | Node → Core | 212 | Keep-alive |
| 4 | `TEXT` | Node → Core | 212 | Wi-Fi observation, CSV `BSSID,SSID,AUTH,CH,RSSI,W` |
| 5 | `ADMIN` | Core → Node | varies | Channel/role/transmit-slot assignment |
| 6 | `BLE_OBS` | Node → Core | **212** | BLE observation (Piglet extension) |
| `0x25` | `OTA_BEGIN` | Core → Node | packed | Start a Core-pushed firmware update |
| `0x26` | `OTA_DATA` | Core → Node | packed | One firmware chunk |
| `0x27` | `OTA_ACK` | Node → Core | packed | Cumulative OTA ack / status |

Types 1–4 are unchanged from the upstream JCMK protocol. **Type 5 carries a
backward-compatible Piglet extension** (a trailing `role` byte, see below).
**Type 6 is a Piglet addition** — legacy/third-party Cores (Biscuit Pro, JCMK
C5) dispatch on type with no default case, so they accept the 212-byte length
and silently drop the frame. No interop is broken in any direction.

## Type 5 — `jcmk_admin_msg_t` (channel + role)

Defined in `Arduino Files/Piglet/MeshNode.cpp`, with byte-identical copies in
`PigletNode/PigletNode.ino` and `TDongleC5_Piglet/TDongleC5_Piglet.ino` — keep
all three in sync. The Core sends this to JCMK and marker-confirmed Piglet nodes
at join and on a periodic refresh. Other full-size-frame nodes instead get the
Biscuit role+config pair (type 5 text payload + type 10); see the table below.

| Offset | Field | Type | Notes |
|---|---|---|---|
| 0  | `magic` | `char[4]` | `ENOW` |
| 4  | `type` | `uint8_t` | 5 |
| 5  | `assignment_version` | `uint8_t` | bumped on channel reassignment |
| 6  | `node_index` | `uint8_t` | this node's index |
| 7  | `node_count` | `uint8_t` | active node count |
| 8  | `start_channel_idx` | `uint8_t` | index into the channel table |
| 9  | `end_channel_idx` | `uint8_t` | index into the channel table |
| 10 | `role` | `uint8_t` | **Piglet extension:** 0=both, 1=wifi, 2=ble |

The legacy frame is 10 bytes (no `role`); Piglet's is 11. **Back-compat is
length-guarded both ways:** a Piglet node accepts an admin frame of length ≥ 10
(applies channels) and reads `role` only when length ≥ 11, so a 10-byte frame
from an old/third-party Core leaves the node at its default role (`both`). A
third-party node reading its own 10-byte struct ignores the trailing byte.
Channel fields are applied only when `assignment_version` advances; `role` is
applied unconditionally (idempotent).

> **The length guard needs an UPPER bound too.** Biscuit-style Cores also send
> type 5 as a full-size 212-byte `jcmk_text_msg_t` role frame (below), and that
> frame's `text[0]` lands at offset 10 — exactly this struct's `role` byte — with
> value `1`, which is `NODE_ROLE_WIFI`. A guard of only `len >= 10` therefore
> parses that text frame as an admin frame, pinning the node to Wi-Fi-only
> (silently disabling its BLE) and taking garbage channel indices from the
> `counter`/`len` bytes. Guard with `len >= 10 && len <= sizeof(...)` so only
> genuine 10/11-byte admin frames are accepted. All three firmwares do this.
> Role is set per-node from the Core's
`/wardriver.cfg` (`node.<MAC>=wifi|ble|both`); editing it requires a Core reboot.

**Which path a Piglet-family node takes (since the v2.635 sync).** Every
Piglet-family node sends full-size (212-byte) `CORE_REQUEST`/`TEXT`/`HEARTBEAT`
frames, so the Core's size heuristic sets `isBiscuit`. What decides the path is
whether the node also carries the `PIGLET1` marker (below):

| Node | Marker | Core sends | Role arrives via |
|---|:-:|---|---|
| Main Piglet firmware, T-Dongle | ✅ | binary type-5 admin (11 bytes) | `role` byte |
| PigletNode | ❌ | Biscuit pair: type-5 text + type-10 `MSG_CONFIG_UPDATE` | `;role=` token |
| Real Biscuit node | ❌ | Biscuit pair | — (ignores the unknown key) |
| Real JCMK node (short frames) | ❌ | binary type-5 admin | — (reads its own 10 bytes) |

`isPiglet` wins over `isBiscuit` because only the binary admin frame carries the
transmit-slot fields and the role byte. On the Biscuit path the Core appends
`;role=wifi|ble|both` to the type-10 `channels=...;dwell=...` string; all three
firmwares parse it (`role=` token, value terminated by `;` or end), so a
marker-carrying node still gets its role from an older Piglet Core that
classifies it as Biscuit. Both routes set the same node-side role and are
idempotent.

A node acks the Biscuit pair with type 15 (after the type-5 text frame) and
type 11 (after type 10). That is upstream's plain-reply Biscuit handshake; a
Piglet Core ignores both.

## Piglet marker and transmit slots (upstream v2.62)

`CORE_REQUEST`, `CORE_REPLY` and `HEARTBEAT` carry the 7-byte text `PIGLET1`
from the main firmware and the T-Dongle. Since upstream v3.02 the marker is
followed by a 1-byte board type and a fixed-width firmware version so a Core
can push the matching OTA image. Third-party peers never read that payload.
When **both** ends have seen the marker:

- the node sends `HEARTBEAT`, `TEXT` and `BLE_OBS` **unicast** to the Core (real
  link-layer ACK/retry) instead of broadcast;
- the Core numbers its marker-confirmed nodes and puts each one's slot in the
  admin frame's `node_index` / `node_count` bytes. A node buffers Wi-Fi results
  and sends them only inside its own 200 ms slot of the repeating cycle, timed
  from the Core's last heartbeat/admin. `BLE_OBS` frames are not slot-buffered;
  they go out when the BLE window closes.

A node first seen via a `TEXT` or `BLE_OBS` frame is registered without the
marker and upgraded on its next heartbeat, at which point the Core re-sends
assignments. A node that hears nothing from its Core for 30 s drops the pairing
and searches again.

## Type 6 — `jcmk_ble_obs_msg_t` (frozen, 212 bytes)

Defined in `Arduino Files/Piglet/JcmkBle.h`, copied into `PigletNode/` and
`TDongleC5_Piglet/`. Sent by any Piglet node scanning BLE (main sketch node mode,
PigletNode, T-Dongle node mode); received and logged by any Piglet Core (main
sketch or T-Dongle). **Do not reorder or resize existing
fields** — append only, via the `_pad` block, and shrink `_pad` to match so the
total stays 212. A `static_assert` enforces the size.

| Offset | Field | Type | Notes |
|---|---|---|---|
| 0  | `magic` | `char[4]` | `ENOW` |
| 4  | `type` | `uint8_t` | 6 |
| 5  | `counter` | `uint32_t` | monotonic per sender |
| 9  | `len` | `uint16_t` | active prefix length (informational) |
| 11 | `bda` | `uint8_t[6]` | big-endian (display order) |
| 17 | `addrType` | `uint8_t` | 0=public 1=random 2=RPA 3=NRPA |
| 18 | `channel` | `uint8_t` | 37/38/39 |
| 19 | `rssi` | `int8_t` | dBm |
| 20 | `mfgrId` | `uint16_t` | AD 0xFF company id, LE-decoded |
| 22 | `observedAtMsRel` | `uint32_t` | node's observe time (advisory; Core re-stamps) |
| 26 | `name` | `char[33]` | null-terminated |
| 59 | `serviceUuids` | `char[64]` | `;`-joined 16-bit UUIDs, null-terminated |
| 123 | `_pad` | `uint8_t[89]` | pad to 212 |

The Core never trusts `observedAtMsRel` for geotagging — it stamps each forwarded
observation with its own GPS fix and UTC time, identical to the Wi-Fi `TEXT` path
(nodes carry no GPS). Pack/unpack is via `jcmkBleBuild` / `jcmkBleParse`, covered
by `test/test_jcmk_ble.cpp`.

## Core-pushed OTA (upstream v3.02)

Types `0x25`/`0x26`/`0x27` (`OtaProto.h`) sit above the JCMK/Biscuit range, so
third-party peers ignore them. A Core reads `/Firmware/<Board>.ota.bin` from SD
and pushes it to a paired node. The node checks SHA-256 before switching boot
partition. Boards still on the old single-app Huge APP scheme report that they
have no OTA slot.
