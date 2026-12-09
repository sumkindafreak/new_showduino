#include <cstdio>
#include <cstring>

#include "../../protocol/showduino_web_timeline_upload_policy.h"

static int failures = 0;

static void expect(bool condition, const char *name) {
  std::printf("%s  %s\n", condition ? "PASS" : "FAIL", name);
  if (!condition) ++failures;
}

int main() {
  using namespace ShowduinoWebTimelineUploadPolicy;

  expect(envelopeAllowed("SHOW:TL:BEGIN"), "allows timeline begin");
  expect(envelopeAllowed("SHOW:TL:END"), "allows timeline end");

  const char *payload = nullptr;
  expect(cueEnvelopeAllowed("SHOW:TL:C:0:PIXEL:SEGMENT:0:START", &payload),
         "allows pixel cue envelope");
  expect(payload && std::strcmp(payload, "PIXEL:SEGMENT:0:START") == 0,
         "returns nested pixel payload");

  payload = nullptr;
  expect(cueEnvelopeAllowed("SHOW:TL:C:2500:AUDIO:NODE:STOP", &payload),
         "allows audio-node cue envelope");
  expect(payload && std::strcmp(payload, "AUDIO:NODE:STOP") == 0,
         "returns nested audio payload");

  // AUD-H13: the Studio envelope families (must match
  // js/studio-deploy.js UPLOAD_PAYLOAD_FAMILIES).
  payload = nullptr;
  expect(cueEnvelopeAllowed("SHOW:TL:C:100:MOSFET:NODE:MOSFET-01:OUT:1:LEVEL:80", &payload),
         "allows mosfet cue envelope");
  expect(payload && std::strcmp(payload, "MOSFET:NODE:MOSFET-01:OUT:1:LEVEL:80") == 0,
         "returns nested mosfet payload");
  expect(cueEnvelopeAllowed("SHOW:TL:C:100:ESTOP:NODE:PIXEL:SEGMENT:0:START", &payload),
         "allows estop-pixel cue envelope");
  expect(cueEnvelopeAllowed("SHOW:TL:C:100:LAMP:NODE:LAMP-01:IGNITE", &payload),
         "allows lamp cue envelope");
  expect(cueEnvelopeAllowed("SHOW:TL:C:100:INTERNAL:LOG:scene-1:lights up", &payload),
         "allows internal log cue envelope");
  expect(cueEnvelopeAllowed("SHOW:TL:C:100:INTERNAL:TEST:c0001:smoke", &payload),
         "allows internal test cue envelope");
  // AUD-H10 deploy half / AUD-H21: AMBIENCE: is a timeline family so the
  // Time Machine production's p4-ambience clips can RAM-deploy. The
  // envelope is a family gate only — the P4's webCommandAllowed applies
  // showduinoAmbienceCommandAllowed to the nested payload, so a bad
  // ambience path passes this gate and is refused there.
  payload = nullptr;
  expect(cueEnvelopeAllowed("SHOW:TL:C:100:AMBIENCE:VOLUME:30", &payload),
         "allows ambience volume cue envelope");
  expect(payload && std::strcmp(payload, "AMBIENCE:VOLUME:30") == 0,
         "returns nested ambience payload");
  expect(cueEnvelopeAllowed("SHOW:TL:C:100:AMBIENCE:LOOP:/showduino/audio/ambience/machine.wav", &payload),
         "allows ambience loop cue envelope");
  expect(cueEnvelopeAllowed("SHOW:TL:C:100:AMBIENCE:PLAY:/showduino/audio/ambience/whales.wav", &payload),
         "allows ambience play cue envelope");
  expect(cueEnvelopeAllowed("SHOW:TL:C:100:AMBIENCE:STOP:/showduino/audio/ambience/machine.wav", &payload),
         "allows ambience per-clip stop cue envelope");
  expect(cueEnvelopeAllowed("SHOW:TL:C:100:AMBIENCE:PLAY:/showduino/audio/system/boot.wav", &payload),
         "ambience path outside ambience dir passes the family gate (P4 detail validation refuses it)");
  expect(!cueEnvelopeAllowed("SHOW:TL:C:100:AMBIENCE", &payload),
         "rejects bare AMBIENCE without the colon family prefix");
  // Bare ESTOP:NODE: without the PIXEL: segment must not slip through:
  // node control traffic is not a timeline payload family.
  expect(!cueEnvelopeAllowed("SHOW:TL:C:100:ESTOP:NODE:LED-01:PIXEL:BLACKOUT"),
         "rejects estop-node id form (only ESTOP:NODE:PIXEL: is a family)");
  expect(!cueEnvelopeAllowed("SHOW:TL:C:100:INTERNAL:FOO:bar"),
         "rejects other INTERNAL: families");
  expect(!cueEnvelopeAllowed("SHOW:TL:C:100:MOSFET:OUT:1:LEVEL:80"),
         "rejects mosfet without node prefix");
  expect(!cueEnvelopeAllowed("SHOW:TL:C:100:LAMP:IGNITE"),
         "rejects lamp without node prefix");

  expect(!cueEnvelopeAllowed("SHOW:TL:C::PIXEL:OFF"),
         "rejects missing timestamp");
  expect(!cueEnvelopeAllowed("SHOW:TL:C:-1:PIXEL:OFF"),
         "rejects negative timestamp");
  expect(!cueEnvelopeAllowed("SHOW:TL:C:abc:PIXEL:OFF"),
         "rejects non-numeric timestamp");
  expect(!cueEnvelopeAllowed("SHOW:TL:C:4294967296:PIXEL:OFF"),
         "rejects timestamp above uint32");
  expect(!cueEnvelopeAllowed("SHOW:TL:C:10:"),
         "rejects empty nested command");

  expect(!cueEnvelopeAllowed("SHOW:TL:C:10:EMERGENCY:STOP"),
         "rejects nested emergency command");
  expect(!cueEnvelopeAllowed("SHOW:TL:C:10:SHOW:START"),
         "rejects nested show command");
  expect(!cueEnvelopeAllowed("SHOW:TL:C:10:PRODUCTION:UNLOAD"),
         "rejects nested production command");
  expect(!cueEnvelopeAllowed("SHOW:TL:C:10:NET:APPLY"),
         "rejects nested network command");
  expect(!cueEnvelopeAllowed("SHOW:TL:C:10:AUDIO:TEST:EMERGENCY"),
         "rejects P4 system-audio command");
  expect(!cueEnvelopeAllowed("SHOW:TL:C:10:RELAY:1:ON"),
         "rejects legacy relay command");
  expect(!cueEnvelopeAllowed("SHOW:TL:C:10:DMX:1:255"),
         "rejects parked DMX command");

  const char *longPayload =
      "SHOW:TL:C:10:PIXEL:SEGMENT:0:COLOR:123:123:123:EXTRA:EXTRA:EXTRA:EXTRA:EXTRA:EXTRA";
  expect(!cueEnvelopeAllowed(longPayload),
         "rejects nested command over TimelineEngine limit");

  expect(!envelopeAllowed("SHOW:TL:ABORT"),
         "rejects unknown timeline envelope");
  expect(!envelopeAllowed("PIXEL:OFF"),
         "policy is envelope-only, not a general web whitelist");

  if (failures == 0) {
    std::printf("All web timeline upload policy tests passed.\n");
    return 0;
  }

  std::printf("%d web timeline upload policy test(s) failed.\n", failures);
  return 1;
}
