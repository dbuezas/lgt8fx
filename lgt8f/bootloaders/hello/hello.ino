// Blinks the LED on D13 and prints "Hello World" once a second (9600 baud).
void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  Serial.begin(9600);
}

void loop() {
  digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
  Serial.println("Hello World");
  delay(1000);
}
