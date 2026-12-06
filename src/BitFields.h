#pragma once
#include <EEPROM.h>
#include <TGTDB.h>

#define BIT2BYTE(bit) ((bit) / 8)
#define LNONE 0xFFFFFFFF
#define DEL0BITS 0xFE

// MAXDATATYPES Supported by code = 126(0-125). 4-byte RAM alloc cost per def.
template <uint8_t MAXDATATYPES>
class BitFields {
public:
  BitFields(uint16_t _StartAddr, uint16_t _EndAddr): StartAddr(_StartAddr), EndAddr(_EndAddr) { }

  template <size_t N>
  bool defineDataType(uint8_t _dataType, const int (&_BitFields)[N]) { //255 fields total of 255 bits.
    if(_dataType>125)           { DBDBERROR(("BitFields::defineDataType _dataType>125 Max Supported\n")) return false; }
    if(_dataType>=MAXDATATYPES) { DBDBERROR(("BitFields::defineDataType _dataType>=MAXDATATYPES\n")) return false; }
    if(N>255)                   { DBDBERROR(("BitFields::defineDataType Fields>255 Max Supported\n")) return false; }
    uint16_t TotalBits = 0;
    for(uint8_t i=0; i<N; i++) { 
      uint16_t FieldBits = abs(_BitFields[i]);
      if(FieldBits>16) {DBDBAERROR((FieldBits),("BitFields::defineDataType FieldBits>16 get/set doesn't support it\n")) return false;}
      TotalBits+=FieldBits;
    }
    if(TotalBits>255) { DBDBAERROR((_dataType),("BitFields::defineDataType _dataType(#) TotalBits>255\n")) return false; }
    if(_dataType>=64 && bitRead(highTypeAssignedFlgs,_dataType-64) ||
       _dataType<64  && bitRead(lowTypeAssignedFlgs,_dataType)) {
      DBDBERROR(("BitFields::defineDataType _dataType already assigned.\n"))
      return false;
    }
    if(_dataType>=64) {bitSet(highTypeAssignedFlgs,_dataType-64);} else {bitSet(lowTypeAssignedFlgs,_dataType);}
    dataTypeBitFields[_dataType] = _BitFields;
    dataTypeFieldCnt[_dataType] = N;
    dataTypeBits[_dataType] = TotalBits;
    return true;
  }

  uint8_t dataDef(uint8_t _dataUID) { return pmemRead(EndAddr-_dataUID); }
  bool dataDef(uint8_t _dataType, uint8_t _dataUID) {
    if(_dataType>=MAXDATATYPES)               {DBDBAERROR((_dataType),("BitFields::dataDef[SET] dataTypeBitFields[(dataType)]==nullptr\n")) return false;}
    if(dataTypeBitFields[_dataType]==nullptr) {DBDBAERROR((_dataType),("BitFields::dataDef[SET] dataTypeBitFields[dataType]==nullptr\n")) return false;}
    if(_dataType>125)                         {DBDBAERROR((_dataType),("BitFields::dataDef[SET] _dataType>125 limit\n")) return false;}
    if(EndAddr-_dataUID<=StartAddr)           {DBDBERROR(("BitFields::dataDef[SET] EndAddr-_dataUID<=StartAddr\n")) return false;}
    uint8_t dataType = pmemRead(EndAddr-_dataUID);  // get stored DD for this dataUID
    if(dataType==_dataType) return true;            // if stored is same as given it is already defined; return true
    if(dataType==0xFF) {                            // if DD==0xFF (never-assigned) then assign it, checking memory limits.
      // Memory Check before new dataDef.
      if(freeBits==LNONE) freeBits=calcfreeBits(); uint16_t newSlotBits = dataTypeBits[_dataType];
      if(freeBits==LNONE||freeBits<newSlotBits+32) {      // Leave 3-byte buffer gap.
        DBDBAERROR((freeBits),("BitFields::dataDef[SET] freeBits==LNONE||freeBits<required\n")) 
        return false;
      }
      freeBits=freeBits-(newSlotBits+8);         // Adjust freeBits for new dataDef.
      pmemWrite(EndAddr-_dataUID, _dataType);    // pmem Assign and make sure no 0xFF.unsets exist prior
      for(int32_t Addr=EndAddr; Addr>=EndAddr-_dataUID; Addr--) { if(pmemRead(Addr)==0xFF) {pmemWrite(Addr,DEL0BITS); freeBits-=8;} }
      return true;
    } else if(dataType&0x80) {                                // Deleted dataDef Re-Assign.
      return ReassignDataDef(_dataUID, _dataType, dataType);  //_dataType is type passed, dataType is pmem(old)
    } else {                                                  // Else Error.
      DBDBAAERROR((_dataUID),(dataType),("BitFields::dataType[SET] dataUID(#) already defined as dataType(#)\n")) 
      return false;
    }
  }
  
