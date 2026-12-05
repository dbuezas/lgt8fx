// Per-pin functions of the LGT8F328P and LGT8F328D, keyed by port pin.
// Sources: LGT8FX8P databook v1.0.5 (pin tables, "Port x Alternate Function",
// high-current HDR table), LGT8FX8D databook v1.0.5, and wollewald's pinouts
// in docs/boards. Arduino pin numbers come from lgt8f/variants/standard/pins_arduino.h.
//
// Each function is [category, text]. Categories: tim (timer/PWM/clock),
// int (external interrupt), ser (serial), spi, i2c, ana (analog), sys (reset,
// SWD debug, crystal), hc (80 mA high-current output), pwr, gnd, led.
// A "*" marks an alternative (remapped) output.

// LGT8F328P functions as on the QFP48 package (every I/O on its own pin).
const P = {
  PB0: [['tim', 'ICP1'], ['tim', 'CLKO']],
  PB1: [['tim', 'OC1A'], ['spi', 'SS*']], // PMX0.SSB1
  PB2: [['tim', 'OC1B'], ['spi', 'SS']],
  PB3: [['tim', 'OC2A'], ['spi', 'MOSI']],
  PB4: [['spi', 'MISO']],
  PB5: [['ana', 'AC1P'], ['spi', 'SCK']],
  PB6: [['sys', 'XTAL']],
  PB7: [['sys', 'XTAL']],
  PC0: [['tim', 'OC0A*'], ['ana', 'ADC0'], ['ana', 'APP0']],
  PC1: [['ana', 'ADC1'], ['ana', 'APP1']],
  PC2: [['ana', 'ADC2'], ['ana', 'APN0']],
  PC3: [['ana', 'ADC3'], ['ana', 'APN1']],
  PC4: [['ana', 'ADC4'], ['i2c', 'SDA']],
  PC5: [['ana', 'ADC5'], ['i2c', 'SCL']],
  PC6: [['sys', 'RST']],
  PC7: [['ana', 'ADC8'], ['ana', 'APN2']],
  PD0: [['ser', 'RX']],
  PD1: [['ser', 'TX']],
  PD2: [['int', 'INT0'], ['ana', 'AC0O']],
  PD3: [['int', 'INT1'], ['tim', 'OC2B']],
  PD4: [['tim', 'T0'], ['ana', 'DAC0'], ['ser', 'XCK']],
  PD5: [['tim', 'OC0B'], ['tim', 'T1'], ['ser', 'RXalt'], ['hc', '80mA']],
  PD6: [['tim', 'OC0A'], ['ser', 'TXalt'], ['hc', '80mA']],
  PD7: [['ana', 'ACXN']],
  PE0: [['sys', 'SWC'], ['ana', 'APN4']],
  PE1: [['ana', 'ADC6'], ['ana', 'ACXP']],
  PE2: [['sys', 'SWD']],
  PE3: [['ana', 'ADC7'], ['ana', 'AC1N']],
  PE4: [['tim', 'OC0A*']],
  PE5: [['tim', 'CLKO*'], ['ana', 'AC1O']], // copy of PB0/CLKO
  PE6: [['ana', 'ADC10'], ['ana', 'AVREF']],
  PE7: [['ana', 'ADC11']],
  PF0: [['ana', 'ADC9'], ['ana', 'APN3']],
  PF1: [['tim', 'OC3A'], ['hc', '80mA']],
  PF2: [['tim', 'OC3B'], ['hc', '80mA']],
  PF3: [['tim', 'OC3C'], ['tim', 'OC0B*']],
  PF4: [['tim', 'OC1B*'], ['tim', 'ICP3'], ['hc', '80mA']],
  PF5: [['tim', 'OC1A*'], ['hc', '80mA']],
  PF6: [['tim', 'OC2A*'], ['tim', 'T3']],
  PF7: [['tim', 'OC2B*']],
  AC0P: [['ana', 'AC0P'], ['tim', 'OC3A*']], // QFP48 only: own pin, not a GPIO
};

// QFP32: some QFP48 I/Os are bonded together on one package pin.
const P32 = {
  ...P,
  PD1: [['tim', 'OC3A'], ['ser', 'TX'], ['hc', '80mA']], // + PF1
  PD2: [['int', 'INT0'], ['tim', 'OC3B'], ['ana', 'AC0O'], ['hc', '80mA']], // + PF2
  PD6: [['tim', 'OC0A'], ['tim', 'OC3A*'], ['ana', 'AC0P'], ['ser', 'TXalt'], ['hc', '80mA']], // + AC0P
  PE4: [['tim', 'OC0A*'], ['tim', 'OC1B*'], ['tim', 'ICP3'], ['hc', '80mA']], // + PF4
  PE5: [['tim', 'CLKO*'], ['tim', 'OC1A*'], ['ana', 'AC1O'], ['hc', '80mA']], // + PF5
};

