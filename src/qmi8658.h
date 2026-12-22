#pragma once
#include <Wire.h>
#include "reactions.h"

namespace dial {
// The QMI8658 shares Wire with the touch controller. Poll on the same
// thread, never from the touch IRQ. An unavailable IMU leaves touch working.
struct Qmi8658 {
  uint8_t addr=0,errors=0;
  uint32_t last=0,samples=0;
  Axes accel{},gyro{};

  bool read(uint8_t reg,uint8_t *data,uint8_t size){
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if(Wire.endTransmission(false) || Wire.requestFrom(addr,size_t(size),true)!=size)return false;
    for(int i=0;i<size;++i)data[i]=Wire.read();
    return true;
  }
  bool write(uint8_t reg,uint8_t val){
    Wire.beginTransmission(addr);
    Wire.write(reg);Wire.write(val);
    return Wire.endTransmission()==0;
  }
  bool begin(){
    for(uint8_t id:{0x6b,0x6a}){
      addr=id;
      uint8_t who=0;
      if(!read(0,&who,1) || who!=5)continue;
      // Typical sensor mode, incrementing little-endian registers. Both
      // sensors run at 112.1 Hz, +/-8 g and +/-512 degrees per second.
      if(write(8,0) && write(2,0x40) && write(3,0x26) && write(4,0x56) && write(8,3)){
        delay(50);errors=0;
        return true;
      }
    }
    addr=0;return false;
  }
  bool poll(uint32_t now){
    if(!addr || now-last<10)return false;
    last=now;
    uint8_t data[12];
    if(!read(0x35,data,sizeof(data))){
      if(++errors>=5)addr=0;
      return false;
    }
    auto value=[&](int i){return int16_t(data[i]|(uint16_t(data[i+1])<<8));};
    accel={value(0)/4096.f,value(2)/4096.f,value(4)/4096.f};
    gyro={value(6)/64.f,value(8)/64.f,value(10)/64.f};
    ++samples;errors=0;
    return true;
  }
};
}