  void dataDel(uint8_t _dataUID) {
    uint16_t addr = EndAddr-_dataUID;
    uint8_t dataType = pmemRead(addr);
    if(dataType==0xFF) return;
    bitSet(dataType,7);
    pmemWrite(addr,dataType);
  }

  bool set(uint8_t _dataUID, uint8_t _dataType, uint8_t _fieldIdx, int _val) {
    uint32_t bitAddr;
    uint8_t width;
    bool isSigned;
    if(!GetFieldAddr(_dataUID, _dataType, _fieldIdx, bitAddr, width, isSigned)) {
      DBDBERROR(("BitFields::set Invalid field.\n"))
      return false;
    }
    if(width==0) return true;
    // Validate value range.
    int32_t minVal = 0;
    int32_t maxVal = 0;
    if(isSigned) { minVal = -(1L << (width-1)); maxVal = (1L << (width-1))-1; }
    else { minVal = 0; maxVal = (1L << width)-1; }

    if(_val < minVal || _val > maxVal) {
      DBDBAAAERROR((_dataUID),(_val),(_fieldIdx),("BitFields::set(dataUID) The (val) for (fieldIdx) is out of bit-width range\n"))
      return false;
    }
    uint16_t raw = (uint16_t)_val;
    for(uint8_t i=0; i<width; i++) {
      uint32_t addr = StartAddr + BIT2BYTE(bitAddr+i);
      uint8_t bit = (bitAddr+i) & 7;
      uint8_t data = pmemRead(addr);
      if(raw & ((uint16_t)1 << i)) data |= (1 << bit);
      else data &= ~(1 << bit);
      pmemWrite(addr, data);
    }
    return true;
  }

  int get(uint8_t _dataUID, uint8_t _dataType, uint8_t _fieldIdx) {
    uint32_t bitAddr;
    uint8_t width;
    bool isSigned;
    if(!GetFieldAddr(_dataUID, _dataType, _fieldIdx, bitAddr, width, isSigned)) {
      DBDBERROR(("BitFields::get Invalid field.\n"))
      return 0;
    }
    if(width==0) return 0;
    uint16_t raw = 0;
    for(uint8_t i=0; i<width; i++) {
      uint32_t addr = StartAddr + BIT2BYTE(bitAddr+i);
      uint8_t bit = (bitAddr+i) & 7;
      if(pmemRead(addr) & (1 << bit)) {
        raw |= (uint16_t)1 << i;
      }
    }
    // Sign extend.
    if(isSigned && width < 16 && (raw & ((uint16_t)1 << (width-1)))) {
      raw |= (uint16_t)(0xFFFFU << width);
    }
    return (int16_t)raw;
  }

  void resetMemory() {
    for(int addr=StartAddr; addr<=EndAddr; addr++) {pmemWrite(addr,0xFF);}
    freeBits = LNONE;
  }

