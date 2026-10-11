# Changelog

## Unreleased

### Synced with upstream v2.59 – v2.635

Merged Hamspiced/piglet `v2.59`, `v2.62`, `v2.63` and `v2.635` (see those
sections below for what each added). Fork-specific notes:

- **Breaking config change: `blacklistSsid` is gone — use `ssidWhitelist1`–`10`.**
  Upstream's Network Whitelist does the same job as the fork's SSID blacklist,
  so the fork's version was removed in favour of it. Differences to be aware of:
  matching is now **case-sensitive**, the limit is 10 entries (was 16), inline
  `# label` comments are not supported on these keys, and the list is editable
  from the web UI. Existing `blacklistSsid=` lines are silently ignored — move
  them to `ssidWhitelistN=`.
- **`blacklistMac` is unchanged.** Upstream has no MAC/BSSID exclusion, so the
  MAC half of the blacklist stays.
- **The whitelist also filters BLE rows.** A BLE device whose advertised name is
  on the whitelist is skipped, as it was with `blacklistSsid`.
- **Mesh: Piglet nodes now get the binary admin frame.** A Piglet Core sends
  marker-confirmed Piglet nodes the 11-byte type-5 admin frame (channels +
  transmit slot + role byte) instead of the Biscuit role/config pair, so
  upstream's transmit-slot scheduling and the fork's per-node roles both reach
  the node. PigletNode (no marker) still takes the Biscuit path and reads its
  role from the type-10 `;role=` token.
- **BLE observations follow upstream's send rule** — unicast to a confirmed
  Piglet Core, broadcast otherwise — and failed sends show in the new `Fail:`
  counter.
- **XIAO C3 CSV header** now reports `Xiao-ESP32C3` (it fell through to
  `Xiao-ESP32S3`).
- **All nine build targets rebuilt** — see the verified build matrix in
  `docs/setup/README.md`. The Waveshare C6 port is untouched by this sync and
  gets none of the v2.59–v2.635 features.
- **T-Dongle C5:** `uploadOnNetworkSeen` is forced off when
  `autoStartAfterUpload` is on, matching the main firmware (the fork's dongle
  build has both options; upstream's has only the former).

### Docs — build troubleshooting

Added a **Build troubleshooting** section to the main README, covering the
errors people actually hit, each with the error text they'd paste into a search:

- **"Sketch too big" / "text section exceeds available space"** — the common one.
  States plainly that it's a menu setting, gives both fixes (switch to a `XIAO_*`
  board profile, or Partition Scheme → Huge APP), reproduces the per-target
  matrix, and tells you how to confirm it took (`Maximum is 3342336` vs
  `1310720`). Also records that shipping a `partitions.csv` would *not* help —
  the IDE's size check reads `upload.maximum_size` from the board menu and never
  recomputes it from a partition file.
- `fatal error: LovyanGFX.hpp` — Waveshare-only dependency.
- NimBLE link errors / undefined deep-sleep wakeup — you're on esp32 core 4.x.
- Missing `NimBLEDevice.h` with `bleEnabled=false` — NimBLE is a compile-time
  dependency on any BT-capable chip, not a runtime one.
- T-Dongle builds but screen/SD/GPS dead — wrong sketch.

Prompted by a real report: "Sketch too big" building the T-Dongle firmware,
which was `ESP32C5 Dev Module`'s 1.25 MB default partition against a ~1.76 MB
sketch.

### Build fixes

- **XIAO ESP32-C3 did not compile at all.** Upstream's v2.58 added C3 support
  but left `enterDeepSleep()` routing the C3 through an `esp_sleep_enable_ext0_wakeup()`
  fallback — the RISC-V parts have no ext0 wake source, so that function is not
  even declared for them and the build died at `Piglet.ino:73`. The C3 now uses
  `esp_deep_sleep_enable_gpio_wakeup()` alongside the C5/C6.
- **`enterDeepSleep()` now refuses to sleep on a board with no button.** The C3
  pinmap has `btn = -1`; every wake path is a button press, so it would have
  slept with no way back short of a power cycle — and `1ULL << -1` is undefined
  behaviour besides.
