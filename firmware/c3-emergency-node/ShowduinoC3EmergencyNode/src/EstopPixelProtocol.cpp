#include "EstopPixelProtocol.h"
#include "EstopPixelEngine.h"
#include "EspNowEmergencyTransport.h"
#include "../BoardConfig.h"
#include "../../../protocol/showduino_pixel_node.h"
#include "../../../protocol/showduino_cue_dedup.h"
#include "../../../protocol/showduino_log.h"
#include "../../../protocol/showduino_node_packet.h"

/*
 * Pixel capability on the Emergency Node peer (ESTOP-xx).
 * Accepts PIXEL:* and ESTOP:NODE:PIXEL:* — never invents LED-xx identity.
 *
 * Round-2: this is the SAFETY-CRITICAL pixel line (ESTOP white). Its
 * effects are deduplicated like every other pixel receiver, and it
 * never pauses: a show pause must never freeze emergency white.
 * A PIXEL:SHOW:PAUSE aimed at it is explicitly refused so a sender
 * bug cannot hide the emergency line behind a frozen frame.
 */

static bool sShowOwned = false;
static bool sHadRadio = false;
static uint8_t sLastLatchPixel = 0xFF;
// Round-2 retry deduplication: a retried theatrical cue re-sends
// PIXEL:ACCEPTED without re-executing (a lost ACK must never restart
// an effect on the safety line).
static ShowduinoCueDedup::CueDedup sDedup;

static void report(const char *line, uint32_t seq) {
  if (!line || !line[0]) return;
  if (!strncmp(line, "PIXEL:STATUS:", 13) || !strncmp(line, "PIXEL:CAPS:", 11)) {
    SD_LOGT("ESTOP-PIX", "%s", line);
  } else if (strstr(line, "REJECTED") || strstr(line, "ERROR") || strstr(line, "FAILED")) {
    SD_LOGW("ESTOP-PIX", "%s", line);
  } else {
    SD_LOGI("ESTOP-PIX", "%s", line);
  }
  emergencyEspNowSend(line, seq);
}

void estopPixelProtocolBegin() {
  sShowOwned = false;
  sHadRadio = emergencyEspNowLinkFresh();
  sLastLatchPixel = 0xFF;
}

bool estopPixelShowControlled() { return sShowOwned; }

void estopPixelProtocolOnEmergencyLatch(bool latched) {
  /* Assert path must already have queued/sent ESTOP before this runs. */
  if (latched) {
    pixelEngineOnEmergency(true);
  }
}

void estopPixelProtocolOnGlobalClearNormal() {
  /* Legitimate clear + button released: BLACK, do not auto-resume FX. */
  pixelEngineOnEmergency(false);
  pixelEngineBlackout();
}

void estopPixelProtocolOnRadioLost() {
  if (pixelEngineEmergency()) return; /* Emergency White stays authoritative */
  if (sShowOwned || pixelEngineReady()) {
    Serial.println("[ESTOP-PIX] Fail-safe blackout — radio/authority lost");
    pixelEngineBlackout();
  }
  sShowOwned = false;
}

void estopPixelProtocolOnRadioRestored() {
  /* Ownership re-granted via ESTOP:OWN:GRANT / PIXEL:OWN:GRANT. */
}

