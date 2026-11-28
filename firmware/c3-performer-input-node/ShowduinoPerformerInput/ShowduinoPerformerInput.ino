#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_system.h>
#include <esp_mac.h>
#include <Preferences.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_NeoPixel.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <ctype.h>
#include "BoardConfig.h"

// Experimental BENCH ONLY protocol. Intentionally not a production Showduino
// desk/node packet: the existing Comms and P4 must not act on these frames.
constexpr uint32_t MAGIC = 0x31495053; // SPI1
enum Kind : uint8_t { HELLO=1, STATE=2, PRESS=3, ACK=4 };
enum Gate : uint8_t { LOCKED=0, ARMED=1, EMERGENCY=2 };
struct Packet {
  uint32_t magic, session, receiver, epoch, seq;
  uint8_t kind, value, count, reserved;
};
static_assert(sizeof(Packet)==24, "Bench packet size changed");
// Explicit declarations keep Arduino's sketch preprocessor from moving a
// prototype that references Packet ahead of the type definition.
void handleReceiver(const Packet &p, uint32_t now);
void handleController(const Packet &p, uint32_t now);
struct Button {
  bool raw, stable, released;
  uint32_t changed;
};
Preferences prefs;
Button buttons[MAX_BUTTONS] = {};
Adafruit_SSD1306 *oled = nullptr;
Adafruit_NeoPixel pixels(MAX_BUTTONS, RGB_PIN, NEO_GRB + NEO_KHZ800);
QueueHandle_t inbox = nullptr;
uint8_t peer[6] = {}, ownMac[6] = {};
uint8_t count=1, profile=WIDE32, gate=LOCKED;
bool rxMode=false, rgb=false, radio=false, paired=false, displayOK=false;
bool haveState=false, haveHello=false, ackOK=false;
uint32_t session=0, receiver=0, epoch=1, seq=0, helloSeq=0;
uint32_t lastHello=0, lastState=0, lastEvent=0, remoteSession=0;
uint32_t pending=0, pendingAt=0, lastPaint=0, ackAt=0;
uint8_t pendingButton=0, ackButton=0;
char labels[3][7]={"GO","CUE B","CUE C"};
String serialLine;
bool discardLine=false;

bool elapsed(uint32_t now,uint32_t then,uint32_t interval) {
  return uint32_t(now-then)>=interval;
}
uint32_t nonce() {
  uint32_t n=esp_random();
  return n ? n : 1;
}
bool macValid(const uint8_t *m) {
  bool nonzero=false;
  for(int i=0;i<6;i++) nonzero |= m[i]!=0;
  return nonzero && !(m[0]&1);
}
void printMac(const uint8_t *m) {
  Serial.printf("%02X:%02X:%02X:%02X:%02X:%02X",m[0],m[1],m[2],m[3],m[4],m[5]);
}
bool parseMac(const String &s,uint8_t *m) {
  if(s.length()!=17) return false;
  for(int i=0;i<6;i++) {
    if(!isxdigit((unsigned char)s[i*3]) || !isxdigit((unsigned char)s[i*3+1]) ||
       (i<5 && s[i*3+2]!=':')) return false;
    char b[3]={s[i*3],s[i*3+1],0};
    m[i]=uint8_t(strtoul(b,nullptr,16));
  }
  return macValid(m);
}
void disarmButtons() {
  for(uint8_t i=0;i<count;i++) {
    buttons[i].released=false;
    buttons[i].changed=millis();
  }
}
bool fresh(uint32_t now) {
  return haveState && !elapsed(now,lastState,LINK_MS);
}
bool sendPacket(uint8_t kind,uint8_t value,uint32_t number,uint32_t senderSession,
                uint32_t targetReceiver,uint32_t targetEpoch) {
  if(!radio || !paired) return false;
  Packet p={MAGIC,senderSession,targetReceiver,targetEpoch,number,kind,value,count,0};
  return esp_now_send(peer,reinterpret_cast<const uint8_t*>(&p),sizeof(p))==ESP_OK;
}

