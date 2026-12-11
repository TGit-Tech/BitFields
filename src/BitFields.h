#pragma once
#include <Arduino.h>
#include <EEPROM.h>
#include <TGTDB.h>

#define BIT2BYTE(bit) ((bit) / 8)
#define LNONE 0xFFFFFFFF
#define DEL0BITS 0xFE

#define MAXDATATYPES 30 //Max supported by code = 126(0-125). 4-byte RAM alloc cost per def.

class BitFields {
public:
  BitFields(uint16_t _StartAddr, uint16_t _EndAddr): StartAddr(_StartAddr), EndAddr(_EndAddr) { }
  uint64_t UsedPins = 0;  // Courtesy variable only; BitFields does not use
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
  uint8_t   dataDef(uint8_t _dataUID);
  bool      dataDef(uint8_t _dataType, uint8_t _dataUID);
  void      dataDel(uint8_t _dataUID);
  bool      set(uint8_t _dataUID, uint8_t _dataType, uint8_t _fieldIdx, int _val);
  int       get(uint8_t _dataUID, uint8_t _dataType, uint8_t _fieldIdx);
  void      resetMemory();
  uint32_t  calcfreeBits();

protected:
  virtual uint8_t pmemRead(int _addr) { return EEPROM.read(_addr); }
  virtual void    pmemWrite(int _addr, uint8_t _value) { EEPROM.update(_addr, _value); }

private:
  const int*  dataTypeBitFields[MAXDATATYPES] = {}; 
  uint8_t     dataTypeFieldCnt[MAXDATATYPES] = {};
  uint8_t     dataTypeBits[MAXDATATYPES] = {};
  uint64_t    highTypeAssignedFlgs = 0;
  uint64_t    lowTypeAssignedFlgs = 0;
  uint32_t    freeBits = LNONE;
  uint16_t    StartAddr;
  uint16_t    EndAddr;

  bool GetFieldAddr(uint8_t _dataUID, uint8_t _dataType, uint8_t _fieldIdx, uint32_t &_bitAddr, uint8_t &_width, bool &_isSigned);
  bool ReadDataBit(uint32_t _bitAddr);
  void WriteDataBit(uint32_t _bitAddr, bool _value);
  bool ReassignDataDef(uint8_t _dataUID, uint8_t _newdataType, uint8_t _olddataType);
};
