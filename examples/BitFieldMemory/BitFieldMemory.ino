#include "BitFieldMemory.h"


// EEPROM layout:
// - dataUID definition assignment grows downward from EndAddr, every dataUID uses 1-byte of definition.
// - defBitFields(dataType,{bit-pattern}) registers definitions in RAM.  Persist memory only stores the dataType per dataUID.
// - The data itself is bit-packed continuously, does not require byte alignment, from StartAddr onward (no gaps).
// - The Total EEPROM cost is 1-byte per dataUID + the bits as defined in the {bit-pattern}.

#define DATATYPESDEFINED 3
// Use RAM for testing.
class bfMem : public BitFields<DATATYPESDEFINED> {
public:
  bfMem() : BitFields<DATATYPESDEFINED>(0,0x02FF) { memset(RAM_EEPROM, 0xFF, sizeof(RAM_EEPROM)); }
protected:
  uint8_t pmemRead(int _addr) override { return RAM_EEPROM[_addr]; }
  void pmemWrite(int _addr, uint8_t _value) override { RAM_EEPROM[_addr]=_value; }
private:
  uint8_t RAM_EEPROM[0x0300];
};

bfMem bfm;
constexpr int BFONOFF[] = {6,1,1};
#define DTONOFF     0           // OnOff defIdx, i.e. 1st added
#define ONOFFPIN    DTONOFF,0   // FieldIdx 0, 6b(0-63),Pin
#define ONOFFPULLUP DTONOFF,1   // FieldIdx 1, 1b(0-1), Pin INPUT_PULLUP (Not used on ONOFFIN)
#define ONOFFACTLOW DTONOFF,2   // FieldIdx 2, 1b(0-1), Pin Active Low

constexpr int BFSONAR[] = {6,1,6,1,1,3,-11};
#define DTSONAR       1           // Sonar defIdx, i.e. 2nd added
#define SNRTPIN       DTSONAR,0   // fieldIdx 0, 6b(0-63),Trig Pin
#define SNRTPINACTLOW DTSONAR,1   // fieldIdx 1, 1b(0-1), Trig Pin Active Low
#define SNREPIN       DTSONAR,2   // fieldIdx 2, 6b(0-63),Echo Pin
#define SNREPINPULLUP DTSONAR,3   // fieldIdx 3, 1b(0-1), Echo Pin INPUT_PULLUP
#define SNREPINACTLOW DTSONAR,4   // fieldIdx 4, 1b(0-1), Echo Pin Active Low
#define SNRSAMPLES    DTSONAR,5   // fieldIdx 5, 3b(0-7), 4x Samples (0, 4, 8, 12, 16, 20, 24, 28) per 250ms@28 = 7sec window.
#define SNROFFSET     DTSONAR,6   // fieldIdx 6, 11b(+-1023), Used just to test signed

constexpr int BFANAIN[] = {4,1,-16,-11,3};
#define DTANAIN       2         // Analog Input, i.e. 3rd added
#define AINPIN        DTANAIN,0 // fieldIdx 0, 4b(0-15),      Input Pin
#define AINPINPULLUP  DTANAIN,1 // fieldIdx 1, 1b(0-1),       Input Pin INPUT_PULLUP
#define AINMULT       DTANAIN,2 // fieldIdx 2, 16b(+-32,767), Multiplier
#define AINROFFSET    DTANAIN,3 // fieldIdx 3, 11b(+-1023),   Raw Read Offset
#define AINSAMPLES    DTANAIN,4 // fieldIdx 4, 3b(0-7),       4x Samples (0, 4, 8, 12, 16, 20, 24, 28) per 250ms@28 = 7sec window

