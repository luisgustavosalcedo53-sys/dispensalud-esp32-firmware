#pragma once
#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>

enum HardwareKind : uint8_t { HW_BUTTON, HW_SENSOR, HW_LED, HW_MODE, HW_ERROR };
struct HardwareRecord {
  char bootId[17];
  uint32_t sequence,uptime;
  int64_t observedAt;
  HardwareKind kind;
  OutputOrigin origin;
  uint8_t slot;
  bool value;
};
struct HardwareFrame { HardwareRecord event;uint32_t crc; };
constexpr uint32_t MAX_HARDWARE_RECORDS=2048;
static uint32_t hardwareCount=0,hardwareAck=0,hardwareSequence=0;
static bool hardwareHealthy=false,hardwareFull=false;
static const char *HARDWARE_PATH="/hardware-v2.bin";
static bool readHardware(uint32_t index,HardwareRecord &event) {
  File file=LittleFS.open(HARDWARE_PATH,"r");HardwareFrame frame={};
  if(!file||!file.seek(index*sizeof(frame))||file.read(reinterpret_cast<uint8_t*>(&frame),sizeof(frame))!=sizeof(frame))return false;
  if(frame.crc!=crc32(&frame.event,sizeof(frame.event)))return false;
  event=frame.event;return true;
}
static bool loadHardware(Preferences &prefs) {
  File file=LittleFS.open(HARDWARE_PATH,"r");size_t size=file?file.size():0;file.close();
  hardwareCount=size/sizeof(HardwareFrame);hardwareAck=prefs.getUInt("hardwareAck",0);
  if(hardwareCount>MAX_HARDWARE_RECORDS)return false;
  if(!size&&hardwareAck){hardwareAck=0;if(prefs.putUInt("hardwareAck",0)!=4)return false;}
  if(hardwareAck>hardwareCount)return false;
  uint32_t valid=0;HardwareRecord event;
  for(;valid<hardwareCount;valid++)if(!readHardware(valid,event))break;
  if(valid<hardwareCount||size%sizeof(HardwareFrame)) {
    if(valid+1<hardwareCount||hardwareAck>valid)return false;
    File source=LittleFS.open(HARDWARE_PATH,"r"),target=LittleFS.open("/hardware-repair.tmp","w");
    if(!target)return false;
    uint8_t block[256];size_t left=valid*sizeof(HardwareFrame);
    while(left){size_t n=source.read(block,min(left,sizeof(block)));if(!n||target.write(block,n)!=n)return false;left-=n;}
    target.flush();target.close();source.close();
    if(!LittleFS.rename("/hardware-repair.tmp",HARDWARE_PATH))return false;
    hardwareCount=valid;
  }
  hardwareFull=hardwareCount>=MAX_HARDWARE_RECORDS;return true;
}
static bool appendHardware(const HardwareRecord &event) {
  if(!hardwareHealthy)return false;
  if(hardwareCount>=MAX_HARDWARE_RECORDS){hardwareFull=true;return false;}
  HardwareFrame frame={};frame.event=event;frame.crc=crc32(&frame.event,sizeof(frame.event));
  File file=LittleFS.open(HARDWARE_PATH,"a");if(!file)return hardwareHealthy=false;
  bool ok=file.write(reinterpret_cast<const uint8_t*>(&frame),sizeof(frame))==sizeof(frame);file.flush();file.close();
  if(!ok)return hardwareHealthy=false;
  hardwareCount++;return true;
}
static bool saveHardwareAck(Preferences &prefs,uint32_t count) {
  if(count<hardwareAck||count>hardwareCount)return false;
  if(prefs.putUInt("hardwareAck",count)!=4)return hardwareHealthy=false;
  hardwareAck=count;
  if(hardwareAck==hardwareCount&&hardwareCount>=128){
    if(!LittleFS.remove(HARDWARE_PATH))return hardwareHealthy=false;
    hardwareAck=hardwareCount=0;hardwareFull=false;
    if(prefs.putUInt("hardwareAck",0)!=4)return hardwareHealthy=false;
  }
  return true;
}
