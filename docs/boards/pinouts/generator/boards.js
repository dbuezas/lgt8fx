// Board data for make.js. Each photo is an upright, top-down cutout made by
// warp.swift (docs/boards/photos/, see photos.json): long headers vertical,
// digital pins on the left, USB (or the serial header) at the end. Pin
// positions are pixel coordinates in that photo, measured on the solder holes;
// a header row is given by its first and last hole ("from"/"to") and
// interpolated. Pins: "label:spec[+LED]", where label is the silkscreen text
// and spec is the port pin (PD3), pwr, gnd or nc.
//   mode 'h': label rows beside the pins (horizontal leaders)
//   mode 'v': label rows stacked above/below the board (vertical leaders),
//             starting at y0 (canvas px) and moving away from the board.
// n points from a to b (inclusive).
const line = (a, b, n) => Array.from({ length: n }, (_, i) => [a[0] + (b[0] - a[0]) * i / (n - 1), a[1] + (b[1] - a[1]) * i / (n - 1)]);


module.exports = [
  {
    id: 'ttgo_xi', title: 'Wemos TTGO XI', chip: 'P32', variant: '328P-LQFP32 wemos-TTGO-XI',
    photo: 'photos/ttgo.png', out: 'lgt8f328p_ttgo_xi_pinout.png', scale: 0.8, pos: [570, 40],
    W: 1540, H: 1130, colL: 540, colR: 1030, legend: [12, 785], legendCols: 3, legendW: 440,
    notes: ['Right-row "D0"/"D1" are MOSI/MISO (D11/D12), as the back side says.',
      'The LED is on D12 (LED_BUILTIN = 12). VIO: I/O supply, 5V or 3.3V by solder jumper.'],
    groups: [ // photo px, measured
      { mode: 'h', side: 'L', from: [32, 134], to: [32, 888],
        pins: ['D12:PB4+LED', 'D11:PB3', 'D10:PB2', 'D9:PB1', 'D8:PB0', 'D7:PD7', 'D6:PD6', 'D5:PD5', 'D4:PD4', 'D3:PD3', 'D2:PD2', 'D1:PD1', 'D0:PD0',
          'RST:PC6', 'GND:gnd', '5V:pwr'] },
      { mode: 'h', side: 'R', from: [488, 134.5], to: [488, 889],
        pins: ['A5:PC5', 'A4:PC4', 'A3:PC3', 'A2:PC2', 'A1:PC1', 'A0:PC0', 'REF:PE6', 'SDA:PC4', 'SCL:PC5', 'SWD:PE2', 'D1:PB4+LED', 'D0:PB3',
          'SCK:PB5', 'VIO:pwr', 'SWC:PE0', '3V3:pwr'] },
    ],
  },
  {
    id: 'wavgat', title: 'WAVGAT Pro Mini pseudo-clone (chip marked AVGA328P)', chip: 'P32', variant: '328P-LQFP32',
    photo: 'photos/wavgat.png', out: 'lgt8f328p_wavgat_pro_mini_pinout.png', scale: 0.65, pos: [560, 130],
    W: 1430, H: 1040, colL: 530, colR: 905, legend: [12, 695], legendCols: 3, legendW: 440,
    notes: ['"A8" is printed on the board; it is A6 (PE1) in the core.', 'The L LED is on 13.'],
    groups: [ // photo px = (mm + 0.3) * 25, from the hole fit in photos.json (inner holes: circles on the photo, mapped through it)
      { mode: 'h', side: 'L', from: [31.25, 93], to: [31.25, 791.5],
        pins: ['TXD:PD1', 'RXD:PD0', 'RST:PC6', 'GND:gnd', '2:PD2', '3:PD3', '4:PD4', '5:PD5', '6:PD6', '7:PD7', '8:PB0', '9:PB1'] },
      { mode: 'h', side: 'R', edgeX: 875, fan: 14, // inner A5/A4: leaders pass between the outer holes
        at: [...line([415, 94.5], [415, 793], 12), [349.9, 316.7], [349.3, 378]],
        pins: ['RAW:pwr', 'GND:gnd', 'RST:PC6', 'VCC:pwr', 'A3:PC3', 'A2:PC2', 'A1:PC1', 'A0:PC0', '13:PB5+LED', '12:PB4', '11:PB3', '10:PB2', 'A5:PC5', 'A4:PC4'] },
      { mode: 'v', side: 'L', edge: 'top', y0: 110, col: 'auto', from: [62.75, 31.25], to: [189.75, 31.25],
        pins: ['DTR:nc', 'TXO:PD1', 'RXI:PD0'] },
      { mode: 'v', side: 'R', edge: 'top', y0: 110, col: 'auto', from: [253.25, 31.25], to: [380.25, 31.25],
        pins: ['VCC:pwr', 'GND:gnd', 'GND:gnd'] },
      { mode: 'v', side: 'R', edge: 'bottom', y0: 705, col: 'auto', from: [223.1, 792.5], to: [350.5, 795],
        pins: ['GND:gnd', 'A8:PE1', 'A7:PE3'] },
    ],
  },
  {
    id: 'uno48', title: 'Uno style LQFP48 (Funduino UNO V2, red)', chip: 'P48', variant: '328P-LQFP48 MiniEVB',
    photo: 'photos/uno48.png', out: 'lgt8f328p_uno_qfp48l_pinout.png', scale: 0.95, pos: [590, 330],
    W: 1850, H: 1445, colL: 560, colR: 1345, legend: [1360, 1000], legendCols: 3, legendW: 440,
    notes: ['3-row headers: S = the pin itself, V = VCC, G = GND.', 'SPI: no pin 1 mark; the usual Arduino ICSP order is assumed.'],
    groups: [ // photo px, measured with circles on the cutout: the outer female headers (left: the oval pads beside it)
      { mode: 'h', side: 'L', at: [...line([82.5, 212.5], [82.5, 444.5], 8), ...line([82.5, 495.5], [82.5, 791], 10)],
        pins: ['0:PD0', '1:PD1', '2:PD2', '3:PD3', '4:PD4', '5:PD5', '6:PD6', '7:PD7', '8:PB0', '9:PB1', '10:PB2', '11:PB3', '12:PB4', '13:PB5+LED',
          'GND:gnd', 'AREF:PE6', 'SDA:PC4', 'SCL:PC5'] },
      { mode: 'v', side: 'L', edge: 'top', y0: 310, col: 'auto', from: [70.5, 52.5], to: [364.5, 52.5],
        pins: ['ACOP:AC0P', 'PF7:PF7', 'PF6:PF6', 'PF5:PF5', 'PF4:PF4', 'PF3:PF3', 'PF2:PF2', 'PF1:PF1', 'PB7:PB7', 'PB6:PB6'] },
      { mode: 'v', side: 'R', edge: 'top', y0: 310, col: 'auto', from: [449.5, 43.5], to: [684.5, 43],
        pins: ['PE5:PE5', 'PE4:PE4', 'A11:PE7', 'GND:gnd', 'A9:PF0', 'A8:PC7', 'A7:PE3', 'A6:PE1'] },
      { mode: 'h', side: 'R', at: [...line([694, 202], [694, 368.5], 6), ...line([697.5, 432.4], [698.7, 663], 8)],
        pins: ['A5:PC5', 'A4:PC4', 'A3:PC3', 'A2:PC2', 'A1:PC1', 'A0:PC0', 'Vin:pwr', 'GND:gnd', 'GND:gnd', '+5V:pwr', '3V3:pwr', 'RST:PC6', 'VCC:pwr', 'NC:nc'] },
      { mode: 'grid', title: 'UART', cols: 4, box: [240, 356],
        at: [[138, 169], [173, 169], [205, 169], [237, 169]], pins: ['TXD 1:PD1', 'RXD 0:PD0', 'GND:gnd', 'VCC:pwr'] },
      { mode: 'grid', title: 'SPI', cols: 3, box: [1520, 330],
        at: [[329, 168], [361, 168], [393, 168], [329, 202], [361, 201], [393, 202]], pins: ['VCC:pwr', 'MOSI 11:PB3', 'GND:gnd', 'MISO 12:PB4', 'SCK 13:PB5', 'RST:PC6'] },
      { mode: 'grid', title: 'I2C', cols: 4, box: [1380, 436],
        at: [[530, 172], [565, 172], [598, 172], [632, 172]], pins: ['GND:gnd', 'VCC:pwr', 'SDA A4:PC4', 'SCL A5:PC5'] },
    ],
  },
  {
    id: 'uno32', title: 'Uno style LQFP32 (keyes, red, 3-row headers)', chip: 'P32', variant: '328P-LQFP32',
    photo: 'photos/uno_keyes.png', out: 'lgt8f328p_uno_qfp32l_pinout.png', scale: 0.625, pos: [610, 140],
    W: 1640, H: 1080, colL: 575, colR: 1080, legend: [1090, 700], legendCols: 3, legendW: 440,
    notes: ['3-row headers: S = the pin itself, VCC, GND.', 'B6/B7 (PB6/PB7) have no Arduino pin number in the 32-pin variants.',
      'The 5V / 3.3V pads select VCC (solder jumper).'],
    groups: [ // photo px, measured: the tip of the S (signal) pin of each header (the pins lean in the photo)
      { mode: 'h', side: 'L', at: [[123.1, 198.4], [122.7, 246.3], [120.6, 296.1], [119.6, 349.6], [119.6, 398.2], [118.2, 449.2], [118.8, 501.7], [119.3, 550.8], [117.5, 600.9], [118.9, 653.6], [117.6, 705.5], [117.3, 754.3], [116.9, 807.5], [116.1, 858.0]],
        pins: ['RX0:PD0', 'TX1:PD1', 'D2:PD2', 'D3:PD3', 'D4:PD4', 'D5:PD5', 'D6:PD6', 'D7:PD7', 'D8:PB0', 'D9:PB1', 'D10:PB2', 'D11:PB3', 'D12:PB4', 'D13:PB5+LED'] },
      { mode: 'v', side: 'L', edge: 'top', y0: 125, col: 'auto', at: [[189.0, 135.7], [238.4, 134.7], [287.9, 137.1], [339.4, 134.5]],
        pins: ['B7:PB7', 'B6:PB6', 'AREF:PE6', 'E5:PE5'] },
      { mode: 'v', side: 'R', edge: 'top', y0: 125, col: 'auto', at: [[392.1, 136.8], [440.6, 134.4], [491.6, 136.0]],
        pins: ['E4:PE4', 'E1:PE1', 'E3:PE3'] },
      { mode: 'h', side: 'R', at: [[558.4, 195.0], [555.2, 245.4], [556.0, 295.0], [555.1, 347.2], [556.4, 397.0], [555.2, 447.9], [548, 552.7], [547.3, 603.6], [545.6, 654.5], [552.1, 712.2], [557.9, 762.0], [558.2, 813.6]],
        pins: ['A5:PC5', 'A4:PC4', 'A3:PC3', 'A2:PC2', 'A1:PC1', 'A0:PC0', 'SWD:PE2', 'SWC:PE0', 'RST:PC6', 'GND:gnd', '5V:pwr', '3.3V:pwr'] },
    ],
  },
  {
    id: 'larduino', title: 'LARDUINO Uno (LGT8F328D)', chip: 'D32', variant: '328D (rare)',
    photo: 'photos/larduino.png', out: 'lgt8f328d_larduino_uno_pinout.png', scale: 1.05, pos: [460, 150],
    W: 1800, H: 1140, colL: 430, colR: 1235, legend: [1270, 735], legendCols: 3, legendW: 440,
    notes: ['"25" is PE5: pin 26 in this core (25 in the old Larduino numbering).',
      'Both rows of the 25/24/A7/A6 header carry the same signal.',
      'ICSP: the usual Arduino order is assumed (triangle = pin 1).'],
    groups: [ // photo px = (mm + 0.5) * 12, from the hole fit in photos.json: the solder holes beside the female headers
      { mode: 'h', side: 'L', at: [...line([70, 70], [70, 283.3], 8), ...line([67.8, 335.5], [67.8, 609.8], 10)],
        pins: ['Rx←0:PD0', 'Tx→1:PD1', '2:PD2', '~3:PD3', 'DAC→4:PD4', '~5:PD5', '~6:PD6', '7:PD7', '8:PB0', '~9:PB1', '~10:PB2', '~11:PB3', '12:PB4', '13:PB5+LED',
          'GND:gnd', 'AREF:PE6', 'SDA:PC4', 'SCL:PC5'] },
      { mode: 'v', side: 'R', edge: 'top', y0: 128, col: 'auto', from: [413.5, 29.5], to: [505, 29.5],
        pins: ['25:PE5', '24:PE4', 'A7:PE3', 'A6:PE1'] },
      { mode: 'grid', title: 'UART / I2C block', cols: 2, box: [250, 12],
        at: [[445, 127], [478, 127], [445, 157.5], [478, 157.5], [445, 188], [478, 188], [444, 218.5], [477, 218.5]],
        pins: ['GND:gnd', 'GND:gnd', '5V:pwr', '5V:pwr', 'RX 0:PD0', 'SDA A4:PC4', 'TX 1:PD1', 'SCL A5:PC5'] },
      { mode: 'grid', title: 'ICSP', cols: 3, box: [500, 12], mark: 3, // pin tips
        at: [[300, 19], [335.5, 19], [366, 19], [300, 50.5], [336, 50.5], [366, 50.5]],
        pins: ['VCC:pwr', 'MOSI 11:PB3', 'GND:gnd', 'MISO 12:PB4', 'SCK 13:PB5', 'RST:PC6'] },
      { mode: 'h', side: 'R', at: [...line([594.1, 61.8], [594.1, 214.2], 6), ...line([596.5, 273.6], [596.5, 487], 8)],
        pins: ['A5:PC5', 'A4:PC4', 'A3:PC3', 'A2:PC2', 'A1:PC1', 'A0:PC0', 'VIN:pwr', 'GND:gnd', 'GND:gnd', '5V:pwr', '3V3:pwr', 'RST:PC6', '5V:pwr', '3V3:pwr'] },
    ],
  },
  {
    id: 'uno_blue', title: 'Uno style (blue, LGT8F328 UNO R3)', chip: 'P32', variant: '328P-LQFP32',
    photo: 'photos/uno_blue.png', out: 'lgt8f328p_uno_blue_pinout.png', scale: 0.8, pos: [590, 200],
    W: 1840, H: 1248, colL: 560, colR: 1330, legend: [12, 880], legendCols: 3, legendW: 440,
    notes: ['ICSP: the usual Arduino order is assumed (triangle = pin 1).', 'L LED on 13, 16 MHz crystal on PB6/PB7.'],
    groups: [ // photo px = (mm + 3) * 15, from the hole fit in photos.json (the clone does not follow the Uno R3 hole plan)
      { mode: 'h', side: 'L', at: [...line([138.9, 122.3], [138.9, 388.9], 8), ...line([140.7, 445.7], [140.7, 788.6], 10)],
        pins: ['RX←0:PD0', 'TX→1:PD1', '2:PD2', '~3:PD3', '4:PD4', '~5:PD5', '~6:PD6', '7:PD7', '8:PB0', '~9:PB1', '~10:PB2', '~11:PB3', '12:PB4', '13:PB5+LED',
          'GND:gnd', 'A10/REF:PE6', 'SDA:PC4', 'SCL:PC5'] },
      { mode: 'h', side: 'R', at: [[650.4, 71.9], [650.4, 110], ...line([742.8, 125.3], [742.8, 315.8], 6), ...line([743.9, 388.1], [743.9, 616.7], 7)],
        pins: ['A7:PE3', 'A6:PE1', 'A5:PC5', 'A4:PC4', 'A3:PC3', 'A2:PC2', 'A1:PC1', 'A0:PC0', 'VIN:pwr', 'GND:gnd', 'GND:gnd', '5V:pwr', '3V3:pwr', 'RESET:PC6', 'IOREF:pwr'] },
      { mode: 'grid', title: 'UART / I2C block', cols: 3, box: [960, 16],
        at: [[534, 72], [573, 72], [611, 72], [534, 110.5], [573, 110.5], [611, 110.5], [534, 148.5], [573, 148.5], [611, 148.5], [534, 187], [573, 187], [611, 187]],
        pins: ['GND:gnd', 'GND:gnd', 'GND:gnd', '5V:pwr', '5V:pwr', 'GND:gnd', 'TX 1:PD1', 'SDA A4:PC4', '3V3:pwr', 'RX 0:PD0', 'SCL A5:PC5', '3V3:pwr'] },
      { mode: 'grid', title: 'ICSP', cols: 3, box: [640, 40], mark: 3, // pin tips (top row) and leg bends (bottom row)
        at: [[373, 92], [413, 92], [458, 92], [383, 162], [420, 162], [463, 162]],
        pins: ['VCC:pwr', 'MOSI 11:PB3', 'GND:gnd', 'MISO 12:PB4', 'SCK 13:PB5', 'RST:PC6'] },
    ],
  },
];
