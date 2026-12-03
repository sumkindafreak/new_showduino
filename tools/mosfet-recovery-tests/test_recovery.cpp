#define SHOWDUINO_LOG_H
#include <cassert>
#include <Preferences.h>
#include <thread>
#include <atomic>
#include <chrono>
#ifndef MOSFET_OUTPUT_SOURCE
#define MOSFET_CANDIDATE 1
#define MOSFET_OUTPUT_SOURCE "../../firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetOutputEngine.cpp"
#endif
#ifndef MOSFET_STATE_SOURCE
#define MOSFET_STATE_SOURCE "../../firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetNodeState.cpp"
#endif
#include MOSFET_OUTPUT_SOURCE
#include MOSFET_STATE_SOURCE
void mosfetIdentifierPixelsAllOff(){}
#ifdef MOSFET_CANDIDATE
#include "../../firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetProtocol.cpp"
const char* mosfetIdentityId(){return "MOSFET-01";}
const char* mosfetIdentityName(){return "TEST";}
bool mosfetIdentitySetId(const char*){return true;}
bool mosfetIdentitySetName(const char*){return true;}
bool mosfetIdentitySetOutName(uint8_t,const char*){return true;}
bool mosfetEspNowSend(const char*,uint32_t){return true;}
void mosfetEspNowMacString(char* out,size_t n){std::snprintf(out,n,"00:11:22:33:44:55");}
void mosfetIdentifierPixelsIdentify(){}
#endif
static void boot(){mosfetOutputEngineBegin();mosfetNodeStateBegin();}
static uint8_t level(unsigned i){
 uint8_t out[4];mosfetOutputEngineLevels(out);
 const unsigned pins[4]={16,17,26,27};
 assert(duty[pins[i]]==(unsigned(out[i])*255U)/100U);
 return out[i];
}
static void tick(uint32_t delta){testNow+=delta;mosfetOutputEngineLoop();mosfetNodeStateLoop();}
static void grant(){mosfetNodeStateOnGrant(testNow);}
static void expectAllOff(){for(unsigned i=0;i<4;++i)assert(level(i)==0);}
int main(int argc,char**){
 flashRecords.clear();boot();grant();assert(mosfetOutputEngineSetLevel(1,37));
 tick(8001);assert(!mosfetNodeStateOwned());assert(level(0)==0);
 // The audited reference must fail the preceding assertion.
 if(argc>1)return 0;
 tick(10000);expectAllOff();grant();expectAllOff();
 // A fresh command is required after every authority-loss/regrant edge.
 assert(mosfetOutputEngineSetLevel(2,64));grant();assert(level(1)==64);
 boot();expectAllOff();grant();expectAllOff();
 // Pulses, fades and steady outputs are all cancelled, not paused.
 assert(mosfetOutputEngineSetLevel(1,44));
 assert(mosfetOutputEnginePulse(3,80,20000));
 assert(mosfetOutputEngineFade(4,100,20000));
 tick(8001);assert(!mosfetNodeStateOwned());expectAllOff();
 tick(30000);grant();expectAllOff();tick(1000);expectAllOff();
 // Completed fades must not survive a reboot.
 assert(mosfetOutputEngineFade(4,100,1000));tick(1001);assert(level(3)==100);
 boot();grant();expectAllOff();
 // No new command should write active output levels to flash.
 const auto writes=storeWrites;
 assert(mosfetOutputEngineSetLevel(1,55));assert(storeWrites==writes);
 // Legacy valid nonzero record must never be applied, even if clearing fails.
 flashRecords["sdmosresume:steady"]={1,29,64,0,0,uint8_t(0xa5^1^29^64)};
 failStoreWrite=true;boot();expectAllOff();grant();expectAllOff();
 failStoreWrite=false;boot();grant();expectAllOff();
 uint8_t saved[4]={};mosfetRecoveryLoad(saved);
 for(auto v:saved)assert(v==0);
 // Invalid record and unavailable storage must also remain safe.
 flashRecords["sdmosresume:steady"]={1,101,0,0,0,uint8_t(0xa5^1^101)};
 boot();grant();expectAllOff();
 failStoreBegin=true;boot();grant();expectAllOff();failStoreBegin=false;
 // Emergency, clear and fault do not restore state.
 assert(mosfetOutputEngineSetLevel(1,55));mosfetNodeStateOnEmergencyStop();
 grant();expectAllOff();mosfetNodeStateOnEmergencyClear();grant();expectAllOff();
 assert(mosfetOutputEngineSetLevel(1,55));mosfetNodeStateSetFault("TEST");expectAllOff();
 boot();grant();expectAllOff();
 // Rollover during an authority loss must not revive a pulse.
 testNow=UINT32_MAX-10000U;boot();grant();
 assert(mosfetOutputEnginePulse(1,70,20000));tick(8001);expectAllOff();
 tick(30000);grant();expectAllOff();
 #ifdef MOSFET_CANDIDATE
 // Simulate contention with an earlier command holding the shared lock.
 boot();grant();lockContention=0;
 std::atomic<bool> earlierLocked{false},releaseEarlier{false};
 std::thread earlier([&]{
  MosfetOutputStateLock lock;assert(lock);
  assert(mosfetProtocolApply("MOSFET:OUT:1:LEVEL:73",1,SHOWDUINO_CMD_ORIGIN_SHOW));
  earlierLocked=true;while(!releaseEarlier.load())std::this_thread::yield();
 });
 while(!earlierLocked.load())std::this_thread::yield();
 std::thread later([]{mosfetNodeStateOnEmergencyStop();});
 const auto waitStart=std::chrono::steady_clock::now();
 while(!lockContention.load()&&std::chrono::steady_clock::now()-waitStart<std::chrono::seconds(2))std::this_thread::yield();
 assert(lockContention.load()>0);
 releaseEarlier=true;earlier.join();later.join();expectAllOff();
 assert(!mosfetProtocolApply("MOSFET:OUT:1:LEVEL:62",2,SHOWDUINO_CMD_ORIGIN_SHOW));expectAllOff();
 assert(mosfetProtocolApply("MOSFET:OWN:GRANT",3,SHOWDUINO_CMD_ORIGIN_SHOW));expectAllOff();
 assert(mosfetProtocolApply("EMERGENCY:CLEAR",4,SHOWDUINO_CMD_ORIGIN_SHOW));grant();expectAllOff();
 boot();grant();expectAllOff();
 sEngineMutex=nullptr;failMutexCreate=true;boot();grant();expectAllOff();
 assert(!mosfetOutputEngineSetLevel(1,80));failMutexCreate=false;
 #endif
 puts("PASS actual MOSFET fail-safe: loss, regrant, reboot, pulse/fade cancellation, legacy storage, Emergency/fault and lock contention");
}
