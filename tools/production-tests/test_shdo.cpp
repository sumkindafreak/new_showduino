#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#include "../../protocol/showduino_shdo.h"
#include "../../protocol/showduino_pixel_defaults.h"
#include "../../firmware/stage-engine-p4/ShowduinoStageEngineP4/src/ProductionFormat.h"

static bool loadFile(const char *path, std::string *out) {
  if (!path || !out) return false;
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  out->assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return !out->empty();
}

static bool loadFirstAudioExample(std::string *out, std::string *usedPath) {
  static const char *kCandidates[] = {
      "../../examples/productions/first-audio-test.shdo",
      "../examples/productions/first-audio-test.shdo",
      "examples/productions/first-audio-test.shdo",
      "first-audio-test.shdo",
      nullptr};
  for (int i = 0; kCandidates[i]; ++i) {
    if (loadFile(kCandidates[i], out)) {
      if (usedPath) *usedPath = kCandidates[i];
      return true;
    }
  }
  return false;
}

static bool loadFixture(const char *name, std::string *out) {
  static const char *kDirs[] = {"tools/production-tests/fixtures/", "fixtures/",
                                "../../tools/production-tests/fixtures/", nullptr};
  for (int i = 0; kDirs[i]; ++i) {
    if (loadFile((std::string(kDirs[i]) + name).c_str(), out)) return true;
  }
  return false;
}


static int failures = 0;

static void expect(bool condition, const char *name) {
  std::printf("%s  %s\n", condition ? "PASS" : "FAIL", name);
  if (!condition) ++failures;
}

static const char *kMinimal =
    "{\n"
    "  \"schema\": \"showduino-production-v2\",\n"
    "  \"package\": { \"version\": 2 },\n"
    "  \"project\": { \"id\": \"bench_one\", \"name\": \"Bench One\" },\n"
    "  \"architecture\": {\n"
    "    \"runtimeAuthority\": \"esp32-p4-show-engine\",\n"
    "    \"transport\": \"esp32-s3-comms-controller\"\n"
    "  },\n"
    "  \"safety\": {\n"
    "    \"policy\": \"firmware-authoritative\",\n"
    "    \"productionCannotDisable\": true,\n"
    "    \"emergency\": {\n"
    "      \"autoResume\": false,\n"
    "      \"requiresManualClear\": true,\n"
    "      \"stopTimeline\": true,\n"
    "      \"pixelOverride\": \"all-white\"\n"
    "    }\n"
    "  },\n"
    "  \"clips\": [{ \"id\": \"c1\", \"type\": \"test\", \"startMs\": 0, \"name\": \"hello\" }]\n"
    "}\n";

static const char *kWeakSafety =
    "{\n"
    "  \"schema\": \"showduino-production-v2\",\n"
    "  \"package\": { \"version\": 2 },\n"
    "  \"project\": { \"id\": \"unsafe\", \"name\": \"Unsafe\" },\n"
    "  \"safety\": {\n"
    "    \"policy\": \"firmware-authoritative\",\n"
    "    \"productionCannotDisable\": true,\n"
    "    \"emergency\": { \"autoResume\": true, \"requiresManualClear\": true, \"stopTimeline\": true, \"pixelOverride\": \"all-white\" }\n"
    "  },\n"
    "  \"clips\": [{ \"id\": \"c1\", \"type\": \"test\", \"startMs\": 0, \"name\": \"hello\" }]\n"
    "}\n";

