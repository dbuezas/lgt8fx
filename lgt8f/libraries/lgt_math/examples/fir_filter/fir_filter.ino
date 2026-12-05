// Smooths analogRead(A0) with a 16-tap FIR filter: each output is the sum of
// the last 16 samples times a weight. lgt_dot() does the 16 multiplications
// and additions. Open the Serial Plotter (115200 baud) and touch A0.
#include <lgt_math.h>

#define TAPS 16
// Weights (a bell shape), sum = 1024.
const int16_t weights[TAPS] = {6, 18, 34, 52, 70, 88, 108, 136, 136, 108, 88, 70, 52, 34, 18, 6};
// The last TAPS samples, newest at the end.
int16_t samples[TAPS];

void setup() {
  Serial.begin(115200);
}

void loop() {
  memmove(samples, samples + 1, (TAPS - 1) * sizeof(samples[0]));
  samples[TAPS - 1] = analogRead(A0);
  int32_t sum = lgt_dot(weights, samples, TAPS);
  Serial.print(samples[TAPS - 1]);
  Serial.print(' ');
  Serial.println(sum / 1024);
  delay(5);
}