void setup() {
  Serial.begin(115200);delay(1500);
  Serial.println("Start");

  // Step 1. Load BitField definitions into 'bfm' RAM.
  // bfm.defineDataType(dataType,{bit-pattern});
  /// ******************************************* NOTICE ****************************************************************
  /// BitField definitions are the foundation of persistent memory allocation sizes and data-type markers in-memory.
  /// Therefore; DO NOT change the (DT)DataType#s or associated (BF){bitFields} or not-load any previously used in memory.
  /// Consider these a static requirement of the memory block you're using.  Fresh memory(0xFF) is required to change them.
  /// Adding new ones is fine.  Changing or removing ones used on memory is memory corruption (undefined behavior).
  /// i.e. If you plan to keep your persistent settings create a new one and stop using the bad one but keep it defined.
  bfm.defineDataType(DTONOFF,BFONOFF);
  bfm.defineDataType(DTSONAR,BFSONAR);
  bfm.defineDataType(DTANAIN,BFANAIN);
  
  // Step 2. Define every data block (i.e. dataUID) before attempting to use it.
  // i.e. Like defining a variable for use:  data-type(DTONOFF,0)0-is-varname;
  // Try to prevent iteration gaps (i.e. dataDef(10) but not dataDef(9)) else data-bits re-packing occurs.
  // Every (0)as-varname's data-type(DD) is stored in persistent memory.
  // Multiple calling of dataDef(DD,10) is good practice to ensure pmem's dataDef matches what is expected.
  // If the dataDef in pmem conflicts with the given assignment the call returns false.
  // Once defined; the only way to change it is by dataDel() first then call dataDef.  The data-pool will be re-packed by new DD.
  if(!bfm.dataDef(DTONOFF,0)) {Serial.println("!bfm.dataDef"); return;} // Check all dataDefs for success before using.
  if(!bfm.dataDef(DTSONAR,1)) {Serial.println("!bfm.dataDef"); return;}
  if(!bfm.dataDef(DTANAIN,3)) {Serial.println("!bfm.dataDef"); return;}
  if(!bfm.dataDef(DTONOFF,4)) {Serial.println("!bfm.dataDef"); return;}
  if(!bfm.dataDef(DTSONAR,5)) {Serial.println("!bfm.dataDef"); return;}

  // Step 3.  You can now get/set values.
  // The #define dataDef,fieldIdx notation checks each field-use with its dataDef.
  // The check isn't an implementation requirment; but a courtesy to keep data get/set consistent with definitions.
  // set() returns false for invalid dataUID, definition, fieldIdx, or value range.
  if(!bfm.set(0,ONOFFPIN,33)) Serial.println("Wrong definition for this data.");
  if(!bfm.set(0,ONOFFACTLOW,true)) Serial.println("Wrong definition for this data.");
  if(!bfm.set(1,SNRTPIN,20)) Serial.println("Wrong definition for this data.");
  if(!bfm.set(1,SNROFFSET,-280)) Serial.println("Wrong definition for this data.");
  if(!bfm.set(3,AINPIN,4)) Serial.println("Wrong definition for this data.");
  if(!bfm.set(4,ONOFFPIN,37)) Serial.println("Wrong definition for this data.");
  if(!bfm.set(5,SNROFFSET,-1010)) Serial.println("Wrong definition for this data.");
  
  // get() returns 0 on error (check DBERROR output if enabled).
  Serial.println(bfm.get(0,ONOFFPIN));
  Serial.println(bfm.get(1,SNRTPIN));
  Serial.println(bfm.get(0,ONOFFACTLOW));
  Serial.println(bfm.get(1,SNROFFSET));
  Serial.println(bfm.get(3,AINPIN));

  // Test re-assignment/re-packing functionality
  bfm.dataDel(1); // delete sonar#1
  Serial.println(bfm.get(0,ONOFFPIN));
  Serial.println(bfm.get(1,SNRTPIN));
  Serial.println(bfm.get(0,ONOFFACTLOW));
  Serial.println(bfm.get(1,SNROFFSET));

  bfm.dataDef(DTONOFF,1); // re-assign as OnOff
  bfm.set(1,0,0,18);
  Serial.println(bfm.get(1,0,0)); // Check retention
  bfm.set(1,0,0,5);

  Serial.println(bfm.dataDef(1)); // Check (1) is now assigned DTONOFF=0
  Serial.println(bfm.get(4,ONOFFPIN));
  Serial.println(bfm.get(5,SNROFFSET));
}

void loop() {
  // put your main code here, to run repeatedly:

}
