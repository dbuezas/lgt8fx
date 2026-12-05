// The accumulator keeps a 32-bit sum inside the accelerator: lgt_mac(a, b)
// adds a * b to it, without reading it back each time. Two uses, with the
// pairs computed on the fly (115200 baud):
//  1. Noise of A0 (standard deviation): from the sum of the samples and the
//     sum of their squares.
//  2. A PID controller: Kp * error + Ki * integral + Kd * change, in one sum.
#include <lgt_math.h>

// 1. Standard deviation of 256 samples of A0. Each sample is taken relative
//    to the first one, so the sums stay small and exact; the last step uses
//    float so that cutting the mean to a whole number adds no error.
float noiseA0() {
  int16_t first = analogRead(A0);
  int32_t sum = 0;
  lgt_mac_begin();
  for (uint16_t i = 0; i < 256; i++) {
    int16_t x = analogRead(A0) - first;   // -1023..1023 with the default 10 bits
    sum += x;
    lgt_mac(x, x);                        // sum of squares += x * x (at most 256 * 1023^2: fits)
  }
  float mean = sum / 256.0;
  float variance = lgt_mac_result() / 256.0 - mean * mean;
  return sqrt(variance);
}

// 2. PID with gains in 1/256 units (fixed point: 256 means 1.0).
const int16_t Kp = 300, Ki = 40, Kd = 100;
int16_t integral = 0, lastError = 0;

int16_t pid(int16_t setpoint, int16_t measured) {
  int16_t error = setpoint - measured;
  integral = constrain(integral + error, -4000, 4000);
  lgt_mac_begin();
  lgt_mac(Kp, error);
  lgt_mac(Ki, integral);
  lgt_mac(Kd, error - lastError);
  lastError = error;
  return lgt_mac_result() / 256;
}

void setup() {
  Serial.begin(115200);
}

void loop() {
  Serial.print(F("A0 noise: "));
  Serial.println(noiseA0());
  // A made-up system that moves 1/8 of the way toward the PID output.
  static int16_t position = 0;
  position += (pid(500, position) - position) / 8;
  Serial.print(F("PID position (goes to 500): "));
  Serial.println(position);
  delay(200);
}
