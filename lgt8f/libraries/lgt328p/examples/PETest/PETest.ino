
void setup() {
  // put your setup code here, to run once:
  pinMode(PIN_PE0, OUTPUT);
  pinMode(PIN_PE1, OUTPUT);
  pinMode(PIN_PE2, OUTPUT);
  pinMode(PIN_PE3, OUTPUT);
  pinMode(PIN_PE4, OUTPUT);
  pinMode(PIN_PE5, OUTPUT);
}

void loop() {
  // put your main code here, to run repeatedly:
  digitalToggle(PIN_PE0);
  digitalToggle(PIN_PE1);
  digitalToggle(PIN_PE2);
  digitalToggle(PIN_PE3);
  digitalToggle(PIN_PE4);
  digitalToggle(PIN_PE5);     
}