// Wi-Fi task only checks the sender and queues a copy. No UI, logging or
// state-machine mutations in the callback. Arduino-ESP32 3.x / IDF 5.x.
void onReceive(const esp_now_recv_info_t *info,const uint8_t *data,int len) {
  if(!info || !data || !paired || !inbox || len!=sizeof(Packet) ||
      memcmp(info->src_addr,peer,6)!=0) return;
  Packet p;
  memcpy(&p,data,sizeof(p));
  if(p.magic!=MAGIC || p.reserved!=0 || !p.session || !p.seq ||
      p.count<1 || p.count>3) return;
  xQueueSend(inbox,&p,0);
}
bool beginRadio() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.disconnect(false,false);
  if(esp_wifi_set_channel(RADIO_CHANNEL,WIFI_SECOND_CHAN_NONE)!=ESP_OK) return false;
  if(esp_now_init()!=ESP_OK) return false;
  if(!inbox || esp_now_register_recv_cb(onReceive)!=ESP_OK) return false;
  if(paired) {
    esp_now_peer_info_t p={};
    memcpy(p.peer_addr,peer,6);
    p.channel=RADIO_CHANNEL;
    p.ifidx=WIFI_IF_STA;
    p.encrypt=false; // bench isolation only, NOT production authentication
    if(esp_now_add_peer(&p)!=ESP_OK) return false;
  }
  return true;
}
void loadConfig() {
  prefs.begin("performer",false);
  count=prefs.getUChar("count",1);
  if(count<1 || count>3) count=1;
  profile=prefs.getUChar("oled",WIDE32);
  if(profile>FULL64) profile=WIDE32;
  rxMode=prefs.getBool("rx",false);
  rgb=prefs.getBool("rgb",false);
  if(prefs.getBytesLength("peer")==6) prefs.getBytes("peer",peer,6);
  paired=macValid(peer);
  for(uint8_t i=0;i<3;i++) {
    char key[4]={'n',char('A'+i),0,0};
    String v=prefs.getString(key,labels[i]);
    if(v.length()>0 && v.length()<=6) v.toCharArray(labels[i],7);
  }
}
void setGate(uint8_t next) {
  if(!rxMode) return;
  if(gate!=next) { gate=next; epoch++; if(!epoch) epoch=1; }
  Serial.printf("[BENCH RX] gate=%u epoch=%lu\n",gate,(unsigned long)epoch);
}
void help() {
  Serial.println("BENCH ONLY. HELP | STATUS | PEER xx:xx:xx:xx:xx:xx | UNPAIR");
  Serial.println("COUNT 1/2/3 | OLED NONE/MINI/32/64 | RGB ON/OFF");
  Serial.println("NAME A/B/C text (1-6 ASCII chars) | MODE TX/RX | REBOOT");
  Serial.println("Receiver only: ARM | LOCK | EMERGENCY (simulated, no real outputs)");
  Serial.println("Configuration saved; REBOOT to apply. Pair using both station MACs.");
}
void status() {
  Serial.print("MAC "); printMac(ownMac);
  Serial.print(" peer "); printMac(peer);
  Serial.printf(" mode=%s buttons=%u OLED=%u RGB=%u radio=%u gate=%u fresh=%u\n",
                rxMode?"RX":"TX",count,profile,rgb,radio,gate,fresh(millis()));
}
void command(String line) {
  line.trim();
  String upper=line; upper.toUpperCase();
  if(upper=="HELP") help();
  else if(upper=="STATUS") status();
  else if(upper=="REBOOT") { Serial.println("Rebooting"); Serial.flush(); ESP.restart(); }
  else if(upper=="ARM" && rxMode) setGate(ARMED);
  else if(upper=="LOCK" && rxMode) setGate(LOCKED);
  else if(upper=="EMERGENCY" && rxMode) setGate(EMERGENCY);
  else if(upper=="UNPAIR") { prefs.remove("peer"); Serial.println("Saved; REBOOT"); }
  else if(upper.startsWith("PEER ")) {
    uint8_t m[6];
    if(!parseMac(line.substring(5),m) || memcmp(m,ownMac,6)==0) {
      Serial.println("Invalid peer MAC"); return;
    }
    prefs.putBytes("peer",m,6); Serial.println("Saved; REBOOT");
  } else if(upper=="MODE TX" || upper=="MODE RX") {
    prefs.putBool("rx",upper=="MODE RX"); Serial.println("Saved; REBOOT");
  } else if(upper=="COUNT 1" || upper=="COUNT 2" || upper=="COUNT 3") {
    prefs.putUChar("count",upper[6]-'0'); Serial.println("Saved; REBOOT");
  } else if(upper=="RGB ON" || upper=="RGB OFF") {
    prefs.putBool("rgb",upper=="RGB ON"); Serial.println("Saved; REBOOT");
  } else if(upper=="OLED NONE" || upper=="OLED MINI" || upper=="OLED 32" || upper=="OLED 64") {
    uint8_t n=upper=="OLED NONE"?NONE:upper=="OLED MINI"?MINI:upper=="OLED 32"?WIDE32:FULL64;
    prefs.putUChar("oled",n); Serial.println("Saved; REBOOT");
  } else if(upper.startsWith("NAME ") && upper.length()>=8 && upper[6]==' ' &&
             upper[5]>='A' && upper[5]<='C') {
    String v=line.substring(7); v.trim();
    if(!v.length() || v.length()>6) { Serial.println("Name must be 1-6 ASCII characters"); return; }
    for(unsigned i=0;i<v.length();i++) if(v[i]<32 || v[i]>126) {
      Serial.println("ASCII only"); return;
    }
    char key[3]={'n',upper[5],0};
    prefs.putString(key,v); Serial.println("Saved; REBOOT");
  } else Serial.println("Unknown command. HELP");
}
void serviceSerial() {
  while(Serial.available()) {
    char c=char(Serial.read());
    if(c=='\r' || c=='\n') {
      if(!discardLine && serialLine.length()) command(serialLine);
      serialLine=""; discardLine=false;
    } else if(!discardLine) {
      if(serialLine.length()<80) serialLine+=c;
      else { discardLine=true; Serial.println("Command too long"); }
    }
  }
}

