#ifndef SHOWDUINO_SHDO_H
#define SHOWDUINO_SHDO_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <ctype.h>

#include "showduino_version.h"
#include "showduino_cue_policy.h"
#include "showduino_ambience_command.h"
#include "showduino_audio_node.h"
#include "showduino_lamp_node.h"
#include "showduino_pixel_node.h"
#include "showduino_pixel_fx.h"
#include "showduino_mosfet_node.h"

// AUD-L07: the SHDO compiler is C++ (ShdoJson, lambdas, auto) and this
// header cannot be parsed by a C compiler at all, despite the extern "C"
// guards around the plain data types below. Fail loudly at compile time
// for a C translation unit instead of silently returning INVALID_JSON
// from a function that could never have run.
#ifndef __cplusplus
#error "showduino_shdo.h requires C++: include it from a C++ translation unit only"
#endif

/*
 * SHDO v2 authoring-document validator and P4 runtime projector.
 * Host-testable. No Arduino, SD, or UART side effects.
 */

#define SHOWDUINO_SHDO_ID_MAX 48
#define SHOWDUINO_SHDO_NAME_MAX 64
#define SHOWDUINO_SHDO_TEXT_MAX 128
#define SHOWDUINO_SHDO_AUTHOR_MAX 64
#define SHOWDUINO_SHDO_CUE_ID_MAX 40
#define SHOWDUINO_SHDO_CMD_MAX 64
#define SHOWDUINO_SHDO_TYPE_MAX 12
#define SHOWDUINO_SHDO_MAX_DEVICES 32
#define SHOWDUINO_SHDO_MAX_CUES 512
#define SHOWDUINO_SHDO_PIXEL_SLOTS 16

#ifdef __cplusplus
extern "C" {
#endif

typedef enum ShdoStatus {
  SHDO_OK = 0,
  SHDO_INVALID_JSON,
  SHDO_UNSUPPORTED_SCHEMA,
  SHDO_UNSUPPORTED_PACKAGE,
  SHDO_MISSING_FIELD,
  SHDO_INVALID_PRODUCTION_ID,
  SHDO_SAFETY_WEAKENED,
  SHDO_UNSUPPORTED_ARCHITECTURE,
  SHDO_UNSUPPORTED_ACTION,
  SHDO_MISSING_DEVICE,
  SHDO_UNSUPPORTED_DEVICE,
  SHDO_DMX_OUT_OF_SCOPE,
  SHDO_COMMAND_TOO_LONG,
  SHDO_TOO_MANY_CUES,
  SHDO_TOO_MANY_DEVICES,
  SHDO_EMPTY_TIMELINE,
  SHDO_PULSE_TRUNCATED
} ShdoStatus;

typedef struct ShdoManifest {
  char productionId[SHOWDUINO_SHDO_ID_MAX];
  char name[SHOWDUINO_SHDO_NAME_MAX];
  char description[SHOWDUINO_SHDO_TEXT_MAX];
  char author[SHOWDUINO_SHDO_AUTHOR_MAX];
  uint32_t revision;
} ShdoManifest;

typedef struct ShdoCue {
  char id[SHOWDUINO_SHDO_CUE_ID_MAX];
  uint32_t timeMs;
  char type[SHOWDUINO_SHDO_TYPE_MAX];
  char command[SHOWDUINO_SHDO_CMD_MAX];
} ShdoCue;

static inline const char *shdoStatusName(ShdoStatus status) {
  switch (status) {
    case SHDO_OK: return "OK";
    case SHDO_INVALID_JSON: return "INVALID_JSON";
    case SHDO_UNSUPPORTED_SCHEMA: return "UNSUPPORTED_SHDO_VERSION";
    case SHDO_UNSUPPORTED_PACKAGE: return "UNSUPPORTED_PACKAGE";
    case SHDO_MISSING_FIELD: return "MISSING_FIELD";
    case SHDO_INVALID_PRODUCTION_ID: return "INVALID_PRODUCTION_ID";
    case SHDO_SAFETY_WEAKENED: return "SAFETY_WEAKENED";
    case SHDO_UNSUPPORTED_ARCHITECTURE: return "UNSUPPORTED_ARCHITECTURE";
    case SHDO_UNSUPPORTED_ACTION: return "UNSUPPORTED_ACTION";
    case SHDO_MISSING_DEVICE: return "MISSING_DEVICE";
    case SHDO_UNSUPPORTED_DEVICE: return "UNSUPPORTED_DEVICE";
    case SHDO_DMX_OUT_OF_SCOPE: return "DMX_OUT_OF_SCOPE";
    case SHDO_COMMAND_TOO_LONG: return "COMMAND_TOO_LONG";
    case SHDO_TOO_MANY_CUES: return "TOO_MANY_CUES";
    case SHDO_TOO_MANY_DEVICES: return "TOO_MANY_DEVICES";
    case SHDO_EMPTY_TIMELINE: return "EMPTY_TIMELINE";
    case SHDO_PULSE_TRUNCATED: return "PULSE_TRUNCATED";
    default: return "INVALID_JSON";
  }
}

#ifdef __cplusplus
}

namespace {

class ShdoJson {
public:
  ShdoJson(const char *json, size_t length) : p_(json), end_(json + length) {}

  void ws() {
    while (p_ < end_ && isspace((unsigned char)*p_)) ++p_;
  }

  bool take(char expected) {
    ws();
    if (p_ >= end_ || *p_ != expected) return false;
    ++p_;
    return true;
  }

  char peek() {
    ws();
    return p_ < end_ ? *p_ : '\0';
  }

  bool finished() {
    ws();
    return p_ == end_;
  }

