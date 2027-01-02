#include "HauntSyncClient.h"
#include "../../BoardConfig.h"
#include "CommsGateway.h"
#include "../ProtocolBridge.h"
#include "../update/CommsOta.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <esp_random.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <cstring>
#include <time.h>

// Pilot policy: no cloud network job during a running show, emergency or OTA.
// Only the main loop reads bridge state; the worker gets a value snapshot.
namespace {
constexpr uint32_t kMagic = 0x48533131;
constexpr uint32_t kHeartbeatMs = 15000;
constexpr uint32_t kRetryMs = 10000;
struct Record { uint32_t magic; char ticket[65]; char credential[65]; char system[37]; };
struct Snapshot { bool ready; bool p4; bool director; uint32_t sampled; };
enum ControlKind : uint8_t { Pair, Forget };
struct Control { ControlKind kind; char ticket[65]; };
enum Status : uint8_t { Disabled, Unpaired, Pending, Waiting, Connected, Rejected, Error };
QueueHandle_t snapshots = nullptr, controls = nullptr, statuses = nullptr;

bool hex64(const char *s) {
  if (!s || strlen(s)!=64) return false;
  for (size_t i=0;i<64;i++) if (!((s[i]>='0'&&s[i]<='9')||(s[i]>='a'&&s[i]<='f'))) return false;
  return true;
}
bool uuid(const char *s) {
  if (!s || strlen(s)!=36) return false;
  for (size_t i=0;i<36;i++) {
    if (i==8||i==13||i==18||i==23) { if(s[i]!='-')return false; }
    else if(!((s[i]>='0'&&s[i]<='9')||(s[i]>='a'&&s[i]<='f')))return false;
  }
  return true;
}
void setStatus(Status s) { if(statuses)xQueueOverwrite(statuses,&s); }
const char *word(Status s) {
  switch(s){case Disabled:return "DISABLED";case Unpaired:return "UNPAIRED";
  case Pending:return "PAIRING";case Waiting:return "WAITING_FOR_NETWORK_OR_SAFE_IDLE";
  case Connected:return "LAST_HEARTBEAT_ACCEPTED";case Rejected:return "CREDENTIAL_OR_INVITATION_REJECTED";
  default:return "ERROR";}
}
bool configured() {
  return SHOWDUINO_HAUNTSYNC_PILOT && !strncmp(SHOWDUINO_HAUNTSYNC_ENDPOINT,"https://",8)
    && strlen(SHOWDUINO_HAUNTSYNC_PUBLIC_KEY)>0 && strstr(SHOWDUINO_HAUNTSYNC_ROOT_CA,"BEGIN CERTIFICATE");
}
void generateCredential(char out[65]) {
  uint8_t bytes[32]; esp_fill_random(bytes,sizeof(bytes));
  const char digits[]="0123456789abcdef";
  for(size_t i=0;i<sizeof(bytes);i++){out[i*2]=digits[bytes[i]>>4];out[i*2+1]=digits[bytes[i]&15];}
  out[64]=0; memset(bytes,0,sizeof(bytes));
}
bool valid(const Record &r) {
  return r.magic==kMagic && !r.ticket[64] && !r.credential[64] && !r.system[36]
    && hex64(r.credential) && ((uuid(r.system)&&!r.ticket[0])||(!r.system[0]&&hex64(r.ticket)));
}
bool save(Preferences &p,const Record &r) { return p.putBytes("record",&r,sizeof(r))==sizeof(r); }
bool extractSystem(const String &body,char out[37]) {
  int at=body.indexOf("\"system_id\""); if(at<0)return false;
  at=body.indexOf(':',at+11); if(at<0)return false;
  at=body.indexOf('"',at+1); if(at<0)return false;
  int end=body.indexOf('"',at+1); if(end-at!=37)return false;
  String id=body.substring(at+1,end);if(!uuid(id.c_str()))return false;
  memcpy(out,id.c_str(),37);return true;
}
// This endpoint is fixed at build time, redirects are disabled and TLS trust is mandatory.
int post(const String &body,String &reply) {
  if(WiFi.status()!=WL_CONNECTED||time(nullptr)<1704067200)return -1;
  WiFiClientSecure client;
  client.setCACert(SHOWDUINO_HAUNTSYNC_ROOT_CA);
  HTTPClient http;
  http.setConnectTimeout(3000);
  http.setTimeout(4000);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if(!http.begin(client,SHOWDUINO_HAUNTSYNC_ENDPOINT))return -1;
  http.addHeader("Content-Type","application/json");
  http.addHeader("apikey",SHOWDUINO_HAUNTSYNC_PUBLIC_KEY);
  const int status=http.POST(body);
  if(status==200 && http.getSize()<=1024) reply=http.getString();
  http.end();
  if(reply.length()>1024) {reply="";return -1;}
  return status;
}
void worker(void *) {
  Preferences prefs;
  if(!prefs.begin("hauntsync",false)){setStatus(Error);vTaskDelete(nullptr);return;}
  Record record{}; bool blocked=false;
  if(prefs.getBytesLength("record")==sizeof(record)) prefs.getBytes("record",&record,sizeof(record));
  if(!valid(record))memset(&record,0,sizeof(record));
  setStatus(record.magic==kMagic?Pending:Unpaired);
  uint32_t last=0,interval=0;
  for(;;){
    Control ctl{};
    if(xQueueReceive(controls,&ctl,0)==pdTRUE){
      if(ctl.kind==Forget){
        if(prefs.isKey("record")&&!prefs.remove("record")){setStatus(Error);}
        else{memset(&record,0,sizeof(record));blocked=false;setStatus(Unpaired);Serial.println("[HAUNTSYNC] Local credentials forgotten; revoke the system in HauntSync as well.");}
      }else if(record.magic==kMagic){Serial.println("[HAUNTSYNC] Existing pairing/pending record: revoke and CLOUD:FORGET before replacing.");}
      else {
        Record pending{};pending.magic=kMagic;memcpy(pending.ticket,ctl.ticket,sizeof(pending.ticket));generateCredential(pending.credential);
        if(save(prefs,pending)){record=pending;blocked=false;interval=0;setStatus(Pending);Serial.println("[HAUNTSYNC] Pairing queued locally.");}
        else setStatus(Error);
        memset(&pending,0,sizeof(pending));
      }
      memset(&ctl,0,sizeof(ctl));
    }
    Snapshot snap{};
    const uint32_t now=millis();
    if(!valid(record)||blocked){vTaskDelay(pdMS_TO_TICKS(200));continue;}
    if(xQueuePeek(snapshots,&snap,0)!=pdTRUE||!snap.ready||now-snap.sampled>1500){
      setStatus(Waiting);vTaskDelay(pdMS_TO_TICKS(200));continue;
    }
    if(now-last<interval){vTaskDelay(pdMS_TO_TICKS(200));continue;}
    last=now; interval=kRetryMs;
    String body,reply; const bool pairing=!record.system[0];
    body.reserve(320);
    if(pairing){
      setStatus(Pending);
      body="{\"version\":1,\"action\":\"pair\",\"code\":\"";body+=record.ticket;
      body+="\",\"credential\":\"";body+=record.credential;body+="\"}";
    }else{
      body="{\"version\":1,\"action\":\"heartbeat\",\"system_id\":\"";body+=record.system;
      body+="\",\"credential\":\"";body+=record.credential;body+="\",\"firmware\":\"" SHOWDUINO_COMMS_FIRMWARE_VERSION "\",\"p4_link\":";
      body+=snap.p4?"true":"false";body+=",\"director_link\":";body+=snap.director?"true":"false";body+="}";
    }
    const int http=post(body,reply);
    if(http==200&&pairing){
      Record paired=record;
      if(extractSystem(reply,paired.system)){
        memset(paired.ticket,0,sizeof(paired.ticket));
        if(save(prefs,paired)){record=paired;interval=0;Serial.println("[HAUNTSYNC] Pairing accepted.");}
        else setStatus(Error);
      }else setStatus(Error);
      memset(&paired,0,sizeof(paired));
    }else if(http==200&&!pairing){
      // The server contract returns HTTP 200 only after authenticating the heartbeat.
      setStatus(Connected);interval=kHeartbeatMs;
    }else if(http==400||http==401||http==403){blocked=true;setStatus(Rejected);Serial.println("[HAUNTSYNC] Credential or invitation rejected; local operation unaffected.");}
    else{setStatus(Waiting);}
    body="";reply="";vTaskDelay(pdMS_TO_TICKS(200));
  }
}
}