// LGT8F328D (LGT8FX8D databook): no Timer 3, no high-current pins.
const D32 = {
  PB0: [['tim', 'ICP1'], ['tim', 'CLKO*']],
  PB1: [['tim', 'OC1A'], ['spi', 'SS*']],
  PB2: [['tim', 'OC1B'], ['spi', 'SS']],
  PB3: [['tim', 'OC2A'], ['spi', 'MOSI']],
  PB4: [['spi', 'MISO']],
  PB5: [['spi', 'SCK']],
  PB6: [['sys', 'XTAL']],
  PB7: [['sys', 'XTAL']],
  PC0: [['tim', 'OC0A*'], ['ana', 'ADC0']],
  PC1: [['ana', 'ADC1']],
  PC2: [['ana', 'ADC2']],
  PC3: [['ana', 'ADC3']],
  PC4: [['ana', 'ADC4'], ['i2c', 'SDA']],
  PC5: [['ana', 'ADC5'], ['i2c', 'SCL']],
  PC6: [['sys', 'RST']],
  PD0: [['ser', 'RX']],
  PD1: [['ser', 'TX']],
  PD2: [['int', 'INT0']],
  PD3: [['int', 'INT1'], ['tim', 'OC2B']],
  PD4: [['tim', 'T0'], ['ana', 'DAC0'], ['ser', 'XCK']],
  PD5: [['tim', 'OC0B'], ['tim', 'T1'], ['ser', 'RXalt']],
  PD6: [['tim', 'OC0A'], ['ana', 'AIN0'], ['ser', 'TXalt']],
  PD7: [['tim', 'OC2B*'], ['ana', 'AIN1']],
  PE0: [['sys', 'SWC']],
  PE1: [['ana', 'ADC6'], ['ana', 'AIN2']],
  PE2: [['sys', 'SWD']],
  PE3: [['ana', 'ADC7'], ['ana', 'AIN3']],
  PE4: [['tim', 'OC0A*']],
  PE5: [['tim', 'CLKO'], ['ana', 'DAC1']],
  PE6: [['ana', 'AVREF']],
};

// Pin change interrupt number of a port pin (the same on P and D).
function pcint(port) {
  const base = { B: 0, C: 8, D: 16, E: 24, F: 32 }[port[1]];
  return base === undefined ? null : 'PCINT' + (base + Number(port[2]));
}

// Arduino pin numbers (lgt8f/variants/standard/pins_arduino.h).
const NUM32 = { // modelP, modelP-wemos-TTGO-XI and modelD (328D)
  PD0: 0, PD1: 1, PD2: 2, PD3: 3, PD4: 4, PD5: 5, PD6: 6, PD7: 7,
  PB0: 8, PB1: 9, PB2: 10, PB3: 11, PB4: 12, PB5: 13,
  PC0: 14, PC1: 15, PC2: 16, PC3: 17, PC4: 18, PC5: 19,
  PE1: 20, PE3: 21, PE0: 22, PE2: 23, PE4: 24, PE6: 25, PE5: 26, PC6: 27,
};
const NUM48 = { // modelP48
  PD0: 0, PD1: 1, PD2: 2, PD3: 3, PD4: 4, PD5: 5, PD6: 6, PD7: 7,
  PB0: 8, PB1: 9, PB2: 10, PB3: 11, PB4: 12, PB5: 13,
  PC0: 14, PC1: 15, PC2: 16, PC3: 17, PC4: 18, PC5: 19,
  PE1: 20, PE3: 21, PB6: 22, PC7: 23, PF0: 24, PE6: 25, PE7: 26, PB7: 27, PC6: 28,
  PE0: 29, PE2: 30, PE4: 31, PE5: 32,
  PF1: 33, PF2: 34, PF3: 35, PF4: 36, PF5: 37, PF6: 38, PF7: 39,
};

// digitalPinHasPWM() of each variant (the "~" after the pin name).
const CHIPS = {
  P32: { name: 'LGT8F328P-LQFP32', funcs: P32, num: NUM32, pwm: [1, 2, 3, 5, 6, 9, 10, 11] },
  P48: { name: 'LGT8F328P-LQFP48', funcs: P, num: NUM48, pwm: [3, 5, 6, 9, 10, 11, 33, 34, 35] },
  // The core lists D1/D2 as PWM for modelD too (Timer 3), but the 328D has no Timer 3.
  D32: { name: 'LGT8F328D-LQFP32', funcs: D32, num: NUM32, pwm: [3, 5, 6, 9, 10, 11] },
};

module.exports = { CHIPS, pcint };