  uint32_t calcfreeBits() {
    uint32_t uBits = 0;
    uint16_t Count = 0;
    for(int16_t Addr=EndAddr; Addr>=StartAddr; Addr--) {
      uint8_t def = pmemRead(Addr);
      if(def == 0xFF) break;
      if(def == DEL0BITS) {Count++;continue;}
      def=def&0x7F;
      if(def >= MAXDATATYPES || dataTypeBitFields[def]==nullptr) return LNONE;
      uBits += dataTypeBits[def];
      Count++;
    }
    return ((EndAddr-StartAddr+1)*8) - (uBits+(8*Count));
  }

protected:
  virtual uint8_t pmemRead(int _addr) { return EEPROM.read(_addr); }
  virtual void pmemWrite(int _addr, uint8_t _value) { EEPROM.update(_addr, _value); }

private:
  const int* dataTypeBitFields[MAXDATATYPES] = {}; 
  uint8_t dataTypeFieldCnt[MAXDATATYPES] = {};
  uint8_t dataTypeBits[MAXDATATYPES] = {};
  uint64_t highTypeAssignedFlgs = 0;
  uint64_t lowTypeAssignedFlgs = 0;
  uint32_t freeBits = LNONE;
  uint16_t StartAddr;
  uint16_t EndAddr;
/*
- 0x00–0x7D: Active definitions
- 0x80–0xFD: Deleted definitions, retaining original definition index
- 0xFE (DEL0BITS): Zero-allocation/recovery sentinel
- 0xFF: Never allocated
Definition 0x7F is reserved because deleting it would produce 0xFF, 0x7E is reserved because deleting it would produce 0xFE.
That gives you 126 usable definition IDs (0–125), with unambiguous states.
*/
  bool GetFieldAddr(uint8_t _dataUID, uint8_t _dataType, uint8_t _fieldIdx, uint32_t &_bitAddr, uint8_t &_width, bool &_isSigned) {
    if(freeBits==LNONE) freeBits=calcfreeBits();
    
    uint8_t pmdataType = pmemRead(EndAddr-_dataUID);
    if(pmdataType!=_dataType) {
      if((pmdataType&0x7F)==_dataType&&_dataType!=127) {DBDBAERROR((_dataUID),("BitFields::GetFieldAddr dataUID(#) is flagged deleted\n"))}
      else {DBDBAERROR((_dataUID),("BitFields::GetFieldAddr pmemRead!=_dataType at dataUID(#)\n"))}
      return false;
    }
    
    _bitAddr = 0; int bitwidth = 0;
    for(int16_t Addr=EndAddr-_dataUID; Addr<=EndAddr; Addr++) {
      uint8_t dataType = pmemRead(Addr);
      if(dataType==0xFF) {
        DBDBAINFO((EndAddr-Addr),("BitFields::GetFieldAddr undefined0xFF data(#) set to DEL0BITS\n"))
        pmemWrite(Addr,DEL0BITS);dataType=DEL0BITS;
        continue;
      }
      if(dataType==DEL0BITS) continue;  // zero-bits
      dataType=dataType&0x7F;
      if(dataType >= MAXDATATYPES ||
        (dataType >= 64 && !bitRead(highTypeAssignedFlgs, dataType-64)) ||
        (dataType < 64 && !bitRead(lowTypeAssignedFlgs, dataType))) {
        DBDBAAERROR((dataType),(EndAddr-Addr),("BitFields::GetFieldAddr dataType(#) at dataUID(#) is undefined.\n"))
        return false;
      }
      if(Addr == EndAddr-_dataUID) {
        if(_fieldIdx>=dataTypeFieldCnt[dataType]){DBDBAAERROR((_fieldIdx),(dataTypeFieldCnt[dataType]),("BitFields::GetFieldAddr (fieldIdx)>=(dataTypeFieldCnt)\n")) return false;}
        if(dataTypeBitFields[dataType]==nullptr)    {DBDBAERROR((dataType),("BitFields::GetFieldAddr dataTypeBitFields[dataType]==nullptr\n")) return false;}
        for(uint8_t i=0; i<_fieldIdx; i++) {_bitAddr += abs(dataTypeBitFields[dataType][i]);} // Add to req _fieldIdx
        bitwidth = dataTypeBitFields[dataType][_fieldIdx];
      } else { 
        _bitAddr += dataTypeBits[dataType]; 
      }
    }
    _isSigned = (bitwidth < 0);
    _width = abs(bitwidth);
    if(!_isSigned && _width > 15) return false;
    return true;
  }

/*
1. Read the existing pointer byte.
2. If 0xFF, this is a never-allocated slot.
3. If bit 7 is clear, it's already active — reject.
4. If bit 7 is set, it's deleted — reuse is allowed.
5. Recover the old definition with & 0x7F.
6. If the stored byte is DEL0BITS, old allocation is zero; otherwise get dataTypeBits[oldDef].
7. Compare old and new allocations.
8. Shift the packed data pool by the allocation difference.
9. Write the new definition ID, clearing the deleted flag.
The allocation difference is:
int16_t bitDiff = dataTypeBits[_dataType] - oldBits; 
- Positive: make room by shifting subsequent data upward.
- Negative: close the excess space by shifting subsequent data downward.
- Zero: no data movement required.
*/

