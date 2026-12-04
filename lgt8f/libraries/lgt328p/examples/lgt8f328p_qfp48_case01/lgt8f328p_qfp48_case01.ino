void setup() {
  // put your setup code here, to run once:
  pinMode(PIN_PF0, OUTPUT);
  pinMode(PIN_PF1, OUTPUT);
  pinMode(PIN_PF2, OUTPUT);
  pinMode(PIN_PF3, OUTPUT);
  pinMode(PIN_PF4, OUTPUT);
  pinMode(PIN_PF5, OUTPUT);
  pinMode(PIN_PF6, OUTPUT);
  pinMode(PIN_PF7, OUTPUT);    

  pinMode(PIN_PB6, OUTPUT);
  pinMode(PIN_PC7, OUTPUT);
}

void loop() {
  // put your main code here, to run repeatedly:
  digitalToggle(PIN_PB6);
  digitalToggle(PIN_PC7);    
  digitalToggle(PIN_PF0);
  digitalToggle(PIN_PF1);
  digitalToggle(PIN_PF2);
  digitalToggle(PIN_PF3);
  digitalToggle(PIN_PF4);
  digitalToggle(PIN_PF5);
  digitalToggle(PIN_PF6);
  digitalToggle(PIN_PF7);
}