  bool string(char *out, size_t outLen) {
    if (!out || outLen == 0 || !take('"')) return false;
    size_t used = 0;
    while (p_ < end_) {
      unsigned char c = (unsigned char)*p_++;
      if (c == '"') {
        out[used] = '\0';
        return true;
      }
      if (c < 0x20) return false;
      if (c == '\\') {
        if (p_ >= end_) return false;
        c = (unsigned char)*p_++;
        // AUD-L06: escapes decode to the real character, not a space, so a
        // clip name containing a newline survives parse and manifest write
        // (shdoJsonEscape re-escapes it). \uXXXX decodes to UTF-8 instead
        // of being rejected outright.
        if (c == 'n') c = '\n';
        else if (c == 'r') c = '\r';
        else if (c == 't') c = '\t';
        else if (c == 'b') c = '\b';
        else if (c == 'f') c = '\f';
        else if (c == 'u') {
          uint32_t cp = 0;
          if (!hex4(&cp)) return false;
          if (cp >= 0xD800 && cp <= 0xDBFF) {
            // High surrogate: only valid with a following low surrogate.
            uint32_t lo = 0;
            if ((size_t)(end_ - p_) < 6 || p_[0] != '\\' || p_[1] != 'u') return false;
            p_ += 2;
            if (!hex4(&lo) || lo < 0xDC00 || lo > 0xDFFF) return false;
            cp = 0x10000u + ((cp - 0xD800u) << 10) + (lo - 0xDC00u);
          } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
            return false;  // lone low surrogate
          } else if (cp < 0x20 && cp != 0x08 && cp != 0x09 && cp != 0x0A &&
                     cp != 0x0C && cp != 0x0D) {
            return false;  // NUL and other control characters stay rejected
          }
          char utf8[4];
          size_t n = 0;
          if (cp < 0x80) {
            utf8[n++] = (char)cp;
          } else if (cp < 0x800) {
            utf8[n++] = (char)(0xC0 | (cp >> 6));
            utf8[n++] = (char)(0x80 | (cp & 0x3F));
          } else if (cp < 0x10000) {
            utf8[n++] = (char)(0xE0 | (cp >> 12));
            utf8[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
            utf8[n++] = (char)(0x80 | (cp & 0x3F));
          } else {
            utf8[n++] = (char)(0xF0 | (cp >> 18));
            utf8[n++] = (char)(0x80 | ((cp >> 12) & 0x3F));
            utf8[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
            utf8[n++] = (char)(0x80 | (cp & 0x3F));
          }
          if (used + n >= outLen) return false;
          memcpy(out + used, utf8, n);
          used += n;
          continue;
        }
        else if (c != '"' && c != '\\' && c != '/') return false;
      }
      if (used + 1 >= outLen) return false;
      out[used++] = (char)c;
    }
    return false;
  }

  bool u32(uint32_t *out) {
    if (!out) return false;
    ws();
    if (p_ >= end_ || !isdigit((unsigned char)*p_)) return false;
    uint64_t value = 0;
    while (p_ < end_ && isdigit((unsigned char)*p_)) {
      value = value * 10u + (uint64_t)(*p_++ - '0');
      if (value > 0xFFFFFFFFull) return false;
    }
    *out = (uint32_t)value;
    return true;
  }

  bool boolean(bool *out) {
    if (!out) return false;
    ws();
    if (match("true")) {
      *out = true;
      return true;
    }
    if (match("false")) {
      *out = false;
      return true;
    }
    return false;
  }

  bool skipValue(unsigned depth = 0) {
    if (depth > 10) return false;
    ws();
    if (p_ >= end_) return false;
    if (*p_ == '"') {
      char sink[2];
      return skipString(sink, sizeof(sink));
    }
    if (*p_ == '{') {
      ++p_;
      ws();
      if (p_ < end_ && *p_ == '}') {
        ++p_;
        return true;
      }
      while (p_ < end_) {
        char key[2];
        if (!skipString(key, sizeof(key)) || !take(':') || !skipValue(depth + 1)) {
          return false;
        }
        ws();
        if (p_ < end_ && *p_ == '}') {
          ++p_;
          return true;
        }
        if (p_ >= end_ || *p_++ != ',') return false;
      }
      return false;
    }
    if (*p_ == '[') {
      ++p_;
      ws();
      if (p_ < end_ && *p_ == ']') {
        ++p_;
        return true;
      }
      while (p_ < end_) {
        if (!skipValue(depth + 1)) return false;
        ws();
        if (p_ < end_ && *p_ == ']') {
          ++p_;
          return true;
        }
        if (p_ >= end_ || *p_++ != ',') return false;
      }
      return false;
    }
    if (match("true") || match("false") || match("null")) return true;
    ws();
    if (p_ < end_ && (*p_ == '-' || isdigit((unsigned char)*p_))) {
      if (*p_ == '-') ++p_;
      while (p_ < end_ && (isdigit((unsigned char)*p_) || *p_ == '.' ||
                           *p_ == 'e' || *p_ == 'E' || *p_ == '+' || *p_ == '-')) {
        ++p_;
      }
      return true;
    }
    return false;
  }

  bool finishMember(bool *done) {
    if (take('}')) {
      *done = true;
      return true;
    }
    if (take(',')) {
      *done = false;
      return true;
    }
    return false;
  }

private:
  const char *p_;
  const char *end_;

  bool match(const char *word) {
    size_t n = strlen(word);
    if ((size_t)(end_ - p_) < n || strncmp(p_, word, n) != 0) return false;
    p_ += n;
    return true;
  }

  // Reads exactly four hex digits (a \uXXXX escape) into *out.
  bool hex4(uint32_t *out) {
    if ((size_t)(end_ - p_) < 4) return false;
    uint32_t value = 0;
    for (int i = 0; i < 4; ++i) {
      char c = *p_++;
      value <<= 4;
      if (c >= '0' && c <= '9') value |= (uint32_t)(c - '0');
      else if (c >= 'a' && c <= 'f') value |= (uint32_t)(c - 'a' + 10);
      else if (c >= 'A' && c <= 'F') value |= (uint32_t)(c - 'A' + 10);
      else return false;
    }
    *out = value;
    return true;
  }

  bool skipString(char *, size_t) {
    ws();
    if (p_ >= end_ || *p_++ != '"') return false;
    while (p_ < end_) {
      unsigned char c = (unsigned char)*p_++;
      if (c == '"') return true;
      if (c < 0x20) return false;
      if (c == '\\') {
        if (p_ >= end_) return false;
        ++p_;
      }
    }
    return false;
  }
};

struct ShdoDevice {
  char id[SHOWDUINO_SHDO_ID_MAX];
  char type[24];
  char route[32];
  char nodeId[16];
  uint32_t pixelStart;
  uint32_t pixelCount;
};

struct ShdoParams {
  char file[80];
  char effect[24];
  char secondary[16];
  char out[12];
  char mode[12];
  uint32_t startPixel;
  uint32_t length;
  uint32_t count;
  uint32_t r, g, b;
  uint32_t brightness;
  uint32_t speed;
  uint32_t intensity;
  uint32_t randomness;
  uint32_t volume;
  // AUD-L08: whether the author set a volume at all. The ambience route
  // must not emit a VOLUME cue for a clip that never asked for one —
  // the bed keeps whatever level it already had.
  bool haveVolume;
  uint32_t duty;
  uint32_t pulseMs;
  uint32_t fadeInMs;
  uint32_t fadeOutMs;
  uint32_t fadeMs;          // AUD-M31: independent fade time for
                            // FADE_IN / FADE_OUT pixel clips (ms).
  // Legacy Studio audio fields. The runtime has no fade/pan/rate engine,
  // so shdoCompileAudio refuses any non-default value (AUD-H12) instead
  // of silently dropping it; Studio validateShdo() errors on the same
  // values. fadeInMs/fadeOutMs above are the separate MOSFET fields.
  uint32_t fadeIn;
  uint32_t fadeOut;
  uint32_t pan;
  uint32_t rate;
  bool reverse;
  bool loop;
  bool blackoutAtEnd;
  bool safeOff;
  bool haveSafeOff;
  bool haveR, haveG, haveB;
  bool haveLength, haveCount;
  bool haveDuty;
  bool state;
  bool haveState;
  uint32_t segment;
  bool haveSegment;
};

struct ShdoClip {
  char id[SHOWDUINO_SHDO_ID_MAX];
  char name[SHOWDUINO_SHDO_NAME_MAX];
  char type[24];
  char targetDeviceId[SHOWDUINO_SHDO_ID_MAX];
  char command[SHOWDUINO_SHDO_CMD_MAX];
  // Round-2 cue failure policy: author's declared cue class
  // ("decorative" / "production-critical" / "safety-critical"), or ""
  // when undeclared (the default for the clip type/route applies).
  // Declared in .shdo as clip.cueClass (or action.cueClass). The
  // compiler validates it against the default — a safety default may
  // never be downgraded — but the compiled cue carries no class field:
  // the P4 runtime re-derives the class from the command at dispatch
  // (protocol/showduino_cue_policy.h), so a hand-built timeline cannot
  // smuggle a safety cue in as decorative.
  char cueClass[24];
  uint32_t startMs;
  uint32_t durationMs;
  bool enabled;
  ShdoParams params;
};

static void shdoLowerCopy(char *out, size_t outLen, const char *in) {
  size_t i = 0;
  if (!out || outLen == 0) return;
  if (!in) {
    out[0] = '\0';
    return;
  }
  while (in[i] && i + 1 < outLen) {
    out[i] = (char)tolower((unsigned char)in[i]);
    ++i;
  }
  out[i] = '\0';
}

static bool shdoIdOk(const char *id) {
  if (!id || !id[0] || strlen(id) >= SHOWDUINO_SHDO_ID_MAX) return false;
  if (!islower((unsigned char)id[0]) && !isdigit((unsigned char)id[0])) return false;
  for (const char *p = id; *p; ++p) {
    unsigned char c = (unsigned char)*p;
    if (!(islower(c) || isdigit(c) || c == '_' || c == '-')) return false;
  }
  return true;
}

static uint32_t shdoClampU32(uint32_t value, uint32_t lo, uint32_t hi, uint32_t fallback) {
  if (value < lo || value > hi) return fallback;
  return value;
}

static void shdoHexRgb(const char *text, uint32_t *r, uint32_t *g, uint32_t *b) {
  const char *raw = text ? text : "";
  if (raw[0] == '#') ++raw;
  size_t n = strlen(raw);
  auto nib = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
  };
  if (n == 3) {
    int r1 = nib(raw[0]), g1 = nib(raw[1]), b1 = nib(raw[2]);
    if (r1 >= 0 && g1 >= 0 && b1 >= 0) {
      *r = (uint32_t)(r1 * 17);
      *g = (uint32_t)(g1 * 17);
      *b = (uint32_t)(b1 * 17);
    }
    return;
  }
  if (n == 6) {
    int v[6];
    for (int i = 0; i < 6; ++i) v[i] = nib(raw[i]);
    if (v[0] >= 0 && v[1] >= 0 && v[2] >= 0 && v[3] >= 0 && v[4] >= 0 && v[5] >= 0) {
      *r = (uint32_t)((v[0] << 4) | v[1]);
      *g = (uint32_t)((v[2] << 4) | v[3]);
      *b = (uint32_t)((v[4] << 4) | v[5]);
    }
  }
}

static void shdoEffectToken(const char *in, char *out, size_t outLen) {
  if (!out || outLen == 0) return;
  const char *src = (in && in[0]) ? in : "SOLID";
  size_t used = 0;
  for (const char *p = src; *p && used + 1 < outLen; ++p) {
    unsigned char c = (unsigned char)*p;
    if (isspace(c) || c == '-') c = '_';
    else c = (unsigned char)toupper(c);
    if (!(isalnum(c) || c == '_')) continue;
    out[used++] = (char)c;
  }
  if (used == 0) {
    strncpy(out, "SOLID", outLen - 1);
    out[outLen - 1] = '\0';
    return;
  }
  out[used] = '\0';
}

// Formats one runtime command or command prefix. A result that would not fit is
// returned as an empty string, so shdoAddCue() refuses it with SHDO_COMMAND_TOO_LONG
// instead of the P4 storing a silently truncated command (for example an
// AUDIO:NODE:PLAY with a cut-off file name, which would play the wrong file or none).
#if defined(__GNUC__)
__attribute__((format(printf, 3, 4)))
#endif
static bool shdoFormatCommand(char *out, size_t cap, const char *fmt, ...) {
  if (!out || cap == 0) return false;
  va_list args;
  va_start(args, fmt);
  const int n = vsnprintf(out, cap, fmt, args);
  va_end(args);
  if (n < 0 || (size_t)n >= cap) {
    out[0] = '\0';
    return false;
  }
  return true;
}

static bool shdoAddCue(ShdoCue *cues, uint16_t *count, uint32_t timeMs,
                       const char *type, const char *command, ShdoStatus *status) {
  if (*count >= SHOWDUINO_SHDO_MAX_CUES) {
    *status = SHDO_TOO_MANY_CUES;
    return false;
  }
  if (!command || !command[0] || strlen(command) >= SHOWDUINO_SHDO_CMD_MAX) {
    *status = SHDO_COMMAND_TOO_LONG;
    return false;
  }
  ShdoCue &cue = cues[*count];
  memset(&cue, 0, sizeof(cue));
  snprintf(cue.id, sizeof(cue.id), "c%04u", (unsigned)(*count + 1u));
  cue.timeMs = timeMs;
  strncpy(cue.type, type, sizeof(cue.type) - 1);
  strncpy(cue.command, command, sizeof(cue.command) - 1);
  ++(*count);
  return true;
}

static bool shdoParseParams(ShdoJson &r, ShdoParams *params) {
  if (!r.take('{')) return false;
  *params = ShdoParams{};
  params->g = 255;
  params->b = 200;
  params->brightness = 255;
  params->speed = 50;
  params->intensity = 100;
  params->volume = 100;
  params->length = 1;
  params->duty = 100;
  params->safeOff = true;
  params->rate = 1;
  bool done = false;
  if (r.take('}')) return true;
  while (!done) {
    char key[32];
    if (!r.string(key, sizeof(key)) || !r.take(':')) return false;
    if (strcmp(key, "file") == 0 || strcmp(key, "asset") == 0) {
      if (!r.string(params->file, sizeof(params->file))) return false;
    } else if (strcmp(key, "effect") == 0) {
      if (!r.string(params->effect, sizeof(params->effect))) return false;
    } else if (strcmp(key, "secondary") == 0 || strcmp(key, "color") == 0) {
      if (!r.string(params->secondary, sizeof(params->secondary))) return false;
    } else if (strcmp(key, "out") == 0) {
      if (!r.string(params->out, sizeof(params->out))) return false;
    } else if (strcmp(key, "mode") == 0) {
      if (!r.string(params->mode, sizeof(params->mode))) return false;
    } else if (strcmp(key, "startPixel") == 0) {
      if (!r.u32(&params->startPixel)) return false;
    } else if (strcmp(key, "segment") == 0) {
      // Authored pixel segment. Anything that is not a whole number (null, "", text)
      // means "not chosen", exactly as website Studio treats it.
      const char next = r.peek();
      if (next >= '0' && next <= '9') {
        if (!r.u32(&params->segment)) return false;
        params->haveSegment = true;
      } else if (!r.skipValue()) {
        return false;
      }
    } else if (strcmp(key, "length") == 0) {
      if (!r.u32(&params->length)) return false;
      params->haveLength = true;
    } else if (strcmp(key, "count") == 0) {
      if (!r.u32(&params->count)) return false;
      params->haveCount = true;
    } else if (strcmp(key, "r") == 0) {
      if (!r.u32(&params->r)) return false;
      params->haveR = true;
    } else if (strcmp(key, "g") == 0) {
      if (!r.u32(&params->g)) return false;
      params->haveG = true;
    } else if (strcmp(key, "b") == 0) {
      if (!r.u32(&params->b)) return false;
      params->haveB = true;
    } else if (strcmp(key, "brightness") == 0) {
      if (!r.u32(&params->brightness)) return false;
    } else if (strcmp(key, "speed") == 0) {
      if (!r.u32(&params->speed)) return false;
    } else if (strcmp(key, "intensity") == 0) {
      if (!r.u32(&params->intensity)) return false;
    } else if (strcmp(key, "randomness") == 0) {
      if (!r.u32(&params->randomness)) return false;
    } else if (strcmp(key, "volume") == 0) {
      if (!r.u32(&params->volume)) return false;
      params->haveVolume = true;
    } else if (strcmp(key, "duty") == 0) {
      if (!r.u32(&params->duty)) return false;
      params->haveDuty = true;
    } else if (strcmp(key, "state") == 0) {
      if (!r.boolean(&params->state)) return false;
      params->haveState = true;
    } else if (strcmp(key, "pulseMs") == 0) {
      if (!r.u32(&params->pulseMs)) return false;
    } else if (strcmp(key, "fadeInMs") == 0) {
      if (!r.u32(&params->fadeInMs)) return false;
    } else if (strcmp(key, "fadeOutMs") == 0) {
      if (!r.u32(&params->fadeOutMs)) return false;
    } else if (strcmp(key, "fadeMs") == 0) {
      // AUD-M31: pixel fade time. Parsed here; only honoured for
      // FADE_IN / FADE_OUT clips (see shdoCompilePixel).
      if (!r.u32(&params->fadeMs)) return false;
    } else if (strcmp(key, "fadeIn") == 0) {
      // Legacy Studio audio fade (ms). Non-integer values fail the u32
      // parse and the whole document is refused as INVALID_JSON; any
      // non-zero integer is refused by shdoCompileAudio (AUD-H12).
      if (!r.u32(&params->fadeIn)) return false;
    } else if (strcmp(key, "fadeOut") == 0) {
      if (!r.u32(&params->fadeOut)) return false;
    } else if (strcmp(key, "pan") == 0) {
      // Negative or fractional pan likewise fails the u32 parse.
      if (!r.u32(&params->pan)) return false;
    } else if (strcmp(key, "rate") == 0) {
      // Fractional rate fails the u32 parse; integer rate != 1 is
      // refused by shdoCompileAudio (AUD-H12).
      if (!r.u32(&params->rate)) return false;
    } else if (strcmp(key, "reverse") == 0) {
      if (!r.boolean(&params->reverse)) return false;
    } else if (strcmp(key, "loop") == 0) {
      if (!r.boolean(&params->loop)) return false;
    } else if (strcmp(key, "blackoutAtEnd") == 0) {
      if (!r.boolean(&params->blackoutAtEnd)) return false;
    } else if (strcmp(key, "safeOff") == 0) {
      if (!r.boolean(&params->safeOff)) return false;
      params->haveSafeOff = true;
    } else if (!r.skipValue()) {
      return false;
    }
    if (!r.finishMember(&done)) return false;
  }
  return true;
}

static bool shdoParseAction(ShdoJson &r, ShdoClip *clip) {
  if (!r.take('{')) return false;
  bool done = false;
  if (r.take('}')) return true;
  while (!done) {
    char key[32];
    if (!r.string(key, sizeof(key)) || !r.take(':')) return false;
    if (strcmp(key, "type") == 0) {
      char type[24];
      if (!r.string(type, sizeof(type))) return false;
      if (!clip->type[0]) shdoLowerCopy(clip->type, sizeof(clip->type), type);
    } else if (strcmp(key, "targetDeviceId") == 0) {
      if (!r.string(clip->targetDeviceId, sizeof(clip->targetDeviceId))) return false;
    } else if (strcmp(key, "cueClass") == 0) {
      // Round-2 cue failure policy: author-declared class, validated
      // against the clip default in shdoCompile().
      if (!r.string(clip->cueClass, sizeof(clip->cueClass))) return false;
    } else if (strcmp(key, "value") == 0) {
      // Consume exactly one action.value. The previous form read the string and then,
      // because file was now set, skipped a second value: the following token.
      if (clip->params.file[0]) {
        if (!r.skipValue()) return false;
      } else if (!r.string(clip->params.file, sizeof(clip->params.file))) {
        return false;
      }
    } else if (strcmp(key, "params") == 0) {
      if (!shdoParseParams(r, &clip->params)) return false;
    } else if (!r.skipValue()) {
      return false;
    }
    if (!r.finishMember(&done)) return false;
  }
  return true;
}

static bool shdoParseClip(ShdoJson &r, ShdoClip *clip) {
  if (!r.take('{')) return false;
  *clip = ShdoClip{};
  clip->enabled = true;
  clip->params.g = 255;
  clip->params.b = 200;
  clip->params.brightness = 255;
  clip->params.speed = 50;
  clip->params.intensity = 100;
  clip->params.volume = 100;
  clip->params.length = 1;
  bool done = false;
  if (r.take('}')) return true;
  while (!done) {
    char key[32];
    if (!r.string(key, sizeof(key)) || !r.take(':')) return false;
    if (strcmp(key, "id") == 0) {
      if (!r.string(clip->id, sizeof(clip->id))) return false;
    } else if (strcmp(key, "name") == 0) {
      if (!r.string(clip->name, sizeof(clip->name))) return false;
    } else if (strcmp(key, "type") == 0) {
      char type[24];
      if (!r.string(type, sizeof(type))) return false;
      shdoLowerCopy(clip->type, sizeof(clip->type), type);
    } else if (strcmp(key, "targetDeviceId") == 0) {
      if (!r.string(clip->targetDeviceId, sizeof(clip->targetDeviceId))) return false;
    } else if (strcmp(key, "cueClass") == 0) {
      if (!r.string(clip->cueClass, sizeof(clip->cueClass))) return false;
    } else if (strcmp(key, "command") == 0) {
      if (!r.string(clip->command, sizeof(clip->command))) return false;
    } else if (strcmp(key, "startMs") == 0) {
      if (!r.u32(&clip->startMs)) return false;
    } else if (strcmp(key, "durationMs") == 0) {
      if (!r.u32(&clip->durationMs)) return false;
    } else if (strcmp(key, "enabled") == 0) {
      if (!r.boolean(&clip->enabled)) return false;
    } else if (strcmp(key, "action") == 0) {
      if (!shdoParseAction(r, clip)) return false;
    } else if (strcmp(key, "params") == 0) {
      if (!shdoParseParams(r, &clip->params)) return false;
    } else if (!r.skipValue()) {
      return false;
    }
    if (!r.finishMember(&done)) return false;
  }
  return true;
}

static bool shdoParseDevice(ShdoJson &r, ShdoDevice *device) {
  if (!r.take('{')) return false;
  *device = ShdoDevice{};
  bool done = false;
  if (r.take('}')) return true;
  while (!done) {
    char key[32];
    if (!r.string(key, sizeof(key)) || !r.take(':')) return false;
    if (strcmp(key, "id") == 0) {
      if (!r.string(device->id, sizeof(device->id))) return false;
    } else if (strcmp(key, "type") == 0) {
      if (!r.string(device->type, sizeof(device->type))) return false;
    } else if (strcmp(key, "binding") == 0) {
      if (!r.take('{')) return false;
      bool bindDone = false;
      if (r.take('}')) {
        /* empty binding */
      } else {
        while (!bindDone) {
          char bkey[32];
          if (!r.string(bkey, sizeof(bkey)) || !r.take(':')) return false;
          if (strcmp(bkey, "route") == 0) {
            if (!r.string(device->route, sizeof(device->route))) return false;
          } else if (strcmp(bkey, "pixelStart") == 0) {
            if (!r.u32(&device->pixelStart)) return false;
          } else if (strcmp(bkey, "pixelCount") == 0) {
            if (!r.u32(&device->pixelCount)) return false;
          } else if (strcmp(bkey, "nodeId") == 0) {
            if (!r.string(device->nodeId, sizeof(device->nodeId))) return false;
          } else if (!r.skipValue()) {
            return false;
          }
          if (!r.finishMember(&bindDone)) return false;
        }
      }
    } else if (!r.skipValue()) {
      return false;
    }
    if (!r.finishMember(&done)) return false;
  }
  return true;
}

static const ShdoDevice *shdoFindDevice(const ShdoDevice *devices, uint8_t n,
                                        const char *id) {
  if (!id || !id[0]) return nullptr;
  for (uint8_t i = 0; i < n; ++i) {
    if (strcmp(devices[i].id, id) == 0) return &devices[i];
  }
  return nullptr;
}

// Pixel segment allocation, shared rule with website Studio (js/studio-deploy.js
// freePixelSlot). A segment runs one effect at a time.
//   1. A cue that names a segment gets it when it is free at the cue's start.
//   2. A cue without one gets the next number on its output, as before.
//   3. If that segment is still running an earlier cue, the lowest free one is used,
//      so simultaneous effects never replace each other.
//   4. A cue with no duration holds its segment for the rest of the show.
// Clips must be visited in start-time order. Returns SHOWDUINO_SHDO_PIXEL_SLOTS (or
// more) when no segment is free; shdoCompilePixel() then refuses the show.
struct ShdoPixelOutputState {
  uint32_t busyUntil[SHOWDUINO_SHDO_PIXEL_SLOTS];  // exclusive end time of the running cue
  bool forever[SHOWDUINO_SHDO_PIXEL_SLOTS];        // held by a cue with no duration
  bool timed[SHOWDUINO_SHDO_PIXEL_SLOTS];          // last cue on the segment set a DURATION
  uint8_t next;                                    // next number for cues without a segment
};

static uint8_t shdoAllocatePixelSlot(ShdoPixelOutputState *state, const ShdoClip &clip,
                                     bool *resetDuration) {
  *resetDuration = false;
  uint32_t wanted;
  if (clip.params.haveSegment) {
    wanted = clip.params.segment < SHOWDUINO_SHDO_PIXEL_SLOTS
                 ? clip.params.segment : (uint32_t)SHOWDUINO_SHDO_PIXEL_SLOTS - 1u;
  } else {
    wanted = state->next;
    if (state->next < 255u) state->next = (uint8_t)(wanted + 1u);
  }
  auto busy = [&](uint32_t slot) {
    return state->forever[slot] || state->busyUntil[slot] > clip.startMs;
  };
  uint32_t slot = wanted;
  if (slot < SHOWDUINO_SHDO_PIXEL_SLOTS && busy(slot)) {
    slot = 0;
    while (slot < SHOWDUINO_SHDO_PIXEL_SLOTS && busy(slot)) ++slot;
  }
  if (slot >= SHOWDUINO_SHDO_PIXEL_SLOTS) return SHOWDUINO_SHDO_PIXEL_SLOTS;
  if (clip.durationMs == 0) {
    state->forever[slot] = true;
    // The engine keeps a segment's last DURATION, so a held cue on a reused segment
    // must clear it or it would expire after the earlier cue's length.
    *resetDuration = state->timed[slot];
    state->timed[slot] = false;
  } else {
    const uint32_t end = clip.startMs + clip.durationMs;
    state->busyUntil[slot] = end >= clip.startMs ? end : 0xFFFFFFFFu;
    state->timed[slot] = true;
  }
  return (uint8_t)slot;
}

static bool shdoCompilePixel(const ShdoClip &clip, const ShdoDevice *device,
                             uint8_t slot, bool resetDuration, ShdoCue *cues,
                             uint16_t *count, ShdoStatus *status) {
  if (!device) {
    *status = SHDO_MISSING_DEVICE;
    return false;
  }
  char prefix[40];
  prefix[0] = '\0';
  const char *cueType = "PIXEL";
  if (strcmp(device->route, "p4-show-pixels") == 0) {
    strncpy(prefix, "PIXEL:", sizeof(prefix) - 1);
  } else if (strcmp(device->route, "pixel-node") == 0) {
    const char *nid = device->nodeId[0] ? device->nodeId : device->id;
    if (!nid[0] || strlen(nid) > SHOWDUINO_PIXEL_ID_MAX) {
      *status = SHDO_UNSUPPORTED_DEVICE;
      return false;
    }
    if (!shdoFormatCommand(prefix, sizeof(prefix), "PIXEL:NODE:%s:", nid)) { *status = SHDO_COMMAND_TOO_LONG; return false; }
  } else if (strcmp(device->route, "audio-node-pixels") == 0) {
    /* Same physical Audio Node peer as AUDIO:NODE:* — not a fake LED-XX identity. */
    strncpy(prefix, "AUDIO:NODE:PIXEL:", sizeof(prefix) - 1);
    cueType = "AUDIO";
  } else if (strcmp(device->route, "estop-node-pixels") == 0) {
    /* Same physical Emergency Node peer as ESTOP:NODE:* — not a fake LED-XX identity. */
    strncpy(prefix, "ESTOP:NODE:PIXEL:", sizeof(prefix) - 1);
    cueType = "ESTOP";
  } else {
    *status = SHDO_UNSUPPORTED_DEVICE;
    return false;
  }
  prefix[sizeof(prefix) - 1] = '\0';
  if (slot >= SHOWDUINO_SHDO_PIXEL_SLOTS) {
    *status = SHDO_TOO_MANY_CUES;
    return false;
  }
  const uint32_t localStart = clip.params.startPixel;
  uint32_t pixCount = 1;
  if (clip.params.haveCount) pixCount = clip.params.count;
  else if (clip.params.haveLength) pixCount = clip.params.length;
  if (pixCount < 1) pixCount = 1;
  // AUD-M28: the range check used to run only when the binding declared
  // a pixelCount. With an undeclared region (pixelCount 0) an
  // out-of-range clip compiled and the node rejected it at runtime with
  // PIXEL:ERROR:RANGE, silently. Check against the output's absolute
  // maximum instead: 1024 for the P4 show line, 512 for every node line.
  const uint32_t rangeLimit = device->pixelCount > 0
      ? device->pixelCount
      : (strcmp(device->route, "p4-show-pixels") == 0
             ? SHOWDUINO_PIXEL_P4_MAX_PIXELS : SHOWDUINO_PIXEL_NODE_MAX_PIXELS);
  if (localStart > rangeLimit || pixCount > rangeLimit - localStart) {
    *status = SHDO_UNSUPPORTED_ACTION;
    return false;
  }
  const uint32_t start = device->pixelStart + localStart;
  uint32_t r = clip.params.haveR ? shdoClampU32(clip.params.r, 0, 255, 0) : 0;
  uint32_t g = clip.params.haveG ? shdoClampU32(clip.params.g, 0, 255, 255) : 255;
  uint32_t b = clip.params.haveB ? shdoClampU32(clip.params.b, 0, 255, 200) : 200;
  uint32_t r2 = 16, g2 = 24, b2 = 32;
  if (clip.params.secondary[0]) shdoHexRgb(clip.params.secondary, &r2, &g2, &b2);
  const uint32_t brightness = shdoClampU32(clip.params.brightness, 0, 255, 255);
  const uint32_t speed = shdoClampU32(clip.params.speed, 1, 100, 50);
  const uint32_t intensity = shdoClampU32(clip.params.intensity, 0, 100, 100);
  const uint32_t randomness = shdoClampU32(clip.params.randomness, 0, 100, 0);
  char fx[24];
  shdoEffectToken(clip.params.effect, fx, sizeof(fx));
  ShowduinoPixelFx effect;
  if (!showduinoPixelFxFromName(fx, &effect)) {
    *status = SHDO_UNSUPPORTED_ACTION;
    return false;
  }
  // AUD-M11: emit the canonical effect name, not the authored token, so an
  // accepted alias (e.g. FADE) reaches the node as the token the node
  // renders (FADE_IN). Canonical inputs are unchanged by this.
  strncpy(fx, showduinoPixelFxName(effect), sizeof(fx) - 1);
  fx[sizeof(fx) - 1] = '\0';
  char cmd[SHOWDUINO_SHDO_CMD_MAX];
  auto add = [&](const char *line) -> bool {
    return shdoAddCue(cues, count, clip.startMs, cueType, line, status);
  };
  shdoFormatCommand(cmd, sizeof(cmd), "%sSEGMENT:%u:RANGE:%lu:%lu",
           prefix, (unsigned)slot, (unsigned long)start, (unsigned long)pixCount);
  if (strlen(cmd) >= SHOWDUINO_SHDO_CMD_MAX) { *status = SHDO_COMMAND_TOO_LONG; return false; }
  if (!add(cmd)) return false;
  shdoFormatCommand(cmd, sizeof(cmd), "%sSEGMENT:%u:FX:%s", prefix, (unsigned)slot, fx);
  if (!add(cmd)) return false;
  shdoFormatCommand(cmd, sizeof(cmd), "%sSEGMENT:%u:COLOR:%lu:%lu:%lu",
           prefix, (unsigned)slot, (unsigned long)r, (unsigned long)g, (unsigned long)b);
  if (!add(cmd)) return false;
  shdoFormatCommand(cmd, sizeof(cmd), "%sSEGMENT:%u:COLOR2:%lu:%lu:%lu",
           prefix, (unsigned)slot, (unsigned long)r2, (unsigned long)g2, (unsigned long)b2);
  if (!add(cmd)) return false;
  shdoFormatCommand(cmd, sizeof(cmd), "%sSEGMENT:%u:BRIGHTNESS:%lu",
           prefix, (unsigned)slot, (unsigned long)brightness);
  if (!add(cmd)) return false;
  shdoFormatCommand(cmd, sizeof(cmd), "%sSEGMENT:%u:SPEED:%lu",
           prefix, (unsigned)slot, (unsigned long)speed);
  if (!add(cmd)) return false;
  shdoFormatCommand(cmd, sizeof(cmd), "%sSEGMENT:%u:INTENSITY:%lu",
           prefix, (unsigned)slot, (unsigned long)intensity);
  if (!add(cmd)) return false;
  shdoFormatCommand(cmd, sizeof(cmd), "%sSEGMENT:%u:RANDOMNESS:%lu",
           prefix, (unsigned)slot, (unsigned long)randomness);
  if (!add(cmd)) return false;
  shdoFormatCommand(cmd, sizeof(cmd), "%sSEGMENT:%u:REVERSE:%u",
           prefix, (unsigned)slot, clip.params.reverse ? 1u : 0u);
  if (!add(cmd)) return false;
  if (clip.durationMs > 0) {
    shdoFormatCommand(cmd, sizeof(cmd), "%sSEGMENT:%u:DURATION:%lu",
             prefix, (unsigned)slot, (unsigned long)clip.durationMs);
    if (!add(cmd)) return false;
  } else if (resetDuration) {
    shdoFormatCommand(cmd, sizeof(cmd), "%sSEGMENT:%u:DURATION:0", prefix, (unsigned)slot);
    if (!add(cmd)) return false;
  }
  // AUD-M31: a fade clip always states its fade time (0 = fade over the
  // cue duration, else over the speed-derived period), so a reused
  // segment never inherits a stale fadeMs. A 2 s fade-in that then
  // holds for 60 s is DURATION:60000 + FADE:2000.
  if (effect == ShowduinoPixelFx::FadeIn || effect == ShowduinoPixelFx::FadeOut) {
    shdoFormatCommand(cmd, sizeof(cmd), "%sSEGMENT:%u:FADE:%lu",
             prefix, (unsigned)slot, (unsigned long)clip.params.fadeMs);
    if (!add(cmd)) return false;
  }
  shdoFormatCommand(cmd, sizeof(cmd), "%sSEGMENT:%u:START", prefix, (unsigned)slot);
  if (!add(cmd)) return false;
  if (clip.durationMs > 0 && clip.params.blackoutAtEnd) {
    shdoFormatCommand(cmd, sizeof(cmd), "%sSEGMENT:%u:STOP", prefix, (unsigned)slot);
    if (!shdoAddCue(cues, count, clip.startMs + clip.durationMs, cueType, cmd, status)) {
      return false;
    }
  }
  return true;
}

static uint8_t shdoMosfetChannel(const char *outToken) {
  if (!outToken || !outToken[0]) return 1;
  if ((outToken[0] == 'o' || outToken[0] == 'O') &&
      (outToken[1] == 'u' || outToken[1] == 'U') &&
      (outToken[2] == 't' || outToken[2] == 'T') &&
      outToken[3] >= '1' && outToken[3] <= '4' && outToken[4] == '\0') {
    return (uint8_t)(outToken[3] - '0');
  }
  if (outToken[0] >= '1' && outToken[0] <= '4' && outToken[1] == '\0') {
    return (uint8_t)(outToken[0] - '0');
  }
  return 0;
}

static bool shdoCompileMosfet(const ShdoClip &clip, const ShdoDevice *device,
                              ShdoCue *cues, uint16_t *count, ShdoStatus *status) {
  if (!device) {
    *status = SHDO_MISSING_DEVICE;
    return false;
  }
  if (strcmp(device->route, "mosfet-node") != 0 &&
      strcmp(device->type, "mosfet-node") != 0 &&
      strcmp(device->type, "mosfet") != 0) {
    *status = SHDO_UNSUPPORTED_DEVICE;
    return false;
  }
  if (clip.params.haveSafeOff && !clip.params.safeOff) {
    *status = SHDO_SAFETY_WEAKENED;
    return false;
  }
  const char *nid = device->nodeId[0] ? device->nodeId : device->id;
  if (!showduino_mosfet_id_ok(nid)) {
    *status = SHDO_UNSUPPORTED_DEVICE;
    return false;
  }
  uint8_t ch = shdoMosfetChannel(clip.params.out[0] ? clip.params.out : "out1");
  if (!showduino_mosfet_channel_ok(ch)) {
    *status = SHDO_UNSUPPORTED_ACTION;
    return false;
  }
  uint32_t duty = clip.params.haveDuty ? shdoClampU32(clip.params.duty, 0, 100, 100)
                                       : 100;
  char mode[12];
  shdoLowerCopy(mode, sizeof(mode), clip.params.mode[0] ? clip.params.mode : "hold");
  if (strcmp(mode, "pwm") == 0) strncpy(mode, "hold", sizeof(mode) - 1);
  char cmd[SHOWDUINO_SHDO_CMD_MAX];
  auto addAt = [&](uint32_t t, const char *line) -> bool {
    return shdoAddCue(cues, count, t, "MOSFET", line, status);
  };

  // Explicit OFF overrides duty, mode and timing. Never schedule a stale end cue.
  if (clip.params.haveState && !clip.params.state) {
    shdoFormatCommand(cmd, sizeof(cmd), "MOSFET:NODE:%s:OUT:%u:OFF", nid, (unsigned)ch);
    return addAt(clip.startMs, cmd);
  }

  if (strcmp(mode, "pulse") == 0) {
    uint32_t pulseMs = clip.params.pulseMs ? clip.params.pulseMs : clip.durationMs;
    if (!pulseMs) pulseMs = 500;
    pulseMs = shdoClampU32(pulseMs, 1, SHOWDUINO_MOSFET_DURATION_MAX_MS, 500);
    // AUD-M30: the trailing OFF at startMs + durationMs cuts a longer
    // pulse short with no warning. Refuse instead of silently
    // truncating the authored pulse; the author extends the clip or
    // shortens the pulse. No trailing OFF is emitted when the clip
    // duration is 0, so a zero-duration clip is not truncated.
    if (clip.durationMs > 0 && pulseMs > clip.durationMs) {
      *status = SHDO_PULSE_TRUNCATED;
      return false;
    }
    if (duty == 0) {
      shdoFormatCommand(cmd, sizeof(cmd), "MOSFET:NODE:%s:OUT:%u:OFF", nid, (unsigned)ch);
    } else {
      shdoFormatCommand(cmd, sizeof(cmd), "MOSFET:NODE:%s:OUT:%u:PULSE:%lu:%lu",
               nid, (unsigned)ch, (unsigned long)duty, (unsigned long)pulseMs);
    }
    if (strlen(cmd) >= SHOWDUINO_SHDO_CMD_MAX) { *status = SHDO_COMMAND_TOO_LONG; return false; }
    if (!addAt(clip.startMs, cmd)) return false;
  } else if (strcmp(mode, "fade") == 0) {
    uint32_t fadeIn = shdoClampU32(clip.params.fadeInMs, 0, SHOWDUINO_MOSFET_DURATION_MAX_MS, 0);
    uint32_t fadeOut = shdoClampU32(clip.params.fadeOutMs, 0, SHOWDUINO_MOSFET_DURATION_MAX_MS, 0);
    if (fadeOut > clip.durationMs) fadeOut = clip.durationMs;
    if (fadeIn > 0 && duty > 0) {
      shdoFormatCommand(cmd, sizeof(cmd), "MOSFET:NODE:%s:OUT:%u:FADE:%lu:%lu",
               nid, (unsigned)ch, (unsigned long)duty, (unsigned long)fadeIn);
    } else if (duty > 0) {
      shdoFormatCommand(cmd, sizeof(cmd), "MOSFET:NODE:%s:OUT:%u:LEVEL:%lu",
               nid, (unsigned)ch, (unsigned long)duty);
    } else {
      shdoFormatCommand(cmd, sizeof(cmd), "MOSFET:NODE:%s:OUT:%u:OFF", nid, (unsigned)ch);
    }
    if (strlen(cmd) >= SHOWDUINO_SHDO_CMD_MAX) { *status = SHDO_COMMAND_TOO_LONG; return false; }
    if (!addAt(clip.startMs, cmd)) return false;
    if (fadeOut > 0) {
      uint32_t t = clip.startMs + clip.durationMs;
      if (t >= fadeOut) t -= fadeOut;
      else t = clip.startMs;
      shdoFormatCommand(cmd, sizeof(cmd), "MOSFET:NODE:%s:OUT:%u:FADE:0:%lu",
               nid, (unsigned)ch, (unsigned long)fadeOut);
      if (strlen(cmd) >= SHOWDUINO_SHDO_CMD_MAX) { *status = SHDO_COMMAND_TOO_LONG; return false; }
      if (!addAt(t, cmd)) return false;
      return true;
    }
  } else {
    if (duty == 0) {
      shdoFormatCommand(cmd, sizeof(cmd), "MOSFET:NODE:%s:OUT:%u:OFF", nid, (unsigned)ch);
    } else {
      shdoFormatCommand(cmd, sizeof(cmd), "MOSFET:NODE:%s:OUT:%u:LEVEL:%lu",
               nid, (unsigned)ch, (unsigned long)duty);
    }
    if (strlen(cmd) >= SHOWDUINO_SHDO_CMD_MAX) { *status = SHDO_COMMAND_TOO_LONG; return false; }
    if (!addAt(clip.startMs, cmd)) return false;
  }

  if (clip.durationMs > 0) {
    shdoFormatCommand(cmd, sizeof(cmd), "MOSFET:NODE:%s:OUT:%u:OFF", nid, (unsigned)ch);
    if (strlen(cmd) >= SHOWDUINO_SHDO_CMD_MAX) { *status = SHDO_COMMAND_TOO_LONG; return false; }
    if (!addAt(clip.startMs + clip.durationMs, cmd)) return false;
  }
  return true;
}

static bool shdoCompileAudio(const ShdoClip &clip, const ShdoDevice *device,
                             bool emitEndStop, ShdoCue *cues, uint16_t *count, ShdoStatus *status) {
  // AUD-H12: Studio validateShdo() errors on audio fade/pan/rate, and the
  // runtime has no fade/pan/rate engine. Refuse here too so a hand-authored
  // file that bypasses Studio cannot silently lose its fades. This applies
  // to both the Audio Node route and the P4 ambience route.
  if (clip.params.fadeIn != 0 || clip.params.fadeOut != 0 ||
      clip.params.pan != 0 || clip.params.rate != 1) {
    *status = SHDO_UNSUPPORTED_ACTION;
    return false;
  }
  if (clip.params.volume > 100) {
    *status = SHDO_UNSUPPORTED_ACTION;
    return false;
  }
  if (!device) {
    *status = SHDO_MISSING_DEVICE;
    return false;
  }
  if (strcmp(device->route, "p4-ambience") == 0) {
    // Use the same directory/filename validation as independent operator playback.
    char cmd[SHOWDUINO_SHDO_CMD_MAX];
    const char *file = clip.params.file;
    const char *base = "/showduino/audio/ambience/";
    const int n = snprintf(cmd, sizeof(cmd), "AMBIENCE:%s:%s%s",
        clip.params.loop ? "LOOP" : "PLAY", file[0] == '/' ? "" : base, file);
    if (n <= 0 || (size_t)n >= sizeof(cmd)) {
      *status = SHDO_COMMAND_TOO_LONG; return false;
    }
    if (!showduinoAmbienceTimelineCommandAllowed(cmd)) {
      *status = SHDO_UNSUPPORTED_ACTION; return false;
    }
    char volume[32];
    volume[0] = '\0';
    if (clip.params.haveVolume) {
      snprintf(volume, sizeof(volume), "AMBIENCE:VOLUME:%lu",
          (unsigned long)shdoClampU32(clip.params.volume, 0, 100, 100));
      if (!shdoAddCue(cues, count, clip.startMs, "AMBIENCE", volume, status)) return false;
    }
    if (!shdoAddCue(cues, count, clip.startMs, "AMBIENCE", cmd, status)) return false;
    if (emitEndStop && clip.durationMs > 0) {
      // AUD-H06: per-clip STOP, tagged with the same asset path the PLAY
      // used, so this clip's end cannot silence a different ambience clip.
      char stop[SHOWDUINO_SHDO_CMD_MAX];
      const int m = snprintf(stop, sizeof(stop), "AMBIENCE:STOP:%s%s",
          file[0] == '/' ? "" : base, file);
      if (m <= 0 || (size_t)m >= sizeof(stop)) {
        *status = SHDO_COMMAND_TOO_LONG; return false;
      }
      if (!shdoAddCue(cues, count, clip.startMs + clip.durationMs,
                      "AMBIENCE", stop, status)) return false;
    }
    return true;
  }
  if (strcmp(device->route, "audio-node") != 0) {
    *status = SHDO_UNSUPPORTED_DEVICE;
    return false;
  }
  // Command-length failure takes precedence over path format; the existing
  // diagnostics and 63-byte wire boundary remain stable.
  if (strlen(clip.params.file) + strlen("AUDIO:NODE:PLAY:") >= SHOWDUINO_SHDO_CMD_MAX) {
    *status = SHDO_COMMAND_TOO_LONG;
    return false;
  }
  // Validate against the same path rule used at the actual Audio Node.
  char resolved[SHOWDUINO_AUDIO_PATH_MAX + 1];
  if (showduino_audio_resolve_asset_path(clip.params.file, resolved, sizeof(resolved)) != SHOWDUINO_AUDIO_PATH_OK) {
    *status = SHDO_UNSUPPORTED_ACTION;
    return false;
  }
  const uint32_t volume = shdoClampU32(clip.params.volume, 0, 100, 100);
  char cmd[SHOWDUINO_SHDO_CMD_MAX];
  // AUD-H19: VOLUME-then-PLAY was two independent fire-and-forget sends, so
  // a lost VOLUME meant the clip played at the previous clip's volume.
  // Emit one atomic PLAY:<file>:VOL=<n> cue instead (same receipt, same
  // queue slot on the node). If the atomic form would exceed the 63-char
  // command cap, fall back to the old VOLUME+PLAY pair: both cues are
  // receipt-tracked on the P4, and a missing receipt aborts the show
  // rather than playing at the wrong volume.
  char play[SHOWDUINO_SHDO_CMD_MAX];
  const int playLen = snprintf(play, sizeof(play), "AUDIO:NODE:%s:%s:VOL=%lu",
      clip.params.loop ? "LOOP" : "PLAY", clip.params.file, (unsigned long)volume);
  if (playLen > 0 && (size_t)playLen < sizeof(play)) {
    if (!shdoAddCue(cues, count, clip.startMs, "AUDIO", play, status)) return false;
  } else {
    shdoFormatCommand(cmd, sizeof(cmd), "AUDIO:NODE:VOLUME:%lu", (unsigned long)volume);
    if (!shdoAddCue(cues, count, clip.startMs, "AUDIO", cmd, status)) return false;
    shdoFormatCommand(cmd, sizeof(cmd), "AUDIO:NODE:%s:%s",
             clip.params.loop ? "LOOP" : "PLAY", clip.params.file);
    if (!shdoAddCue(cues, count, clip.startMs, "AUDIO", cmd, status)) return false;
  }
  if (emitEndStop && clip.durationMs > 0) {
    // AUD-H06: per-clip STOP, tagged with the clip's file. The Audio Node
    // stops only the clip it names; a bare STOP is still used for manual
    // stops and show reset (P4.ino showResetOutputs). The tag fits exactly
    // when the PLAY does: both prefixes are 16 chars ("AUDIO:NODE:PLAY:"
    // vs "AUDIO:NODE:STOP:"), and the length guard above already enforces
    // strlen(file) + 16 < SHOWDUINO_SHDO_CMD_MAX.
    shdoFormatCommand(cmd, sizeof(cmd), "AUDIO:NODE:STOP:%s", clip.params.file);
    if (!shdoAddCue(cues, count, clip.startMs + clip.durationMs, "AUDIO",
                    cmd, status)) {
      return false;
    }
  }
  return true;
}

static bool shdoCompileLamp(const ShdoClip &clip, const ShdoDevice *device,
                            ShdoCue *cues, uint16_t *count, ShdoStatus *status) {
  if (!device) {
    *status = SHDO_MISSING_DEVICE;
    return false;
  }
  if (strcmp(device->route, "lamp-node") != 0) {
    *status = SHDO_UNSUPPORTED_DEVICE;
    return false;
  }
  char fx[24];
  shdoEffectToken(clip.params.effect, fx, sizeof(fx));
  char prefix[40];
  if (device->nodeId[0] && showduino_lamp_id_ok(device->nodeId)) {
    if (!shdoFormatCommand(prefix, sizeof(prefix), "LAMP:NODE:%s:", device->nodeId)) { *status = SHDO_COMMAND_TOO_LONG; return false; }
  } else if (device->nodeId[0]) {
    // AUD-L04: a present-but-invalid lamp node id is an authoring error,
    // not a broadcast. Refuse it — silently firing every lamp on a typo
    // is the wrong default. An empty nodeId still means broadcast.
    *status = SHDO_UNSUPPORTED_DEVICE;
    return false;
  } else {
    if (!shdoFormatCommand(prefix, sizeof(prefix), "LAMP:NODE:")) { *status = SHDO_COMMAND_TOO_LONG; return false; }
  }
  char cmd[SHOWDUINO_SHDO_CMD_MAX];
  if (strcmp(fx, "IGNITE") == 0 || strcmp(fx, "STRIKE") == 0) {
    shdoFormatCommand(cmd, sizeof(cmd), "%sIGNITE", prefix);
    if (!shdoAddCue(cues, count, clip.startMs, "LAMP", cmd, status)) return false;
    if (clip.durationMs > 0) {
      shdoFormatCommand(cmd, sizeof(cmd), "%sEXTINGUISH", prefix);
      if (!shdoAddCue(cues, count, clip.startMs + clip.durationMs, "LAMP",
                      cmd, status)) {
        return false;
      }
    }
    return true;
  }
  if (strcmp(fx, "EXTINGUISH") == 0 || strcmp(fx, "OFF") == 0) {
    shdoFormatCommand(cmd, sizeof(cmd), "%sEXTINGUISH", prefix);
    return shdoAddCue(cues, count, clip.startMs, "LAMP", cmd, status);
  }
  ShowduinoLampFx lampFx;
  if (showduino_lamp_fx_from_token(fx, &lampFx) != 0) {
    *status = SHDO_UNSUPPORTED_ACTION;
    return false;
  }
  uint32_t bri = clip.params.brightness;
  if (bri > 100) bri = (bri * 100u + 127u) / 255u;
  bri = shdoClampU32(bri, 0, 100, 80);
  // AUD-M34: the node parses SPD=/INT=/RAND= but the compiler never
  // emitted them, so authored lamp speed/intensity/randomness were
  // dropped. Emit each one when it differs from the default (50/100/0).
  // All three at once do not fit the 63-char timeline cap for the
  // longest tokens — the command is refused, not truncated.
  const uint32_t speed = shdoClampU32(clip.params.speed, 1, 100, 50);
  const uint32_t intensity = shdoClampU32(clip.params.intensity, 0, 100, 100);
  const uint32_t randomness = shdoClampU32(clip.params.randomness, 0, 100, 0);
  if (!shdoFormatCommand(cmd, sizeof(cmd), "%sFX:%s:BRI=%lu", prefix, fx, (unsigned long)bri)) { *status = SHDO_COMMAND_TOO_LONG; return false; }
  auto appendParam = [&](const char *fmt, uint32_t value) -> bool {
    const size_t len = strlen(cmd);
    const int n = snprintf(cmd + len, sizeof(cmd) - len, fmt, (unsigned long)value);
    return n >= 0 && (size_t)n < sizeof(cmd) - len;
  };
  if (speed != 50 && !appendParam(":SPD=%lu", speed)) { *status = SHDO_COMMAND_TOO_LONG; return false; }
  if (intensity != 100 && !appendParam(":INT=%lu", intensity)) { *status = SHDO_COMMAND_TOO_LONG; return false; }
  if (randomness != 0 && !appendParam(":RAND=%lu", randomness)) { *status = SHDO_COMMAND_TOO_LONG; return false; }
  if (!shdoAddCue(cues, count, clip.startMs, "LAMP", cmd, status)) return false;
  if (clip.durationMs > 0) {
    shdoFormatCommand(cmd, sizeof(cmd), "%sEXTINGUISH", prefix);
    if (!shdoAddCue(cues, count, clip.startMs + clip.durationMs, "LAMP",
                    cmd, status)) {
      return false;
    }
  }
  return true;
}

static int shdoClipOrder(const void *a, const void *b) {
  const ShdoClip *left = (const ShdoClip *)a;
  const ShdoClip *right = (const ShdoClip *)b;
  if (left->startMs < right->startMs) return -1;
  if (left->startMs > right->startMs) return 1;
  return 0;
}

static void shdoJsonEscape(const char *in, char *out, size_t outLen) {
  size_t used = 0;
  if (!out || outLen == 0) return;
  if (!in) in = "";
  // AUD-L06: control characters are escaped, not dropped, so a name that
  // round-trips through manifest/timeline JSON comes back identical.
  for (const unsigned char *p = (const unsigned char *)in; *p && used + 1 < outLen; ++p) {
    const unsigned char c = *p;
    const char *esc = nullptr;
    char uesc[8];
    if (c == '"') esc = "\\\"";
    else if (c == '\\') esc = "\\\\";
    else if (c == '\n') esc = "\\n";
    else if (c == '\r') esc = "\\r";
    else if (c == '\t') esc = "\\t";
    else if (c == '\b') esc = "\\b";
    else if (c == '\f') esc = "\\f";
    else if (c < 0x20) {
      snprintf(uesc, sizeof(uesc), "\\u%04x", c);
      esc = uesc;
    }
    if (esc) {
      const size_t n = strlen(esc);
      if (used + n >= outLen) break;
      memcpy(out + used, esc, n);
      used += n;
    } else {
      out[used++] = (char)c;
    }
  }
  out[used] = '\0';
}

}  // namespace

