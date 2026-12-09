#pragma once
#include <string.h>
#include <stddef.h>
#include "showduino_protocol_version.h"
// Operator playback stays within the dedicated SD ambience directory.
// AUD-M02: the filename after the base may contain subdirectories
// (e.g. machine/loop.wav). '/' is allowed as a segment separator;
// '//', a leading or trailing '/', and '..' are still refused, as is
// any character outside the allow-list.
inline bool showduinoAmbiencePathOk(const char *p) {
  size_t n = strlen(p);
  if (n < 5 || strcmp(p + n - 4, ".wav") || strstr(p, "..")) return false;
  if (p[0] == '/' || p[n - 1] == '/') return false;
  for (const char *q = p; *q; ++q) {
    const char c = *q;
    if (c == '/') {
      if (q[1] == '/') return false;
      continue;
    }
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' || c == ' ')) return false;
  }
  return true;
}

inline bool showduinoAmbienceCommandAllowed(const char *c) {
  if(!c||strlen(c)>=SHOWDUINO_DESK_COMMAND_MAX)return false;
  if(!strcmp(c,"AMBIENCE:STATUS")||!strcmp(c,"AMBIENCE:STOP"))return true;
  // AUD-H06: per-clip STOP carries the asset path ("AMBIENCE:STOP:<path>").
  // The path must satisfy the same rules as a PLAY path below.
  if(!strncmp(c,"AMBIENCE:STOP:",14)){
    const char *p=c+14;
    const char *base="/showduino/audio/ambience/";
    if(strncmp(p,base,strlen(base))||strlen(p)>=96)return false;
    p+=strlen(base);
    return showduinoAmbiencePathOk(p);
  }
  if(!strncmp(c,"AMBIENCE:FILE:",14)){
    const char *p=c+14;unsigned n=0;while(*p){if(*p<'0'||*p>'9'||++n>3)return false;++p;}return n>0;
  }
  if(!strncmp(c,"AMBIENCE:VOLUME:",16)){
    const char *p=c+16;unsigned v=0,n=0;
    while(*p){if(*p<'0'||*p>'9'||++n>3)return false;v=v*10+(*p++-'0');}
    return n&&v<=100;
  }
  if(strncmp(c,"AMBIENCE:PLAY:",14)&&strncmp(c,"AMBIENCE:LOOP:",14))return false;
  const char *p=c+14;
  const char *base="/showduino/audio/ambience/";
  if(strncmp(p,base,strlen(base))||strlen(p)>=96)return false;
  p+=strlen(base);
  return showduinoAmbiencePathOk(p);
}

// Persisted shows may control playback only; inventory/status are operator queries.
inline bool showduinoAmbienceTimelineCommandAllowed(const char *c) {
  return c && showduinoAmbienceCommandAllowed(c) &&
    (!strcmp(c,"AMBIENCE:STOP") || !strncmp(c,"AMBIENCE:STOP:",14) ||
     !strncmp(c,"AMBIENCE:VOLUME:",16) ||
     !strncmp(c,"AMBIENCE:PLAY:",14) || !strncmp(c,"AMBIENCE:LOOP:",14));
}
