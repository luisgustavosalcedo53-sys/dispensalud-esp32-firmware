#pragma once
#include <stdint.h>

// Pure control policy, shared by the sketch and host regression tests.
// Reminder output is always selected by the caller before temporary outputs.
enum ControlAction : uint8_t { SET_LED_COMMAND, STATUS_COMMAND, LED_TEST_COMMAND, TEST_MODE_COMMAND };
enum OutputOrigin : uint8_t { ORIGIN_IDLE, ORIGIN_REMINDER, ORIGIN_REMOTE, ORIGIN_TEST, ORIGIN_BUTTON_TEST, ORIGIN_SAFETY };
enum ControlResult : uint8_t { RESULT_OK, RESULT_REMINDER, RESULT_EXPIRED, RESULT_STALE, RESULT_STORAGE, RESULT_INVALID, RESULT_CLOCK, RESULT_TEST_MODE };
struct RemoteCommand {
  uint64_t sequence;
  int64_t expiresAt;
  uint32_t duration;
  ControlAction action;
  uint8_t slot;
  bool on, enabled;
};
class RemoteControl {
 public:
  uint64_t highest = 0;
  void reset() { mode_=false; for (auto &output:outputs_)output.active=false; for(auto &probe:probes_)probe={}; }
  void floor(uint64_t value) { if(value>highest)highest=value; }
  bool testing(uint32_t now) const { return mode_ && before(now,modeUntil_); }
  uint32_t remaining(uint32_t now) const { return testing(now)?modeUntil_-now:0; }
  void reconcile(const bool reminders[4],uint32_t now) {
    bool any=false;for(uint8_t i=0;i<4;i++)any|=reminders[i];
    if(mode_&&(!testing(now)||any)) {
      mode_=false;
      for(auto &output:outputs_)if(output.origin==ORIGIN_BUTTON_TEST)output.active=false;
    }
    for(uint8_t i=0;i<4;i++)if(reminders[i]||(outputs_[i].active&&!before(now,outputs_[i].until))){outputs_[i].active=false;probes_[i]={};}
  }
  ControlResult check(const RemoteCommand &command,const bool reminders[4],uint32_t now,int64_t epoch) const {
    if(command.sequence<=highest)return RESULT_STALE;
    if(!epoch)return RESULT_CLOCK;
    if(command.expiresAt<=epoch)return RESULT_EXPIRED;
    if(command.action>TEST_MODE_COMMAND)return RESULT_INVALID;
    if(command.action==SET_LED_COMMAND&&(command.slot<1||command.slot>4||command.duration<1000||command.duration>30000))return RESULT_INVALID;
    if(command.action==LED_TEST_COMMAND&&(command.duration<1000||command.duration>10000))return RESULT_INVALID;
    if(command.action==TEST_MODE_COMMAND&&(command.duration<1000||command.duration>120000))return RESULT_INVALID;
    if(command.action==STATUS_COMMAND)return RESULT_OK;
    bool any=false;for(uint8_t i=0;i<4;i++)any|=reminders[i];
    if((command.action==SET_LED_COMMAND&&reminders[command.slot-1])||
       (command.action==LED_TEST_COMMAND&&any)||
       (command.action==TEST_MODE_COMMAND&&command.enabled&&any))return RESULT_REMINDER;
    if(testing(now)&&(command.action==SET_LED_COMMAND||command.action==LED_TEST_COMMAND))return RESULT_TEST_MODE;
    return RESULT_OK;
  }
  // Call only after persisting sequence and check()==OK. GPIO is applied in loop().
  void apply(const RemoteCommand &command,uint32_t now,int64_t epoch) {
    highest=command.sequence;
    const uint32_t available=uint32_t(command.expiresAt-epoch>120000?120000:command.expiresAt-epoch);
    const uint32_t duration=command.duration<available?command.duration:available;
    if(command.action==SET_LED_COMMAND){
      set(command.slot-1,command.on,ORIGIN_REMOTE,now+duration);
      // A manual ON starts an access test; it never creates a medication occurrence.
      if(command.on)probes_[command.slot-1].active=true;
    }
    if(command.action==LED_TEST_COMMAND)for(uint8_t i=0;i<4;i++)set(i,true,ORIGIN_TEST,now+duration);
    if(command.action==TEST_MODE_COMMAND) {
      reset();mode_=command.enabled;
      // Delivery deadline and mode duration are separate. No mode survives reconnect.
      if(mode_)modeUntil_=now+command.duration;
    }
  }
  enum ProbeEvent : uint8_t { PROBE_NONE, PROBE_HAND, PROBE_OFF };
  bool probing(uint8_t index,uint32_t now) const {
    return index<4&&probes_[index].active&&outputs_[index].active&&outputs_[index].on&&
      outputs_[index].origin==ORIGIN_REMOTE&&before(now,outputs_[index].until);
  }
  // Input must already be debounced. Require 500 ms clear after each manual ON,
  // then a fresh stable hand entry. Shut off 1 s later, including millis rollover.
  ProbeEvent observeManualAccess(uint8_t index,bool stable,bool detecting,uint32_t now) {
    if(index>=4)return PROBE_NONE;
    auto &probe=probes_[index];
    if(!probing(index,now)){probe={};return PROBE_NONE;}
    if(probe.detected){
      if(!before(now,probe.offAt)){outputs_[index].active=false;probe={};return PROBE_OFF;}
      return PROBE_NONE;
    }
    if(!stable){probe.clearTracking=false;return PROBE_NONE;}
    if(!probe.armed){
      if(detecting){probe.clearTracking=false;return PROBE_NONE;}
      if(!probe.clearTracking){probe.clearTracking=true;probe.clearAt=now;}
      if(uint32_t(now-probe.clearAt)>=500)probe.armed=true;
      return PROBE_NONE;
    }
    if(detecting){probe.detected=true;probe.offAt=now+1000;return PROBE_HAND;}
    return PROBE_NONE;
  }
  void button(uint8_t index,uint32_t now) { if(index<4&&testing(now))set(index,true,ORIGIN_BUTTON_TEST,now+2000); }
  bool output(uint8_t index,uint32_t now) const { return index<4&&outputs_[index].active&&before(now,outputs_[index].until)&&outputs_[index].on; }
  OutputOrigin origin(uint8_t index,uint32_t now) const { return index<4&&outputs_[index].active&&before(now,outputs_[index].until)?outputs_[index].origin:ORIGIN_IDLE; }
 private:
  struct Probe { bool active=false,armed=false,clearTracking=false,detected=false;uint32_t clearAt=0,offAt=0; } probes_[4];
  struct Output { uint32_t until=0;bool active=false,on=false;OutputOrigin origin=ORIGIN_IDLE; } outputs_[4];
  bool mode_=false;uint32_t modeUntil_=0;
  static bool before(uint32_t now,uint32_t until) { return int32_t(now-until)<0; }
  void set(uint8_t index,bool on,OutputOrigin origin,uint32_t until) { outputs_[index]={until,true,on,origin};probes_[index]={}; }
};