- Documented a **verified build matrix** in `docs/setup/README.md`: all nine
  firmware/board combinations clean-built against esp32 core 3.3.10. Five of
  them need **Partition Scheme → Huge APP** (Piglet on C6 133% and C3 121%,
  T-Dongle on ESP32C5 Dev Module 135%, PigletNode on ESP32C5 Dev Module 106%,
  Waveshare 100%) — the firmware has outgrown the 1.25 MB default app partition
  on every profile except the `XIAO_*` ones.
- **The Waveshare port needs LovyanGFX**, which was in no library list. Without
  it that sketch fails instantly on a missing header. Added to `LIBRARIES.md`
  and its setup guide, along with the fact that no "Waveshare ESP32-C6 LCD 1.47"
  board entry exists — use `ESP32C6 Dev Module`.

### Docs — setup guides reorganised

All example configs and setup instructions now live under **`docs/setup/`**, one
folder per firmware, each with a step-by-step README and a ready-to-copy `.cfg`
for every role that board supports:

| Folder | Board | Configs |
|---|---|---|
| `docs/setup/piglet-xiao/` | XIAO S3 / C5 / C6 / C3 | standalone, core, node |
| `docs/setup/tdongle-c5/` | LilyGo T-Dongle C5 | standalone, core, node |
| `docs/setup/pigletnode/` | XIAO C5 node build | none — documents why |
| `docs/setup/waveshare-c6/` | Waveshare C6 LCD 1.47" | standalone |

Plus `docs/setup/README.md` (pick a board and role) and
`docs/setup/config-reference.md` (every key, default, and per-firmware support
matrix — the Waveshare port turns out to understand only 8 of ~26 keys).

The four scattered samples they replace are gone: `docs/cluster-core.cfg`,
`docs/cluster-node.cfg`, `Arduino Files/Piglet/wardriver.cfg` and
`TDongleC5_Piglet/wardriver.cfg`. Two source comments pointing at the old paths
were repointed.

**README trimmed 665 → ~320 lines.** It keeps what it is good at — features,
supported hardware, wiring/pinouts, cases, PCB, button and page reference — and
hands off configuration, per-board flashing and cluster setup to `docs/setup/`.

### Docs — corrections

- **README: corrected the T-Dongle board target.** It said to select
  `ESP32C5 Dev Module`, whose default partition gives a 1.25 MB app — the
  firmware is ~1.75 MB with BLE and will not link. Use `XIAO_ESP32C5` (8 MB
  layout, 3 MB app) or set Partition Scheme → Huge APP. Confirmed against real
  hardware: ESP32-C5 rev v1.0, 16 MB flash.
- README: added a T-Dongle config-key support table (what it shares with the
  XIAO, and that `board`/`battPin`/`batteryTest` are N/A), plus a note that
  `bleEnabled=true` alone does nothing on a Core-mode dongle — Core never scans
  BLE locally, so standalone BLE also needs `meshModeOnBoot=none`.
- `docs/PROTOCOL.md`: the admin struct now has three copies to keep in sync;
  T-Dongle nodes are also Biscuit-classified; type-6 senders/receivers listed;
  and the admin length guard's **upper** bound is documented with the failure it
  prevents.
- `LIBRARIES.md`: NimBLE is a compile-time requirement on the T-Dongle whatever
  `bleEnabled` says.

### BLE wardriving on the T-Dongle C5

The T-Dongle previously logged only the BLE observations its mesh nodes
forwarded — it had no scanner of its own, so a standalone dongle collected zero
BLE. It now scans locally, opt-in via `bleEnabled` exactly like the XIAO.

