// Measures the supply voltage (VCC) without the ADC, and warns when it is low.
// AC1 compares VCC / 5 (the internal divider) with the internal DAC, which
// uses the 1.024 V reference: the DAC level where the output flips gives VCC.
// Nothing to connect. 115200 baud.
#include <lgt_comparator.h>

const float LOW_VOLTS = 3.3;  // warn below this

// VCC from a sweep of the DAC: VCC / 5 = 1.024 V * (level + 1) / 256.
// Works up to 5 * 1.024 = 5.12 V.
float supplyVolts() {
  for (int level = 0; level < 256; level++) {
    comparatorDac(level, DAC_REF_INTERNAL);
    delayMicroseconds(20);
    if (Comparator1.read()) return 5 * 1.024 * (level + 1) / 256;
  }
  return 5 * 1.024;  // at least
}

void setup() {
  Serial.begin(115200);
  analogReference(INTERNAL1V024);  // turns the 1.024 V reference on
  comparatorDivider(DIVIDER_VCC);
  Comparator1.begin(AC_PLUS_DAC, AC1_MINUS_DIVIDER);
}

void loop() {
  float v = supplyVolts();
  Serial.print(F("VCC: "));
  Serial.print(v, 2);
  Serial.println(v < LOW_VOLTS ? F(" V  LOW!") : F(" V"));
  delay(1000);
}
