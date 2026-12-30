/*
 * Host-side Showduino protocol validation tests (no Arduino / ESP32 SDK).
 *
 * Build (from repo root or this directory):
 *   g++ -std=c++17 -Wall -Wextra -I../../protocol -o protocol_tests test_protocol.cpp
 *   ./protocol_tests
 *
 * Windows (MinGW / clang):
 *   g++ -std=c++17 -Wall -Wextra -I../../protocol -o protocol_tests.exe test_protocol.cpp
 *   .\protocol_tests.exe
 */

#include <cstdio>
#include <cstring>
#include <cstdlib>

#include "showduino_pixel_defaults.h"
#include "showduino_protocol_version.h"
#include "showduino_desk_packet.h"
#include "showduino_node_packet.h"
#include "showduino_validation.h"
#include "showduino_legacy_strings.h"
#include "showduino_message_types.h"
#include "showduino_state_wire.h"
#include "showduino_show_runtime.h"
#include "showduino_emergency_node.h"
#include "showduino_update_manager.h"
#include "showduino_legacy_strings.h"
#include "showduino_paired_system.h"

static int g_failures = 0;

static void expect(bool ok, const char *name) {
  if (ok) {
    std::printf("PASS  %s\n", name);
  } else {
    std::printf("FAIL  %s\n", name);
    g_failures++;
  }
}

static void expect_eq_int(int got, int want, const char *name) {
  if (got == want) {
    std::printf("PASS  %s\n", name);
  } else {
    std::printf("FAIL  %s (got %d want %d)\n", name, got, want);
    g_failures++;
  }
}