bool estopPixelProtocolApply(const char *command, uint32_t sequence) {
  if (!command || !command[0]) return false;

  const char *work = command;
  if (!strncmp(command, "ESTOP:NODE:PIXEL:", 17)) {
    work = command + 17;
  } else if (!strncmp(command, "EMERGENCY:NODE:PIXEL:", 21)) {
    work = command + 21;
  } else if (!strncmp(command, "PIXEL:", 6)) {
    work = command;
  } else if (!strcmp(command, "PIXEL:OWN:GRANT") || !strcmp(command, "OWN:GRANT")) {
    work = "PIXEL:OWN:GRANT";
  } else {
    return false;
  }

  char innerBuf[SHOWDUINO_NODE_COMMAND_MAX];
  if (strncmp(work, "PIXEL:", 6) != 0 && strncmp(work, "EMERGENCY:", 10) != 0 &&
      strcmp(work, "OWN:GRANT") != 0) {
    snprintf(innerBuf, sizeof(innerBuf), "PIXEL:%s", work);
    work = innerBuf;
  } else if (!strcmp(work, "OWN:GRANT")) {
    work = "PIXEL:OWN:GRANT";
  }

  const ShowduinoPixelCmd cmd = showduino_pixel_classify_command(work);

  // Round-2: the safety line never pauses. Refuse a show-clock PAUSE
  // aimed at it (P4 never sends one — this guards a sender bug).
  if (strstr(work, "SHOW:PAUSE:") != nullptr) {
    report("PIXEL:SHOW:PAUSE:REJECTED:SAFETY_LINE", sequence);
    return true;
  }

  if (cmd == SHOWDUINO_PIXEL_CMD_OWN_GRANT) {
    const bool entered = !sShowOwned;
    sShowOwned = true;
    if (entered) {
      /* First grant clears local/web tests — keepalive grants must not flash black. */
      pixelEngineBlackout();
    }
    report("PIXEL:OWNED", sequence);
    char caps[96];
    snprintf(caps, sizeof(caps), "PIXEL:CAPS:%s", SHOWDUINO_PIXEL_CAPS);
    report(caps, sequence);
    return true;
  }

  if (cmd == SHOWDUINO_PIXEL_CMD_EMERGENCY_STOP) {
    pixelEngineOnEmergency(true);
    report("PIXEL:EMERGENCY", sequence);
    return true;
  }

  if (cmd == SHOWDUINO_PIXEL_CMD_EMERGENCY_CLEAR) {
    /* P4 clear token for pixel engine only — Emergency latch is separate. */
    if (!pixelEngineEmergency()) {
      pixelEngineBlackout();
    }
    report("PIXEL:IDLE", sequence);
    return true;
  }

  if (cmd == SHOWDUINO_PIXEL_CMD_STATUS) {
    char reply[SHOWDUINO_NODE_COMMAND_MAX];
    pixelEngineHandleCommand("PIXEL:STATUS", reply, sizeof(reply));
    if (reply[0]) report(reply, sequence);
    char caps[96];
    snprintf(caps, sizeof(caps), "PIXEL:CAPS:%s", SHOWDUINO_PIXEL_CAPS);
    report(caps, sequence);
    return true;
  }

  /* Local Emergency latch always wins over theatrical Pixel commands. */
  if (pixelEngineEmergency() && showduino_pixel_cmd_theatrical(cmd) &&
      cmd != SHOWDUINO_PIXEL_CMD_OFF) {
    report("PIXEL:REJECTED:EMERGENCY_ACTIVE", sequence);
    return true;
  }

  // Round-2 retry deduplication: a theatrical cue with a non-zero seq
  // this line already executed is a lost-ACK retry. Re-send
  // PIXEL:ACCEPTED without re-executing the effect. A stale seq is
  // never executed. EMERGENCY_STOP / EMERGENCY_CLEAR are never
  // deduplicated (P4 resends them every reconciliation tick).
  if (sequence && showduino_pixel_cmd_theatrical(cmd)) {
    const ShowduinoCueDedup::DedupResult seen =
        sDedup.shouldExecute(sequence, work);
    if (seen == ShowduinoCueDedup::DedupResult::Duplicate) {
      char accepted[48];
      snprintf(accepted, sizeof(accepted), "PIXEL:ACCEPTED:%lu", (unsigned long)sequence);
      report(accepted, sequence);
      return true;
    }
    if (seen == ShowduinoCueDedup::DedupResult::Stale) {
      char line[64];
      snprintf(line, sizeof(line), "PIXEL:FAILED:%lu:STALE", (unsigned long)sequence);
      report(line, sequence);
      return true;
    }
  }

  char reply[SHOWDUINO_NODE_COMMAND_MAX];
  if (pixelEngineHandleCommand(work, reply, sizeof(reply))) {
    if (reply[0]) report(reply, sequence);
    // AUD-C01(b): per-cue delivery receipt, same wire format as the C3
    // Pixel Node. This path has no origin flag; every caller is the
    // radio path, and a zero sequence means no P4 receipt is waiting.
    if (reply[0] && sequence &&
        showduino_pixel_cmd_theatrical(cmd) &&
        strncmp(reply, "PIXEL:ERROR:", 12) != 0 &&
        strncmp(reply, "PIXEL:REJECTED:", 15) != 0) {
      char accepted[48];
      snprintf(accepted, sizeof(accepted), "PIXEL:ACCEPTED:%lu", (unsigned long)sequence);
      report(accepted, sequence);
    }
    return true;
  }

  report("PIXEL:FAILED:BAD_COMMAND", sequence);
  return true;
}

void estopPixelProtocolService() {
  const bool radio = emergencyEspNowLinkFresh();
  if (sHadRadio && !radio) {
    estopPixelProtocolOnRadioLost();
  } else if (!sHadRadio && radio) {
    estopPixelProtocolOnRadioRestored();
  }
  sHadRadio = radio;

  /* Service renderer after Emergency input/assert path (caller order). */
  pixelEngineService();
  (void)sLastLatchPixel;
}
