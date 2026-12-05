// The divider works on its own for 8 CPU cycles: start a division, do other
// work, then take the result (115200 baud).
#include <lgt_math.h>

volatile uint32_t other;

void setup() {
  Serial.begin(115200);
  uint32_t n = 1000000; uint16_t d = 7;
  if (lgt_div_fits(n, d)) {   // n below 2^31 and d not 0
    lgt_div_start(n, d);
    other = millis() * 3;     // any code runs here meanwhile
    uint32_t q = lgt_div_result();
    Serial.print(n); Serial.print(F(" / ")); Serial.print(d); Serial.print(F(" = ")); Serial.println(q);
    uint16_t rem;
    lgt_divmod_start(n, d);   // the same with the remainder
    other = millis() * 5;
    q = lgt_divmod_result(&rem);
    Serial.print(F("remainder ")); Serial.println(rem);
  }
}

void loop() {}
