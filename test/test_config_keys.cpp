// Host-side tests for the config-key dispatch added to the TDongleC5 sketch
// (cfgAssignKV branches at TDongleC5_Piglet.ino:405-420). cfgAssignKV itself is
// not host-includable (it lives in a .ino that pulls in Arduino String / SD /
// WiFi), so this mirrors the dispatch — key routing, MAC-prefix extraction, and
// the per-branch validation guards — over a small fixture struct, exactly as
// test_node_role.cpp:116 mirrors the parse+save round-trip. The branch bodies
// call the same pure helpers the firmware does (roleFromStr / parseMac12 /
// nodeRoleUpsert / blacklistMac*), so a drift in routing or guard logic shows up here.
#include "doctest.h"
#include <string>
#include <cstdlib>
#include "NodeRole.h"
#include "Blacklist.h"

namespace {

// Minimal stand-in for the relevant slice of the sketch's `struct Config`.
struct CfgFixture {
  uint8_t       nodeDefaultRole = NODE_ROLE_BOTH;
  NodeRoleEntry nodeRoles[CFG_MAX_NODE_ROLES];
  uint8_t       nodeRoleCount = 0;
  BlacklistMac  blacklistMacs[CFG_MAX_BLACKLIST];
  uint8_t       blacklistMacCount = 0;
  std::string   ssidWhitelist[10];
  uint32_t      sdMaxSpiHz = 20000000;
  bool          autoStartAfterUpload = false;
  bool          uploadOnNetworkSeen  = true;
};

// Byte-for-byte mirror of the new cfgAssignKV branches (TDongleC5_Piglet.ino).
// std::string here stands in for the firmware's Arduino String; .substr(5)
// mirrors k.substring(5), .c_str() matches the real call sites.
void assignKV(CfgFixture& cfg, const std::string& k, const std::string& v) {
  if (k == "nodeDefaultRole") {
    uint8_t r;
    if (roleFromStr(v.c_str(), r)) cfg.nodeDefaultRole = r;
  } else if (k.rfind("node.", 0) == 0) {  // k.startsWith("node.")
    uint8_t mac[6], role;
    std::string macHex = k.substr(5);
    if (parseMac12(macHex.c_str(), mac) && roleFromStr(v.c_str(), role))
      nodeRoleUpsert(cfg.nodeRoles, &cfg.nodeRoleCount, CFG_MAX_NODE_ROLES, mac, role);
  } else if (k == "blacklistMac") {
    blacklistMacAdd(cfg.blacklistMacs, &cfg.blacklistMacCount, CFG_MAX_BLACKLIST, v.c_str());
  } else if (k == "sdMaxSpiHz") {
    long hz = atol(v.c_str());
    if (hz >= 400000 && hz <= 40000000) cfg.sdMaxSpiHz = (uint32_t)hz;
  } else if (k.rfind("ssidWhitelist", 0) == 0) {  // k.startsWith("ssidWhitelist")
    int idx = atoi(k.substr(13).c_str());          // 1-indexed in the file/UI
    if (idx >= 1 && idx <= 10) cfg.ssidWhitelist[idx - 1] = v;  // empty clears the slot
  } else if (k == "autoStartAfterUpload") {
    cfg.autoStartAfterUpload = (v == "true" || v == "1");
  } else if (k == "uploadOnNetworkSeen") {
    cfg.uploadOnNetworkSeen = (v == "true" || v == "1");
  }
}

// Mirror of cfgEnforceMutualExclusion(), run after load and after a web-UI save.
void enforceMutualExclusion(CfgFixture& cfg) {
  if (cfg.autoStartAfterUpload && cfg.uploadOnNetworkSeen) cfg.uploadOnNetworkSeen = false;
}

}  // namespace