void hauntSyncBegin(){
  if(!configured()){Serial.println("[HAUNTSYNC] Pilot disabled or TLS configuration missing.");return;}
  snapshots=xQueueCreate(1,sizeof(Snapshot));controls=xQueueCreate(2,sizeof(Control));statuses=xQueueCreate(1,sizeof(Status));
  if(!snapshots||!controls||!statuses||xTaskCreate(worker,"hauntsync",16384,nullptr,1,nullptr)!=pdPASS){
    if(snapshots)vQueueDelete(snapshots);if(controls)vQueueDelete(controls);if(statuses)vQueueDelete(statuses);
    snapshots=controls=statuses=nullptr;
    Serial.println("[HAUNTSYNC] Worker unavailable; local operation unaffected.");
  }
}
void hauntSyncLoop(){
  if(!snapshots)return;
  static uint32_t last=0;const uint32_t now=millis();if(now-last<500)return;last=now;
  Snapshot snap{commsGatewayStaHasIp() && commsGatewayRadioChannel()==SHOWDUINO_RADIO_HOME_CHANNEL
    && protocolBridgeP4Alive() && !protocolBridgeShowRunning() && !protocolBridgeEmergencyActive() && !commsOtaBusy(),
    protocolBridgeP4Alive(),protocolBridgeDirectorOnline(),now};
  xQueueOverwrite(snapshots,&snap);
}
bool hauntSyncUsbCommand(const String &line){
  if(!line.startsWith("CLOUD:"))return false;
  if(line=="CLOUD:STATUS"){Status s=Disabled;if(statuses)xQueuePeek(statuses,&s,0);Serial.printf("[HAUNTSYNC] %s\n",word(s));return true;}
  if(!controls){Serial.println("[HAUNTSYNC] Pilot disabled.");return true;}
  Control ctl{};
  if(line=="CLOUD:FORGET")ctl.kind=Forget;
  else if(line.startsWith("CLOUD:PAIR:")){
    const String token=line.substring(11);if(!hex64(token.c_str())){Serial.println("[HAUNTSYNC] Invalid invitation format.");return true;}
    ctl.kind=Pair;memcpy(ctl.ticket,token.c_str(),65);
  }else{Serial.println("[HAUNTSYNC] Use CLOUD:STATUS, CLOUD:PAIR:<invitation>, CLOUD:FORGET.");return true;}
  if(xQueueSend(controls,&ctl,0)!=pdTRUE)Serial.println("[HAUNTSYNC] Busy; try again.");
  memset(&ctl,0,sizeof(ctl));return true;
}
