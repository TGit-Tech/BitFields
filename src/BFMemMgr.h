#include <BitFields.h>

#define BNONE     0xFF    ///< Byte NONE/UNSET sentinel
#define INONE     0xFFFF  ///< Integer NONE/UNSET sentinel
#define SETG_ENDADDR 0x0200

// Comment-out for actual usage (RAM simulation functions)
byte RAMMem[SETG_ENDADDR];                                    // Just a byte[] of RAM memory
void RAMWrite(byte _Addr, byte _Val) {RAMMem[_Addr] = _Val;}  // Sim Function for RAM memory write.
byte RAMRead(uint16_t _Addr) {return RAMMem[_Addr];}          // Sim Function for RAM memory read.
void InitRAMMem() {memset(RAMMem, 0xFF, sizeof(RAMMem));}     // Sim Function to initialize RAMMem to 0xFF.

#define PMEMWRITE      RAMWrite   // Function name to write bytes in memory
#define PMEMREAD       RAMRead    // Function name to read bytes from memory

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
      uint8_t sz = PMEMREAD(Addr);
      if(sz==0||sz>18) {if(FreeAddr==INONE) FreeAddr = Addr; break;} // BitField only supports 16-bytes payload + size + dsID = 18
      uint8_t dsID = PMEMREAD(Addr+1);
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
      PMEMWRITE(UseAddr,bf->totalBytes()+2); // Create new dataset at FreeAddr
      PMEMWRITE(UseAddr+1,_datasetID);
      for(uint8_t i=0; i<bf->totalBytes(); i++) { PMEMWRITE(UseAddr+2+i,bf->buff[i]); }
    } else {
      if(UseAddr+bf->totalBytes()+2>EndAddr) {DBDBERROR(("BFMemMgr::datasetID Out-Of-Mem UseAddr+bf->totalBytes()+2>EndAddr\n")) OutOfMem=true; return false;}
      for(uint8_t i=0; i<bf->totalBytes(); i++) { bf->buff[i] = PMEMREAD(UseAddr+2+i); }
    }
    return UseAddr!=INONE;
  }

  void setValue(byte _FieldIdx, int _val) {
    if(OutOfMem||bf==nullptr||UseAddr==INONE) return;
    bf->setValue(_FieldIdx,_val);
    for(uint8_t i=0; i<bf->totalBytes(); i++) { PMEMWRITE(UseAddr+2+i,bf->buff[i]); }
  }

  int getValue(byte _FieldIdx) {
    if(OutOfMem||bf==nullptr||UseAddr==INONE) return 0;
    return bf->getValue(_FieldIdx);
  }

private:
  BitField* bf = nullptr;
  uint16_t StartAddr=0;
  uint16_t EndAddr=0;
  uint16_t UseAddr=INONE;
  bool OutOfMem = false;
};