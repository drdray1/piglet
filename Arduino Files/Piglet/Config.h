#pragma once
#include <Arduino.h>
#include "PinMapDefs.h"
#include "NodeRole.h"
#include "Blacklist.h"

struct Config {
  String wigleBasicToken;
  String homeSsid;
  String homePsk;
  String wardriverSsid = "Piglet-WARDRIVE";
  String wardriverPsk  = "wardrive1234";
  uint32_t gpsBaud     = 9600;
  String scanMode      = "aggressive"; // aggressive | powersaving
  String board = "auto"; // auto | s3 | c5 | c6 | c3 | exp  (pins selected at boot; reboot required after change)
  String speedUnits  = "kmh"; // kmh | mph
  int battPin        = -1;    // GPIO for battery voltage ADC (-1 = disabled). Expects 1:2 voltage divider from LiPo.
  bool batteryTest   = false; // Enable battery test (logs elapsed time to /battery_test.csv)
  
  // Boot auto-upload limit:
  //  -1 = upload ALL files at boot (no limit)
  //   0 = disabled (no auto-upload at boot)
  //  1+ = upload up to N files at boot (WiGLE allows 25 API calls/day)
  // IMPORTANT: Requires PSRAM enabled in Arduino IDE for reliable TLS connections.
  int maxBootUploads = 25;

  // WDGoWars API key from https://wdgwars.pl/profile -> "Generate API key".
  // If set, CSVs are uploaded to WDGoWars BEFORE WiGLE at every boot.
  // Leave empty to disable WDGoWars uploads.
  String wdgwarsApiKey;

  // Wardrift API key (wdk_...) from wardrift.net, sent as "X-API-Key".
  // The CSV file is uploaded as-is (raw body, Content-Type: text/csv,
  // X-File-Name header) to POST /v1/ingest/signals -- no multipart wrapper
  // and no parsing needed. This endpoint caps files at 10 MiB; larger CSVs
  // are skipped for Wardrift but still attempted on WDGoWars/WiGLE, which
  // have higher limits. If set, CSVs are uploaded to Wardrift AFTER
  // WDGoWars but BEFORE WiGLE at every boot (2nd in the chain). Leave empty
  // to disable Wardrift uploads.
  String wardriftApiKey;

  // Optional device name — appended to WiGLE CSV header and filename so
  // multiple Piglets uploading to the same account can be distinguished.
  // E.g. deviceName=rover1  →  device=Piglet-rover1  /  rover1_Piglet_WiGLE_....csv
  // Leave empty for default ("Piglet-Wardriver" / "WiGLE_....csv").
  String deviceName;

  // Auto-start mesh mode after boot uploads: core, node, or none (default).
  // core — become the mesh coordinator (receives wardriving records from nodes).
  // node — become a scanning node that forwards records to the Core.
  // none — normal solo wardriving mode.
  String meshModeOnBoot = "none";

  // Rotate the OLED display 180° (true = upside-down mount, false = normal).
  // Requires reboot to take effect.
  bool rotateScreen180 = false;

  // When true: after boot uploads complete, disconnect from home WiFi and
  // begin wardriving immediately instead of staying on the STA connection.
  // The web UI is still reachable if you connect to the Wardriver AP later,
  // but the device will not hold the STA link open. Requires reboot.
  bool autoStartAfterUpload = false;

  // ---- BLE wardriving (see piglet_bluetooth_implementation.md) ----
  // Master enable. When false the NimBLE stack is never initialised, so there
  // is no flash/RAM cost beyond this bool. Requires reboot to change.
  bool     bleEnabled      = false;
  // BLE scan-window duration (s). Clamped to 1–10 to avoid starving Wi-Fi.
  uint16_t bleScanDuration = 5;
  // Time between BLE scan-window starts (s). Forced >= bleScanDuration + 5.
  uint16_t bleScanInterval = 30;
  // Cap on the log-once dedupe rings (Wi-Fi + BLE) and the BLE pending FIFO
  // (memory knob). Each unique MAC/BSSID is logged once until evicted past this
  // cap. 100–2000; default 200 matches the upstream JCMK/Biscuit mac_history.
  uint16_t bleMaxResults   = 200;

  // Log-once dedup master switch. true = each MAC/BSSID logged once per boot
  // (WiFi + BLE). false = log every sighting. Reuses the bleMaxResults ring cap.
  bool     dedupEnabled    = true;

  // ---- Mesh per-node scan roles (Core only; SD-config-only management) ----
  // The Core assigns each node a task by full MAC via `node.<12hex>=wifi|ble|both`
  // lines in wardriver.cfg. Unlisted/new nodes use nodeDefaultRole. Roles are
  // delivered to nodes over the existing mesh admin frame. Reboot the Core to
  // apply edits (config is read once at boot).
  uint8_t       nodeDefaultRole = NODE_ROLE_BOTH;
  uint8_t       nodeRoleCount   = 0;
  NodeRoleEntry nodeRoles[CFG_MAX_NODE_ROLES] = {};

