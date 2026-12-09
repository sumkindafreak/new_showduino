// Phase 3: one pixel segment rule for live upload and persisted shows.
//
// studio-expected.tsv in each fixture folder is what website Studio's own live-upload
// compiler (showduino.com js/studio-deploy.js compileShdoForStage) produced for the .shdo
// files next to it. This test requires shdoCompile() to produce the same commands, at the
// same times, with the SAME segment numbers. The two compilers are separate
// implementations, so agreement here is the evidence that a show addresses pixels the
// same way on both paths.
//
// Also checked: shows without a `segment` field still get 0, 1, 2 ... as before; no pixel
// cue can produce an emergency or show-control command; raw emergency commands are refused.
//
// Host test only. LEDs, nodes and timing on a P4 are not exercised.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "../../protocol/showduino_shdo.h"

static int failures = 0, checks = 0;
static void expect(bool ok, const std::string &what) {
  ++checks;
  if (!ok) { ++failures; std::printf("FAIL  %s\n", what.c_str()); }
}
static bool readFile(const std::string &path, std::string *out) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  out->assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return true;
}
struct Compiled { ShdoStatus status; std::vector<ShdoCue> cues; uint16_t count; };
static Compiled compile(const std::string &doc) {
  Compiled c{SHDO_INVALID_JSON, std::vector<ShdoCue>(SHOWDUINO_SHDO_MAX_CUES), 0};
  ShdoManifest manifest{};
  char err[128] = "";
  c.status = shdoCompile(doc.c_str(), doc.size(), &manifest, c.cues.data(), SHOWDUINO_SHDO_MAX_CUES, &c.count, err, sizeof(err));
  return c;
}
static std::string segmentsOf(const Compiled &c) {
  std::string out;
  for (uint16_t i = 0; c.status == SHDO_OK && i < c.count; ++i) {
    const char *range = std::strstr(c.cues[i].command, ":RANGE:");
    const char *seg = std::strstr(c.cues[i].command, "SEGMENT:");
    if (range && seg) { if (!out.empty()) out += ","; out.append(seg + 8, range - (seg + 8)); }
  }
  return out;
}

static void compareWithStudio(const std::string &dir, int *shows) {
  std::string table;
  if (!readFile(dir + "/studio-expected.tsv", &table)) { expect(false, "cannot read " + dir + "/studio-expected.tsv"); return; }
  std::vector<std::string> order;
  std::map<std::string, std::pair<std::string, std::vector<std::string>>> want;
  size_t pos = 0; std::string current;
  while (pos < table.size()) {
    size_t end = table.find('\n', pos); if (end == std::string::npos) end = table.size();
    std::string line = table.substr(pos, end - pos);
    if (!line.empty() && line.back() == '\r') line.pop_back();
      if (!line.empty() && line.back() == '\r') line.pop_back(); pos = end + 1;
    if (line.rfind("SHOW\t", 0) == 0) { const size_t tab = line.find('\t', 5); current = line.substr(5, tab - 5); want[current].first = line.substr(tab + 1); order.push_back(current); }
    else if (line.rfind("CUE\t", 0) == 0 && !current.empty()) want[current].second.push_back(line.substr(4));
  }
  for (const std::string &name : order) {
    std::string doc;
    if (!readFile(dir + "/" + name + ".shdo", &doc)) { expect(false, name + ": fixture is readable"); continue; }
    ++*shows;
    const Compiled c = compile(doc);
    const bool studioOk = want[name].first == "OK";
    expect((c.status == SHDO_OK) == studioOk, name + ": P4 " + shdoStatusName(c.status) + ", Studio " + want[name].first);
    if (c.status != SHDO_OK || !studioOk) continue;
    const std::vector<std::string> &lines = want[name].second;
    bool same = c.count == lines.size();
    std::string firstDifference;
    for (uint16_t i = 0; i < c.count && i < lines.size(); ++i) {
      const std::string mine = std::to_string(c.cues[i].timeMs) + "\t" + c.cues[i].command;
      if (mine != lines[i]) { same = false; firstDifference = " (cue " + std::to_string(i) + ": P4 \"" + mine + "\", Studio \"" + lines[i] + "\")"; break; }
    }
    expect(same, name + ": same commands, times and segment numbers as Studio's live upload" + firstDifference);
    for (uint16_t i = 0; i < c.count; ++i) {
      const char *cmd = c.cues[i].command;
      const bool emergencyRing = std::strncmp(cmd, "ESTOP:NODE:PIXEL:SEGMENT:", 25) == 0;
      const bool control = std::strncmp(cmd, "EMERGENCY", 9) == 0 || std::strncmp(cmd, "SHOW:", 5) == 0 ||
                           std::strncmp(cmd, "PRODUCTION:", 11) == 0 || (std::strncmp(cmd, "ESTOP", 5) == 0 && !emergencyRing);
      if (control) expect(false, name + ": a pixel show produced a control command: " + cmd);
    }
  }
}