int main() {
  std::printf("Showduino protocol host tests\n");
  std::printf("Package %d.%d wire desk version %d\n\n",
              SHOWDUINO_PROTOCOL_VERSION_MAJOR,
              SHOWDUINO_PROTOCOL_VERSION_MINOR,
              (int)SHOWDUINO_DESK_WIRE_VERSION);

  /* ---- sizes ---- */
  expect(sizeof(ShowduinoDeskPacket) == SHOWDUINO_DESK_PACKET_SIZE_EXPECTED,
         "desk packet size == 108");
  expect(sizeof(ShowduinoNodePacket) == SHOWDUINO_NODE_PACKET_SIZE_EXPECTED,
         "node packet size == 116");

  /* ---- magic / version ---- */
  {
    ShowduinoDeskPacket p;
    showduino_desk_packet_init(&p, 1, 1000);
    expect(showduino_desk_set_command(&p, "HELLO") == 0, "desk set_command HELLO");
    expect_eq_int(showduino_validate_desk_rx(&p, sizeof(p)), SHOWDUINO_VALID,
                  "desk valid HELLO");
  }

  {
    ShowduinoDeskPacket p;
    showduino_desk_packet_init(&p, 1, 1000);
    showduino_desk_set_command(&p, "HELLO");
    p.magic = 0xDEADBEEF;
    expect_eq_int(showduino_validate_desk_rx(&p, sizeof(p)), SHOWDUINO_INVALID_MAGIC,
                  "desk invalid magic");
  }

  {
    ShowduinoDeskPacket p;
    showduino_desk_packet_init(&p, 1, 1000);
    showduino_desk_set_command(&p, "HELLO");
    p.version = 99;
    expect_eq_int(showduino_validate_desk_rx(&p, sizeof(p)), SHOWDUINO_UNSUPPORTED_VERSION,
                  "desk unsupported major/wire version");
  }

  {
    ShowduinoDeskPacket p;
    showduino_desk_packet_init(&p, 1, 1000);
    showduino_desk_set_command(&p, "HELLO");
    expect_eq_int(showduino_validate_desk_rx(&p, sizeof(p) - 1), SHOWDUINO_INVALID_SIZE,
                  "desk invalid size");
  }

  /* ---- empty / max / oversized payload ---- */
  {
    ShowduinoDeskPacket p;
    showduino_desk_packet_init(&p, 1, 1000);
    expect_eq_int(showduino_validate_desk_rx(&p, sizeof(p)), SHOWDUINO_EMPTY_PAYLOAD,
                  "desk empty payload");
  }

  {
    char maxCmd[SHOWDUINO_DESK_COMMAND_MAX];
    memset(maxCmd, 'A', SHOWDUINO_DESK_COMMAND_MAX - 1);
    maxCmd[SHOWDUINO_DESK_COMMAND_MAX - 1] = '\0';
    ShowduinoDeskPacket p;
    showduino_desk_packet_init(&p, 1, 1000);
    expect(showduino_desk_set_command(&p, maxCmd) == 0, "desk set max valid payload");
    expect_eq_int(showduino_validate_desk_rx(&p, sizeof(p)), SHOWDUINO_VALID,
                  "desk max valid payload validates");
  }

  {
    char tooLong[SHOWDUINO_DESK_COMMAND_MAX + 8];
    memset(tooLong, 'B', sizeof(tooLong) - 1);
    tooLong[sizeof(tooLong) - 1] = '\0';
    ShowduinoDeskPacket p;
    showduino_desk_packet_init(&p, 1, 1000);
    expect(showduino_desk_set_command(&p, tooLong) == -3, "desk reject oversized set_command");
  }

  /* ---- null termination ---- */
  {
    ShowduinoDeskPacket p;
    showduino_desk_packet_init(&p, 1, 1000);
    memset(p.command, 'X', SHOWDUINO_DESK_COMMAND_MAX);
    expect_eq_int(showduino_validate_desk_rx(&p, sizeof(p)), SHOWDUINO_PAYLOAD_NOT_TERMINATED,
                  "desk unterminated payload");
  }

  /* ---- safe copy ---- */
  {
    char buf[8];
    expect_eq_int(showduino_safe_copy_command(buf, sizeof(buf), "OK"), SHOWDUINO_VALID,
                  "safe_copy short");
    expect(strcmp(buf, "OK") == 0, "safe_copy contents");
    expect_eq_int(showduino_safe_copy_command(buf, sizeof(buf), "TOO_LONG!"),
                  SHOWDUINO_PAYLOAD_TOO_LONG, "safe_copy reject oversized");
    expect_eq_int(showduino_safe_copy_command(buf, sizeof(buf), ""), SHOWDUINO_EMPTY_PAYLOAD,
                  "safe_copy empty");
  }

  /* ---- node packet ---- */
  {
    ShowduinoNodePacket n;
    showduino_node_packet_init(&n, "RELAY", 7);
    expect(showduino_node_set_command(&n, "RELAY:1:ON") == 0, "node set_command");
    expect_eq_int(showduino_validate_node_rx(&n, sizeof(n)), SHOWDUINO_VALID, "node valid");
  }

  {
    ShowduinoNodePacket n;
    showduino_node_packet_clear(&n);
    showduino_node_set_command(&n, "RELAY:1:ON");
    expect_eq_int(showduino_validate_node_rx(&n, sizeof(n)), SHOWDUINO_INVALID_NODE_TYPE,
                  "node empty type");
  }

  /* ---- legacy string mapping ---- */
  expect_eq_int(showduino_legacy_map_command(SHOWDUINO_LEGACY_SHOW_START),
                SHOWDUINO_MSG_SHOW_START_REQUEST, "map SHOW:START");
  expect_eq_int(showduino_legacy_map_command(SHOWDUINO_LEGACY_SHOW_STOP),
                SHOWDUINO_MSG_SHOW_STOP_REQUEST, "map SHOW:STOP");
  expect_eq_int(showduino_legacy_map_command(SHOWDUINO_LEGACY_SHOW_PAUSE),
                SHOWDUINO_MSG_SHOW_PAUSE_REQUEST, "map SHOW:PAUSE");
  expect_eq_int(showduino_legacy_map_command(SHOWDUINO_LEGACY_SHOW_RESUME),
                SHOWDUINO_MSG_SHOW_RESUME_REQUEST, "map SHOW:RESUME");
  expect_eq_int(showduino_legacy_map_command(SHOWDUINO_LEGACY_EMERGENCY_STOP),
                SHOWDUINO_MSG_EMERGENCY_ACTIVATE_REQUEST, "map EMERGENCY:STOP");
  expect_eq_int(showduino_legacy_map_command(SHOWDUINO_LEGACY_EMERGENCY_CLEAR),
                SHOWDUINO_MSG_EMERGENCY_CLEAR_REQUEST, "map EMERGENCY:CLEAR");
  expect(strcmp(SHOWDUINO_LEGACY_EMERGENCY_CLEAR_REJECTED_SUPERSEDED,
                "EMERGENCY:CLEAR:REJECTED:SUPERSEDED") == 0,
         "superseded reject token");
  expect_eq_int(showduino_legacy_map_command(SHOWDUINO_LEGACY_EMERGENCY_CLEAR_CONFIRM),
                SHOWDUINO_MSG_EMERGENCY_CLEAR_REQUEST, "map EMERGENCY:CLEAR_CONFIRM");
  expect_eq_int(showduino_legacy_map_command(SHOWDUINO_LEGACY_EMERGENCY_CLEAR_REQUEST),
                SHOWDUINO_MSG_EMERGENCY_CLEAR_PENDING, "map EMERGENCY:CLEAR_REQUEST");
  expect_eq_int(showduino_legacy_map_command(SHOWDUINO_LEGACY_EMERGENCY_CLEAR_CANCEL),
                SHOWDUINO_MSG_EMERGENCY_CLEAR_CANCEL, "map EMERGENCY:CLEAR_CANCEL");
  expect_eq_int(showduino_legacy_map_command(SHOWDUINO_LEGACY_DIRECTOR_LOCATE),
                SHOWDUINO_MSG_DIRECTOR_LOCATE, "map DIRECTOR:LOCATE");
  expect_eq_int(showduino_legacy_map_command("RELAY:1:ON"), SHOWDUINO_MSG_RELAY_SET_REQUEST,
                "map RELAY:1:ON");
  expect_eq_int(showduino_legacy_map_command("RELAY:1:OFF"), SHOWDUINO_MSG_RELAY_SET_REQUEST,
                "map RELAY:1:OFF");
  expect_eq_int(showduino_legacy_map_command("RELAY:3:TOGGLE"),
                SHOWDUINO_MSG_RELAY_TOGGLE_DEPRECATED, "map deprecated TOGGLE");
  expect_eq_int(showduino_legacy_map_command("NOT_A_REAL_CMD"), SHOWDUINO_MSG_UNKNOWN,
                "map unknown command");
  expect_eq_int(showduino_legacy_map_command("PRODUCTION:LIST"),
                SHOWDUINO_MSG_PRODUCTION_LIST_REQUEST, "map PRODUCTION:LIST");
  expect_eq_int(showduino_legacy_map_command("PRODUCTION:LOAD:system_test"),
                SHOWDUINO_MSG_PRODUCTION_LOAD_REQUEST, "map PRODUCTION:LOAD");
  expect_eq_int(showduino_legacy_map_command("PRODUCTION:UNLOAD"),
                SHOWDUINO_MSG_PRODUCTION_UNLOAD_REQUEST, "map PRODUCTION:UNLOAD");
  expect_eq_int(showduino_legacy_map_command("PRODUCTION:STATUS"),
                SHOWDUINO_MSG_PRODUCTION_STATUS_REQUEST, "map PRODUCTION:STATUS");
  expect(showduino_legacy_is_toggle("RELAY:2:TOGGLE") != 0, "is_toggle true");
  expect(showduino_legacy_is_toggle("RELAY:2:ON") == 0, "is_toggle false for ON");

  /* ---- relay parse ---- */
  {
    int ch = 0;
    ShowduinoRelayState st = SHOWDUINO_RELAY_OFF;
    expect(showduino_legacy_parse_relay_set("RELAY:1:ON", &ch, &st) == 0, "parse RELAY:1:ON");
    expect(ch == 1 && st == SHOWDUINO_RELAY_ON, "parse ON values");
    expect(showduino_legacy_parse_relay_set("RELAY:8:OFF", &ch, &st) == 0, "parse RELAY:8:OFF");
    expect(ch == 8 && st == SHOWDUINO_RELAY_OFF, "parse OFF values");
    expect(showduino_legacy_parse_relay_set("RELAY:1:TOGGLE", &ch, &st) != 0,
           "parse rejects TOGGLE");
    expect(showduino_legacy_parse_relay_set("RELAY:9:ON", &ch, &st) != 0,
           "parse rejects channel 9");
    expect_eq_int(showduino_validate_relay_channel(1), SHOWDUINO_VALID, "relay ch 1 valid");
    expect_eq_int(showduino_validate_relay_channel(0), SHOWDUINO_INVALID_RELAY_CHANNEL,
                  "relay ch 0 invalid");
  }

  /* ---- Stage 3 state wire parsing ---- */
  {
    expect_eq_int(showduino_parse_state_show("STATE:SHOW:IDLE"), SHOWDUINO_SHOW_WIRE_IDLE,
                  "parse STATE:SHOW:IDLE");
    expect_eq_int(showduino_parse_state_show("STATE:SHOW:PLAYING"), SHOWDUINO_SHOW_WIRE_PLAYING,
                  "parse STATE:SHOW:PLAYING");
    expect_eq_int(showduino_parse_state_show("STATE:SHOW:EMERGENCY"), SHOWDUINO_SHOW_WIRE_EMERGENCY,
                  "parse STATE:SHOW:EMERGENCY");
    expect_eq_int(showduino_parse_state_emergency("STATE:EMERGENCY:ACTIVE"),
                  SHOWDUINO_EMERGENCY_WIRE_ACTIVE, "parse STATE:EMERGENCY:ACTIVE");
    expect_eq_int(showduino_parse_state_emergency("STATE:EMERGENCY:CLEAR"),
                  SHOWDUINO_EMERGENCY_WIRE_CLEAR, "parse STATE:EMERGENCY:CLEAR");
    expect_eq_int(showduino_parse_state_node_relay("STATE:NODE:RELAY:ONLINE"),
                  SHOWDUINO_NODE_WIRE_ONLINE, "parse NODE ONLINE");
    expect_eq_int(showduino_parse_state_node_relay("STATE:NODE:RELAY:OFFLINE"),
                  SHOWDUINO_NODE_WIRE_OFFLINE, "parse NODE OFFLINE");

    int ch = 0;
    ShowduinoRelayKnowledgeWire rk = SHOWDUINO_RELAY_WIRE_INVALID;
    expect(showduino_parse_state_relay("STATE:RELAY:1:ON", &ch, &rk) == 0, "parse STATE:RELAY:1:ON");
    expect(ch == 1 && rk == SHOWDUINO_RELAY_WIRE_ON, "STATE relay ON values");
    expect(showduino_parse_state_relay("STATE:RELAY:2:OFF", &ch, &rk) == 0, "parse STATE:RELAY:2:OFF");
    expect(ch == 2 && rk == SHOWDUINO_RELAY_WIRE_OFF, "STATE relay OFF values");
    expect(showduino_parse_state_relay("STATE:RELAY:3:UNKNOWN", &ch, &rk) == 0,
           "parse STATE:RELAY:3:UNKNOWN");
    expect(rk == SHOWDUINO_RELAY_WIRE_UNKNOWN, "STATE relay UNKNOWN value");

    char reason[32];
    expect(showduino_parse_relay_outcome("REJECTED:RELAY:4:EMERGENCY_ACTIVE",
                                         SHOWDUINO_WIRE_REJECTED_RELAY_PREFIX,
                                         &ch, reason, sizeof(reason)) == 0,
           "parse REJECTED:RELAY");
    expect(ch == 4 && strcmp(reason, "EMERGENCY_ACTIVE") == 0, "REJECTED reason");
    expect(showduino_parse_relay_outcome("FAILED:RELAY:5:TIMEOUT",
                                         SHOWDUINO_WIRE_FAILED_RELAY_PREFIX,
                                         &ch, reason, sizeof(reason)) == 0,
           "parse FAILED:RELAY");
    expect(ch == 5 && strcmp(reason, "TIMEOUT") == 0, "FAILED reason");

    expect(strcmp(SHOWDUINO_WIRE_SNAPSHOT_BEGIN, "SNAPSHOT:BEGIN") == 0, "SNAPSHOT:BEGIN token");
    expect(strcmp(SHOWDUINO_WIRE_SNAPSHOT_END, "SNAPSHOT:END") == 0, "SNAPSHOT:END token");
    expect(strncmp(SHOWDUINO_WIRE_UNSUPPORTED_PREFIX, "UNSUPPORTED:", 12) == 0,
           "UNSUPPORTED prefix");
    expect(strncmp(SHOWDUINO_WIRE_ACCEPTED_RELAY_PREFIX, "ACCEPTED:RELAY:", 15) == 0,
           "ACCEPTED:RELAY prefix");
  }

  /* Absolute relay requests preferred; TOGGLE rejected by set-parser when unknown */
  {
    int ch = 0;
    ShowduinoRelayState st = SHOWDUINO_RELAY_OFF;
    expect(showduino_legacy_parse_relay_set("RELAY:1:ON", &ch, &st) == 0, "absolute ON request");
    expect(showduino_legacy_parse_relay_set("RELAY:1:OFF", &ch, &st) == 0, "absolute OFF request");
    expect(showduino_legacy_map_command("RELAY:1:TOGGLE") == SHOWDUINO_MSG_RELAY_TOGGLE_DEPRECATED,
           "TOGGLE remains deprecated mapping");
  }

  /* Invalid packet rejected before payload use */
  {
    ShowduinoDeskPacket bad = {};
    bad.magic = 0;
    bad.version = 1;
    strcpy(bad.command, "HELLO");
    expect_eq_int(showduino_validate_desk_rx(&bad, sizeof(bad)), SHOWDUINO_INVALID_MAGIC,
                  "invalid desk rejected before parse");
  }

  /* ---- Stage 6 ShowRuntime ---- */
  {
    expect(showRuntimeCanTransition(SHOW_STATE_BOOTING, SHOW_STATE_IDLE) != 0,
           "BOOTING→IDLE allowed");
    expect(showRuntimeCanTransition(SHOW_STATE_IDLE, SHOW_STATE_RUNNING) == 0,
           "IDLE→RUNNING rejected");
    expect(showRuntimeCanTransition(SHOW_STATE_SHOW_LOADED, SHOW_STATE_RUNNING) != 0,
           "SHOW_LOADED→RUNNING allowed");
    expect(showRuntimeCanTransition(SHOW_STATE_RUNNING, SHOW_STATE_PAUSED) != 0,
           "RUNNING→PAUSED allowed");
    expect(showRuntimeCanTransition(SHOW_STATE_EMERGENCY_STOP, SHOW_STATE_RUNNING) != 0,
           "EMERGENCY_STOP→RUNNING allowed");
    expect(showRuntimeCanTransition(SHOW_STATE_EMERGENCY_STOP, SHOW_STATE_SHOW_LOADED) != 0,
           "EMERGENCY_STOP→SHOW_LOADED allowed");

    ShowRuntime rt;
    showRuntimeClear(&rt);
    expect(showRuntimeTransition(&rt, SHOW_STATE_IDLE, 1) != 0, "to IDLE");
    expect(showRuntimeTransition(&rt, SHOW_STATE_SHOW_LOADED, 2) != 0, "to SHOW_LOADED");
    rt.elapsedMs = 42000;
    rt.remainingMs = 138000;
    rt.totalDurationMs = 180000;
    rt.currentCue = 3;
    rt.totalCues = 42;
    strncpy(rt.showName, "ZombieBurst", sizeof(rt.showName) - 1);
    showRuntimeSyncFlags(&rt);

    char wire[96];
    expect(showRuntimeSerialize(&rt, wire, sizeof(wire)) != 0, "serialize runtime");
    expect(strlen(wire) < 96, "runtime wire fits desk cmd");

    ShowRuntime parsed;
    expect(showRuntimeParse(wire, &parsed) != 0, "parse runtime");
    expect_eq_int((int)parsed.state, (int)SHOW_STATE_SHOW_LOADED, "parsed state");
    expect(strcmp(parsed.showName, "ZombieBurst") == 0, "parsed name");
    expect(parsed.elapsedMs == 42000 && parsed.totalCues == 42, "parsed clocks/cues");

    char stbuf[48];
    expect(showStateSerialize(SHOW_STATE_RUNNING, stbuf, sizeof(stbuf)) != 0, "SHOW:STATE ser");
    expect(strcmp(stbuf, "SHOW:STATE:RUNNING") == 0, "SHOW:STATE:RUNNING token");
    expect(strcmp(showStateLegacyToken(SHOW_STATE_RUNNING), "PLAYING") == 0, "legacy PLAYING");
    expect(strcmp(SHOW_STATE_QUERY, "SHOW:STATE?") == 0, "SHOW:STATE? token");
  }

  /* ---- Emergency Node Protocol 1.0 additive ---- */
  {
    expect(strcmp(SHOWDUINO_LEGACY_ROUTE_EMERGENCY, "ROUTE:EMERGENCY:") == 0,
           "ROUTE:EMERGENCY token");
    expect(showduino_emergency_is_clear_token("ESTOP:CLEAR") != 0, "ESTOP:CLEAR rejected");
    expect(showduino_emergency_parse_command("ESTOP:CLEAR") ==
               SHOWDUINO_ESTOP_CMD_REJECT_CLEAR,
           "parse rejects ESTOP:CLEAR");
    expect(showduino_emergency_parse_command("EMERGENCY:CLEAR") ==
               SHOWDUINO_ESTOP_CMD_GLOBAL_OBSERVED,
           "P4 fan-out CLEAR is observed");
    char next[16];
    expect(showduino_emergency_next_id("ESTOP-01", next, sizeof(next)) != 0,
           "next after ESTOP-01");
    expect(strcmp(next, "ESTOP-02") == 0, "ESTOP-01 -> ESTOP-02");
    expect(showduino_parse_state_node_emergency("STATE:NODE:EMERGENCY:FAULT") ==
               SHOWDUINO_EMERGENCY_NODE_WIRE_FAULT,
           "emergency node FAULT wire");
    expect(showduino_parse_state_safety_estop_fault("STATE:SAFETY:ESTOP:FAULT") == 1,
           "safety fault wire");
    expect(showduino_update_apply_allowed(0, 0) == 0, "system-wide apply blocked");
    expect(showduino_update_component_ota_available("comms") != 0, "comms OTA available");
    expect(showduino_update_component_ota_available("emergency") == 0,
           "emergency OTA remains unavailable");
    expect(strcmp(SHOWDUINO_UPDATE_POLICY_ONE_AT_TIME,
                  SHOWDUINO_EMERGENCY_UPDATE_POLICY) == 0,
           "update manager reuses Emergency gate policy");
  }

  std::printf("\n");
  expect_eq_int(showduino_pixel_boot_count(0, 512), 10, "unconfigured line boots at ten");
  expect_eq_int(showduino_pixel_boot_count(1, 512), 10, "saved small line normalised to ten");
  expect_eq_int(showduino_pixel_boot_count(9, 512), 10, "minimum boundary");
  expect_eq_int(showduino_pixel_boot_count(10, 512), 10, "ten remains ten");
  expect_eq_int(showduino_pixel_boot_count(100, 512), 100, "larger commissioned line retained");
  expect_eq_int(showduino_pixel_boot_count(513, 512), 10, "invalid saved count falls back");
  {
    /* Paired-system Stage 1: observe + warn, adoption only in Setup Mode. */
    ShowduinoPairedRegistry reg;
    showduino_paired_init(&reg);
    const uint8_t macA[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x01};
    const uint8_t macB[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x02};
    ShowduinoPairedNode *node = nullptr;
    expect(showduino_paired_note_sender(&reg, "PIXEL", macA, "LED-01", 1000, &node) ==
               SHOWDUINO_PAIRED_NEW_UNKNOWN,
           "paired: first unknown sender warns as new");
    expect(showduino_paired_note_sender(&reg, "PIXEL", macA, "LED-01", 2000, nullptr) ==
               SHOWDUINO_PAIRED_UNKNOWN,
           "paired: repeat unknown sender still unknown, not blocked");
    expect(showduino_paired_unknown_active_count(&reg, 2000) == 1,
           "paired: unknown active count");
    expect(showduino_paired_adopt(&reg, "PIXEL", macA, 2000) == 0,
           "paired: adoption refused outside Setup Mode");
    showduino_paired_setup_start(&reg, 2000, 120000);
    expect(showduino_paired_setup_active(&reg, 3000) == 1,
           "paired: setup mode active");
    expect(showduino_paired_adopt(&reg, "PIXEL", macA, 3000) == 1,
           "paired: one-tap adopt inside Setup Mode");
    expect(showduino_paired_note_sender(&reg, "PIXEL", macA, "LED-01", 4000, nullptr) ==
               SHOWDUINO_PAIRED_KNOWN,
           "paired: adopted node is known");
    expect(showduino_paired_note_sender(&reg, "MOSFET", macB, "MOSFET-02", 4000, nullptr) ==
               SHOWDUINO_PAIRED_NEW_UNKNOWN,
           "paired: second unknown warns");
    expect(showduino_paired_adopt_all_seen(&reg, 5000) == 1,
           "paired: adopt-all-seen adopts talking unknowns");
    expect(showduino_paired_adopted_count(&reg) == 2,
           "paired: adopted count");
    expect(showduino_paired_setup_active(&reg, 2000 + 120000) == 0,
           "paired: setup mode auto-expires");
    expect(showduino_paired_setup_remaining_ms(&reg, 2000 + 120001) == 0,
           "paired: expired setup has no remaining time");
    /* Same MAC, different claimed type = separate visible identity. */
    expect(showduino_paired_note_sender(&reg, "LAMP", macA, "", 6000, nullptr) ==
               SHOWDUINO_PAIRED_NEW_UNKNOWN,
           "paired: same MAC claiming another type is unknown");
    /* Restore persisted adopted node, unseen until it talks. */
    ShowduinoPairedRegistry reg2;
    showduino_paired_init(&reg2);
    expect(showduino_paired_restore_adopted(&reg2, "PIXEL", macA, "LED-01") == 1,
           "paired: restore adopted");
    expect(showduino_paired_unknown_active_count(&reg2, 1000) == 0,
           "paired: restored unseen node is not an unknown warning");
    expect(showduino_paired_note_sender(&reg2, "PIXEL", macA, "LED-01", 1000, nullptr) ==
               SHOWDUINO_PAIRED_KNOWN,
           "paired: restored node known when it talks");
    uint8_t parsed[6];
    expect(showduino_paired_mac_parse("AA:BB:CC:DD:EE:01", parsed) == 1 &&
               memcmp(parsed, macA, 6) == 0,
           "paired: MAC parse");
    expect(showduino_paired_mac_parse("not-a-mac", parsed) == 0,
           "paired: bad MAC rejected");
    expect(showduino_paired_mac_parse("00:00:00:00:00:00", parsed) == 0,
           "paired: zero MAC rejected");
  }

  if (g_failures == 0) {
    std::printf("All tests passed.\n");
    return 0;
  }
  std::printf("%d test(s) failed.\n", g_failures);
  return 1;
}
