#include <cstdio>
#include <cstring>

#include "../../protocol/showduino_deploy.h"

static int failures = 0;

static void expect(bool condition, const char *name) {
  std::printf("%s  %s\n", condition ? "PASS" : "FAIL", name);
  if (!condition) ++failures;
}

int main() {
  ShowduinoWebBodyHeader hdr{};
  expect(showduino_web_body_parse_header("WEB/BODY:12:POST:/api/productions/deploy/begin", &hdr) == 1,
         "parses WEB/BODY header");
  expect(hdr.length == 12, "length");
  expect(std::strcmp(hdr.method, "POST") == 0, "method");
  expect(std::strcmp(hdr.path, "/api/productions/deploy/begin") == 0, "path");
  expect(showduino_web_body_parse_header("WEB/POST/api/studio-timeline", &hdr) == 0,
         "rejects WEB/POST as WEB/BODY");

  const char *json = "{\"bytes\":48,\"crc32\":123}";
  uint32_t bytes = 0, crc = 0;
  expect(showduino_json_u32_field(json, "bytes", &bytes) == 1 && bytes == 48, "json bytes");
  expect(showduino_json_u32_field(json, "crc32", &crc) == 1 && crc == 123, "json crc32");

  unsigned char out[4];
  size_t n = 0;
  expect(showduino_hex_decode("4869", out, sizeof(out), &n) == 1 && n == 2 && out[0] == 'H' && out[1] == 'i',
         "hex decode");
  const char sample[] = "Hi";
  expect(showduino_crc32_ieee(sample, 2) != 0, "crc32 non-zero");
  uint8_t staged[6] = {};
  const uint8_t first[] = {1,2,3}, second[] = {4,5,6}, changed[] = {1,9,3};
  size_t used=0;
  expect(showduino_deploy_append(staged,6,&used,0,first,3)==SHOWDUINO_DEPLOY_APPENDED && used==3,"append first chunk");
  expect(showduino_deploy_append(staged,6,&used,0,first,3)==SHOWDUINO_DEPLOY_DUPLICATE && used==3,"lost ACK retry does not duplicate bytes");
  expect(showduino_deploy_append(staged,6,&used,0,changed,3)==SHOWDUINO_DEPLOY_BAD_OFFSET && used==3,"conflicting retransmission refused");
  expect(showduino_deploy_append(staged,6,&used,4,second,2)==SHOWDUINO_DEPLOY_BAD_OFFSET && used==3,"gap refused");
  expect(showduino_deploy_append(staged,6,&used,2,second,3)==SHOWDUINO_DEPLOY_BAD_OFFSET && used==3,"overlapping extension refused");
  expect(showduino_deploy_append(staged,6,&used,3,second,3)==SHOWDUINO_DEPLOY_APPENDED && used==6,"complete exact document");
  expect(showduino_deploy_append(staged,6,&used,6,first,3)==SHOWDUINO_DEPLOY_BAD_OFFSET && used==6,"overflow refused");
  expect(!memcmp(staged,"\x01\x02\x03\x04\x05\x06",6),"correct final contents");
  return failures ? 1 : 0;
}