static std::string show(const std::string &clips, const char *route = "p4-show-pixels") {
  return std::string("{\"schema\":\"showduino-production-v2\",\"package\":{\"version\":2},\"safety\":{\"policy\":\"firmware-authoritative\",\"productionCannotDisable\":true,\"emergency\":{\"autoResume\":false,\"requiresManualClear\":true,\"stopTimeline\":true,\"pixelOverride\":\"all-white\"}},"
                     "\"project\":{\"id\":\"segment_unit\",\"name\":\"Segment unit\"},"
                     "\"devices\":[{\"id\":\"line\",\"type\":\"p4-pixel-line\",\"binding\":{\"route\":\"") + route + "\"}}],"
         "\"clips\":[" + clips + "]}";
}
static std::string clip(int start, int duration, const char *segmentField) {
  return std::string("{\"type\":\"pixel\",\"targetDeviceId\":\"line\",\"startMs\":") + std::to_string(start) +
         ",\"durationMs\":" + std::to_string(duration) + ",\"params\":{" + segmentField +
         "\"startPixel\":0,\"length\":4,\"effect\":\"SOLID\"}}";
}

int main(int argc, char **argv) {
  const std::string base = argc > 1 ? argv[1] : "fixtures";
  int shows = 0;
  compareWithStudio(base + "/studio-phase3", &shows);
  compareWithStudio(base + "/studio-phase3-segments", &shows);
  expect(shows == 33, "33 Studio shows compared (21 original, 12 segment cases)");

  // No `segment` field: numbering is unchanged from before this rule existed.
  expect(segmentsOf(compile(show(clip(0, 500, "") + "," + clip(1000, 500, "") + "," + clip(2000, 500, "")))) == "0,1,2",
         "cues without a segment field still get 0, 1, 2");
  std::string seventeen;
  for (int i = 0; i < 17; ++i) seventeen += (i ? "," : "") + clip(i * 1000, 500, "");
  expect(compile(show(seventeen)).status == SHDO_TOO_MANY_CUES, "17 cues without a segment field are still refused");

  // Explicit segments.
  expect(segmentsOf(compile(show(clip(0, 5000, "\"segment\":7,") + "," + clip(100, 5000, "\"segment\":2,")))) == "7,2", "named segments are honoured");
  expect(segmentsOf(compile(show(clip(0, 5000, "\"segment\":7,") + "," + clip(100, 5000, "\"segment\":7,")))) == "7,0", "a busy named segment moves the later cue to the lowest free one");
  expect(segmentsOf(compile(show(clip(0, 1000, "\"segment\":7,") + "," + clip(1000, 1000, "\"segment\":7,")))) == "7,7", "a segment is free again exactly when its cue ends");
  expect(segmentsOf(compile(show(clip(0, 0, "\"segment\":0,") + "," + clip(60000, 500, "\"segment\":0,")))) == "0,1", "a cue with no duration holds its segment");
  expect(segmentsOf(compile(show(clip(0, 500, "\"segment\":400,")))) == "15", "a segment above the range uses the last one");
  expect(segmentsOf(compile(show(clip(0, 500, "\"segment\":null,") + "," + clip(1000, 500, "\"segment\":\"\",") + "," + clip(2000, 500, "\"segment\":\"3\",")))) == "0,1,2",
         "null, empty and text segments count as not chosen");
  expect(compile(show(clip(0, 500, "\"segment\":1.5,"))).status != SHDO_OK, "a fractional segment is refused, not guessed");

  // A held cue on a segment that last ran a timed cue must clear the stale duration.
  {
    const Compiled c = compile(show(clip(0, 1000, "\"segment\":0,") + "," + clip(2000, 0, "\"segment\":0,")));
    bool reset = false; int durations = 0;
    for (uint16_t i = 0; c.status == SHDO_OK && i < c.count; ++i) {
      if (std::strstr(c.cues[i].command, ":DURATION:")) ++durations;
      if (c.cues[i].timeMs == 2000 && std::strcmp(c.cues[i].command, "PIXEL:SEGMENT:0:DURATION:0") == 0) reset = true;
    }
    expect(reset && durations == 2, "a held cue reusing a timed segment sends DURATION:0");
    const Compiled plain = compile(show(clip(0, 0, "\"segment\":0,")));
    bool any = false;
    for (uint16_t i = 0; plain.status == SHDO_OK && i < plain.count; ++i) if (std::strstr(plain.cues[i].command, ":DURATION:")) any = true;
    expect(!any, "a held cue on a fresh segment sends no DURATION, as before");
  }

  // Emergency signage is not reachable from an ordinary pixel cue or a raw command.
  {
    const Compiled line = compile(show(clip(0, 500, "\"segment\":0,")));
    bool leak = false;
    for (uint16_t i = 0; line.status == SHDO_OK && i < line.count; ++i) if (std::strncmp(line.cues[i].command, "PIXEL:SEGMENT:", 14) != 0) leak = true;
    expect(line.status == SHDO_OK && !leak, "a P4 line cue compiles only to PIXEL:SEGMENT commands");
    // AUD-M24 (safety behaviour, not just routing): an ESTOP pixel cue
    // must keep the ESTOP:NODE:PIXEL: prefix on EVERY command it
    // produces — including the end STOP. A single command falling back
    // to ordinary PIXEL: would play the effect on the wrong line and
    // the Emergency Node would never see it.
    const Compiled estop = compile(show(
        "{\"type\":\"pixel\",\"targetDeviceId\":\"line\",\"startMs\":0,\"durationMs\":5000,"
        "\"params\":{\"segment\":0,\"startPixel\":0,\"length\":4,\"effect\":\"SOLID\",\"blackoutAtEnd\":true}}",
        "estop-node-pixels"));
    expect(estop.status == SHDO_OK, "an ESTOP pixel cue compiles");
    bool estopLeak = false;
    bool estopStop = false;
    for (uint16_t i = 0; estop.status == SHDO_OK && i < estop.count; ++i) {
      if (std::strncmp(estop.cues[i].command, "ESTOP:NODE:PIXEL:", 17) != 0) estopLeak = true;
      if (std::strcmp(estop.cues[i].command, "ESTOP:NODE:PIXEL:SEGMENT:0:STOP") == 0 && estop.cues[i].timeMs == 5000) estopStop = true;
    }
    expect(!estopLeak, "every command of an ESTOP pixel cue keeps the ESTOP:NODE:PIXEL: prefix");
    expect(estopStop, "the ESTOP cue's end STOP is ESTOP-prefixed too");
    const char *raw[] = {"EMERGENCY:CLEAR", "EMERGENCY:STOP", "ESTOP:CLEAR", "ESTOP:NODE:CLEAR", "SHOW:START", "SHOW:STOP", "PRODUCTION:LOAD:other", "ROUTE:LAMP:IGNITE"};
    for (const char *command : raw) {
      const std::string doc = show(std::string("{\"type\":\"pixel\",\"targetDeviceId\":\"line\",\"startMs\":0,\"durationMs\":0,\"command\":\"") + command + "\"}");
      expect(compile(doc).status == SHDO_UNSUPPORTED_ACTION, std::string("raw command ") + command + " is refused");
    }
    expect(compile(show(clip(0, 500, "\"segment\":0,"), "emergency-override")).status != SHDO_OK, "an unknown pixel route is refused");
  }

  // AUD-M28: with an undeclared region (no pixelCount in the binding)
  // the range check falls back to the output maximum instead of being
  // skipped — a clip beyond it is refused at compile time, not by the
  // node at runtime with PIXEL:ERROR:RANGE.
  {
    const std::string far = "{\"type\":\"pixel\",\"targetDeviceId\":\"line\",\"startMs\":0,\"durationMs\":500,"
        "\"params\":{\"segment\":0,\"startPixel\":600,\"length\":10,\"effect\":\"SOLID\"}}";
    expect(compile(show(far, "pixel-node")).status != SHDO_OK,
           "600..609 on an undeclared 512-pixel node line is refused");
    const std::string edge = "{\"type\":\"pixel\",\"targetDeviceId\":\"line\",\"startMs\":0,\"durationMs\":500,"
        "\"params\":{\"segment\":0,\"startPixel\":500,\"length\":12,\"effect\":\"SOLID\"}}";
    expect(compile(show(edge, "pixel-node")).status == SHDO_OK,
           "500..511 on an undeclared node line fits the 512 maximum");
    const std::string p4far = "{\"type\":\"pixel\",\"targetDeviceId\":\"line\",\"startMs\":0,\"durationMs\":500,"
        "\"params\":{\"segment\":0,\"startPixel\":1000,\"length\":100,\"effect\":\"SOLID\"}}";
    expect(compile(show(p4far, "p4-show-pixels")).status != SHDO_OK,
           "1000..1099 on an undeclared P4 line exceeds the 1024 maximum");
    const std::string p4ok = "{\"type\":\"pixel\",\"targetDeviceId\":\"line\",\"startMs\":0,\"durationMs\":500,"
        "\"params\":{\"segment\":0,\"startPixel\":1000,\"length\":24,\"effect\":\"SOLID\"}}";
    expect(compile(show(p4ok, "p4-show-pixels")).status == SHDO_OK,
           "1000..1023 on an undeclared P4 line fits the 1024 maximum");
  }

  // AUD-M31: a fade clip always states its fade time. A 2 s fade-in
  // that then holds for 60 s is DURATION:60000 + FADE:2000; a fade clip
  // without fadeMs states FADE:0 (fade over the cue duration, the old
  // behaviour); a non-fade clip never emits FADE.
  {
    auto hasCmd = [](const Compiled &c, const char *cmd) {
      for (uint16_t i = 0; c.status == SHDO_OK && i < c.count; ++i)
        if (std::strcmp(c.cues[i].command, cmd) == 0) return true;
      return false;
    };
    const std::string fade = "{\"type\":\"pixel\",\"targetDeviceId\":\"line\",\"startMs\":0,\"durationMs\":60000,"
        "\"params\":{\"segment\":0,\"startPixel\":0,\"length\":4,\"effect\":\"FADE_IN\",\"fadeMs\":2000}}";
    const Compiled f = compile(show(fade, "p4-show-pixels"));
    expect(f.status == SHDO_OK, "a FADE_IN clip with fadeMs compiles");
    expect(hasCmd(f, "PIXEL:SEGMENT:0:DURATION:60000"), "the fade clip keeps its 60 s duration");
    expect(hasCmd(f, "PIXEL:SEGMENT:0:FADE:2000"), "the fade clip states its 2 s fade time");
    const std::string noFade = "{\"type\":\"pixel\",\"targetDeviceId\":\"line\",\"startMs\":0,\"durationMs\":5000,"
        "\"params\":{\"segment\":0,\"startPixel\":0,\"length\":4,\"effect\":\"FADE_OUT\"}}";
    const Compiled nf = compile(show(noFade, "p4-show-pixels"));
    expect(nf.status == SHDO_OK, "a FADE_OUT clip without fadeMs compiles");
    expect(hasCmd(nf, "PIXEL:SEGMENT:0:FADE:0"), "a fade clip without fadeMs states FADE:0");
    const std::string solid = "{\"type\":\"pixel\",\"targetDeviceId\":\"line\",\"startMs\":0,\"durationMs\":5000,"
        "\"params\":{\"segment\":0,\"startPixel\":0,\"length\":4,\"effect\":\"SOLID\",\"fadeMs\":2000}}";
    const Compiled s = compile(show(solid, "p4-show-pixels"));
    expect(s.status == SHDO_OK, "a SOLID clip with fadeMs compiles");
    expect(!hasCmd(s, "PIXEL:SEGMENT:0:FADE:2000"), "a non-fade clip never emits FADE");
  }

  std::printf("%s  Pixel segment policy: %d checks, %d failed\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures ? 1 : 0;
}
