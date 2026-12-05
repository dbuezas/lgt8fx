/*
  pins_arduino.h - Pin definition functions for Arduino
  Part of Arduino - http://www.arduino.cc/

  Copyright (c) 2007 David A. Mellis

  This library is free software; you can redistribute it and/or
  modify it under the terms of the GNU Lesser General Public
  License as published by the Free Software Foundation; either
  version 2.1 of the License, or (at your option) any later version.

  This library is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
  Lesser General Public License for more details.

  You should have received a copy of the GNU Lesser General
  Public License along with this library; if not, write to the
  Free Software Foundation, Inc., 59 Temple Place, Suite 330,
  Boston, MA  02111-1307  USA

  $Id: wiring.h 249 2007-02-03 16:52:51Z mellis $
*/

#ifndef __LGT8FX8E__
#define	__LGT8FX8E__

#ifndef	__LGT8F__
#define __LGT8F__
#endif

#include "lgtx8e.h"
#ifndef __LGT8F_SSOP20__
#define __LGT8F_SSOP20__
#endif

// The SSOP20 328D bonds out neither DAO0 (PD4) nor DAO1 (PE5): it has no
// DAC output pin. These keep the same numbers as the QFP32 328D.
static const uint8_t DAC0 = 4;
static const uint8_t DAC1 = 26; // PE5 (DAO1), not bonded on SSOP20

#include "../standard/pins_arduino.h"
#undef NUM_ANALOG_INPUTS
#define NUM_ANALOG_INPUTS           8

#endif
