#include <BFMemMgr.h>

class bfMem : public BFMemMgr {
public:
  bfMem() : BFMemMgr(0,0x0300) { memset(RAM_EEPROM, 0xFF, sizeof(RAM_EEPROM)); }
protected:
  uint8_t pmemRead(int _addr) override { return RAM_EEPROM[_addr]; }
  void pmemWrite(int _addr, uint8_t _value) override { RAM_EEPROM[_addr]=_value; }
private:
  uint8_t RAM_EEPROM[0x0300];
};

bfMem bfm;

void setup() {
  Serial.begin(115200);
  
  // BitFieldDefs
  int bfOnOff[] = {6,1,1,6,1,1};  // 0
  int bfAnother[] = {6,6,6};      // 1
  
  bfm.AddBitFieldDef(bfOnOff);
  bfm.AddBitFieldDef(bfAnother);
  
  // put your setup code here, to run once:
  // bfm.set(uint8_t _dataUID, uint8_t _defIdx, uint8_t _fieldIdx, int _val)
  bfm.set(0,0,0,33);
  bfm.set(0,0,1,true);
  bfm.set(0,0,2,false);
  bfm.set(0,0,3,22);
  
  // bfm.get(_dataUID, _defIdx, _fieldIdx)
  Serial.println(bfm.get(0,0,0));
  Serial.println(bfm.get(0,0,1));
  Serial.println(bfm.get(0,0,2));
  Serial.println(bfm.get(0,0,3));

  bfm.set(1,1,0,10);
  bfm.set(1,1,1,20);
  bfm.set(1,1,2,30);

  Serial.println(bfm.get(1,1,0));
  Serial.println(bfm.get(1,1,1));
  Serial.println(bfm.get(1,1,2));

  Serial.println(bfm.get(0,0,0));
  Serial.println(bfm.get(0,0,1));
  Serial.println(bfm.get(0,0,2));
  Serial.println(bfm.get(0,0,3)); 
  
}

void loop() {
  // put your main code here, to run repeatedly:

}
