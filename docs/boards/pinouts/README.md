Created with https://github.com/stevenj/GenPinoutSVG

## generator/

The pinouts of the WAVGAT Pro Mini, Wemos TTGO XI, the Uno style boards and the
LARDUINO Uno in docs/boards are made with the generator in `generator/`, in the
style of wollewald's pinouts (and with his per-pin data). All boards stand the
same way: long headers vertical, digital pins on the left, USB at the bottom
(Pro Mini style boards: serial header at the top).

- `warp.swift` + `photos.json`: turns a board photo into an upright, top-down
  cutout in docs/boards/photos/ (macOS). The perspective is fitted through solder
  holes measured in the photo, so the hole rows come out straight and on the
  2.54 mm grid; the outline is drawn as polygons in board mm (or found by Vision).
  The head of `warp.swift` explains every field.
- `pinfuncs.js`: the functions of every port pin of the LGT8F328P (QFP48 and QFP32)
  and LGT8F328D, and the Arduino pin numbers of the variants.
- `boards.js`: one entry per board: cutout photo, scale and position, pin positions
  in the photo, the silkscreen label and port pin of each header pin, and the layout.
  Headers in the middle of the board (UART / I2C blocks, ICSP) are `mode: 'grid'`
  groups: a small table beside the board with the pins in the same rows and columns
  as on the board, one line to the header and a dot in every hole.
- `make.js`: builds an HTML page per board, renders it with headless Chrome and
  writes the PNG to docs/boards. It stops with an error if a label row or the
  legend would cover the photo.
- `pngq.js`: reduces a PNG to 256 colors (alpha kept); used by both scripts.

Run them with [bun](https://bun.sh) and Google Chrome installed (`make.js` also runs
with node; `warp.swift` calls bun for `pngq.js`):

```sh
cd docs/boards/pinouts/generator
swift -O warp.swift photos.json                  # all cutouts (-O: 13 s instead of 80)
swift -O warp.swift photos.json photos/ttgo.png  # one cutout
bun make.js            # all pinouts
bun make.js uno_blue   # one pinout
bun make.js uno_blue --debug  # big green dots on the pins, no PNG written
```

Set `CHROME` if Chrome is not in /Applications.

To add a board:

1. Measure solder holes in the source photo: draw a circle the size of the hole's
   ring on each one and move it until it sits exactly on the ring (eye estimates of
   a centre are often 2-4 px off; a matching circle is not). The first and last
   hole of every header is enough, more is better.
2. Add a `photos.json` entry with those holes as `points` (`[mm x, mm y, photo x,
   photo y]`, mm on the 2.54 mm grid in the board's own frame: long headers
   vertical, digital pins on the left), the board size in mm and the margins. Run
   `warp.swift`: it prints how far the holes are from the fitted grid (well under
   1 mm, i.e. a few photo px). If the photo itself is bent (lens, scan), add
   `"poly": 3` or 4 and holes or edge points near the board ends.
3. Look at the cutout, measure the board edges, move the mm frame so the board's
   top-left corner is (0, 0) and draw the outline in `add`. Check every edge up
   close on a coloured background.
4. Copy an entry in `boards.js`. The pin positions are (mm + left margin) × px per
   mm, from the same grid; check them with circles on the cutout and with
   `make.js --debug`.
