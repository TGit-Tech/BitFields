#pragma once

#include <BitFields.h>
#include <EEPROM.h>
#include <TGTDB.h>

#define INONE     0xFFFF  ///< Integer NONE/UNSET

class BFMemMgr {
public:
  BFMemMgr(uint16_t _StartAddr, uint16_t _EndAddr): StartAddr(_StartAddr), EndAddr(_EndAddr) {
    if(StartAddr>=EndAddr) { DBDBERROR(("BFMemMgr::BFMemMgr StartAddr>=EndAddr")) OutOfMem=true; return; }
  }
  ~BFMemMgr() { if(bf != nullptr) delete bf; }

  template <size_t N>
  bool datasetID(byte _datasetID, const int (&_BitField)[N]) {
    if(OutOfMem) return false;
    if(bf!=nullptr) { delete bf; bf = nullptr; }
    bf = new BitField(_BitField, N);
    
    // Find devUID loop (stored End->Start)
    UseAddr=INONE;
    uint16_t FreeAddr = INONE;
    uint16_t Addr = StartAddr;
    while(Addr<EndAddr) {
      uint8_t sz = pmemRead(Addr);
      if(sz==0||sz>18) {if(FreeAddr==INONE) FreeAddr = Addr; break;} // BitField only supports 16-bytes payload + size + dsID = 18
      uint8_t dsID = pmemRead(Addr+1);
      if(dsID==_datasetID) {
        if(sz!=bf->totalBytes()+2) {
          DBDBAAERROR((sz),(bf->totalBytes()+2),("BFMemMgr::datasetID sz!=bf->totalBytes()+2\n"))
          return false;
        }
        UseAddr = Addr; break;
      }
      if(FreeAddr==INONE && dsID==0xFE && sz==bf->totalBytes()+2) FreeAddr = Addr; // Record a matching del but don't break
      Addr=Addr+sz;
    }
    if(UseAddr==INONE) {
      if(FreeAddr==INONE) {DBDBERROR(("BFMemMgr::datasetID Out-Of-Mem UseAddr==INONE FreeAddr==INONE\n")) OutOfMem=true; return false;}
      if(FreeAddr+bf->totalBytes()+2>EndAddr) {DBDBERROR(("BFMemMgr::datasetID Out-Of-Mem FreeAddr+bf->totalBytes()+2>EndAddr\n")) OutOfMem=true; return false;}
      UseAddr=FreeAddr;
      pmemWrite(UseAddr,bf->totalBytes()+2); // Create new dataset at FreeAddr
      pmemWrite(UseAddr+1,_datasetID);
      for(uint8_t i=0; i<bf->totalBytes(); i++) { pmemWrite(UseAddr+2+i,bf->buff[i]); }
    } else {
      if(UseAddr+bf->totalBytes()+2>EndAddr) {DBDBERROR(("BFMemMgr::datasetID Out-Of-Mem UseAddr+bf->totalBytes()+2>EndAddr\n")) OutOfMem=true; return false;}
      for(uint8_t i=0; i<bf->totalBytes(); i++) { bf->buff[i] = pmemRead(UseAddr+2+i); }
    }
    return UseAddr!=INONE;
  }

  void setValue(byte _FieldIdx, int _val) {
    if(OutOfMem||bf==nullptr||UseAddr==INONE) return;
    bf->setValue(_FieldIdx,_val);
    for(uint8_t i=0; i<bf->totalBytes(); i++) { pmemWrite(UseAddr+2+i,bf->buff[i]); }
  }

  int getValue(byte _FieldIdx) {
    if(OutOfMem||bf==nullptr||UseAddr==INONE) return 0;
    return bf->getValue(_FieldIdx);
  }
protected:
  virtual uint8_t pmemRead(int _addr) { return EEPROM.read(_addr); }
  virtual void pmemWrite(int _addr, uint8_t _value) { EEPROM.update(_addr, _value); }
private:
  BitField* bf = nullptr;
  uint16_t StartAddr=0;
  uint16_t EndAddr=0;
  uint16_t UseAddr=INONE;
  bool OutOfMem = false;
};