extern "C" {
#endif

static inline ShdoStatus shdoCompile(const char *json, size_t jsonLen,
                                     ShdoManifest *manifestOut,
                                     ShdoCue *cueBuf, uint16_t cueCap,
                                     uint16_t *cueCount,
                                     char *error, size_t errorLen) {
  auto fail = [&](ShdoStatus status, const char *message) -> ShdoStatus {
    if (error && errorLen) {
      strncpy(error, message ? message : shdoStatusName(status), errorLen - 1);
      error[errorLen - 1] = '\0';
    }
    if (cueCount) *cueCount = 0;
    return status;
  };
  if (!json || jsonLen == 0 || !manifestOut || !cueBuf || !cueCap) {
    return fail(SHDO_INVALID_JSON, "missing SHDO document");
  }

  ShdoJson r(json, jsonLen);
  if (!r.take('{')) return fail(SHDO_INVALID_JSON, "SHDO is not a JSON object");

  char schema[40] = {};
  uint32_t packageVersion = 0;
  bool seenPackageVersion = false;
  char runtimeAuthority[40] = {};
  char nodeAddressing[40] = {};
  char transport[40] = {};
  bool seenSafety = false;
  bool seenProductionCannotDisable = false;
  bool autoResume = true;
  bool requiresManualClear = false;
  bool productionCannotDisable = true;
  bool stopTimeline = false;
  char pixelOverride[24] = {};
  char policy[40] = {};
  ShdoManifest manifest{};
  ShdoDevice devices[SHOWDUINO_SHDO_MAX_DEVICES]{};
  uint8_t deviceCount = 0;
  ShdoClip clips[SHOWDUINO_SHDO_MAX_CUES]{};
  uint16_t clipCount = 0;

  bool done = false;
  if (r.take('}')) return fail(SHDO_MISSING_FIELD, "empty SHDO document");
  while (!done) {
    char key[32];
    if (!r.string(key, sizeof(key)) || !r.take(':')) {
      return fail(SHDO_INVALID_JSON, "malformed SHDO object");
    }
    if (strcmp(key, "schema") == 0) {
      if (!r.string(schema, sizeof(schema))) {
        return fail(SHDO_INVALID_JSON, "invalid schema field");
      }
    } else if (strcmp(key, "package") == 0) {
      if (!r.take('{')) return fail(SHDO_INVALID_JSON, "invalid package object");
      bool pkgDone = false;
      if (!r.take('}')) {
        while (!pkgDone) {
          char pkey[24];
          if (!r.string(pkey, sizeof(pkey)) || !r.take(':')) {
            return fail(SHDO_INVALID_JSON, "invalid package field");
          }
          if (strcmp(pkey, "version") == 0) {
            if (!r.u32(&packageVersion)) {
              return fail(SHDO_INVALID_JSON, "invalid package.version");
            }
            seenPackageVersion = true;
          } else if (!r.skipValue()) {
            return fail(SHDO_INVALID_JSON, "invalid package field");
          }
          if (!r.finishMember(&pkgDone)) {
            return fail(SHDO_INVALID_JSON, "invalid package object");
          }
        }
      }
    } else if (strcmp(key, "project") == 0) {
      if (!r.take('{')) return fail(SHDO_MISSING_FIELD, "invalid project object");
      bool projDone = false;
      if (!r.take('}')) {
        while (!projDone) {
          char pkey[24];
          if (!r.string(pkey, sizeof(pkey)) || !r.take(':')) {
            return fail(SHDO_INVALID_JSON, "invalid project field");
          }
          if (strcmp(pkey, "id") == 0) {
            char rawId[SHOWDUINO_SHDO_ID_MAX];
            if (!r.string(rawId, sizeof(rawId))) {
              return fail(SHDO_INVALID_PRODUCTION_ID, "invalid project.id");
            }
            shdoLowerCopy(manifest.productionId, sizeof(manifest.productionId), rawId);
          } else if (strcmp(pkey, "name") == 0) {
            if (!r.string(manifest.name, sizeof(manifest.name))) {
              return fail(SHDO_MISSING_FIELD, "invalid project.name");
            }
          } else if (strcmp(pkey, "description") == 0) {
            if (!r.string(manifest.description, sizeof(manifest.description))) {
              return fail(SHDO_INVALID_JSON, "invalid project.description");
            }
          } else if (strcmp(pkey, "author") == 0) {
            if (!r.string(manifest.author, sizeof(manifest.author))) {
              return fail(SHDO_INVALID_JSON, "invalid project.author");
            }
          } else if (strcmp(pkey, "revision") == 0) {
            // AUD-M16: manifest.revision comes only from the integer
            // project.revision — the per-production edit counter
            // (hand-authored productions carry e.g. revision 4). The
            // project.version string ("1.0.3", "2.0.0") is a display
            // version, not a revision: strtoul("2.0.0") used to make it
            // revision 2, and a future "10.0.0" would have become 10.
            // Files without a revision keep the default (1, applied when
            // the manifest is written).
            uint32_t revision = 0;
            if (!r.u32(&revision)) {
              return fail(SHDO_INVALID_JSON, "invalid project.revision");
            }
            if (revision) manifest.revision = revision;
          } else if (strcmp(pkey, "version") == 0) {
            // Display version only ("1.0.3", "2.0.0") — never a revision.
            if (!r.skipValue()) {
              return fail(SHDO_INVALID_JSON, "invalid project.version");
            }
          } else if (!r.skipValue()) {
            return fail(SHDO_INVALID_JSON, "invalid project field");
          }
          if (!r.finishMember(&projDone)) {
            return fail(SHDO_INVALID_JSON, "invalid project object");
          }
        }
      }
    } else if (strcmp(key, "architecture") == 0) {
      if (!r.take('{')) return fail(SHDO_UNSUPPORTED_ARCHITECTURE, "invalid architecture");
      bool archDone = false;
      if (!r.take('}')) {
        while (!archDone) {
          char akey[32];
          if (!r.string(akey, sizeof(akey)) || !r.take(':')) {
            return fail(SHDO_INVALID_JSON, "invalid architecture field");
          }
          if (strcmp(akey, "runtimeAuthority") == 0) {
            if (!r.string(runtimeAuthority, sizeof(runtimeAuthority))) {
              return fail(SHDO_UNSUPPORTED_ARCHITECTURE, "invalid runtimeAuthority");
            }
          } else if (strcmp(akey, "nodeAddressing") == 0) {
            // AUD-M10: Studio requires logical-device-id addressing; the
            // firmware used to skip this field entirely, so a file
            // addressed any other way compiled here and failed nowhere.
            if (!r.string(nodeAddressing, sizeof(nodeAddressing))) {
              return fail(SHDO_UNSUPPORTED_ARCHITECTURE, "invalid nodeAddressing");
            }
          } else if (strcmp(akey, "transport") == 0) {
            if (!r.string(transport, sizeof(transport))) {
              return fail(SHDO_UNSUPPORTED_ARCHITECTURE, "invalid transport");
            }
          } else if (!r.skipValue()) {
            return fail(SHDO_INVALID_JSON, "invalid architecture field");
          }
          if (!r.finishMember(&archDone)) {
            return fail(SHDO_INVALID_JSON, "invalid architecture object");
          }
        }
      }
    } else if (strcmp(key, "safety") == 0) {
      if (seenSafety) return fail(SHDO_SAFETY_WEAKENED, "duplicate safety object");
      seenSafety = true;
      if (!r.take('{')) return fail(SHDO_SAFETY_WEAKENED, "invalid safety object");
      bool safetyDone = false;
      if (!r.take('}')) {
        while (!safetyDone) {
          char skey[32];
          if (!r.string(skey, sizeof(skey)) || !r.take(':')) {
            return fail(SHDO_INVALID_JSON, "invalid safety field");
          }
          if (strcmp(skey, "policy") == 0) {
            if (!r.string(policy, sizeof(policy))) {
              return fail(SHDO_SAFETY_WEAKENED, "invalid safety.policy");
            }
          } else if (strcmp(skey, "productionCannotDisable") == 0) {
            bool declared = true;
            if (!r.boolean(&declared)) {
              return fail(SHDO_SAFETY_WEAKENED, "invalid productionCannotDisable");
            }
            seenProductionCannotDisable = true;
            if (!declared) productionCannotDisable = false;
          } else if (strcmp(skey, "emergency") == 0) {
            if (!r.take('{')) return fail(SHDO_SAFETY_WEAKENED, "invalid emergency object");
            bool emDone = false;
            if (!r.take('}')) {
              while (!emDone) {
                char ekey[32];
                if (!r.string(ekey, sizeof(ekey)) || !r.take(':')) {
                  return fail(SHDO_INVALID_JSON, "invalid emergency field");
                }
                if (strcmp(ekey, "autoResume") == 0) {
                  if (!r.boolean(&autoResume)) {
                    return fail(SHDO_SAFETY_WEAKENED, "invalid autoResume");
                  }
                } else if (strcmp(ekey, "requiresManualClear") == 0) {
                  if (!r.boolean(&requiresManualClear)) {
                    return fail(SHDO_SAFETY_WEAKENED, "invalid requiresManualClear");
                  }
                } else if (strcmp(ekey, "stopTimeline") == 0) {
                  if (!r.boolean(&stopTimeline)) {
                    return fail(SHDO_SAFETY_WEAKENED, "invalid stopTimeline");
                  }
                } else if (strcmp(ekey, "pixelOverride") == 0) {
                  if (!r.string(pixelOverride, sizeof(pixelOverride))) {
                    return fail(SHDO_SAFETY_WEAKENED, "invalid pixelOverride");
                  }
                } else if (strcmp(ekey, "productionCannotDisable") == 0) {
                  // Studio writes this flag inside safety.emergency. It was only read at
                  // the top of safety, so a false value here was accepted. False in
                  // either place refuses the production; a later true cannot undo it.
                  bool declared = true;
                  if (!r.boolean(&declared)) {
                    return fail(SHDO_SAFETY_WEAKENED, "invalid productionCannotDisable");
                  }
                  seenProductionCannotDisable = true;
            if (!declared) productionCannotDisable = false;
                } else if (!r.skipValue()) {
                  return fail(SHDO_INVALID_JSON, "invalid emergency field");
                }
                if (!r.finishMember(&emDone)) {
                  return fail(SHDO_INVALID_JSON, "invalid emergency object");
                }
              }
            }
          } else if (!r.skipValue()) {
            return fail(SHDO_INVALID_JSON, "invalid safety field");
          }
          if (!r.finishMember(&safetyDone)) {
            return fail(SHDO_INVALID_JSON, "invalid safety object");
          }
        }
      }
    } else if (strcmp(key, "devices") == 0) {
      if (!r.take('[')) return fail(SHDO_INVALID_JSON, "invalid devices array");
      if (!r.take(']')) {
        while (true) {
          if (deviceCount >= SHOWDUINO_SHDO_MAX_DEVICES) {
            return fail(SHDO_TOO_MANY_DEVICES, "too many devices");
          }
          if (!shdoParseDevice(r, &devices[deviceCount])) {
            return fail(SHDO_INVALID_JSON, "invalid device object");
          }
          ++deviceCount;
          if (r.take(']')) break;
          if (!r.take(',')) return fail(SHDO_INVALID_JSON, "invalid devices array");
        }
      }
    } else if (strcmp(key, "clips") == 0) {
      if (!r.take('[')) return fail(SHDO_INVALID_JSON, "invalid clips array");
      if (!r.take(']')) {
        while (true) {
          if (clipCount >= SHOWDUINO_SHDO_MAX_CUES) {
            return fail(SHDO_TOO_MANY_CUES, "too many clips");
          }
          if (!shdoParseClip(r, &clips[clipCount])) {
            return fail(SHDO_INVALID_JSON, "invalid clip object");
          }
          ++clipCount;
          if (r.take(']')) break;
          if (!r.take(',')) return fail(SHDO_INVALID_JSON, "invalid clips array");
        }
      }
    } else if (!r.skipValue()) {
      return fail(SHDO_INVALID_JSON, "invalid SHDO field");
    }
    if (!r.finishMember(&done)) return fail(SHDO_INVALID_JSON, "malformed SHDO object");
  }
  if (!r.finished()) return fail(SHDO_INVALID_JSON, "trailing SHDO data");

  if (strcmp(schema, SHOWDUINO_SHDO_SCHEMA_NAME) != 0) {
    return fail(SHDO_UNSUPPORTED_SCHEMA, "deployment requires canonical SHDO v2");
  }
  // AUD-M10: package.version is required, not optional. A file with no
  // package object used to compile here while Studio refused it, and a
  // file whose architecture addressed nodes any other way compiled too.
  if (!seenPackageVersion) {
    return fail(SHDO_UNSUPPORTED_PACKAGE, "SHDO package.version is required");
  }
  if (!showduino_shdo_package_supported((int)packageVersion)) {
    return fail(SHDO_UNSUPPORTED_PACKAGE, "unsupported SHDO package version");
  }
  if (nodeAddressing[0] &&
      strcmp(nodeAddressing, "logical-device-id") != 0) {
    return fail(SHDO_UNSUPPORTED_ARCHITECTURE,
                "nodeAddressing must be logical-device-id");
  }
  if (!manifest.productionId[0] || !manifest.name[0]) {
    return fail(SHDO_MISSING_FIELD, "project.id and project.name are required");
  }
  if (!shdoIdOk(manifest.productionId)) {
    return fail(SHDO_INVALID_PRODUCTION_ID, "project.id is not a valid production id");
  }
  if (runtimeAuthority[0] &&
      strcmp(runtimeAuthority, "esp32-p4-show-engine") != 0) {
    return fail(SHDO_UNSUPPORTED_ARCHITECTURE, "runtimeAuthority must be the P4 Show Engine");
  }
  if (transport[0]) {
    if (strstr(transport, "sue") || strstr(transport, "c3-comms") ||
        strstr(transport, "onboard-c6") || strstr(transport, "esp32-c3")) {
      return fail(SHDO_UNSUPPORTED_ARCHITECTURE,
                  "obsolete C3/SUE/C6 communications architecture");
    }
    if (strcmp(transport, "esp32-s3-comms-controller") != 0) {
      return fail(SHDO_UNSUPPORTED_ARCHITECTURE,
                  "transport must be the dedicated Communications S3");
    }
  }
  if (!seenSafety || !seenProductionCannotDisable)
    return fail(SHDO_SAFETY_WEAKENED, "explicit safety policy is required");
  {
    if (autoResume || !requiresManualClear || !productionCannotDisable ||
        !stopTimeline || strcmp(pixelOverride, "all-white") != 0 ||
        strcmp(policy, "firmware-authoritative") != 0) {
      return fail(SHDO_SAFETY_WEAKENED,
                  "production attempted to weaken firmware safety policy");
    }
  }

  // Stable insertion sort: qsort() does not promise to keep clips with the same start
  // time in authored order, and authored order decides setup-before-effect at one time.
  for (uint16_t i = 1; i < clipCount; ++i) {
    ShdoClip clip = clips[i];
    uint16_t j = i;
    while (j > 0 && shdoClipOrder(&clips[j - 1], &clip) > 0) {
      clips[j] = clips[j - 1];
      --j;
    }
    clips[j] = clip;
  }
  uint16_t compiled = 0;
  ShdoPixelOutputState pixelOutputs[SHOWDUINO_SHDO_MAX_DEVICES];
  memset(pixelOutputs, 0, sizeof(pixelOutputs));
  ShdoStatus status = SHDO_OK;
  for (uint16_t i = 0; i < clipCount; ++i) {
    const ShdoClip &clip = clips[i];
    if (!clip.enabled) continue;
    // Round-2 cue failure policy: validate a declared cueClass against
    // the default for this clip. Unknown names are refused; a safety
    // default (MOSFET, ESTOP pixel) may never be downgraded — that
    // would dodge the fail-safe. Upgrades are allowed.
    if (clip.cueClass[0]) {
      ShowduinoCuePolicy::CueClass declared;
      if (!ShowduinoCuePolicy::parseClass(clip.cueClass, declared)) {
        return fail(SHDO_UNSUPPORTED_ACTION, "cueClass is not a known cue class");
      }
      ShowduinoCuePolicy::CueClass def;
      if (clip.command[0]) {
        def = ShowduinoCuePolicy::classifyCommand(clip.command);
      } else {
        const ShdoDevice *bound =
            shdoFindDevice(devices, deviceCount, clip.targetDeviceId);
        def = ShowduinoCuePolicy::classifyClipType(
            clip.type, bound ? bound->route : "");
      }
      if (!ShowduinoCuePolicy::declarationAllowed(declared, def)) {
        return fail(SHDO_SAFETY_WEAKENED,
                    "cueClass downgrades a safety-critical cue");
      }
    }
    if (clip.command[0]) {
      const char *type = "TEST";
      if (strncmp(clip.command, "PIXEL:", 6) == 0) type = "PIXEL";
      else if (strncmp(clip.command, "AUDIO:NODE:", 11) == 0) type = "AUDIO";
      else if (showduinoAmbienceTimelineCommandAllowed(clip.command)) type = "AMBIENCE";
      else if (strncmp(clip.command, "LAMP:", 5) == 0) type = "LAMP";
      else if (strncmp(clip.command, "MOSFET:NODE:", 12) == 0) type = "MOSFET";
      else if (strncmp(clip.command, "INTERNAL:", 9) == 0) type = "TEST";
      else {
        return fail(SHDO_UNSUPPORTED_ACTION, "unsupported raw clip command");
      }
      if (!shdoAddCue(cueBuf, &compiled, clip.startMs, type, clip.command, &status)) {
        return fail(status, shdoStatusName(status));
      }
      continue;
    }
    const char *type = clip.type;
    const ShdoDevice *device = shdoFindDevice(devices, deviceCount, clip.targetDeviceId);
    if (strcmp(type, "dmx") == 0) {
      return fail(SHDO_DMX_OUT_OF_SCOPE, "DMX remains outside Showduino V1 scope");
    }
    if (strcmp(type, "relay") == 0 || strcmp(type, "trigger") == 0) {
      return fail(SHDO_UNSUPPORTED_ACTION, "action is not implemented in Showduino V1");
    }
    if (strcmp(type, "mosfet") == 0) {
      if (!shdoCompileMosfet(clip, device, cueBuf, &compiled, &status)) {
        return fail(status, status == SHDO_MISSING_DEVICE
                                ? "mosfet clip is missing a bound MOSFET Node"
                                : (status == SHDO_SAFETY_WEAKENED
                                       ? "MOSFET safeOff=false is not permitted"
                                       : shdoStatusName(status)));
      }
    } else if (strcmp(type, "pixel") == 0) {
      uint8_t di = 0;
      for (; di < deviceCount; ++di) {
        if (strcmp(devices[di].id, clip.targetDeviceId) == 0) break;
      }
      bool resetDuration = false;
      // AUD-L03: a missing device must fail with MISSING_DEVICE. Do not
      // allocate the clip against device index 0 first — the slot state
      // of the wrong output is not this clip's to consume.
      const uint8_t slot = di < deviceCount
          ? shdoAllocatePixelSlot(&pixelOutputs[di], clip, &resetDuration)
          : SHOWDUINO_SHDO_PIXEL_SLOTS;
      if (!shdoCompilePixel(clip, device, slot, resetDuration, cueBuf, &compiled, &status)) {
        return fail(status, status == SHDO_MISSING_DEVICE
                                ? "pixel clip is missing a bound show-pixel device"
                                : shdoStatusName(status));
      }
    } else if (strcmp(type, "audio") == 0) {
      // Each audio route is a single physical playback voice. Once a later
      // authored clip starts, the earlier clip no longer owns the global STOP.
      // Separate P4 ambience and foreground Audio Node remain independent.
      bool emitEndStop = true;
      if (device && clip.durationMs) {
        const uint64_t end = (uint64_t)clip.startMs + clip.durationMs;
        for (uint16_t j = i + 1; j < clipCount && clips[j].startMs < end; ++j) {
          const ShdoClip &later = clips[j];
          if (!later.enabled || later.command[0] || strcmp(later.type, "audio")) continue;
          const ShdoDevice *other = shdoFindDevice(devices, deviceCount, later.targetDeviceId);
          if (other && !strcmp(device->route, other->route)) {
            emitEndStop = false;
            break;
          }
        }
      }
      if (!shdoCompileAudio(clip, device, emitEndStop, cueBuf, &compiled, &status)) {
        const bool fadePanRate = clip.params.fadeIn != 0 || clip.params.fadeOut != 0 ||
                                 clip.params.pan != 0 || clip.params.rate != 1;
        return fail(status, status == SHDO_MISSING_DEVICE
                                ? "audio clip is missing a bound Audio Node"
                                : (fadePanRate
                                       ? "audio fade/pan/rate are not supported by production playback; clear legacy audio settings"
                                       : shdoStatusName(status)));
      }
    } else if (strcmp(type, "lamp") == 0 || strcmp(type, "lighting") == 0 ||
               strcmp(type, "fx") == 0) {
      if (!shdoCompileLamp(clip, device, cueBuf, &compiled, &status)) {
        return fail(status, status == SHDO_MISSING_DEVICE
                                ? "lamp clip is missing a bound Lamp Node"
                                : shdoStatusName(status));
      }
    } else if (strcmp(type, "test") == 0 || strcmp(type, "log") == 0) {
      char cmd[SHOWDUINO_SHDO_CMD_MAX];
      const char *cueType = strcmp(type, "log") == 0 ? "LOG" : "TEST";
      // AUD-L06: names now keep their real control characters after parsing,
      // but a wire command is one line — flatten any control character in
      // the token to a space so a newline in a clip name cannot split the
      // command. The stored name itself is untouched (manifest escaping
      // preserves it).
      char token[SHOWDUINO_SHDO_NAME_MAX];
      const char *rawToken = clip.params.file[0] ? clip.params.file : clip.name;
      size_t ti = 0;
      for (const char *s = rawToken; *s && ti + 1 < sizeof(token); ++s) {
        const unsigned char ch = (unsigned char)*s;
        token[ti++] = ch < 0x20 ? ' ' : (char)ch;
      }
      token[ti] = '\0';
      int n = snprintf(cmd, sizeof(cmd), "INTERNAL:%s:%s:%s",
                       cueType, clip.id[0] ? clip.id : "clip", token);
      if (n <= 0 || (size_t)n >= sizeof(cmd)) {
        return fail(SHDO_COMMAND_TOO_LONG, "TEST/LOG command exceeds 63 characters");
      }
      if (!shdoAddCue(cueBuf, &compiled, clip.startMs, cueType, cmd, &status)) {
        return fail(status, shdoStatusName(status));
      }
    } else if (type[0]) {
      return fail(SHDO_UNSUPPORTED_ACTION, "clip type has no P4 compiler");
    }
  }
  if (compiled == 0) {
    return fail(SHDO_EMPTY_TIMELINE, "production has no deployable P4 timeline commands");
  }
  if (compiled > cueCap) {
    return fail(SHDO_TOO_MANY_CUES, "compiled timeline exceeds P4 cue capacity");
  }
  // A clip's end commands are emitted with the clip, so when clips overlap they sit
  // before another clip's earlier start. The P4 timeline loader refuses descending cue
  // times, so order by time here. Stable: commands at one time keep their emitted order
  // (volume before play, stop before the next play).
  for (uint16_t i = 1; i < compiled; ++i) {
    ShdoCue cue = cueBuf[i];
    uint16_t j = i;
    while (j > 0 && cueBuf[j - 1].timeMs > cue.timeMs) {
      cueBuf[j] = cueBuf[j - 1];
      --j;
    }
    cueBuf[j] = cue;
  }
  *manifestOut = manifest;
  if (cueCount) *cueCount = compiled;
  if (error && errorLen) {
    strncpy(error, "OK", errorLen - 1);
    error[errorLen - 1] = '\0';
  }
  return SHDO_OK;
}

static inline size_t shdoWriteManifestJson(char *out, size_t cap,
                                           const ShdoManifest *manifest) {
  if (!out || !cap || !manifest) return 0;
  char name[SHOWDUINO_SHDO_NAME_MAX * 2];
  char desc[SHOWDUINO_SHDO_TEXT_MAX * 2];
  char author[SHOWDUINO_SHDO_AUTHOR_MAX * 2];
#ifdef __cplusplus
  shdoJsonEscape(manifest->name, name, sizeof(name));
  shdoJsonEscape(manifest->description, desc, sizeof(desc));
  shdoJsonEscape(manifest->author, author, sizeof(author));
#else
  strncpy(name, manifest->name, sizeof(name) - 1);
  strncpy(desc, manifest->description, sizeof(desc) - 1);
  strncpy(author, manifest->author, sizeof(author) - 1);
#endif
  int n = snprintf(out, cap,
                   "{\n"
                   "  \"formatVersion\": 1,\n"
                   "  \"productionId\": \"%s\",\n"
                   "  \"name\": \"%s\",\n"
                   "  \"description\": \"%s\",\n"
                   "  \"author\": \"%s\",\n"
                   "  \"timeline\": \"timeline.json\",\n"
                   "  \"source\": \"shdo-v2\",\n"
                   "  \"revision\": %lu\n"
                   "}\n",
                   manifest->productionId, name, desc, author,
                   (unsigned long)(manifest->revision ? manifest->revision : 1u));
  if (n <= 0 || (size_t)n >= cap) return 0;
  return (size_t)n;
}

static inline size_t shdoWriteTimelineJson(char *out, size_t cap,
                                           const ShdoCue *cues, uint16_t count) {
  if (!out || !cap || !cues || !count) return 0;
  size_t used = 0;
  int n = snprintf(out, cap, "{\n  \"formatVersion\": 1,\n  \"source\": \"shdo-v2\",\n  \"cues\": [\n");
  if (n <= 0 || (size_t)n >= cap) return 0;
  used = (size_t)n;
  for (uint16_t i = 0; i < count; ++i) {
    char command[SHOWDUINO_SHDO_CMD_MAX * 2] = {};
    char value[SHOWDUINO_SHDO_CMD_MAX * 2] = {};
    shdoJsonEscape(cues[i].command, command, sizeof(command));
    if (!strcmp(cues[i].type,"LOG") || !strcmp(cues[i].type,"TEST")) {
      const char *p = strchr(cues[i].command + 9, ':');
      if (p) p = strchr(p + 1, ':');
      if (p) shdoJsonEscape(p + 1, value, sizeof(value));
    }
    n = snprintf(out + used, cap - used,
                 "    {\"id\":\"%s\",\"timeMs\":%lu,\"type\":\"%s\",\"command\":\"%s\",\"value\":\"%s\"}%s\n",
                 cues[i].id, (unsigned long)cues[i].timeMs, cues[i].type, command, value,
                 (i + 1 < count) ? "," : "");
    if (n <= 0 || used + (size_t)n >= cap) return 0;
    used += (size_t)n;
  }
  n = snprintf(out + used, cap - used, "  ]\n}\n");
  if (n <= 0 || used + (size_t)n >= cap) return 0;
  used += (size_t)n;
  return used;
}

#ifdef __cplusplus
}
#endif

#endif /* SHOWDUINO_SHDO_H */
