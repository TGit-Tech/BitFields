#pragma once

#include <BitFields.h>
#include <EEPROM.h>
#include <TGTDB.h>

#define INONE     0xFFFF  ///< Integer NONE/UNSET
#define BNONE     0xFF    ///< Byte NONE/UNSET

class BFMemMgr {
public:
  BFMemMgr(uint16_t _StartAddr, uint16_t _EndAddr): StartAddr(_StartAddr), EndAddr(_EndAddr) {
    if(StartAddr+2>=EndAddr) { DBDBERROR(("BFMemMgr::BFMemMgr StartAddr>=EndAddr")) OutOfMem=true; return; }
  }
  ~BFMemMgr() { if(bf != nullptr) delete bf; }

  template <size_t N>
  bool AddBitFieldDef(const int (&_BitFieldDef)[N]) {
    if(bfDefCnt>=15) return false;
    if(!bfDefCnt0) {bfDefCnt++;} else {bfDefCnt0=false;}
    bfDef[bfDefCnt] = _BitFieldDef;
    bfDefSz[bfDefCnt] = N;
    return true;
  }

  void set(uint8_t _dataUID, uint8_t _defIdx, uint8_t _fieldIdx, int _val) {
    if(_dataUID!=dataUID) getBF(_dataUID,_defIdx);
    if(bf==nullptr) {DBDBAAAERROR((_dataUID),(_defIdx),(_fieldIdx),("BFMemMgr::set(dataUID,defIdx,fieldIdx) getBF FAILED/n")) return;}
    bf->setValue(_fieldIdx,_val);
    for(uint8_t i=0; i<bf->totalBytes(); i++) { pmemWrite(UseAddr+2+i,bf->buff[i]); }
  }

  int get(uint8_t _dataUID, uint8_t _defIdx, uint8_t _fieldIdx) {
    if(_dataUID!=dataUID) getBF(_dataUID,_defIdx);
    if(bf==nullptr) {DBDBAAAERROR((_dataUID),(_defIdx),(_fieldIdx),("BFMemMgr::get(dataUID,defIdx,fieldIdx) getBF FAILED/n")) return 0;}
    return bf->getValue(_fieldIdx);
  }
protected:
  virtual uint8_t pmemRead(int _addr) { return EEPROM.read(_addr); }
  virtual void pmemWrite(int _addr, uint8_t _value) { EEPROM.update(_addr, _value); }
private:
  const int* bfDef[15] = {}; uint8_t bfDefSz[15] = {}; uint8_t bfDefCnt = 0; bool bfDefCnt0 = true;
  BitField* bf = nullptr;
  uint16_t StartAddr=0;
  uint16_t EndAddr=0;
  uint16_t UseAddr=INONE;
  uint8_t dataUID=BNONE;
  bool OutOfMem = false;
  
  void getBF(uint8_t _dataUID, uint8_t _defIdx) {
    delete bf; bf = nullptr; dataUID = BNONE; UseAddr = INONE;
    if(OutOfMem)         {DBDBERROR(("BFMemMgr::getBF (OutOfMem)/n")) return;}
    if(_defIdx>bfDefCnt) {DBDBAAERROR((_defIdx),(bfDefCnt),("BFMemMgr::getBF(dataUID,defIdx) defIdx>bfDefCnt/n")) return;}
    
    // Find dataUID and match check _defIdx and size
    uint16_t FreeAddr = INONE;
    uint16_t Addr = StartAddr;
    while(Addr<EndAddr) {
      uint8_t b0 = pmemRead(Addr); if(b0==BNONE) {if(FreeAddr==INONE) {FreeAddr=Addr;} break; }
      uint8_t sz = b0 & 0x0F; uint8_t pmDefIdx = b0 >> 4; uint8_t dsID = pmemRead(Addr+1);
      if(dsID==_dataUID) {
        if(pmDefIdx!=_defIdx) {DBDBAAERROR((pmDefIdx),(_defIdx),("BFMemMgr::getBF pmDefIdx!=_defIdx/n")) return;}
        bf = new BitField(bfDef[pmDefIdx],bfDefSz[pmDefIdx]);
        if(sz!=bf->totalBytes()) { 
          DBDBAAERROR((sz),(bf->totalBytes()),("BFMemMgr::getBF sz!=bf->totalBytes()\n")) 
          delete bf; bf = nullptr; dataUID = BNONE; UseAddr = INONE;
          return; 
        }
        UseAddr = Addr; dataUID = _dataUID; break;
      }
      if(FreeAddr==INONE && dsID==0xFE && pmDefIdx==_defIdx) FreeAddr = Addr; // Record a matching del of same defIdx but don't break.
      if(sz==0||Addr+sz+2>EndAddr) break;
      Addr=Addr+sz+2;
    }
    
    // Create a new dataUID if needed.
    if(UseAddr==INONE) {
      if(FreeAddr==INONE) {DBDBERROR(("BFMemMgr::datasetID Out-Of-Mem UseAddr==INONE FreeAddr==INONE\n")) OutOfMem=true; return;}
      bf = new BitField(bfDef[_defIdx],bfDefSz[_defIdx]);
      if(FreeAddr+bf->totalBytes()+2>EndAddr) {
        DBDBERROR(("BFMemMgr::datasetID Out-Of-Mem FreeAddr+bf->totalBytes()+2>EndAddr\n")) 
        delete bf; bf = nullptr; dataUID = BNONE; UseAddr = INONE;
        OutOfMem=true; return;
      }
      uint8_t DefSz = _defIdx << 4 | bf->totalBytes();
      pmemWrite(FreeAddr,DefSz); 
      pmemWrite(FreeAddr+1,_dataUID);
      for(uint8_t i=0; i<bf->totalBytes(); i++) { pmemWrite(FreeAddr+2+i,bf->buff[i]); }
      UseAddr=FreeAddr; dataUID = _dataUID;
    } else {
      if(UseAddr+bf->totalBytes()+2>EndAddr) {
        DBDBERROR(("BFMemMgr::datasetID Out-Of-Mem UseAddr+bf->totalBytes()+2>EndAddr\n")) 
        OutOfMem=true; delete bf; bf = nullptr; dataUID = BNONE; UseAddr = INONE;
        return;
      }
      for(uint8_t i=0; i<bf->totalBytes(); i++) { bf->buff[i] = pmemRead(UseAddr+2+i); }
    }
    if(UseAddr==INONE) { delete bf; bf = nullptr; }
  }
};