TEST_CASE("nodeDefaultRole: valid values set the default, unknown is rejected") {
  CfgFixture cfg;
  CHECK(cfg.nodeDefaultRole == NODE_ROLE_BOTH);  // sketch default

  assignKV(cfg, "nodeDefaultRole", "wifi");
  CHECK(cfg.nodeDefaultRole == NODE_ROLE_WIFI);

  assignKV(cfg, "nodeDefaultRole", "ble # inline comment tolerated");
  CHECK(cfg.nodeDefaultRole == NODE_ROLE_BLE);

  // Unknown value leaves the previous default untouched (roleFromStr returns false).
  assignKV(cfg, "nodeDefaultRole", "bogus");
  CHECK(cfg.nodeDefaultRole == NODE_ROLE_BLE);
}

TEST_CASE("node.<12hex>=role: upserts; malformed MAC or role is a no-op") {
  CfgFixture cfg;

  SUBCASE("well-formed entries land and resolve") {
    assignKV(cfg, "node.AABBCCDDEE01", "wifi");
    assignKV(cfg, "node.AABBCCDDEE02", "ble");
    CHECK(cfg.nodeRoleCount == 2);

    uint8_t m1[6], m2[6];
    REQUIRE(parseMac12("AABBCCDDEE01", m1));
    REQUIRE(parseMac12("AABBCCDDEE02", m2));
    CHECK(roleForMacIn(cfg.nodeRoles, cfg.nodeRoleCount, m1, NODE_ROLE_BOTH) == NODE_ROLE_WIFI);
    CHECK(roleForMacIn(cfg.nodeRoles, cfg.nodeRoleCount, m2, NODE_ROLE_BOTH) == NODE_ROLE_BLE);
  }

  SUBCASE("re-assigning the same MAC updates in place, count unchanged") {
    assignKV(cfg, "node.AABBCCDDEE01", "wifi");
    assignKV(cfg, "node.AABBCCDDEE01", "ble");
    CHECK(cfg.nodeRoleCount == 1);
    uint8_t m[6]; REQUIRE(parseMac12("AABBCCDDEE01", m));
    CHECK(roleForMacIn(cfg.nodeRoles, cfg.nodeRoleCount, m, NODE_ROLE_BOTH) == NODE_ROLE_BLE);
  }

  SUBCASE("malformed MAC -> no phantom entry") {
    assignKV(cfg, "node.ZZBBCCDDEE01", "wifi");  // non-hex
    assignKV(cfg, "node.AABBCC", "wifi");        // too short (6 hex)
    assignKV(cfg, "node.AABBCCDDEE0102", "ble"); // too long (16 hex)
    CHECK(cfg.nodeRoleCount == 0);
  }

  SUBCASE("valid MAC but bad role -> no entry (both guards must pass)") {
    assignKV(cfg, "node.AABBCCDDEE01", "bogus");
    CHECK(cfg.nodeRoleCount == 0);
  }
}

TEST_CASE("node. prefix extraction (substring(5)) takes exactly the MAC hex") {
  CfgFixture cfg;
  // "node." is 5 chars; the remainder must be the 12-hex MAC and nothing else.
  assignKV(cfg, "node.0011223344FF", "both");
  CHECK(cfg.nodeRoleCount == 1);
  uint8_t m[6]; REQUIRE(parseMac12("0011223344FF", m));
  CHECK(roleForMacIn(cfg.nodeRoles, cfg.nodeRoleCount, m, NODE_ROLE_WIFI) == NODE_ROLE_BOTH);
}

TEST_CASE("blacklistMac routes to its table and is findable") {
  CfgFixture cfg;

  assignKV(cfg, "blacklistMac", "AA:BB:CC:DD:EE:FF  # My phone");
  assignKV(cfg, "blacklistMac", "112233445566");        // colons optional
  // The fork's old SSID blacklist key is gone: it must fall through untouched.
  assignKV(cfg, "blacklistSsid", "MyHomeNet # home wifi");

  CHECK(cfg.blacklistMacCount == 2);
  for (auto& slot : cfg.ssidWhitelist) CHECK(slot.empty());

  uint8_t a[6]; REQUIRE(parseMacLoose("AA:BB:CC:DD:EE:FF", a));
  uint8_t b[6]; REQUIRE(parseMacLoose("112233445566", b));
  uint8_t miss[6]; REQUIRE(parseMacLoose("0102030405FF", miss));
  CHECK(blacklistHasMac(cfg.blacklistMacs, cfg.blacklistMacCount, a));
  CHECK(blacklistHasMac(cfg.blacklistMacs, cfg.blacklistMacCount, b));
  CHECK_FALSE(blacklistHasMac(cfg.blacklistMacs, cfg.blacklistMacCount, miss));
}

