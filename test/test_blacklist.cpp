// Host-side tests for Blacklist.h — the pure-C MAC blacklist helpers used
// by Config (parse/save) and SDUtils.cpp (enforce at CSV write). Excluding by
// SSID / BLE name is the network whitelist's job (see test_csv_filter_order.cpp). Config.cpp is
// not host-includable (Arduino String / SD), so these exercise the header that
// holds the production parse/match logic. Mirrors test_node_role.cpp.
//
// Config form is one entry per line (key repeated), value = MAC plus an
// optional inline '# label': blacklistMac=AA:BB:CC:DD:EE:FF  # My phone.
#include "doctest.h"
#include "Blacklist.h"
#include <string>
#include <cstdio>

TEST_CASE("parseMacLoose: bare 12-hex, colon and dash forms; rejects bad length/chars") {
  uint8_t m[6];
  CHECK(parseMacLoose("AABBCCDDEE01", m));
  CHECK(m[0] == 0xAA); CHECK(m[5] == 0x01);
  CHECK(parseMacLoose("AA:BB:CC:DD:EE:FF", m));
  CHECK(m[0] == 0xAA); CHECK(m[5] == 0xFF);
  CHECK(parseMacLoose("aa-bb-cc-dd-ee-01", m));   // dashes + lowercase
  CHECK(m[5] == 0x01);

  CHECK_FALSE(parseMacLoose("AA:BB:CC:DD:EE", m));      // 10 hex
  CHECK_FALSE(parseMacLoose("AA:BB:CC:DD:EE:FF:00", m));// 14 hex
  CHECK_FALSE(parseMacLoose("AA:BB:CC:DD:EE:ZZ", m));   // non-hex
  CHECK_FALSE(parseMacLoose("", m));
}

TEST_CASE("blacklistMacAdd: colon/bare forms, inline label captured, upsert, overflow") {
  BlacklistMac tbl[CFG_MAX_BLACKLIST];
  uint8_t count = 0;

  CHECK(blacklistMacAdd(tbl, &count, CFG_MAX_BLACKLIST, "AA:BB:CC:DD:EE:FF   # My phone"));
  CHECK(count == 1);
  CHECK(tbl[0].mac[0] == 0xAA); CHECK(tbl[0].mac[5] == 0xFF);
  CHECK(std::string(tbl[0].label) == "My phone");

  CHECK(blacklistMacAdd(tbl, &count, CFG_MAX_BLACKLIST, "112233445566"));  // bare, no label
  CHECK(count == 2);
  CHECK(tbl[1].mac[0] == 0x11);
  CHECK(tbl[1].label[0] == 0);

  // '//' comment style also works as a label.
  CHECK(blacklistMacAdd(tbl, &count, CFG_MAX_BLACKLIST, "01:02:03:04:05:06 // router"));
  CHECK(std::string(tbl[2].label) == "router");

  // Upsert: same MAC (different separator) updates label in place, count steady.
  CHECK(blacklistMacAdd(tbl, &count, CFG_MAX_BLACKLIST, "AABBCCDDEEFF # renamed"));
  CHECK(count == 3);
  CHECK(std::string(tbl[0].label) == "renamed");

  // Malformed MAC -> rejected, count unchanged.
  CHECK_FALSE(blacklistMacAdd(tbl, &count, CFG_MAX_BLACKLIST, "not-a-mac # x"));
  CHECK(count == 3);

  // Overflow: fill to cap with fresh MACs, then one more is dropped.
  count = 0;
  for (int i = 0; i < CFG_MAX_BLACKLIST; i++) {
    char line[32]; snprintf(line, sizeof(line), "AABBCCDDEE%02X", i & 0xFF);
    CHECK(blacklistMacAdd(tbl, &count, CFG_MAX_BLACKLIST, line));
  }
  CHECK(count == CFG_MAX_BLACKLIST);
  CHECK_FALSE(blacklistMacAdd(tbl, &count, CFG_MAX_BLACKLIST, "FFEEDDCCBBAA"));
  CHECK(count == CFG_MAX_BLACKLIST);
}

TEST_CASE("blacklistHasMac: hit / miss / empty table") {
  BlacklistMac tbl[2] = {};
  uint8_t a[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x01};
  uint8_t b[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x02};
  uint8_t c[6] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
  memcpy(tbl[0].mac, a, 6);
  memcpy(tbl[1].mac, b, 6);

  CHECK(blacklistHasMac(tbl, 2, a));
  CHECK(blacklistHasMac(tbl, 2, b));
  CHECK_FALSE(blacklistHasMac(tbl, 2, c));   // miss
  CHECK_FALSE(blacklistHasMac(tbl, 0, a));   // empty table
}

TEST_CASE("end-to-end: configured entries filter as expected (Config/SDUtils flow)") {
  BlacklistMac  macs[CFG_MAX_BLACKLIST];
  uint8_t mc = 0;
  blacklistMacAdd(macs, &mc, CFG_MAX_BLACKLIST, "38:44:BE:A4:02:A4   # core");
  blacklistMacAdd(macs, &mc, CFG_MAX_BLACKLIST, "A1B2C3D4E5F6");
  REQUIRE(mc == 2);

  uint8_t listed[6] = {0x38, 0x44, 0xBE, 0xA4, 0x02, 0xA4};
  uint8_t other[6]  = {0x00, 0x11, 0x22, 0x33, 0x44, 0x55};
  CHECK(blacklistHasMac(macs, mc, listed));
  CHECK_FALSE(blacklistHasMac(macs, mc, other));
}