- **Passive observer** implemented inline in the sketch (single-file, so it
  can't use `BleScanner.cpp`), mirroring the XIAO's `BleScanner` and
  PigletNode's inline scanner: NimBLE 2.x, observer-only, `setActiveScan(false)`
  so it never transmits, 100 ms interval / 60 ms window, coex biased to BLE for
  the duration of a window and back to balanced after.
- **Standalone:** BLE windows are time-sliced against the Wi-Fi sweep — a window
  never opens mid-sweep and the sweep is held off while one is active, since an
  active Wi-Fi scan starves BLE of coex airtime. Observations are GPS-stamped
  via `captureGpsFix()` and written through the existing `appendBleRow()`, so
  they get the same blacklist, CSV rotation and writer as Wi-Fi rows.
- **Node mode:** observations are forwarded to the Core as 212-byte type-6
  frames (`jcmkBleBuild`), returning the radio to the admin channel before
  sending. Honors the Core-assigned role — a `wifi` node never opens a BLE
  window, a `ble` node never runs the channel sweep.
- **Core mode does not scan BLE locally**, matching the XIAO: a Core logs what
  its nodes forward.
- New config keys `bleEnabled` (default `false`), `bleScanDuration` (5 s),
  `bleScanInterval` (30 s); `bleDedupeWindow` is parsed and ignored for
  compatibility with older config files. Added a `validateConfig()` that clamps
  the cross-field constraints on load, as the XIAO does.
- `BleDedupe.h` copied into `TDongleC5_Piglet/` — the third copy of that header;
  all three now cross-reference each other.
- TFT: a BLE count row on the status page (only rendered when `bleEnabled`, so
  the layout is untouched otherwise) and a forwarded-BLE tally on the mesh node
  page. `status.json` gains `foundBle` and `bleEnabled`.

**Node-side role delivery fixed.** A Piglet Core classifies nodes by the size of
their `CORE_REQUEST`; this sketch sends a full-size 212-byte request, so every
Piglet Core treats a T-Dongle node as a *Biscuit* node and drives it with a
type-5 **text** role frame plus a type-10 `MSG_CONFIG_UPDATE`, not the binary
admin frame. The dongle handled neither correctly:

- The type-5 text frame is 212 bytes, which passed the admin-frame length guard.
  Its `text[0]` lands exactly on the admin struct's `role` byte and is `1` —
  `NODE_ROLE_WIFI` — so the node would have pinned itself to Wi-Fi-only and
  taken garbage channel indices from the counter/len bytes. The guard is now
  bounded above by `sizeof(jcmk_admin_msg_t)`, so only genuine 10/11-byte admin
  frames are parsed.
- Type 10 was not handled at all, so a T-Dongle node never received a channel
  range or a role from a Piglet Core. It now parses
  `channels=…;dwell=…;role=…` the same way PigletNode does.

Together these are what make the role gating above actually reachable; without
them a T-Dongle node would have sat at the default `both`, or worse, silently
disabled its own BLE.

**Protocol fix found while wiring roles:** the T-Dongle's `jcmk_admin_msg_t` was
the legacy 10-byte struct with no trailing `role` byte, so as a Core it never
told nodes their role, and as a node it never learned its own. It is now the
11-byte frame that `docs/PROTOCOL.md` specifies and that the XIAO and PigletNode
already used, with the documented length guards: channels applied at length ≥ 10,
`role` read only at length ≥ 11. Third-party nodes read their own struct size and
ignore the trailing byte, so nothing breaks in either direction.

### T-Dongle C5 parity with upstream v2.57–v2.58

- **`autoStartAfterUpload` added to the T-Dongle firmware** — the option shipped
  upstream in v2.57 for the XIAO sketch only. Same semantics: once boot uploads
  finish, the STA link is dropped and wardriving starts immediately instead of
  waiting for the connection to time out. Skipped when `meshModeOnBoot` is set
  (mesh tears STA down itself). Settable from the web UI Config panel, from
  `/wardriver.cfg`, or via `POST /saveConfig`, and reported in `status.json`.
  Defaults to `false` — no behaviour change unless enabled.
- **`dedupEnabled` / `bleMaxResults` added to the T-Dongle firmware** — log-once
  dedup was previously hard-wired on with a fixed 200-entry ring, so unlike the
  XIAO there was no way to turn it off or resize it. Both rings are now gated:
  the CSV write path and the node-side forwarding ring (the node must not swallow
  repeats before they reach the Core when dedup is off). SD-config-only, matching
  the XIAO, which exposes neither in its web UI. Defaults (`true` / `200`)
  reproduce the previous behaviour exactly.
- **GPS last-known-position cache now covers every log path.** Upstream's v2.58
  cache was applied only to the Wi-Fi scan path, so Core-logged rows —
  `coreParseAndLogText()` (mesh-forwarded Wi-Fi) and `coreLogBleObs()`
  (mesh-forwarded BLE) — still wrote 0,0 whenever the fix dropped. All three now
  route through a shared `captureGpsFix()`, matching the XIAO firmware. Also
  picks up upstream's `isValid()` guards on altitude/HDOP.
- `GpsFix` moved into `TDongleC5_Piglet/GpsFix.h`: declaring it in the `.ino`
  body breaks the Arduino auto-prototype pass ("'GpsFix' does not name a type").

All three sketches verified to compile against ESP32 core 3.3.10
(PigletNode needs a `huge_app` partition scheme; it overflows the default).

Remaining T-Dongle differences from the XIAO firmware, all deliberate:
`battPin`/`batteryTest` (no battery on the dongle) and `board` (fixed pinmap).
The `ble*` scan keys were also missing at this point; they arrived with the
scanner port in the entry above.

### BLE wardriving (opt-in via `bleEnabled`)

Passive Bluetooth LE wardriving alongside Wi-Fi, solo and across a mesh cluster.
With `bleEnabled=false` (default) there is no behavioural or memory change, and
no NimBLE dependency.

**CSV / format**
- WiGLE-1.6 BLE rows: `appendBleRow()` emits `Type=BLE` into the same log as
  Wi-Fi — channel→frequency (37/38/39 → 2402/2426/2480),
  `[LE Public|Random|Resolvable|NonResolvable]` AuthMode, service UUIDs in RCOIs,
  LE-decoded company id in MfgrId. Pure, host-tested `BleCsv.h`; Wi-Fi and BLE
  writers share one `writeCsvLine()` flush/recovery path. Uploads to WiGLE and
  WDGoWars (and the merged-gzip download) carry BLE rows unchanged.

**Scanning**
- `BleScanner` (NimBLE-Arduino 2.x, observer-only, passive) with a host-tested
  dedupe ring (`BleDedupe.h`) and a bounded hand-off FIFO. Coex set to prefer BLE
  during a window. Solo mode time-slices BLE windows with the Wi-Fi sweep.
- Config keys (persisted in `wardriver.cfg`): `bleEnabled`, `bleScanDuration`,
  `bleScanInterval`, `bleDedupeWindow`, `bleMaxResults`; `validateConfig()` clamps
  cross-field constraints on load.

**Mesh cluster**
- New ESP-Now message type 6 (`JCMK_MSG_BLE_OBS`, 212-byte frame): Nodes scan
  BLE, dedupe, and forward to the single Core, which logs them with its own GPS —
  mirroring the Wi-Fi mesh flow. Legacy/third-party Cores (Biscuit Pro, JCMK C5)
  drop type-6 cleanly; types 1–5 and the Wi-Fi `TEXT` format are unchanged.
- OLED shows BLE tallies on the mesh page (Core `BLE:`, Node `B:`).

**Tests / docs**
- Host suite: `test_ble_csv`, `test_ble_dedupe`, `test_jcmk_ble` (row layout,
  dedupe semantics, 212-byte mesh round-trip).
- `LIBRARIES.md` (NimBLE install), `docs/PROTOCOL.md` (frozen type-6 layout).

On-hardware validation still pending, especially node-mode BLE/ESP-Now
coexistence (the tightest radio scenario).
## v2.635 (2026-10-09)

### Bug Fixes
- **Per-file "Upload" button never moved the file when only WDGoWars was configured** — the single-file upload button in the SD Card Files list only ever attempted a WiGLE upload and moved the file to `/uploaded` solely on WiGLE success. If a WDGoWars API key was set but no WiGLE token was configured, that WiGLE attempt always failed immediately ("No token set"), so the file was uploaded to WDGoWars successfully but never moved out of `/logs`. This endpoint now mirrors the batch upload flow: it tries WDGoWars first (if configured), then WiGLE, and moves the file if either succeeds. Applied to both the main Piglet firmware and the T-Dongle C5 standalone firmware.

### New Features
- **Upload When Home Network Seen toggle** — the home-network auto-return/upload behavior is now a configurable option (`uploadOnNetworkSeen`, default enabled) instead of always-on, via a new Web UI dropdown. On the main Piglet firmware it is also mutually exclusive with **Auto-Start Wardriving After Uploads**: enabling that option always forces this one off (both client-side in the Web UI and server-side on save/load), since the two behaviors conflict — one disconnects from home Wi-Fi for good after boot, the other wants to reconnect to it mid-drive. Applied to both the main Piglet firmware and the T-Dongle C5 standalone firmware (T-Dongle C5 does not have Auto-Start Wardriving After Uploads, so only the toggle applies there).

### Diagnostics
- **File size logged for every upload** — `uploadFileToWigle()` and `uploadFileToWdgwars()` now print the CSV's size in MB (and raw bytes) to Serial right before sending it, for both single-file and batch uploads on the main Piglet firmware and the T-Dongle C5 standalone firmware.

### Configuration
- New config option: `uploadOnNetworkSeen` — connect + upload automatically when the home SSID is seen while wardriving (default: true).

---

## v2.63 (2026-10-07)

### New Features
- **Network Whitelist** — up to 10 SSIDs can now be configured to be scanned but never written to the WiGLE CSV log. Matching is exact and case-sensitive; whitelisted networks still count toward the Found totals, they're simply skipped when logging. Manage the list from the web UI's Configuration card ("Network Whitelist" textarea, one SSID per line) or directly via the new `ssidWhitelist1`–`ssidWhitelist10` keys in `/wardriver.cfg`. Applied to both the main Piglet firmware and the T-Dongle C5 standalone firmware.
- **Home network auto-return** — if the configured `homeSsid` is seen in a scan result while wardriving, the device now stops scanning, connects to it, and automatically uploads pending CSVs (same upload flow used at boot), instead of only connecting at boot. Normal wardriving resumes automatically once the connection is lost (e.g. driving back out of range), using the existing STA-disconnect recovery logic. Connection attempts are rate-limited to once per 30 seconds to avoid repeated retries while lingering near the edge of range. Applied to both the main Piglet firmware and the T-Dongle C5 standalone firmware.

### Bug Fixes
- **Mesh Node interop with plain-reply Biscuit Cores** — a Biscuit Core running in unencrypted-reply mode ("encrypt=0") uses a different post-discovery handshake (admin ack / channel-config ack control messages, type 15 and 11) and sends its channel assignment as a raw channel list rather than the standard JCMK admin message. A Piglet Node now detects this mode from the CORE_REPLY, completes the extra handshake, honors the Biscuit-assigned channel list for scanning, and rewrites auth-mode strings into Biscuit's bracketed format (e.g. `[WPA2_PSK]`) when forwarding scan results. Also identifies itself to the Core with a `Piglet:<version>` tag in its text field so coordinator UIs can recognize Piglet nodes distinctly. Applied to the main Piglet firmware, the T-Dongle C5 standalone firmware, and PigletNode. Contributed by Hedge of Biscuit Shop (PR #16).

### Configuration
- New config options: `ssidWhitelist1` through `ssidWhitelist10` — SSIDs excluded from CSV logging (empty by default).

---

## v2.62 (2026-09-28)

### Upload Speed
- **Faster SD card clock** — boot now negotiates the fastest working SD-over-SPI clock from a descending ladder (up to 20 MHz) instead of a fixed 8 MHz/4 MHz fallback, and logs the speed it settles on. Since every upload streams its CSV straight off the SD card, this directly cuts the SD-read portion of upload time for large files, in addition to speeding up scan-result writes during a drive. Also fixes a T-Dongle C5-specific bug where its clock probe iterated slowest-first and returned on first success — meaning it was effectively always running the SD card at 100 kHz instead of anywhere near its real capability. A new `sdMaxSpiHz` config option (default 20000000) lets you cap it lower if your wiring shows SD write errors at the higher speed.
- **Lower-overhead SD logging** — `appendWigleRow()` (the per-network CSV writer) now builds each row in a fixed stack buffer via `snprintf` instead of chaining ~10 Arduino `String` concatenations per row, cutting heap churn during dense scans so uploads that follow aren't competing with a fragmented heap.

### Bug Fixes
- **Cascading "File does not exist" errors during large batch uploads** — after enough sustained SD read/write activity in a single session (e.g. uploading dozens of large CSVs back-to-back), the SD/SPI bus could wedge into a state where every subsequent `SD.exists()`/`SD.open()` call failed, even though the files were still fully intact on the card. Previously this looked like every remaining file in the batch had vanished (`File does not exist`, `could not open ... assuming it HAS data`), when in fact only the SD bus itself needed a reset. Upload and file-move code now detects this condition and attempts a full SD re-mount before giving up on a file — if the remount succeeds, the file is found and processed normally instead of being skipped for the rest of the session. Recovery attempts are rate-limited (~4s) so a genuinely dead card doesn't get hammered on every file.
- **Mesh Node scan results not reliably reaching the Core** — a Node's `HEARTBEAT` and scan-result `TEXT` messages were broadcast over ESP-Now even after the Core was already known, instead of being sent directly (unicast) to it. Broadcast 802.11/ESP-Now frames have no link-layer acknowledgment or retry, so a dropped broadcast is silently lost with no way for either side to detect it — the Node's local "Sent" counter still increments because it only reflects that `esp_now_send()` was *called*, not that the frame was actually delivered. This could make a Node look completely healthy (Core linked, Found/Sent counts climbing) while none of its results ever reached the Core. Node-to-Core `HEARTBEAT`/`TEXT` messages now unicast directly to the already-paired Core's MAC, which gains real link-layer retry/ACK.
- **Mesh Node never detected a silent Core** — unlike the Biscuit protocol's own timeout handling, a Piglet acting as a mesh Node had no way to notice its Core had gone silent (rebooted, moved out of range, etc.) and would keep scanning/sending into the void indefinitely. Node mode now tracks time since the Core was last heard from and returns to actively searching for a Core after 30 seconds of silence.

### New Features
- **Deterministic transmit-slot scheduling for Piglet-to-Piglet mesh nodes** — when a Piglet acting as Core coordinates other Piglets acting as Nodes, each Node now gets an exclusive, non-overlapping time slot in which to send its found networks, instead of every node returning to the shared ESP-NOW channel opportunistically and risking collisions with other active nodes. A short marker exchanged during the existing discovery handshake lets Core and Node positively confirm they're both genuine Piglets before this activates — real JCMK hardware and Biscuit nodes/cores are completely unaffected and keep working exactly as before. Scanning itself is untouched by this: each node keeps scanning its assigned channels at full pace regardless of slot timing; only sending already-found results is deferred to the node's own slot.

### Improvements
- **Cooperative yielding during large scan batches** — added `yield()` calls at the existing periodic flush points (now every 16 lines instead of 25) and inside the scan-result loop, so a large batch of results doesn't monopolize the CPU without giving WiFi, GPS parsing, and the web server a chance to run.

### Diagnostics
- Added an ESP-Now send-status callback that tracks genuine radio-level delivery failures (as opposed to just "attempted") in a new counter, shown as `Fail:` next to `Sent:` on the mesh Node's on-device page. A climbing `Fail` count with a healthy `Sent` count now makes actual transmission failures visible in the field instead of looking identical to success.

### Configuration
- New config option: `sdMaxSpiHz` — SD-over-SPI clock ceiling in Hz (default 20000000). Lower it if you see SD write errors/corruption on marginal wiring. Requires reboot.

---

## v2.59 (2026-09-14)

### Bug Fixes
- **WDGoWars upload delay** — Uploading to WDGoWars queues the file for async server-side processing (HTTP 202 + job ID), but the firmware was blocking for up to 45 seconds per file (15 poll attempts, 3 s apart) waiting for that job to finish before advancing progress, moving the file to `/uploaded`, or refreshing the display. Since WiGLE uploads run right after WDGoWars for the same file, they appeared delayed too, and the OLED/TFT/web UI progress looked frozen the whole time since nothing refreshed it during the poll. The upload now reports success as soon as the file is accepted (202 + job ID) and checks the job result in the background instead of blocking; progress, file moves, and the display all update immediately. A best-effort check is still run before intentionally dropping the WiFi connection (`autoStartAfterUpload`, entering mesh Core mode) so quick jobs are still confirmed when possible.

### Technical Changes
- WDGoWars job polling moved out of `uploadFileToWdgwars()` into a background queue serviced from `loop()` (`wdgwarsServicePendingJobs()`), with a bounded best-effort drain (`wdgwarsDrainPendingJobs()`) used right before STA teardown. Applied to both the main Piglet firmware and the T-Dongle C5 standalone firmware.

---

## v2.58 (2026-07-23)

### Bug Fixes
- **GPS stale/incorrect coordinates** — Fixed a bug where the last-known position cache only updated when scan results were processed *and* networks were found. Driving through an area with no networks froze the cached position; when the fix was later lost those stale (potentially distant) coordinates were written to CSV. The cache now updates every loop iteration, decoupled from scan processing.
- **GPS bad-fix cache poisoning** — Low-quality re-acquisitions (e.g. brief fixes emerging from a tunnel or under heavy tree cover) no longer overwrite a good cached position. A quality gate now requires HDOP ≤†10 and ≥ 3 satellites before accepting a location into the cache.
- **GPS cache expiry** — Cached positions older than 3 minutes are discarded rather than used indefinitely. Networks logged after a 3-minute GPS outage correctly appear at 0,0 (null island) instead of an arbitrarily stale location.

### New Features
- **XIAO ESP32-C3 board support** — The main Piglet firmware now supports the Seeed XIAO ESP32-C3. Set `board=c3` in `/wardriver.cfg` or select **XIAO C3** in the Web UI Board dropdown; also auto-detected from the chip model string at boot. 2.4 GHz only; optional I2C OLED on D4/D5; no dedicated button (GPIO9 conflicts with SPI MISO — wire one externally to any free GPIO if needed).

### Improvements
- **GPS boot wiring check** — After `GPSSerial.begin()`, firmware waits 2 s and reports whether any data arrived: `chars=0` means RX is not connected to GPS TX; checksum errors indicate a baud-rate mismatch. Applied to both main and T-Dongle C5 firmware.
- **GPS 10-second health log** — While waiting for a GPS fix, a diagnostic line prints every 10 s showing chars processed, checksum pass/fail counts, and satellite count — immediately distinguishes no-data (wiring) from data-but-no-fix (sky view) situations.
- **GPS RX buffer increased to 512 bytes** — Prevents UART overflow during WiFi scan blocking windows at 9600 baud.

### T-Dongle C5
- All GPS fixes above applied to the T-Dongle C5 standalone firmware.

---

## v2.57 (2026-06-24)

### New Features
- **Auto-Start Wardriving After Uploads** (`autoStartAfterUpload`): new config option that disconnects from home Wi-Fi immediately after boot uploads complete and begins scanning without delay. Previously the device held the STA connection open, which paused scanning until the link dropped naturally. Configurable via web UI or `wardriver.cfg`. Disabled by default.

  > **Note:** Once enabled, the web UI is not reachable on the home network after boot (device disconnects immediately after uploading). To disable it, either power on away from the home network so the Wardriver AP broadcasts — connect to it and visit `http://192.168.4.1` — or remove the SD card and set `autoStartAfterUpload=false` in `wardriver.cfg` directly.

### Bug Fixes
- **Mesh node mode on S3 / C6**: nodes no longer attempt to scan 5 GHz channels (36–177) on 2.4 GHz-only hardware. Previously those scan attempts failed silently and wasted ~80 ms each per cycle; the node now skips channels > 14 when not running on a C5.

### T-Dongle C5
- Synced mesh WiFi init fix: `enterCoreMode()` and `enterNodeMode()` now use `WiFi.mode(WIFI_OFF) → WIFI_STA` (full deinit/reinit) instead of `WiFi.disconnect`. Matches the XIAO fix that restored Core/Node connectivity.
- Added `[CORE] RX CORE_REQUEST` diagnostic print in `jcmkOnRecv` and channel-verification prints in both enter functions.

---

## v2.52 (2026-05-28)

Summary entry — the per-release changelog between v1.3-beta and v2.52
was not maintained inline. See git history (`git log v1.3-beta..HEAD`)
for the full per-commit record. Headline changes that shipped in this
range:

- WatchdogsGoWars upload integration alongside WiGLE
- ESP-Now mesh mode (Core / Node) with `meshModeOnBoot` auto-start
- T-Dongle C5 board support and pinmap detection (`board=` config)
- Multi-board pin mapping (XIAO S3, C5, C6, S3 + Expansion Base)
- 5 GHz scanning on C5
- Screen rotation (`rotateScreen180`)
- Device naming in CSV filename + WiGLE header (`deviceName`)
- Battery test logging (`batteryTest`)
- Plain-text `/wardriver.cfg` replaces JSON
- T-Dongle C5: empty-CSV bug fix, SD write-failure recovery, post-batch flush (v2.52)

(Historical entries between v1.3-beta and v2.52 not captured here.)

---

## v1.3-beta (2026-02-23)

### New Features
- **WiGLE Upload History Tracking**: Web UI now displays upload statistics (new networks discovered, total networks) for uploaded files
- **Automatic Boot Upload with Quota Management**: Configurable `maxBootUploads` setting (default: 25) to control how many files upload automatically at boot
- **24-Hour History Caching**: Upload history API calls are cached for 24 hours to conserve WiGLE API quota (25 calls/day limit)
- **On-Demand History Refresh**: History automatically refreshes in web UI when cache expires (only when connected to home network)

### Improvements
- **Optimized Upload Performance**: Removed token pre-checks and reduced timeouts for faster batch uploads
- **Enhanced WiFi Stability**: Scanning now properly pauses when connected to home network to prevent connection drops
- **Web Server Startup Timing**: Web server now starts after WiGLE operations complete to avoid resource conflicts
- **Improved Configuration Management**: Added `maxBootUploads` and `speedUnits` configuration options
- **Better Status Display**: Config form in web UI now properly displays all saved values including WiGLE token

### Bug Fixes
- Fixed scanning interference causing 100% ping loss when connected to home WiFi
- Fixed web UI configuration display issues (all fields now populate correctly)
- Fixed chunked encoding errors in `/status.json` and `/files.json` endpoints
- Corrected WiGLE token display (now shows actual token instead of "(set)")
- Fixed JSON buffer overflow issues in files endpoint

### Technical Changes
- Increased JSON buffer for files endpoint from 4KB to 8KB to handle upload statistics
- Switched from HTTP/1.1 to HTTP/1.0 for WiGLE API compatibility
- Added proper `client.flush()` to ensure complete data transmission
- Reduced upload timeout from 60s to 25s for better reliability
- History parsing now uses incremental JSON parsing to reduce memory fragmentation

### Configuration
- New config option: `maxBootUploads` - Max CSV files to upload at boot (0-25, default: 25)
- Updated config option: `speedUnits` - Display speed in km/h or mph
- Config file now saves `maxBootUploads` setting to `/wardriver.cfg`

### Requirements
- **CRITICAL**: PSRAM must be enabled in Arduino IDE for reliable TLS/HTTPS uploads
  - ESP32-C5/C6: Use OPI PSRAM
  - ESP32-S3: Use QSPI PSRAM
- Arduino-ESP32 core v3.0.0 or later
- Updated library dependencies documented in README

### Known Issues
- ESP32-C5/C6 require PSRAM enabled or TLS connections will fail due to insufficient heap
- Initial boot may show "Failed to allocate dummy cacheline for PSRAM" warning (can be ignored)

### Migration Notes
- No breaking changes from v1.2
- Existing `/wardriver.cfg` files are compatible
- New `maxBootUploads` setting will default to 25 if not present in config

---

## v1.2 (Previous Release)
- Initial stable release with basic wardriving functionality
- SD card CSV logging
- Web UI for file management
- Manual WiGLE upload support