int main() {
  ShdoManifest manifest{};
  ShdoCue cues[8]{};
  uint16_t count = 0;
  char err[96] = "";
  const ShdoStatus ok = shdoCompile(kMinimal, std::strlen(kMinimal), &manifest, cues, 8,
                                    &count, err, sizeof(err));
  expect(ok == SHDO_OK, "minimal SHDO compiles");
  expect(std::strcmp(manifest.productionId, "bench_one") == 0, "production id");
  expect(count == 1, "one compiled cue");

  char manJson[1024];
  char tlJson[2048];
  expect(shdoWriteManifestJson(manJson, sizeof(manJson), &manifest) > 0, "writes manifest json");
  expect(shdoWriteTimelineJson(tlJson, sizeof(tlJson), cues, count) > 0, "writes timeline json");
  expect(std::strstr(manJson, "\"formatVersion\": 1") != nullptr, "manifest format v1");
  expect(std::strstr(tlJson, "INTERNAL:") != nullptr, "timeline has INTERNAL command");

  // AUD-M16: manifest.revision comes only from the integer
  // project.revision. A display version string ("2.0.0", "10.0.0") must
  // not become a revision (strtoul used to make "2.0.0" revision 2);
  // a file without a revision keeps revision 0 here and the manifest
  // writer reports it as 1.
  {
    std::string noRevision(kMinimal);
    const std::string marker = "\"project\": { \"id\": \"bench_one\", \"name\": \"Bench One\" }";
    const std::size_t projPos = noRevision.find(marker);
    expect(projPos != std::string::npos, "project block found for version test");
    if (projPos != std::string::npos) {
      noRevision.replace(projPos, marker.size(),
                         "\"project\": { \"id\": \"bench_one\", \"name\": \"Bench One\", \"version\": \"10.0.0\" }");
      ShdoManifest revManifest{};
      expect(shdoCompile(noRevision.c_str(), noRevision.size(), &revManifest, cues, 8,
                         &count, err, sizeof(err)) == SHDO_OK,
             "a display version string compiles");
      expect(revManifest.revision == 0,
             "version \"10.0.0\" does not become revision 10 (no revision field)");
      std::string withRevision(noRevision);
      const std::size_t revPos = withRevision.find("\"version\": \"10.0.0\"");
      withRevision.insert(revPos + std::string("\"version\": \"10.0.0\"").size(), ", \"revision\": 4");
      ShdoManifest revManifest2{};
      expect(shdoCompile(withRevision.c_str(), withRevision.size(), &revManifest2, cues, 8,
                         &count, err, sizeof(err)) == SHDO_OK,
             "a file with an integer revision compiles");
      expect(revManifest2.revision == 4,
             "integer project.revision 4 is the manifest revision");
    }
  }

  // AUD-M29: an explicitly commissioned count of 1..maximum is honoured;
  // only a missing/zero/invalid stored count falls back to the 10-pixel
  // default. PIXEL:COUNT:3 used to light 10 pixels.
  expect(showduino_pixel_boot_count(0, 512) == 10, "boot count: missing count defaults to 10");
  expect(showduino_pixel_boot_count(1, 512) == 1, "boot count: an explicit 1 is honoured");
  expect(showduino_pixel_boot_count(3, 512) == 3, "boot count: an explicit 3 is honoured");
  expect(showduino_pixel_boot_count(9, 512) == 9, "boot count: an explicit 9 is honoured");
  expect(showduino_pixel_boot_count(10, 512) == 10, "boot count: 10 stays 10");
  expect(showduino_pixel_boot_count(512, 512) == 512, "boot count: the maximum is honoured");
  expect(showduino_pixel_boot_count(513, 512) == 10, "boot count: above the maximum falls back to 10");
  expect(showduino_pixel_boot_count(0, 5) == 5, "boot count: a maximum below 10 caps the default");

  // Regression: Studio writes action.value before action.params and may put
  // the clip-level params after action. Previously parsing skipped a second
  // token after consuming action.value and returned "invalid clip object".
  std::string studioExport(kMinimal);
  const std::string marker = R"shdo("name": "hello")shdo";
  const std::string studioAction =
      R"shdo("name": "hello", "action": { "type": "test", "value": "intro.wav", "params": { "volume": 77 } }, "params": { "file": "intro.wav" })shdo";
  const std::size_t markerPos = studioExport.find(marker);
  expect(markerPos != std::string::npos, "Studio-style clip fixture created");
  if (markerPos != std::string::npos) {
    studioExport.replace(markerPos, marker.size(), studioAction);
    const ShdoStatus studioStatus = shdoCompile(studioExport.c_str(), studioExport.size(),
                                                &manifest, cues, 8, &count, err, sizeof(err));
    expect(studioStatus == SHDO_OK, "Studio-style action.value parses successfully");
    expect(count == 1, "Studio-style action yields a cue");
  }

  const ShdoStatus weak = shdoCompile(kWeakSafety, std::strlen(kWeakSafety), &manifest, cues, 8,
                                      &count, err, sizeof(err));
  expect(weak == SHDO_SAFETY_WEAKENED, "rejects autoResume");
  {
    const char *missing = R"({"schema":"showduino-production-v2","package":{"version":2},"project":{"id":"missing","name":"Missing"},"clips":[{"id":"x","startMs":0,"type":"test"}]})";
    const char *empty = R"({"schema":"showduino-production-v2","package":{"version":2},"project":{"id":"empty","name":"Empty"},"safety":{},"clips":[{"id":"x","startMs":0,"type":"test"}]})";
    for (const char *doc : {missing, empty}) {
      uint16_t count = 0;
      expect(shdoCompile(doc, strlen(doc), &manifest, cues, 8, &count, err, sizeof(err)) == SHDO_SAFETY_WEAKENED,
             "missing or empty safety declaration refused");
    }
  }

  // Round-2 cue failure policy: declared cueClass is validated against
  // the default for the clip. Undeclared clips keep working (the
  // default applies); upgrades are allowed; a safety default may never
  // be downgraded; unknown names are refused.
  {
    auto withClass = [&](const char *cueClass) {
      std::string doc(kMinimal);
      const std::string marker = "\"type\": \"test\"";
      const std::size_t pos = doc.find(marker);
      if (pos != std::string::npos) {
        doc.replace(pos, marker.size(),
                    marker + ", \"cueClass\": \"" + cueClass + "\"");
      }
      return doc;
    };
    uint16_t n = 0;
    expect(shdoCompile(withClass("decorative").c_str(), withClass("decorative").size(),
                       &manifest, cues, 8, &n, err, sizeof(err)) == SHDO_OK,
           "cueClass decorative on a test clip compiles");
    expect(shdoCompile(withClass("production-critical").c_str(),
                       withClass("production-critical").size(),
                       &manifest, cues, 8, &n, err, sizeof(err)) == SHDO_OK,
           "cueClass upgrade to production-critical compiles");
    expect(shdoCompile(withClass("urgent").c_str(), withClass("urgent").size(),
                       &manifest, cues, 8, &n, err, sizeof(err)) == SHDO_UNSUPPORTED_ACTION,
           "unknown cueClass refused");
    // MOSFET is safety-critical by default: declaring it decorative is
    // a safety weakening and must fail the whole production.
    static const char *kMosfetClass =
        "{\"schema\":\"showduino-production-v2\",\"package\":{\"version\":2},"
        "\"project\":{\"id\":\"mosfet-class\",\"name\":\"MOSFET Class\"},"
        "\"architecture\":{\"runtimeAuthority\":\"esp32-p4-show-engine\",\"transport\":\"esp32-s3-comms-controller\"},"
        "\"safety\":{\"policy\":\"firmware-authoritative\",\"productionCannotDisable\":true,"
        "\"emergency\":{\"autoResume\":false,\"requiresManualClear\":true,\"stopTimeline\":true,\"pixelOverride\":\"all-white\"}},"
        "\"devices\":[{\"id\":\"mosfet-one\",\"type\":\"mosfet\",\"binding\":{\"route\":\"mosfet-node\",\"nodeId\":\"MOSFET-01\"}}],"
        "\"clips\":[{\"id\":\"m1\",\"type\":\"mosfet\",\"targetDeviceId\":\"mosfet-one\",\"startMs\":0,"
        "\"cueClass\":\"CLASS\",\"params\":{\"out\":\"1\",\"mode\":\"hold\",\"duty\":80}}]}";
    auto mosfetDoc = [&](const char *cueClass) {
      std::string doc(kMosfetClass);
      doc.replace(doc.find("\"CLASS\""), 7, std::string("\"") + cueClass + "\"");
      return doc;
    };
    expect(shdoCompile(mosfetDoc("safety-critical").c_str(), mosfetDoc("safety-critical").size(),
                       &manifest, cues, 8, &n, err, sizeof(err)) == SHDO_OK,
           "cueClass safety-critical on a MOSFET clip compiles");
    expect(shdoCompile(mosfetDoc("decorative").c_str(), mosfetDoc("decorative").size(),
                       &manifest, cues, 8, &n, err, sizeof(err)) == SHDO_SAFETY_WEAKENED,
           "cueClass downgrade of a MOSFET clip refused as SAFETY_WEAKENED");
    expect(shdoCompile(mosfetDoc("production-critical").c_str(),
                       mosfetDoc("production-critical").size(),
                       &manifest, cues, 8, &n, err, sizeof(err)) == SHDO_SAFETY_WEAKENED,
           "cueClass downgrade of a MOSFET clip to production refused");
}
  // AUD-M10: package.version is required (a file with no package used
  // to compile here while Studio refused it), and nodeAddressing other
  // than logical-device-id is refused (the field used to be skipped).
  {
    std::string noPackage(kMinimal);
    const std::string pkgLine = "  \"package\": { \"version\": 2 },\n";
    const std::size_t pkgPos = noPackage.find(pkgLine);
    expect(pkgPos != std::string::npos, "package line found for removal");
    if (pkgPos != std::string::npos) {
      noPackage.erase(pkgPos, pkgLine.size());
      expect(shdoCompile(noPackage.c_str(), noPackage.size(), &manifest, cues, 8,
                         &count, err, sizeof(err)) == SHDO_UNSUPPORTED_PACKAGE,
             "missing package.version is refused");
    }
    std::string badVersion(kMinimal);
    const std::size_t verPos = badVersion.find("\"version\": 2");
    expect(verPos != std::string::npos, "package version found for change");
    if (verPos != std::string::npos) {
      badVersion.replace(verPos, std::string("\"version\": 2").size(), "\"version\": 3");
      expect(shdoCompile(badVersion.c_str(), badVersion.size(), &manifest, cues, 8,
                         &count, err, sizeof(err)) == SHDO_UNSUPPORTED_PACKAGE,
             "package.version 3 is refused");
    }
    std::string badAddressing(kMinimal);
    const std::string archMarker = "\"runtimeAuthority\": \"esp32-p4-show-engine\"";
    const std::size_t archPos = badAddressing.find(archMarker);
    expect(archPos != std::string::npos, "architecture found for nodeAddressing");
    if (archPos != std::string::npos) {
      badAddressing.insert(archPos, "\"nodeAddressing\": \"physical-address\",\n    ");
      expect(shdoCompile(badAddressing.c_str(), badAddressing.size(), &manifest, cues, 8,
                         &count, err, sizeof(err)) == SHDO_UNSUPPORTED_ARCHITECTURE,
             "non-logical nodeAddressing is refused");
      std::string goodAddressing(kMinimal);
      goodAddressing.insert(archPos, "\"nodeAddressing\": \"logical-device-id\",\n    ");
      expect(shdoCompile(goodAddressing.c_str(), goodAddressing.size(), &manifest, cues, 8,
                         &count, err, sizeof(err)) == SHDO_OK,
             "logical-device-id addressing compiles");
    }
  }

  static const char *kPixelNode =
      "{\n"
      "  \"schema\": \"showduino-production-v2\",\n"
      "  \"package\": { \"version\": 2 },\n"
      "  \"project\": { \"id\": \"pixel_node_bench\", \"name\": \"Pixel Node Bench\" },\n"
      "  \"architecture\": {\n"
      "    \"runtimeAuthority\": \"esp32-p4-show-engine\",\n"
      "    \"transport\": \"esp32-s3-comms-controller\"\n"
      "  },\n"
      "  \"safety\": {\n"
      "    \"policy\": \"firmware-authoritative\",\n"
      "    \"productionCannotDisable\": true,\n"
      "    \"emergency\": {\n"
      "      \"autoResume\": false,\n"
      "      \"requiresManualClear\": true,\n"
      "      \"stopTimeline\": true,\n"
      "      \"pixelOverride\": \"all-white\"\n"
      "    }\n"
      "  },\n"
      "  \"devices\": [{\n"
      "    \"id\": \"crypt-line\",\n"
      "    \"type\": \"pixel\",\n"
      "    \"binding\": { \"route\": \"pixel-node\", \"nodeId\": \"LED-03\", \"pixelStart\": 0, \"pixelCount\": 100 }\n"
      "  }],\n"
      "  \"clips\": [{\n"
      "    \"id\": \"flicker-door\",\n"
      "    \"type\": \"pixel\",\n"
      "    \"targetDeviceId\": \"crypt-line\",\n"
      "    \"startMs\": 0,\n"
      "    \"params\": { \"effect\": \"FLICKER\", \"startPixel\": 0, \"count\": 20, \"r\": 255, \"g\": 0, \"b\": 0, \"brightness\": 160, \"speed\": 40 }\n"
      "  }]\n"
      "}\n";

  ShdoCue pixelCues[32]{};
  uint16_t pixelCount = 0;
  const ShdoStatus pixelOk = shdoCompile(kPixelNode, std::strlen(kPixelNode), &manifest,
                                         pixelCues, 32, &pixelCount, err, sizeof(err));
  expect(pixelOk == SHDO_OK, "pixel-node SHDO compiles");
  expect(pixelCount >= 9, "pixel-node emits segment command chain");
  {
    std::string badFx(kPixelNode);
    badFx.replace(badFx.find("FLICKER"), std::strlen("FLICKER"), "NO_SUCH_EFFECT");
    ShdoManifest rejectedManifest{};
    ShdoCue unused[32]{};
    uint16_t rejectedCount = 99;
    expect(shdoCompile(badFx.data(), badFx.size(), &rejectedManifest, unused, 32,
                       &rejectedCount, err, sizeof(err)) == SHDO_UNSUPPORTED_ACTION && rejectedCount == 0,
           "an unknown pixel effect cannot publish a partial command chain");
  }
  {
    // AUD-M11: Studio aliases resolve to the canonical effect, and the
    // compiler emits the canonical token (not the authored alias), so the
    // node renders exactly what Studio authored.
    std::string aliasFx(kPixelNode);
    aliasFx.replace(aliasFx.find("FLICKER"), std::strlen("FLICKER"), "FADE");
    ShdoManifest aliasManifest{};
    ShdoCue aliasCues[32]{};
    uint16_t aliasCount = 0;
    expect(shdoCompile(aliasFx.data(), aliasFx.size(), &aliasManifest, aliasCues, 32,
                       &aliasCount, err, sizeof(err)) == SHDO_OK && aliasCount >= 9,
           "Studio alias FADE compiles as a pixel effect");
    bool sawFadeIn = false;
    bool sawRawAlias = false;
    for (uint16_t i = 0; i < aliasCount; ++i) {
      if (std::strstr(aliasCues[i].command, ":FX:FADE_IN") != nullptr) sawFadeIn = true;
      // ":FX:FADE:" (with a trailing colon) or a bare ":FX:FADE" end would
      // be the raw alias token; ":FX:FADE_IN" is the canonical form.
      if (std::strstr(aliasCues[i].command, ":FX:FADE:") != nullptr) sawRawAlias = true;
    }
    expect(sawFadeIn, "alias FADE is emitted as canonical FX:FADE_IN");
    expect(!sawRawAlias, "no raw alias token is emitted");
  }
  bool sawNodePrefix = false;
  bool sawFlicker = false;
  for (uint16_t i = 0; i < pixelCount; ++i) {
    if (std::strstr(pixelCues[i].command, "PIXEL:NODE:LED-03:") != nullptr) sawNodePrefix = true;
    if (std::strstr(pixelCues[i].command, ":FX:FLICKER") != nullptr) sawFlicker = true;
  }
  expect(sawNodePrefix, "compiled commands target PIXEL:NODE:LED-03");
  expect(sawFlicker, "compiled FX is FLICKER");

  static const char *kAudioPixels =
      "{\n"
      "  \"schema\": \"showduino-production-v2\",\n"
      "  \"package\": { \"version\": 2 },\n"
      "  \"project\": { \"id\": \"audio_pixels\", \"name\": \"Audio Node Pixels\" },\n"
      "  \"architecture\": {\n"
      "    \"runtimeAuthority\": \"esp32-p4-show-engine\",\n"
      "    \"transport\": \"esp32-s3-comms-controller\"\n"
      "  },\n"
      "  \"safety\": {\n"
      "    \"policy\": \"firmware-authoritative\",\n"
      "    \"productionCannotDisable\": true,\n"
      "    \"emergency\": {\n"
      "      \"autoResume\": false,\n"
      "      \"requiresManualClear\": true,\n"
      "      \"stopTimeline\": true,\n"
      "      \"pixelOverride\": \"all-white\"\n"
      "    }\n"
      "  },\n"
      "  \"devices\": [{\n"
      "    \"id\": \"audio-node\",\n"
      "    \"type\": \"audio-node\",\n"
      "    \"binding\": { \"route\": \"audio-node\", \"nodeId\": \"audio-node\" }\n"
      "  },{\n"
      "    \"id\": \"audio-node-pixels\",\n"
      "    \"type\": \"audio-node-pixels\",\n"
      "    \"binding\": { \"route\": \"audio-node-pixels\", \"nodeId\": \"audio-node\", \"outputLabel\": \"gpio22\", \"pixelStart\": 0, \"pixelCount\": 10 }\n"
      "  }],\n"
      "  \"clips\": [{\n"
      "    \"id\": \"ambience\",\n"
      "    \"type\": \"audio\",\n"
      "    \"targetDeviceId\": \"audio-node\",\n"
      "    \"startMs\": 0,\n"
      "    \"durationMs\": 5000,\n"
      "    \"params\": { \"file\": \"chamber.wav\", \"volume\": 80 }\n"
      "  },{\n"
      "    \"id\": \"fire\",\n"
      "    \"type\": \"pixel\",\n"
      "    \"targetDeviceId\": \"audio-node-pixels\",\n"
      "    \"startMs\": 0,\n"
      "    \"params\": { \"effect\": \"FIRE\", \"startPixel\": 0, \"count\": 10, \"brightness\": 200, \"speed\": 55 }\n"
      "  }]\n"
      "}\n";

  ShdoCue audioPxCues[48]{};
  uint16_t audioPxCount = 0;
  const ShdoStatus audioPxOk = shdoCompile(kAudioPixels, std::strlen(kAudioPixels), &manifest,
                                           audioPxCues, 48, &audioPxCount, err, sizeof(err));
  expect(audioPxOk == SHDO_OK, "audio-node-pixels SHDO compiles");
  bool sawAudioPlay = false;
  bool sawAudioPixelFire = false;
  bool sawFakeLed = false;
  for (uint16_t i = 0; i < audioPxCount; ++i) {
    if (std::strstr(audioPxCues[i].command, "AUDIO:NODE:PLAY:chamber.wav") != nullptr) {
      sawAudioPlay = true;
    }
    if (std::strstr(audioPxCues[i].command, "AUDIO:NODE:PIXEL:SEGMENT:0:FX:FIRE") != nullptr) {
      sawAudioPixelFire = true;
    }
    if (std::strstr(audioPxCues[i].command, "PIXEL:NODE:LED") != nullptr) sawFakeLed = true;
    expect(std::strlen(audioPxCues[i].command) < 64, "audio pixel command fits SHDO cmd max");
  }
  expect(sawAudioPlay, "audio playback compiles on same parent node");
  expect(sawAudioPixelFire, "audio pixel FX uses AUDIO:NODE:PIXEL prefix");
  expect(!sawFakeLed, "audio pixels must not invent LED-XX identity");

  const char *kEstopPixels =
      "{\n"
      "  \"schema\": \"showduino-production-v2\",\n"
      "  \"package\": { \"version\": 2 },\n"
      "  \"project\": { \"id\": \"estop_pixels\", \"name\": \"Estop Node Pixels\" },\n"
      "  \"architecture\": {\n"
      "    \"runtimeAuthority\": \"esp32-p4-show-engine\",\n"
      "    \"transport\": \"esp32-s3-comms-controller\"\n"
      "  },\n"
      "  \"safety\": {\n"
      "    \"policy\": \"firmware-authoritative\",\n"
      "    \"productionCannotDisable\": true,\n"
      "    \"emergency\": {\n"
      "      \"autoResume\": false,\n"
      "      \"requiresManualClear\": true,\n"
      "      \"stopTimeline\": true,\n"
      "      \"pixelOverride\": \"all-white\"\n"
      "    }\n"
      "  },\n"
      "  \"devices\": [{\n"
      "    \"id\": \"estop-node-pixels\",\n"
      "    \"type\": \"estop-node-pixels\",\n"
      "    \"binding\": { \"route\": \"estop-node-pixels\", \"nodeId\": \"ESTOP-01\", \"outputLabel\": \"gpio2\", \"pixelStart\": 0, \"pixelCount\": 30 }\n"
      "  }],\n"
      "  \"clips\": [{\n"
      "    \"id\": \"fire\",\n"
      "    \"type\": \"pixel\",\n"
      "    \"targetDeviceId\": \"estop-node-pixels\",\n"
      "    \"startMs\": 0,\n"
      "    \"params\": { \"effect\": \"FIRE\", \"startPixel\": 0, \"count\": 30, \"brightness\": 200, \"speed\": 55 }\n"
      "  }]\n"
      "}\n";

  ShdoCue estopPxCues[48]{};
  uint16_t estopPxCount = 0;
  const ShdoStatus estopPxOk = shdoCompile(kEstopPixels, std::strlen(kEstopPixels), &manifest,
                                           estopPxCues, 48, &estopPxCount, err, sizeof(err));
  expect(estopPxOk == SHDO_OK, "estop-node-pixels SHDO compiles");
  bool sawEstopPixelFire = false;
  bool sawEstopFakeLed = false;
  for (uint16_t i = 0; i < estopPxCount; ++i) {
    if (std::strstr(estopPxCues[i].command, "ESTOP:NODE:PIXEL:SEGMENT:0:FX:FIRE") != nullptr) {
      sawEstopPixelFire = true;
    }
    if (std::strstr(estopPxCues[i].command, "PIXEL:NODE:LED") != nullptr ||
        std::strstr(estopPxCues[i].command, "LED-01") != nullptr) {
      sawEstopFakeLed = true;
    }
  }
  expect(sawEstopPixelFire, "estop pixel FX uses ESTOP:NODE:PIXEL prefix");
  expect(!sawEstopFakeLed, "estop pixels must not invent LED-XX identity");
  char estopTimelineJson[16384]={};
  const size_t estopTimelineBytes=shdoWriteTimelineJson(estopTimelineJson,sizeof(estopTimelineJson),estopPxCues,estopPxCount);
  ProductionCue persistedEstop[48]{};ProductionTimeline persistedTimeline{};ProductionParseResult persistResult{};
  expect(estopTimelineBytes>0&&productionParseTimeline(estopTimelineJson,estopTimelineBytes,persistedEstop,48,&persistedTimeline,&persistResult),"compiled ESTOP pixel production reloads through P4 persistent parser");
  expect(persistedTimeline.cueCount==estopPxCount,"persistent ESTOP roundtrip preserves every cue");
  for(unsigned i=0;i<persistedTimeline.cueCount;++i)expect(!strcmp(persistedEstop[i].command,estopPxCues[i].command),"persistent ESTOP roundtrip preserves command order and content");

  static const char *kMissingPixel =
      "{\n"
      "  \"schema\": \"showduino-production-v2\",\n"
      "  \"package\": { \"version\": 2 },\n"
      "  \"project\": { \"id\": \"missing_led\", \"name\": \"Missing LED\" },\n"
      "  \"architecture\": {\n"
      "    \"runtimeAuthority\": \"esp32-p4-show-engine\",\n"
      "    \"transport\": \"esp32-s3-comms-controller\"\n"
      "  },\n"
      "  \"safety\": {\n"
      "    \"policy\": \"firmware-authoritative\",\n"
      "    \"productionCannotDisable\": true,\n"
      "    \"emergency\": { \"autoResume\": false, \"requiresManualClear\": true, \"stopTimeline\": true, \"pixelOverride\": \"all-white\" }\n"
      "  },\n"
      "  \"clips\": [{\n"
      "    \"id\": \"c1\",\n"
      "    \"type\": \"pixel\",\n"
      "    \"targetDeviceId\": \"led-03\",\n"
      "    \"startMs\": 0,\n"
      "    \"params\": { \"effect\": \"FLICKER\" }\n"
      "  }]\n"
      "}\n";
  const ShdoStatus missing = shdoCompile(kMissingPixel, std::strlen(kMissingPixel), &manifest,
                                         pixelCues, 32, &pixelCount, err, sizeof(err));
  expect(missing == SHDO_MISSING_DEVICE, "pixel clip without bound device is SHDO_MISSING_DEVICE");

  static const char *kMixedPixels =
      "{\n"
      "  \"schema\": \"showduino-production-v2\",\n"
      "  \"package\": { \"version\": 2 },\n"
      "  \"project\": { \"id\": \"mixed_pixels\", \"name\": \"Mixed Pixels\" },\n"
      "  \"architecture\": {\n"
      "    \"runtimeAuthority\": \"esp32-p4-show-engine\",\n"
      "    \"transport\": \"esp32-s3-comms-controller\"\n"
      "  },\n"
      "  \"safety\": {\n"
      "    \"policy\": \"firmware-authoritative\",\n"
      "    \"productionCannotDisable\": true,\n"
      "    \"emergency\": {\n"
      "      \"autoResume\": false,\n"
      "      \"requiresManualClear\": true,\n"
      "      \"stopTimeline\": true,\n"
      "      \"pixelOverride\": \"all-white\"\n"
      "    }\n"
      "  },\n"
      "  \"devices\": [\n"
      "    { \"id\": \"p4-show-pixels\", \"type\": \"p4-pixel-line\",\n"
      "      \"binding\": { \"route\": \"p4-show-pixels\", \"nodeId\": \"p4\", \"pixelStart\": 0, \"pixelCount\": 80 } },\n"
      "    { \"id\": \"LED-01\", \"type\": \"pixel-node\",\n"
      "      \"binding\": { \"route\": \"pixel-node\", \"nodeId\": \"LED-01\", \"pixelStart\": 0, \"pixelCount\": 100 } },\n"
      "    { \"id\": \"LED-02\", \"type\": \"pixel-node\",\n"
      "      \"binding\": { \"route\": \"pixel-node\", \"nodeId\": \"LED-02\", \"pixelStart\": 0, \"pixelCount\": 80 } },\n"
      "    { \"id\": \"audio-1\", \"type\": \"audio-node\",\n"
      "      \"binding\": { \"route\": \"audio-node\" } }\n"
      "  ],\n"
      "  \"clips\": [\n"
      "    { \"id\": \"p4-fire\", \"type\": \"pixel\", \"targetDeviceId\": \"p4-show-pixels\",\n"
      "      \"startMs\": 0, \"params\": { \"effect\": \"FIRE\", \"startPixel\": 0, \"count\": 10 } },\n"
      "    { \"id\": \"led1-flicker\", \"type\": \"pixel\", \"targetDeviceId\": \"LED-01\",\n"
      "      \"startMs\": 2500, \"params\": { \"effect\": \"FLICKER\", \"startPixel\": 0, \"count\": 20 } },\n"
      "    { \"id\": \"led2-warn\", \"type\": \"pixel\", \"targetDeviceId\": \"LED-02\",\n"
      "      \"startMs\": 4000, \"params\": { \"effect\": \"WARNING\", \"startPixel\": 0, \"count\": 8 } },\n"
      "    { \"id\": \"boom\", \"type\": \"audio\", \"targetDeviceId\": \"audio-1\",\n"
      "      \"startMs\": 1000, \"params\": { \"file\": \"door_slam.wav\", \"volume\": 80 } }\n"
      "  ]\n"
      "}\n";

  ShdoCue mixedCues[64]{};
  uint16_t mixedCount = 0;
  const ShdoStatus mixedOk = shdoCompile(kMixedPixels, std::strlen(kMixedPixels), &manifest,
                                         mixedCues, 64, &mixedCount, err, sizeof(err));
  expect(mixedOk == SHDO_OK, "mixed P4 + Pixel Node + audio SHDO compiles");
  bool sawP4 = false, sawLed01 = false, sawLed02 = false, sawAudio = false;
  for (uint16_t i = 0; i < mixedCount; ++i) {
    if (std::strstr(mixedCues[i].command, "PIXEL:SEGMENT:") != nullptr &&
        std::strstr(mixedCues[i].command, "PIXEL:NODE:") == nullptr) sawP4 = true;
    if (std::strstr(mixedCues[i].command, "PIXEL:NODE:LED-01:") != nullptr) sawLed01 = true;
    if (std::strstr(mixedCues[i].command, "PIXEL:NODE:LED-02:") != nullptr) sawLed02 = true;
    if (std::strstr(mixedCues[i].command, "AUDIO:NODE:PLAY:door_slam.wav") != nullptr) sawAudio = true;
  }
  expect(sawP4, "mixed production keeps P4 PIXEL:SEGMENT commands");
  expect(sawLed01, "mixed production keeps LED-01 PIXEL:NODE commands");
  expect(sawLed02, "mixed production keeps LED-02 PIXEL:NODE commands");
  expect(sawAudio, "mixed production keeps Audio Node commands");

  static const char *kLampNode =
      "{\n"
      "  \"schema\": \"showduino-production-v2\",\n"
      "  \"package\": { \"version\": 2 },\n"
      "  \"project\": { \"id\": \"lamp_bench\", \"name\": \"Lamp Bench\" },\n"
      "  \"architecture\": {\n"
      "    \"runtimeAuthority\": \"esp32-p4-show-engine\",\n"
      "    \"transport\": \"esp32-s3-comms-controller\"\n"
      "  },\n"
      "  \"safety\": {\n"
      "    \"policy\": \"firmware-authoritative\",\n"
      "    \"productionCannotDisable\": true,\n"
      "    \"emergency\": {\n"
      "      \"autoResume\": false,\n"
      "      \"requiresManualClear\": true,\n"
      "      \"stopTimeline\": true,\n"
      "      \"pixelOverride\": \"all-white\"\n"
      "    }\n"
      "  },\n"
      "  \"devices\": [{\n"
      "    \"id\": \"carbide\",\n"
      "    \"type\": \"lamp\",\n"
      "    \"binding\": { \"route\": \"lamp-node\", \"nodeId\": \"LAMP-01\" }\n"
      "  }],\n"
      "  \"clips\": [{\n"
      "    \"id\": \"light\",\n"
      "    \"type\": \"lamp\",\n"
      "    \"targetDeviceId\": \"carbide\",\n"
      "    \"startMs\": 12000,\n"
      "    \"durationMs\": 5000,\n"
      "    \"params\": { \"effect\": \"IGNITE\" }\n"
      "  },{\n"
      "    \"id\": \"flutter\",\n"
      "    \"type\": \"lamp\",\n"
      "    \"targetDeviceId\": \"carbide\",\n"
      "    \"startMs\": 14000,\n"
      "    \"params\": { \"effect\": \"UNSTABLE_FLAME\", \"brightness\": 80 }\n"
      "  }]\n"
      "}\n";
  ShdoCue lampCues[16]{};
  uint16_t lampCount = 0;
  const ShdoStatus lampOk = shdoCompile(kLampNode, std::strlen(kLampNode), &manifest,
                                        lampCues, 16, &lampCount, err, sizeof(err));
  expect(lampOk == SHDO_OK, "lamp-node SHDO v2 compiles");
  bool sawIgnite = false, sawExt = false, sawUnstable = false;
  for (uint16_t i = 0; i < lampCount; ++i) {
    if (std::strstr(lampCues[i].command, "LAMP:NODE:LAMP-01:IGNITE") != nullptr) sawIgnite = true;
    if (std::strstr(lampCues[i].command, "LAMP:NODE:LAMP-01:EXTINGUISH") != nullptr) sawExt = true;
    if (std::strstr(lampCues[i].command, "LAMP:NODE:LAMP-01:FX:UNSTABLE_FLAME") != nullptr) {
      sawUnstable = true;
    }
  }
  expect(sawIgnite, "IGNITE compiles to LAMP:NODE:LAMP-01:IGNITE");
  expect(sawExt, "duration end compiles EXTINGUISH");
  expect(sawUnstable, "UNSTABLE_FLAME compiles as FX token");

  // AUD-M34: authored lamp speed/intensity/randomness are emitted as
  // SPD=/INT=/RAND=; defaults stay silent so the command fits the
  // 63-char timeline cap for the longest tokens.
  {
    auto lampDoc = [](const char *params) {
      return std::string(R"({"schema":"showduino-production-v2","package":{"version":2},"safety":{"policy":"firmware-authoritative","productionCannotDisable":true,"emergency":{"autoResume":false,"requiresManualClear":true,"stopTimeline":true,"pixelOverride":"all-white"}},"project":{"id":"lamp_params","name":"Lamp params"},"devices":[{"id":"carbide","type":"lamp","binding":{"route":"lamp-node","nodeId":"LAMP-01"}}],"clips":[{"id":"fx","type":"lamp","targetDeviceId":"carbide","startMs":0,"durationMs":0,"params":)") + params + "}]}";
    };
    ShdoCue c[8]{}; uint16_t n = 0;
    const std::string fast = lampDoc(R"({"effect":"FLICKER","brightness":80,"speed":80,"intensity":60,"randomness":30})");
    expect(shdoCompile(fast.c_str(), fast.size(), &manifest, c, 8, &n, err, sizeof(err)) == SHDO_OK && n == 1 &&
           std::strcmp(c[0].command, "LAMP:NODE:LAMP-01:FX:FLICKER:BRI=80:SPD=80:INT=60:RAND=30") == 0,
           "non-default lamp speed/intensity/randomness are emitted");
    const std::string plain = lampDoc(R"({"effect":"FLICKER","brightness":80})");
    expect(shdoCompile(plain.c_str(), plain.size(), &manifest, c, 8, &n, err, sizeof(err)) == SHDO_OK && n == 1 &&
           std::strcmp(c[0].command, "LAMP:NODE:LAMP-01:FX:FLICKER:BRI=80") == 0,
           "default lamp speed/intensity/randomness stay silent");
    const std::string fastOnly = lampDoc(R"({"effect":"FLICKER","brightness":80,"speed":20})");
    expect(shdoCompile(fastOnly.c_str(), fastOnly.size(), &manifest, c, 8, &n, err, sizeof(err)) == SHDO_OK && n == 1 &&
           std::strcmp(c[0].command, "LAMP:NODE:LAMP-01:FX:FLICKER:BRI=80:SPD=20") == 0,
           "a single non-default lamp param is emitted alone");
  }

  std::string example;
  std::string examplePath;
  expect(loadFirstAudioExample(&example, &examplePath),
         "canonical first-audio-test.shdo is loadable");
  if (!example.empty()) {
    ShdoManifest hello{};
    ShdoCue helloCues[16]{};
    uint16_t helloCount = 0;
    const ShdoStatus helloOk = shdoCompile(example.c_str(), example.size(), &hello,
                                           helloCues, 16, &helloCount, err, sizeof(err));
    expect(helloOk == SHDO_OK, "first-audio-test.shdo compiles");
    expect(std::strcmp(hello.productionId, "first-audio-test") == 0,
           "first-audio-test keeps production id");
    expect(std::strcmp(hello.name, "First Audio Test") == 0,
           "first-audio-test keeps production name");
    expect(helloCount == 3, "first-audio-test compiles three runtime cues");

    bool sawVol = false, sawPlay = false, sawStop = false, sawEnd = false;
    bool sawPixel = false, sawLamp = false, sawGpio = false, sawEmerg = false;
    uint32_t lastMs = 0;
    std::printf("first-audio-test compiled from %s\n", examplePath.c_str());
    for (uint16_t i = 0; i < helloCount; ++i) {
      std::printf("  %lu ms -> %s\n",
                  (unsigned long)helloCues[i].timeMs, helloCues[i].command);
      if (helloCues[i].timeMs == 3000 &&
          std::strcmp(helloCues[i].command, "AUDIO:NODE:PLAY:test.wav:VOL=80") == 0) {
        sawVol = true;
        sawPlay = true;
      }
      if (helloCues[i].timeMs == 25000 &&
          std::strcmp(helloCues[i].command, "AUDIO:NODE:STOP:test.wav") == 0) {
        sawStop = true;
      }
      if (helloCues[i].timeMs == 30000 &&
          std::strstr(helloCues[i].command, "INTERNAL:LOG:") != nullptr) {
        sawEnd = true;
      }
      if (std::strstr(helloCues[i].command, "PIXEL:") != nullptr) sawPixel = true;
      if (std::strstr(helloCues[i].command, "LAMP:") != nullptr) sawLamp = true;
      if (std::strstr(helloCues[i].command, "GPIO") != nullptr) sawGpio = true;
      if (std::strstr(helloCues[i].command, "EMERGENCY") != nullptr) sawEmerg = true;
      if (helloCues[i].timeMs > lastMs) lastMs = helloCues[i].timeMs;
    }
    expect(sawVol, "first-audio-test emits atomic PLAY:test.wav:VOL=80 at 3000 ms");
    expect(sawPlay, "first-audio-test emits PLAY:test.wav at 3000 ms");
    expect(sawStop, "first-audio-test emits STOP at 25000 ms");
    expect(sawEnd, "first-audio-test ends at 30000 ms");
    expect(lastMs == 30000, "first-audio-test duration is last cue at 30000 ms");
    expect(!sawPixel && !sawLamp && !sawGpio && !sawEmerg,
           "first-audio-test has no pixel, lamp, GPIO, or emergency cues");
    expect(example.find("pixel-node") == std::string::npos &&
               example.find("lamp-node") == std::string::npos &&
               example.find("\"type\": \"pixel\"") == std::string::npos &&
               example.find("\"type\": \"lamp\"") == std::string::npos,
           "first-audio-test authoring binds only the Audio Node");
  }

  // Compile and reload the actual consolidated non-DMX acceptance package.
  std::string bench;
  expect(loadFile("examples/productions/all-nodes-bench-test.shdo", &bench) ||
         loadFile("../../examples/productions/all-nodes-bench-test.shdo", &bench),
         "all-nodes acceptance package is loadable");
  ShdoManifest benchManifest{};
  ShdoCue benchCues[128]{};
  uint16_t benchCount = 0;
  expect(shdoCompile(bench.c_str(), bench.size(), &benchManifest, benchCues, 128,
                    &benchCount, err, sizeof(err)) == SHDO_OK,
         "all-nodes acceptance package compiles");
  if (benchCount == 0) std::printf("Acceptance compiler error: %s\n", err);
  char benchTimeline[32768]{};
  const size_t benchLength = shdoWriteTimelineJson(benchTimeline, sizeof(benchTimeline),
                                                 benchCues, benchCount);
  ProductionCue reloaded[128]{};
  ProductionTimeline reloadTimeline{};
  ProductionParseResult reloadResult{};
  expect(benchLength > 0 && productionParseTimeline(
      benchTimeline, benchLength, reloaded, 128, &reloadTimeline, &reloadResult),
      "all-nodes acceptance timeline reloads");
  expect(reloadTimeline.cueCount == benchCount && benchCount > 0,
         "all acceptance cues survive persistent roundtrip");
  for (uint16_t i = 0; i < reloadTimeline.cueCount; ++i) {
    expect(reloaded[i].timeMs == benchCues[i].timeMs &&
           (std::strcmp(reloaded[i].command, benchCues[i].command) == 0 ||
            (!std::strcmp(benchCues[i].type, "LOG") &&
             !std::strncmp(reloaded[i].command, "INTERNAL:LOG:", 13))),
           "acceptance cue preserves physical command or normalized log and time");
  }
  expect(benchCount > 0 && benchCues[benchCount - 1].timeMs == 22000,
         "acceptance show completes at 22 seconds");
  // W005: genuine files exported by the website Studio (Export .shdo button, website
  // main at 1f4986a). They put action.value before action.params and carry no
  // clip-level params, which is what the old parser rejected.
  {
    std::string web;
    expect(loadFixture("website-studio-export.shdo", &web), "website Studio export fixture loads");
    if (!web.empty()) {
      ShdoManifest webManifest{};
      ShdoCue webCues[64]{};
      uint16_t webCount = 0;
      const ShdoStatus webStatus = shdoCompile(web.c_str(), web.size(), &webManifest, webCues, 64,
                                               &webCount, err, sizeof(err));
      expect(webStatus == SHDO_OK, "website Studio export compiles");
      expect(webCount == 26, "website Studio export yields 26 cues");
      bool p4Fx = false, nodeFx = false, thunder = false, scream = false;
      for (uint16_t i = 0; i < webCount; ++i) {
        const char *c = webCues[i].command;
        if (webCues[i].timeMs == 0 && std::strcmp(c, "PIXEL:SEGMENT:0:FX:LIGHTNING") == 0) p4Fx = true;
        if (webCues[i].timeMs == 500 && std::strcmp(c, "PIXEL:NODE:LED-01:SEGMENT:0:FX:FIRE") == 0) nodeFx = true;
        if (webCues[i].timeMs == 1000 && std::strcmp(c, "AUDIO:NODE:PLAY:thunder.wav:VOL=80") == 0) thunder = true;
        if (webCues[i].timeMs == 6000 && std::strcmp(c, "AUDIO:NODE:PLAY:scream.wav:VOL=90") == 0) scream = true;
      }
      expect(p4Fx, "website export: P4 pixel lightning at 0 ms");
      expect(nodeFx, "website export: Pixel Node fire at 500 ms");
      expect(thunder && scream, "website export: both Audio Node plays at the authored times");
      expect(std::strcmp(webManifest.name, "W005 website Studio export") == 0,
             "website export keeps production name");
    }
    std::string slots;
    expect(loadFixture("website-17-pixel-clips.shdo", &slots), "17-pixel-clip website export loads");
    if (!slots.empty()) {
      ShdoManifest slotsManifest{};
      ShdoCue slotsCues[SHOWDUINO_SHDO_MAX_CUES]{};
      uint16_t slotsCount = 0;
      const ShdoStatus slotsStatus = shdoCompile(slots.c_str(), slots.size(), &slotsManifest,
                                                 slotsCues, SHOWDUINO_SHDO_MAX_CUES, &slotsCount,
                                                 err, sizeof(err));
      expect(slotsStatus == SHDO_OK && slotsCount > 0,
             "17 sequential Studio pixel clips reuse authored segments within the simultaneous limit");
    }
    // W005: a genuine website export whose audio file name (74 characters) cannot fit
    // the 63-character command. It used to compile with the PLAY command silently cut
    // short, so the Audio Node would be told to play a file that does not exist.
    std::string longName;
    expect(loadFixture("website-long-audio-name.shdo", &longName), "long audio name website export loads");
    if (!longName.empty()) {
      ShdoManifest longManifest{};
      ShdoCue longCues[16]{};
      uint16_t longCount = 0;
      const ShdoStatus longStatus = shdoCompile(longName.c_str(), longName.size(), &longManifest,
                                                longCues, 16, &longCount, err, sizeof(err));
      expect(longStatus == SHDO_COMMAND_TOO_LONG,
             "over-long audio file name is refused, not truncated");
      expect(longCount == 0, "a refused production yields no cues");
    }
  }
  // Boundary: "AUDIO:NODE:PLAY:" is 16 characters, so a 47-character file name makes a
  // complete 63-character command and a 48-character name is refused.
  {
    std::string base;
    if (loadFixture("website-long-audio-name.shdo", &base)) {
      const std::string original(70, 'f');
      auto withName = [&](size_t stemLength) {
        std::string doc = base;
        const std::string replacement = std::string(stemLength - 4, 'g') + ".wav";
        for (size_t at = doc.find(original + ".wav"); at != std::string::npos;
             at = doc.find(original + ".wav", at + replacement.size())) {
          doc.replace(at, original.size() + 4, replacement);
        }
        return doc;
      };
      ShdoManifest m{};
      ShdoCue c[16]{};
      uint16_t n = 0;
      const std::string fits = withName(47);
      const ShdoStatus fitStatus = shdoCompile(fits.c_str(), fits.size(), &m, c, 16, &n, err, sizeof(err));
      bool complete = false;
      for (uint16_t i = 0; i < n; ++i) {
        if (std::strcmp(c[i].command, ("AUDIO:NODE:PLAY:" + std::string(43, 'g') + ".wav").c_str()) == 0) complete = true;
      }
      expect(fitStatus == SHDO_OK && complete, "47-character audio name compiles to the complete command");
      // AUD-H19: the atomic PLAY:VOL form does not fit a 47-character
      // file, so the compiler falls back to the VOLUME+PLAY pair.
      bool longVol = false;
      for (uint16_t i = 0; i < n; ++i) {
        if (std::strcmp(c[i].command, "AUDIO:NODE:VOLUME:80") == 0) longVol = true;
      }
      expect(longVol, "47-character audio name falls back to VOLUME+PLAY");
      const std::string over = withName(48);
      expect(shdoCompile(over.c_str(), over.size(), &m, c, 16, &n, err, sizeof(err)) == SHDO_COMMAND_TOO_LONG,
             "48-character audio name is refused");
    }
  }


  // Exercise action member order through the public compiler, not a parser mock.
  {
    auto actionDocument = [](const std::string &action) {
      return std::string(R"({"schema":"showduino-production-v2","package":{"version":2},"safety":{"policy":"firmware-authoritative","productionCannotDisable":true,"emergency":{"autoResume":false,"requiresManualClear":true,"stopTimeline":true,"pixelOverride":"all-white"}},"project":{"id":"action_order","name":"Action order"},"devices":[{"id":"sound","type":"audio-node","binding":{"route":"audio-node","nodeId":"AUDIO-01"}}],"clips":[{"id":"sound_cue","type":"audio","targetDeviceId":"sound","startMs":1000,"durationMs":1000,"action":)") + action + "}]}";
    };
    for (const char *action : {
         R"({"type":"audio","value":"fallback.wav","params":{"file":"explicit.wav","volume":34}})",
         R"({"params":{"file":"explicit.wav","volume":34},"value":"fallback.wav","type":"audio"})"}) {
      const std::string doc = actionDocument(action);
      ShdoCue actionCues[8]{}; ShdoManifest m{}; uint16_t n=0;
      expect(shdoCompile(doc.c_str(),doc.size(),&m,actionCues,8,&n,err,sizeof(err))==SHDO_OK,
             "action.value consumes one member in either order");
      bool explicitFile=false, volume=false;
      for(uint16_t i=0;i<n;++i){
        // AUD-H19: volume rides on the PLAY cue (atomic PLAY:VOL); a long
        // filename falls back to a separate VOLUME cue, asserted in the
        // 47-character boundary test below.
        explicitFile |= !std::strcmp(actionCues[i].command,"AUDIO:NODE:PLAY:explicit.wav:VOL=34");
        volume |= !std::strcmp(actionCues[i].command,"AUDIO:NODE:PLAY:explicit.wav:VOL=34");
      }
      expect(explicitFile && volume,"explicit params file and volume survive action member order");
    }
    for (const char *action : {R"({"type":"audio","value":42})", R"({"type":"audio","value":"broken.wav",})"}) {
      const std::string doc=actionDocument(action);
      ShdoCue actionCues[8]{}; ShdoManifest m{}; uint16_t n=123;
      expect(shdoCompile(doc.c_str(),doc.size(),&m,actionCues,8,&n,err,sizeof(err))!=SHDO_OK && n==0,
             "malformed action value refuses the production without exposing cues");
    }
  }


  // AUD-C03: explicit OFF must win over duty, mode and duration, in either
  // canonical action.params or the supported legacy clip-level params form.
  for (const char *mode : {"hold", "pulse", "fade"}) {
    for (bool actionParams : {false, true}) {
      for (const char *state : {"false", "true", "null"}) {
        const std::string params = std::string(R"({"out":"out1","mode":")") + mode
            + R"(","duty":100,"pulseMs":500,"fadeInMs":100,"fadeOutMs":100,"safeOff":true)"
            + (std::strcmp(state, "null") == 0 ? "" : std::string(",\"state\":") + state) + "}";
        const std::string member = actionParams
            ? std::string(R"("action":{"type":"mosfet","params":)") + params + "}"
            : std::string(R"("params":)") + params;
        const std::string doc = std::string(R"({"schema":"showduino-production-v2","package":{"version":2},"safety":{"policy":"firmware-authoritative","productionCannotDisable":true,"emergency":{"autoResume":false,"requiresManualClear":true,"stopTimeline":true,"pixelOverride":"all-white"}},"project":{"id":"mosfet_off","name":"MOSFET off"},"devices":[{"id":"smoke","type":"mosfet","binding":{"route":"mosfet-node","nodeId":"MOSFET-01"}}],"clips":[{"id":"off","type":"mosfet","targetDeviceId":"smoke","startMs":123,"durationMs":1000,)") + member + "}]}";
        ShdoManifest m{}; ShdoCue c[8]{}; uint16_t n = 0;
        const auto status = shdoCompile(doc.c_str(), doc.size(), &m, c, 8, &n, err, sizeof(err));
        expect(status == SHDO_OK, "MOSFET state fixture compiles");
        if (std::strcmp(state, "false") == 0) {
          expect(n == 1 && c[0].timeMs == 123 &&
                 std::strcmp(c[0].command, "MOSFET:NODE:MOSFET-01:OUT:1:OFF") == 0,
                 "explicit state:false emits exactly one immediate OFF");
        } else {
          const std::string expected = std::string("MOSFET:NODE:MOSFET-01:OUT:1:") +
              (std::strcmp(mode, "hold") == 0 ? "LEVEL:100" :
               std::strcmp(mode, "pulse") == 0 ? "PULSE:100:500" : "FADE:100:100");
          expect(n > 0 && c[0].timeMs == 123 && expected == c[0].command,
                 "state:true or omitted preserves existing active cue semantics");
        }
      }
    }
  }

  // AUD-M30: a pulse longer than its clip is refused instead of being
  // silently cut short by the trailing OFF at startMs + durationMs.
  {
    auto mosfetDoc = [](unsigned pulseMs, unsigned durationMs) {
      char b[1024];
      snprintf(b, sizeof(b),
               R"({"schema":"showduino-production-v2","package":{"version":2},"safety":{"policy":"firmware-authoritative","productionCannotDisable":true,"emergency":{"autoResume":false,"requiresManualClear":true,"stopTimeline":true,"pixelOverride":"all-white"}},"project":{"id":"mosfet_pulse","name":"MOSFET pulse"},"devices":[{"id":"smoke","type":"mosfet","binding":{"route":"mosfet-node","nodeId":"MOSFET-01"}}],"clips":[{"id":"pulse","type":"mosfet","targetDeviceId":"smoke","startMs":0,"durationMs":%u,"action":{"type":"mosfet","params":{"out":"out1","mode":"pulse","duty":100,"pulseMs":%u,"safeOff":true}}}]})",
               durationMs, pulseMs);
      return std::string(b);
    };
    ShdoManifest m{}; ShdoCue c[8]{}; uint16_t n = 0;
    const std::string tooLong = mosfetDoc(60000, 5000);
    expect(shdoCompile(tooLong.c_str(), tooLong.size(), &m, c, 8, &n, err, sizeof(err)) == SHDO_PULSE_TRUNCATED,
           "a 60 s pulse on a 5 s clip is refused, not truncated");
    const std::string equal = mosfetDoc(500, 500);
    expect(shdoCompile(equal.c_str(), equal.size(), &m, c, 8, &n, err, sizeof(err)) == SHDO_OK,
           "a pulse equal to its clip duration compiles");
    const std::string shorter = mosfetDoc(350, 1000);
    expect(shdoCompile(shorter.c_str(), shorter.size(), &m, c, 8, &n, err, sizeof(err)) == SHDO_OK,
           "a pulse shorter than its clip duration compiles");
  }

  {
    const std::string prefix = R"({"schema":"showduino-production-v2","package":{"version":2},"safety":{"policy":"firmware-authoritative","productionCannotDisable":true,"emergency":{"autoResume":false,"requiresManualClear":true,"stopTimeline":true,"pixelOverride":"all-white"}},"project":{"id":"audio_overlap","name":"Audio overlap"},"devices":[{"id":"sound","type":"audio-node","binding":{"route":"audio-node"}},{"id":"bed","type":"p4-ambience","binding":{"route":"p4-ambience"}}],"clips":[)";
    auto clip = [](const char *id,const char *device,const char *file,unsigned start,unsigned duration) {
      char b[512];
      snprintf(b,sizeof(b),R"({"id":"%s","type":"audio","targetDeviceId":"%s","startMs":%u,"durationMs":%u,"params":{"file":"%s","volume":60}})",id,device,start,duration,file);
      return std::string(b);
    };
    auto compile = [&](const std::string &body, ShdoCue *c, uint16_t *n) {
      const std::string doc = prefix + body + "]}";
      ShdoManifest m{};
      return shdoCompile(doc.c_str(),doc.size(),&m,c,16,n,err,sizeof(err));
    };
    ShdoCue c[16]{};
    uint16_t n=0;
    auto body = clip("a","sound","same.wav",0,1000)+","+clip("b","sound","same.wav",500,1500)+","+clip("c","bed","bed.wav",0,800);
    expect(compile(body,c,&n)==SHDO_OK,"overlapping audio and independent ambience compile");
    bool oldStop=false,newStop=false,bedStop=false;
    for(unsigned i=0;i<n;++i){
      oldStop|=c[i].timeMs==1000&&!strcmp(c[i].command,"AUDIO:NODE:STOP:same.wav");
      newStop|=c[i].timeMs==2000&&!strcmp(c[i].command,"AUDIO:NODE:STOP:same.wav");
      bedStop|=c[i].timeMs==800&&!strcmp(c[i].command,"AMBIENCE:STOP:/showduino/audio/ambience/bed.wav");
    }
    expect(!oldStop&&newStop&&bedStop,"older clip cannot stop newer same-file playback; independent ambience stops normally");
    // AUD-H06: sequential clips on one route each get a STOP tagged with
    // their own file (previously both STOPs were bare and identical).
    auto seqBody = clip("a","sound","one.wav",0,1000)+","+clip("b","sound","two.wav",2000,1000);
    expect(compile(seqBody,c,&n)==SHDO_OK,"sequential audio clips compile");
    bool stopOne=false,stopTwo=false;
    for(unsigned i=0;i<n;++i){
      stopOne|=c[i].timeMs==1000&&!strcmp(c[i].command,"AUDIO:NODE:STOP:one.wav");
      stopTwo|=c[i].timeMs==3000&&!strcmp(c[i].command,"AUDIO:NODE:STOP:two.wav");
    }
    expect(stopOne&&stopTwo,"each clip end STOP names its own file");
    // AUD-H12: legacy audio fade/pan/rate are refused like Studio refuses
    // them; default values (fade 0, pan 0, rate 1) still compile.
    auto withParam = [&](const char *extra) {
      std::string doc = clip("bad","sound","valid.wav",0,100);
      doc.replace(doc.find("\"volume\":60"),11,std::string("\"volume\":60,")+extra);
      return doc;
    };
    expect(compile(withParam("\"fadeIn\":500"),c,&n)==SHDO_UNSUPPORTED_ACTION,"audio fadeIn refused");
    expect(compile(withParam("\"fadeOut\":500"),c,&n)==SHDO_UNSUPPORTED_ACTION,"audio fadeOut refused");
    expect(compile(withParam("\"pan\":50"),c,&n)==SHDO_UNSUPPORTED_ACTION,"audio pan refused");
    expect(compile(withParam("\"rate\":2"),c,&n)==SHDO_UNSUPPORTED_ACTION,"audio rate 2 refused");
    expect(compile(withParam("\"fadeIn\":0,\"fadeOut\":0,\"pan\":0,\"rate\":1"),c,&n)==SHDO_OK,"audio defaults (fade 0, pan 0, rate 1) compile");
    {
      const ShdoStatus st = compile(withParam("\"fadeIn\":500"),c,&n);
      expect(st==SHDO_UNSUPPORTED_ACTION && std::strstr(err,"fade/pan/rate")!=nullptr,
             "fade refusal names fade/pan/rate like Studio");
    }
    expect(compile(clip("bad","sound","wrong.ogg",0,100),c,&n)==SHDO_UNSUPPORTED_ACTION,"reject unsupported audio extension at compile");
    expect(compile(clip("bad","sound","bad name.wav",0,100),c,&n)==SHDO_UNSUPPORTED_ACTION,"reject invalid audio path at compile");
    auto badVolume=clip("bad","sound","valid.wav",0,100);
    badVolume.replace(badVolume.find("\"volume\":60"),11,"\"volume\":101");
    expect(compile(badVolume,c,&n)==SHDO_UNSUPPORTED_ACTION,"reject volume 101 instead of silently playing full volume");
  }

  // AUD-L02/L03/L04/L06/L08: LOW-finding regressions.
  {
    const char *kHead =
        R"({"schema":"showduino-production-v2","package":{"version":2},"project":{"id":"lows","name":"Lows"},"safety":{"policy":"firmware-authoritative","productionCannotDisable":true,"emergency":{"autoResume":false,"requiresManualClear":true,"stopTimeline":true,"pixelOverride":"all-white"}},)";
    auto doc = [&](const std::string &body) { return std::string(kHead) + body + "}"; };
    ShdoCue lc[32]{};
    uint16_t ln = 0;
    auto run = [&](const std::string &d) {
      return shdoCompile(d.c_str(), d.size(), &manifest, lc, 32, &ln, err, sizeof(err));
    };
    // AUD-L02: 33 devices fail with the device status, not TOO_MANY_CUES.
    {
      std::string devices = "\"devices\":[";
      for (int i = 0; i < 33; ++i) {
        if (i) devices += ",";
        devices += "{\"id\":\"dev-" + std::to_string(i) +
                   "\",\"type\":\"pixel\",\"binding\":{\"route\":\"pixel-node\",\"nodeId\":\"LED-01\"}}";
      }
      devices += "],";
      const std::string d =
          doc(devices + "\"clips\":[{\"id\":\"c1\",\"type\":\"test\",\"startMs\":0,\"name\":\"x\"}]");
      expect(run(d) == SHDO_TOO_MANY_DEVICES, "33 devices refused as TOO_MANY_DEVICES");
      expect(std::string(shdoStatusName(SHDO_TOO_MANY_DEVICES)) == "TOO_MANY_DEVICES",
             "TOO_MANY_DEVICES names itself");
    }
    // AUD-L03: a pixel clip with no bound device is MISSING_DEVICE. (The
    // fix itself — no slot allocation against device index 0 first — is
    // not observable through the public API because a failed compile
    // discards everything; the status is the observable contract.)
    {
      const std::string d = doc(
          "\"devices\":[{\"id\":\"line\",\"type\":\"pixel\",\"binding\":{\"route\":\"pixel-node\","
          "\"nodeId\":\"LED-01\",\"pixelCount\":10}}],"
          "\"clips\":[{\"id\":\"c1\",\"type\":\"pixel\",\"targetDeviceId\":\"no-such-line\","
          "\"startMs\":0,\"params\":{\"count\":2}}]");
      expect(run(d) == SHDO_MISSING_DEVICE, "pixel clip with missing device is MISSING_DEVICE");
    }
    // AUD-L04: a present-but-invalid lamp node id is refused; an empty
    // id still means broadcast, and a valid id still compiles.
    {
      auto lampDoc = [&](const char *nodeId) {
        return doc(std::string("\"devices\":[{\"id\":\"lamp-1\",\"type\":\"lamp\",\"binding\":"
                               "{\"route\":\"lamp-node\",\"nodeId\":\"") +
                   nodeId +
                   "\"}}],\"clips\":[{\"id\":\"c1\",\"type\":\"lamp\",\"targetDeviceId\":\"lamp-1\","
                   "\"startMs\":0,\"params\":{\"effect\":\"IGNITE\"}}]");
      };
      expect(run(lampDoc("LANTERN-9")) == SHDO_UNSUPPORTED_DEVICE,
             "invalid lamp node id refused, not broadcast");
      expect(run(lampDoc("LAMP-01")) == SHDO_OK, "valid lamp node id compiles");
      expect(run(lampDoc("")) == SHDO_OK && ln == 1 &&
                 std::strstr(lc[0].command, "LAMP:NODE:IGNITE") != nullptr,
             "empty lamp node id still broadcasts");
    }
    // AUD-L06: escapes decode to the real character; \uXXXX decodes to
    // UTF-8; the manifest writer re-escapes control characters.
    {
      const char *kSafety =
          "\"safety\":{\"policy\":\"firmware-authoritative\",\"productionCannotDisable\":true,"
          "\"emergency\":{\"autoResume\":false,\"requiresManualClear\":true,\"stopTimeline\":true,"
          "\"pixelOverride\":\"all-white\"}}";
      std::string d = std::string("{\"schema\":\"showduino-production-v2\",\"package\":{\"version\":2},"
                                  "\"project\":{\"id\":\"lows\",\"name\":\"Line one\\nLine two\"},") +
                      kSafety + ",\"clips\":[{\"id\":\"c1\",\"type\":\"test\",\"startMs\":0,\"name\":\"x\"}]}";
      expect(run(d) == SHDO_OK, "project name with \\n escape compiles");
      expect(std::strchr(manifest.name, '\n') != nullptr,
             "\\n escape parses to a real newline, not a space");
      char mj[1024];
      expect(shdoWriteManifestJson(mj, sizeof(mj), &manifest) > 0, "manifest with newline writes");
      expect(std::strstr(mj, "Line one\\nLine two") != nullptr,
             "manifest re-escapes the newline as \\n");
      d = std::string("{\"schema\":\"showduino-production-v2\",\"package\":{\"version\":2},"
                      "\"project\":{\"id\":\"lows\",\"name\":\"caf\\u00e9\"},") +
          kSafety + ",\"clips\":[{\"id\":\"c1\",\"type\":\"test\",\"startMs\":0,\"name\":\"x\"}]}";
      expect(run(d) == SHDO_OK, "project name with \\u00e9 escape compiles");
      expect(std::strcmp(manifest.name, "caf\xC3\xA9") == 0, "\\u00e9 decodes to UTF-8 e-acute");
      d = std::string("{\"schema\":\"showduino-production-v2\",\"package\":{\"version\":2},"
                      "\"project\":{\"id\":\"lows\",\"name\":\"grinning \\uD83D\\uDE00\"},") +
          kSafety + ",\"clips\":[{\"id\":\"c1\",\"type\":\"test\",\"startMs\":0,\"name\":\"x\"}]}";
      expect(run(d) == SHDO_OK, "surrogate pair \\uD83D\\uDE00 compiles");
      expect(std::strcmp(manifest.name, "grinning \xF0\x9F\x98\x80") == 0,
             "surrogate pair decodes to UTF-8");
      d = std::string("{\"schema\":\"showduino-production-v2\",\"package\":{\"version\":2},"
                      "\"project\":{\"id\":\"lows\",\"name\":\"bad \\uD83D\"},") +
          kSafety + ",\"clips\":[{\"id\":\"c1\",\"type\":\"test\",\"startMs\":0,\"name\":\"x\"}]}";
      // A name that fails to parse is reported by the project parser as
      // MISSING_FIELD ("invalid project.name") — the point is rejection,
      // not which status carries it.
      expect(run(d) == SHDO_MISSING_FIELD, "lone high surrogate rejected");
      d = std::string("{\"schema\":\"showduino-production-v2\",\"package\":{\"version\":2},"
                      "\"project\":{\"id\":\"lows\",\"name\":\"bad \\u00ZZ\"},") +
          kSafety + ",\"clips\":[{\"id\":\"c1\",\"type\":\"test\",\"startMs\":0,\"name\":\"x\"}]}";
      expect(run(d) == SHDO_MISSING_FIELD, "non-hex \\u escape rejected");
      d = std::string("{\"schema\":\"showduino-production-v2\",\"package\":{\"version\":2},"
                      "\"project\":{\"id\":\"lows\",\"name\":\"bad \\u0000\"},") +
          kSafety + ",\"clips\":[{\"id\":\"c1\",\"type\":\"test\",\"startMs\":0,\"name\":\"x\"}]}";
      expect(run(d) == SHDO_MISSING_FIELD, "\\u0000 rejected");
    }
    // AUD-L08: an ambience clip that sets no volume emits no VOLUME cue;
    // one that does still emits it.
    {
      const std::string d = doc(
          "\"devices\":[{\"id\":\"p4-bed\",\"type\":\"p4-ambience\",\"binding\":{\"route\":\"p4-ambience\","
          "\"nodeId\":\"p4\"}}],"
          "\"clips\":[{\"id\":\"bed\",\"type\":\"audio\",\"targetDeviceId\":\"p4-bed\",\"startMs\":1000,"
          "\"durationMs\":2000,\"action\":{\"type\":\"audio\",\"params\":{\"file\":\"whales.wav\","
          "\"loop\":true}}}]");
      expect(run(d) == SHDO_OK, "ambience clip without volume compiles");
      expect(ln == 2, "ambience clip without volume emits PLAY + STOP only, no VOLUME");
      bool sawVolume = false;
      for (uint16_t i = 0; i < ln; ++i) {
        if (std::strstr(lc[i].command, "AMBIENCE:VOLUME:") != nullptr) sawVolume = true;
      }
      expect(!sawVolume, "no AMBIENCE:VOLUME cue without an authored volume");
      const std::string d2 = doc(
          "\"devices\":[{\"id\":\"p4-bed\",\"type\":\"p4-ambience\",\"binding\":{\"route\":\"p4-ambience\","
          "\"nodeId\":\"p4\"}}],"
          "\"clips\":[{\"id\":\"bed\",\"type\":\"audio\",\"targetDeviceId\":\"p4-bed\",\"startMs\":1000,"
          "\"durationMs\":2000,\"action\":{\"type\":\"audio\",\"params\":{\"file\":\"whales.wav\","
          "\"volume\":35,\"loop\":true}}}]");
      expect(run(d2) == SHDO_OK && ln == 3 &&
                 std::strstr(lc[0].command, "AMBIENCE:VOLUME:35") != nullptr,
             "ambience clip with volume still emits its VOLUME cue");
    }
  }

  return failures ? 1 : 0;
}