// Receiver emulates ONLY an acceptance gate and logs presses. It never
// dispatches a cue, never transmits production commands and boots locked.
void handleReceiver(const Packet &p,uint32_t now) {
  if(p.kind==HELLO && p.value==0) {
    if(remoteSession!=p.session) { remoteSession=p.session; lastEvent=0; }
    haveHello=true; lastHello=now;
    sendPacket(STATE,gate,p.seq,p.session,session,epoch);
  } else if(p.kind==PRESS && p.session==remoteSession && p.receiver==session) {
    bool accepted=haveHello && !elapsed(now,lastHello,LINK_MS) &&
      p.epoch==epoch && gate==ARMED && p.value<p.count && p.seq>lastEvent;
    // Never re-execute a duplicated packet, even after a negative result.
    if(p.seq>lastEvent) lastEvent=p.seq;
    if(accepted) Serial.printf("[BENCH RX] ACCEPT button %c seq=%lu (NO EFFECT)\n",
                                'A'+p.value,(unsigned long)p.seq);
    else Serial.printf("[BENCH RX] REJECT seq=%lu\n",(unsigned long)p.seq);
    sendPacket(ACK,accepted?1:0,p.seq,p.session,session,epoch);
  }
}
void handleController(const Packet &p,uint32_t now) {
  if(p.session!=session || !p.receiver) return;
  if(p.kind==STATE && p.seq==helloSeq && helloSeq && p.value<=EMERGENCY) {
    helloSeq=0;
    if(!fresh(now) || receiver!=p.receiver || epoch!=p.epoch || gate!=p.value) {
      pending=0; ackOK=false; disarmButtons();
      Serial.printf("[BENCH TX] gate=%u\n",p.value);
    }
    receiver=p.receiver; epoch=p.epoch; gate=p.value;
    haveState=true; lastState=now;
  } else if(p.kind==ACK && pending && p.seq==pending && p.receiver==receiver &&
            p.epoch==epoch && fresh(now) && gate==ARMED && p.value<=1 &&
            !elapsed(now,pendingAt,ACK_MS)) {
    ackOK=p.value==1; ackButton=pendingButton; ackAt=now; pending=0;
    Serial.printf("[BENCH TX] %s button %c (receiver only)\n",ackOK?"ACK":"REJECT",'A'+ackButton);
  }
}
void serviceRadio(uint32_t now) {
  if(!rxMode && haveState && !fresh(now)) {
    haveState=false; pending=0; ackOK=false; disarmButtons();
    Serial.println("[BENCH TX] link expired, events discarded");
  }
  Packet p;
  // Bound loop work so a noisy radio cannot indefinitely starve input.
  for(int i=0;inbox && i<8 && xQueueReceive(inbox,&p,0)==pdTRUE;i++) {
    if(rxMode) handleReceiver(p,now); else handleController(p,now);
  }
  if(rxMode) return;
  if(pending && elapsed(now,pendingAt,ACK_MS)) {
    pending=0; ackOK=false; Serial.println("[BENCH TX] ACK timeout; not retried");
  }
  if(radio && paired && elapsed(now,lastHello,HELLO_MS)) {
    lastHello=now;
    if(++seq==0) { ESP.restart(); return; }
    helloSeq=seq;
    if(!sendPacket(HELLO,0,helloSeq,session,0,0)) helloSeq=0;
  }
}
void trigger(uint8_t i,uint32_t now) {
  Serial.printf("[BUTTON] %c pressed\n",'A'+i);
  if(!fresh(now) || gate!=ARMED || pending) {
    Serial.println("[BENCH TX] blocked or busy; not queued"); return;
  }
  if(++seq==0) { ESP.restart(); return; }
  ackOK=false;
  if(sendPacket(PRESS,i,seq,session,receiver,epoch)) {
    pending=seq; pendingAt=now; pendingButton=i;
    Serial.printf("[BENCH TX] waiting ACK seq=%lu\n",(unsigned long)seq);
  } else Serial.println("[BENCH TX] send failed; not retried");
}
void serviceButtons(uint32_t now) {
  for(uint8_t i=0;i<count;i++) {
    Button &b=buttons[i];
    bool level=digitalRead(BUTTON_PINS[i])==LOW;
    if(level!=b.raw) { b.raw=level; b.changed=now; }
    if(!elapsed(now,b.changed,DEBOUNCE_MS)) continue;
    if(b.raw!=b.stable) {
      b.stable=b.raw;
      if(b.stable) {
        if(b.released) trigger(i,now);
        b.released=false;
      }
    }
    // Boot-held and gate-change-held inputs require a new stable release.
    if(!b.raw && !b.stable) b.released=true;
  }
}
const char *stateText(uint32_t now) {
  if(!radio) return "RADIO FAULT";
  if(!paired) return "UNPAIRED";
  if(!fresh(now)) return "LINK LOST";
  if(gate==EMERGENCY) return "EMERGENCY";
  if(gate!=ARMED) return "LOCKED";
  if(pending) return "WAIT ACK";
  if(ackOK && !elapsed(now,ackAt,700)) return "ACK (BENCH)";
  return "READY (BENCH)";
}
void beginDisplay() {
  if(profile==NONE) return;
  Wire.begin(OLED_SDA,OLED_SCL);
  Wire.setClock(400000);
  Wire.beginTransmission(OLED_ADDR);
  if(Wire.endTransmission()!=0) { Serial.println("[OLED] not detected"); return; }
  oled=new Adafruit_SSD1306(128,profile==WIDE32?32:64,&Wire,-1);
  displayOK=oled && oled->begin(SSD1306_SWITCHCAPVCC,OLED_ADDR,true,false);
  if(!displayOK) { Serial.println("[OLED] init failed"); return; }
  if(profile==MINI) {
    // Copy the actual Emergency board's controller remap and viewport.
    oled->ssd1306_command(SSD1306_SEGREMAP);
    oled->ssd1306_command(SSD1306_COMSCANINC);
  }
  oled->setTextSize(1); oled->setTextColor(SSD1306_WHITE); oled->setTextWrap(false);
}
void paint(uint32_t now) {
  if(!elapsed(now,lastPaint,100)) return;
  lastPaint=now;
  if(displayOK) {
    oled->clearDisplay();
    const int x=profile==MINI?28:0, y=profile==MINI?2:0;
    const int w=profile==MINI?96:128;
    oled->setCursor(x,y); oled->print(stateText(now));
    // Mini viewport gets one compact row per button; 128x32 uses columns.
    if(profile==MINI) {
      for(uint8_t i=0;i<count;i++) {
        oled->setCursor(x,y+9*(i+1)); oled->print(char('A'+i));
        oled->print(": "); oled->print(labels[i]);
      }
    } else {
      int col=w/count;
      for(uint8_t i=0;i<count;i++) {
        oled->setCursor(x+i*col,y+11); oled->print(char('A'+i));
        oled->setCursor(x+i*col,y+22); oled->print(labels[i]);
      }
    }
    oled->display();
  }
  if(rgb) {
    for(uint8_t i=0;i<count;i++) {
      uint32_t color=pixels.Color(12,0,16); // ready violet
      if(!fresh(now) || !paired) color=pixels.Color(24,10,0);
      if(!radio) color=(now/300)%2?pixels.Color(35,0,35):pixels.Color(35,15,0);
      else if(fresh(now) && gate==EMERGENCY) color=pixels.Color(255,255,255);
      else if(fresh(now) && gate==LOCKED) color=pixels.Color(24,10,0);
      else if(fresh(now) && gate==ARMED) {
        color=pixels.Color(0,12,12); // linked cyan; no false active-output green
        if(pending && pendingButton==i) color=pixels.Color(35,15,0);
        if(ackOK && ackButton==i && !elapsed(now,ackAt,700)) color=pixels.Color(0,35,35);
      }
      pixels.setPixelColor(i,color);
    }
    pixels.show();
  }
}
void setup() {
  Serial.begin(115200);
  loadConfig();
  esp_read_mac(ownMac,ESP_MAC_WIFI_STA);
  inbox=xQueueCreate(16,sizeof(Packet));
  radio=beginRadio();
  session=nonce();
  if(!rxMode) {
    for(uint8_t i=0;i<count;i++) {
      pinMode(BUTTON_PINS[i],INPUT_PULLUP);
      bool pressed=digitalRead(BUTTON_PINS[i])==LOW;
      buttons[i]={pressed,pressed,false,millis()};
    }
    beginDisplay();
    if(rgb) { pixels.begin(); pixels.clear(); pixels.show(); }
  }
  Serial.println("\nShowduino Performer Input v0.1 BENCH ONLY - no production effects");
  status(); help();
}
void loop() {
  serviceSerial();
  uint32_t now=millis();
  serviceRadio(now);
  if(!rxMode) { serviceButtons(now); paint(now); }
  delay(2);
}