TEST_CASE("ssidWhitelist1..10 map to slots 0..9; out-of-range indexes are ignored") {
  CfgFixture cfg;
  assignKV(cfg, "ssidWhitelist1", "MyHomeNet");
  assignKV(cfg, "ssidWhitelist10", "Office WiFi");
  assignKV(cfg, "ssidWhitelist0", "nope");
  assignKV(cfg, "ssidWhitelist11", "nope");
  assignKV(cfg, "ssidWhitelist", "nope");       // no index -> toInt() == 0
  CHECK(cfg.ssidWhitelist[0] == "MyHomeNet");
  CHECK(cfg.ssidWhitelist[9] == "Office WiFi");
  for (int i = 1; i < 9; i++) CHECK(cfg.ssidWhitelist[i].empty());

  // Saving a slot blank from the web UI clears it.
  assignKV(cfg, "ssidWhitelist1", "");
  CHECK(cfg.ssidWhitelist[0].empty());
}

TEST_CASE("sdMaxSpiHz: accepted inside 400 kHz - 40 MHz, otherwise left at the default") {
  CfgFixture cfg;
  assignKV(cfg, "sdMaxSpiHz", "8000000");
  CHECK(cfg.sdMaxSpiHz == 8000000u);
  assignKV(cfg, "sdMaxSpiHz", "100000");     // too slow
  assignKV(cfg, "sdMaxSpiHz", "80000000");   // too fast
  assignKV(cfg, "sdMaxSpiHz", "fast");       // not a number
  CHECK(cfg.sdMaxSpiHz == 8000000u);
}

TEST_CASE("autoStartAfterUpload forces uploadOnNetworkSeen off; alone it stays on") {
  CfgFixture cfg;
  enforceMutualExclusion(cfg);
  CHECK(cfg.uploadOnNetworkSeen);            // default on, autoStart off

  assignKV(cfg, "autoStartAfterUpload", "true");
  assignKV(cfg, "uploadOnNetworkSeen", "true");
  enforceMutualExclusion(cfg);
  CHECK(cfg.autoStartAfterUpload);
  CHECK_FALSE(cfg.uploadOnNetworkSeen);
}

TEST_CASE("full mini-config parses into the expected counts and lookups") {
  CfgFixture cfg;
  struct { const char* k; const char* v; } lines[] = {
    {"nodeDefaultRole", "ble"},
    {"node.AABBCCDDEE01", "wifi"},
    {"node.AABBCCDDEE02", "both"},
    {"blacklistMac", "38:44:BE:A4:02:A4 # core"},
    {"ssidWhitelist2", "Net#7"},              // '#' mid-name is part of the SSID
    {"unknownKey", "ignored"},                // unrelated key falls through
  };
  for (auto& l : lines) assignKV(cfg, l.k, l.v);

  CHECK(cfg.nodeDefaultRole == NODE_ROLE_BLE);
  CHECK(cfg.nodeRoleCount == 2);
  CHECK(cfg.blacklistMacCount == 1);

  // Unlisted MAC resolves to the configured default (ble), listed ones to theirs.
  uint8_t listed[6]; REQUIRE(parseMac12("AABBCCDDEE01", listed));
  uint8_t other[6];  REQUIRE(parseMac12("FFEEDDCCBBAA", other));
  CHECK(roleForMacIn(cfg.nodeRoles, cfg.nodeRoleCount, listed, cfg.nodeDefaultRole) == NODE_ROLE_WIFI);
  CHECK(roleForMacIn(cfg.nodeRoles, cfg.nodeRoleCount, other,  cfg.nodeDefaultRole) == NODE_ROLE_BLE);

  // The '#'-containing SSID survived as a whole-name entry.
  CHECK(cfg.ssidWhitelist[1] == "Net#7");
}