  bool ReadDataBit(uint32_t _bitAddr) {
    uint16_t addr = StartAddr + BIT2BYTE(_bitAddr);
    uint8_t bit = _bitAddr & 7;
    return pmemRead(addr) & (1 << bit);
  }

  void WriteDataBit(uint32_t _bitAddr, bool _value) {
    uint16_t addr = StartAddr + BIT2BYTE(_bitAddr);
    uint8_t bit = _bitAddr & 7;
    uint8_t data = pmemRead(addr);
    if(_value) data |= (1 << bit);
    else       data &= ~(1 << bit);
    pmemWrite(addr,data);
  }

  bool ReassignDataDef(uint8_t _dataUID, uint8_t _newdataType, uint8_t _olddataType) {
    if(freeBits==LNONE) freeBits=calcfreeBits();
    if(freeBits==LNONE) return false;
    uint16_t currentAddr = EndAddr-_dataUID;

    // Determine old allocation.
    uint16_t oldBits = 0;
    if(_olddataType!=DEL0BITS) {
      uint8_t oldIdx = _olddataType & 0x7F;
      if(oldIdx>=MAXDATATYPES) {DBDBAERROR((oldIdx),("BitFields::ReassignDataDef oldIdx>=MAXDATATYPES\n")) return false;}
      if(dataTypeBitFields[oldIdx]==nullptr)   {DBDBAERROR((oldIdx),("BitFields::ReassignDataDef dataTypeBitFields[oldIdx]==nullptr\n")) return false;}
      oldBits = dataTypeBits[oldIdx];
    }

    uint16_t newBits = dataTypeBits[_newdataType];
    int16_t bitDiff = (int16_t)newBits-(int16_t)oldBits;
    DBDBAINFO((bitDiff),("BitFields::ReassignDataDef shifting data bits by(#)\n"))
    
    // Calculate data preceding this allocation.
    uint32_t prefixBits = 0;
    for(int32_t Addr=EndAddr; Addr>currentAddr; Addr--) {
      uint8_t def = pmemRead(Addr);
      if(def==0xFF) {DBDBAERROR((Addr,HEX),("BitFields::ReassignDataDef def==0xFF at (Addr)\n")) return false;}
      if(def==DEL0BITS) continue;
      def &= 0x7F;
      if(def>=MAXDATATYPES || dataTypeBitFields[def]==nullptr) {
        DBDBAERROR((def),("BitFields::ReassignDataDef delDef(def) not defined\n")) return false;}
      prefixBits += dataTypeBits[def];
    }

    // Calculate data following this allocation.
    uint32_t suffixBits = 0;

    for(int32_t Addr=currentAddr-1; Addr>=StartAddr; Addr--) {
      uint8_t def = pmemRead(Addr);
      if(def==0xFF) break;
      if(def==DEL0BITS) continue;
      def &= 0x7F;
      if(def>=MAXDATATYPES || dataTypeBitFields[def]==nullptr) return false;
      suffixBits += dataTypeBits[def];
    }

    // Ensure enough free space if growing.
    if(bitDiff>0 && freeBits<(uint32_t)bitDiff) return false;

    uint32_t shiftStart = prefixBits+oldBits;

    // Expand: copy backward.
    if(bitDiff>0) {
      for(uint32_t i=suffixBits; i>0; i--) {
        bool bit = ReadDataBit(shiftStart+i-1);
        WriteDataBit(shiftStart+i-1+bitDiff,bit);
      }
    }
    // Contract: copy forward.
    else if(bitDiff<0) {
      for(uint32_t i=0; i<suffixBits; i++) {
        bool bit = ReadDataBit(shiftStart+i);
        WriteDataBit(shiftStart+i+bitDiff,bit);
      }
    }
    freeBits -= bitDiff;  // Update available space.
    pmemWrite(currentAddr,_newdataType); // Assign new definition, clearing deleted flag.  
    return true;
  }






















};
