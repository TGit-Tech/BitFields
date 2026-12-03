#include <BFMemMgr.h>

BFMemMgr bfm(0,SETG_ENDADDR);

void setup() {
  Serial.begin(115200);
  // put your setup code here, to run once:
  InitRAMMem();
  int bfOnOff[] = {6,1,1,6,1,1};
  int bfAnother[] = {6,6,6};

  bfm.datasetID(0,bfOnOff);
  bfm.setValue(0, 33);
  bfm.setValue(1, true);
  bfm.setValue(2, false);
  bfm.setValue(3, 22);

  Serial.println(bfm.getValue(0));
  Serial.println(bfm.getValue(1));
  Serial.println(bfm.getValue(2));
  Serial.println(bfm.getValue(3));

  
  bfm.datasetID(1, bfAnother);
  bfm.setValue(0, 1);
  bfm.setValue(1, 2);
  bfm.setValue(2, 3);

  bfm.datasetID(0,bfOnOff);
  Serial.println(bfm.getValue(0));
  Serial.println(bfm.getValue(1));
  Serial.println(bfm.getValue(2));
  Serial.println(bfm.getValue(3));

  bfm.datasetID(1, bfAnother);
  Serial.println(bfm.getValue(0));
  Serial.println(bfm.getValue(1));
  Serial.println(bfm.getValue(2));
  
}

void loop() {
  // put your main code here, to run repeatedly:

}
