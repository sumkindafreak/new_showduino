// shdo_compile_cli — host harness for the real P4 .shdo compiler.
//
// Reads one .shdo file, runs shdoCompile() with a 512-cue buffer, and prints
// one machine-readable line:
//
//   OK <cueCount> <fileBytes>
//   FAIL <STATUS> <cueCount> <fileBytes> <message>
//
// Exit code: 0 when the file compiles, 1 when the compiler refuses it,
// 2 for usage / I/O errors.
//
// This is the firmware side of the validator differential test
// (shdo_validator_diff.cjs): the validator must never disagree with this
// program on the error/no-error verdict for the same file. The deploy
// session's 48 KiB file-size gate is NOT applied here — the diff script
// applies it from <fileBytes>, because shdoCompile() itself has no size
// limit and the validator's V01 size error is a persist-path refusal.
//
// Build (from the repo root, as run_tests.sh does):
//   g++ -std=c++17 -Wall -Wextra -I protocol -o tools/production-tests/shdo_compile_cli tools/production-tests/shdo_compile_cli.cpp
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#include "showduino_shdo.h"
#include "showduino_deploy.h"

int main(int argc, char **argv) {
  if (argc != 2) {
    std::fprintf(stderr, "usage: shdo_compile_cli <file.shdo>\n");
    return 2;
  }
  std::ifstream in(argv[1], std::ios::binary);
  if (!in) {
    std::fprintf(stderr, "cannot read %s\n", argv[1]);
    return 2;
  }
  std::string json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  if (json.empty()) {
    std::printf("FAIL INVALID_JSON 0 0 %s is empty\n", argv[1]);
    return 1;
  }
  ShdoManifest manifest{};
  static ShdoCue cues[SHOWDUINO_SHDO_MAX_CUES];
  uint16_t cueCount = 0;
  char error[256] = {};
  ShdoStatus status = shdoCompile(json.c_str(), json.size(), &manifest, cues,
                                  SHOWDUINO_SHDO_MAX_CUES, &cueCount, error, sizeof(error));
  if (status == SHDO_OK) {
    std::printf("OK %u %zu\n", static_cast<unsigned>(cueCount), json.size());
    return 0;
  }
  // Escape newlines in the message so the output stays one line.
  for (char *p = error; *p; ++p) {
    if (*p == '\n' || *p == '\r') *p = ' ';
  }
  std::printf("FAIL %s %u %zu %s\n", shdoStatusName(status),
              static_cast<unsigned>(cueCount), json.size(), error);
  return 1;
}
