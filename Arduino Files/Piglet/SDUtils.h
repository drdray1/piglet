#pragma once
#include <Arduino.h>
#include <vector>

struct BleObservation;   // defined in BleScanner.h

bool   openLogFile();
void   closeLogFile();
// Returns true if the row was actually written to the CSV, false if skipped
// (SD/log file unavailable, or the SSID matches a configured whitelist entry).
bool   appendWigleRow(const String& mac, const String& ssid, const String& auth,
                      const String& firstSeen, int channel, int rssi,
                      double lat, double lon, double altM, double accM);
// BLE observation row (Type=BLE). Mirrors appendWigleRow; addrType is the
// NimBLE address-type code (0=public,1=random,2=resolvable,3=non-resolvable),
// serviceUuids is a ';'-joined 16-bit UUID list (may be empty), mfgrId is the
// LE-decoded company identifier (0 if none). See BleCsv.h for the layout.
void   appendBleRow(const String& bda, const String& name, uint8_t addrType,
                    const String& firstSeen, int channel, int rssi,
                    double lat, double lon, double altM, double accM,
                    const String& serviceUuids, uint16_t mfgrId);
// Write a batch of BLE observations using a single GPS snapshot for the whole
// batch (one fix per scan window — see BLE_PHASE2_PLAN.md §9). No-fix rows are
// written with 0,0,0,0, matching the Wi-Fi path. Used by solo mode; the Core
// has its own equivalent in MeshNode.cpp for forwarded node observations.
void   writeBleRowsFromObs(const std::vector<BleObservation>& obs);

String normalizeSdPath(const char* dir, const char* nameIn);
String pathBasename(const String& p);
bool   isAllowedDataPath(const String& p);
bool   moveToUploaded(const String& srcPath);

// True for dot-prefixed entries (e.g. "/logs/.gzscratch", "/logs/.upload_state.cfg")
// -- internal housekeeping, never user wardriving data. Both the upload path
// (collectEligibleCsvs()) and "Delete All" (handleDeleteAll()) use this so
// neither one ever reads, uploads, or deletes the gzip scratch directory or
// the per-file upload-ledger, regardless of what extension (if any) a future
// housekeeping file ends up using.
bool isHiddenSdEntry(const String& basename);

// Negotiates the fastest working SD-over-SPI clock: tries a descending
// ladder of speeds (capped by cfg.sdMaxSpiHz) via SD.begin(csPin, SPI, hz)
// and stops at the first one that mounts successfully. Assumes SPI.begin()
// has already been called with the correct pins. Logs the negotiated speed.
bool sdBeginBestClock(uint8_t csPin);

// Attempts to recover a wedged SD/SPI bus after a transient failure (e.g.
// SD.exists()/SD.open() unexpectedly failing on a file that should be
// present, typically after sustained heavy SD I/O). Fully re-mounts the
// card via SD.end() + sdBeginBestClock() and updates the global sdOk flag.
// Rate-limited internally (~4s cooldown) so a genuinely dead card doesn't
// get hammered with a remount attempt on every single file. Returns true
// if the card responded again after recovery.
bool sdTryRecover();