  // ---- MAC blacklist (Core/standalone only; SD-config-only) ----
  // MAC/BSSIDs listed here are never written to the CSV. One entry per line
  // (key repeated), with an optional inline '# label':
  //   blacklistMac=AA:BB:CC:DD:EE:FF   # My phone     (colons or bare 12-hex)
  // Exact 6-byte match, enforced at CSV write time, so it covers both local
  // scans and mesh-forwarded node observations. To exclude by SSID / BLE name
  // use ssidWhitelist below.
  uint8_t       blacklistMacCount  = 0;
  BlacklistMac  blacklistMacs[CFG_MAX_BLACKLIST]  = {};

  // When true (default): if the configured home SSID is seen in a scan
  // result while wardriving, the device stops scanning, connects to it, and
  // uploads pending CSVs automatically. Mutually exclusive with
  // autoStartAfterUpload -- enforced in cfgEnforceMutualExclusion() so the
  // two features can never both be active (one wants to leave home Wi-Fi
  // for good after boot, the other wants to return to it mid-drive).
  bool uploadOnNetworkSeen = true;

  // Ceiling for SD-over-SPI clock negotiation (Hz). Boot tries a descending
  // ladder of speeds up to this cap and uses the fastest one that mounts
  // successfully. Lower this if you see SD write errors/corruption on
  // marginal wiring (e.g. long breadboard jumpers); default is a commonly-
  // safe ceiling for SD-over-SPI. Requires reboot.
  uint32_t sdMaxSpiHz = 20000000;

  // Network whitelist: up to 10 SSIDs that are scanned normally (still count
  // toward Found totals) but are never written to the CSV log -- e.g. your
  // own home/work network you don't want captured. Exact, case-sensitive
  // match. Empty slots are ignored. Applies to both local scanning and
  // mesh-forwarded records written by this device, and to BLE device names.
  String ssidWhitelist[10];

  // Wardrive Go / WarBLE Go BLE bridge. When true, the Mesh Node/Core page
  // (and only that page) advertises a RocketGod "iosESP" BLE bridge so the
  // Wardrive Go / WarBLE Go phone app can pair and plot APs live: Node pushes
  // its own scan finds + GPS, Core pushes every node-forwarded AP + its own
  // GPS. Started/stopped from enterNodeMode()/exitNodeMode()/enterCoreMode()/
  // exitCoreMode() in MeshNode.cpp. Default off.
  bool wardriveGoBridge = false;

  // When true: a headless PigletNode (PIGLET_BOARD_NODE, no display/buttons
  // of its own) that connects to this Core running older firmware is
  // automatically pushed the staged /Firmware/PigletNode.ota.bin image over
  // ESP-NOW, with no on-device confirmation (there's no screen to confirm
  // on). Retried at most once per node per session -- see autoUpdateAttempted
  // in MeshNode.cpp. XIAO-based nodes (Piglet/TDongleC5_Piglet) are never
  // auto-pushed; they always get the on-screen "Update Nodes through Core?"
  // confirm prompt instead. CAUTION: repeated OTA writes are ordinary flash
  // wear on the node's own partitions, not the Core's SD card -- but a Core
  // actively pushing updates benefits from a card rated for sustained writes;
  // 16GB+ is recommended. Default off.
  bool autoUpdateHeadlessNodes = false;

  // When true (default): CSVs are gzip-compressed before upload to WiGLE
  // (one combined/merged archive per batch) and WDGoWars (each file
  // individually compressed, since it cannot accept a multi-file archive).
  // Wardrift uploads are ALWAYS sent uncompressed regardless of this
  // setting -- its /v1/ingest/signals endpoint does not honor
  // Content-Encoding: gzip (confirmed in the field: a gzip body comes back
  // HTTP 400 "file did not contain supported signal rows"). Escape hatch in
  // case WiGLE/WDGoWars ever reject the gzip framing too -- flip off to
  // fall back to plain uncompressed uploads for those without a rebuild.
  bool gzipUploads = true;
};

const PinMap& detectPinsByChip();
PinMap pickPinsFromConfig();
bool wardriverIsC5();

String trimCopy(String s);
bool parseKeyValueLine(const String& lineIn, String& keyOut, String& valOut);
void cfgAssignKV(const String& k, const String& v);
uint8_t cfgRoleForMac(const uint8_t mac[6]);  // node role by MAC, or nodeDefaultRole
bool cfgBlacklistedMac(const uint8_t mac[6]);  // true if MAC/BSSID is blacklisted
bool cfgSsidWhitelisted(const String& ssid);   // true if SSID/BLE-name is on the network whitelist
void validateConfig();   // clamp cross-field constraints after a load
bool loadConfigFromSD();
bool saveConfigToSD();

// Forces uploadOnNetworkSeen off whenever autoStartAfterUpload is on, so the
// two mutually-exclusive STA-connection behaviors never both run. Call after
// any bulk config change (file load, Web UI save) -- not from cfgAssignKV()
// itself, since key order within a save is not guaranteed.
void cfgEnforceMutualExclusion();
