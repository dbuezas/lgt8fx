#!/usr/bin/env node
// Writes the PlatformIO board files (lgt8f/boards/*.json) from lgt8f/boards.txt,
// so both IDEs build with the same settings. Run it by hand after changing
// boards.txt (`node platformio-boards.js`); make.js also runs it on each release.
const fs = require("fs");
const path = require("path");

const folder = path.join(__dirname, "lgt8f");

// PlatformIO board id for each "Variant" menu entry. The ids are the ones the
// old darkautism/pio-lgt8fx platform used, so its projects only need a new
// `platform =` line.
const ids = {
  modelP: "LGT8F328P",
  modelP48: "lgt8f328p-LQFP48",
  "modelP-wemos-TTGO-XI": "lgt8f328p-wemos-TTGO-XI",
  modelP_SSOP20: "LGT8F328P-SSOP20",
  modelD: "lgt8f328d",
};

function readBoardsTxt() {
  const props = {};
  for (const line of fs.readFileSync(path.join(folder, "boards.txt"), "utf8").split("\n")) {
    const m = line.match(/^\s*([^#=\s][^=]*?)\s*=\s*(.*?)\s*$/);
    if (m) props[m[1]] = m[2];
  }
  return props;
}

// The first entry of a menu is the default the Arduino IDE picks.
function menuDefault(props, board, menu, key) {
  const prefix = `${board}.menu.${menu}.`;
  const first = Object.keys(props).find((k) => k.startsWith(prefix) && k.endsWith(`.${key}`));
  return props[first];
}

function generate() {
  const props = readBoardsTxt();
  const board = "328";
  const get = (key) => props[`${board}.${key}`];
  const fOsc = menuDefault(props, board, "clock_source", "build.f_osc");
  const fDiv = Number(menuDefault(props, board, "clock_div", "build.f_div"));
  const outDir = path.join(folder, "boards");
  fs.rmSync(outDir, { recursive: true, force: true });
  fs.mkdirSync(outDir);

  for (const [variant, id] of Object.entries(ids)) {
    const v = (key) => props[`${board}.menu.variant.${variant}.${key}`];
    if (!v("build.variant")) throw new Error(`boards.txt has no variant ${variant}`);
    const json = {
      build: {
        core: get("build.core"),
        mcu: get("build.mcu"),
        board: get("build.board"),
        variant: v("build.variant"),
        clock_source: menuDefault(props, board, "clock_source", "build.clock_source"),
        f_osc: fOsc,
        f_cpu: `${parseInt(fOsc) / fDiv}L`,
      },
      // the default E2PROM size: no suffix
      bootloader: { file: v("bootloader.file").replace("{bootloader.e2prom_suffix}", "") },
      frameworks: ["arduino"],
      name: `LGT8F${props[`${board}.menu.variant.${variant}`]}`,
      upload: {
        maximum_ram_size: Number(get("upload.maximum_data_size")),
        maximum_size: Number(get("upload.maximum_size")),
        protocol: get("upload.protocol"),
        require_upload_port: true,
        speed: Number(menuDefault(props, board, "upload_speed", "upload.speed")),
      },
      url: "https://github.com/dbuezas/lgt8fx",
      vendor: "LogicGreen",
    };
    fs.writeFileSync(path.join(outDir, `${id}.json`), JSON.stringify(json, null, 2) + "\n");
  }
}

module.exports = generate;
if (require.main === module) generate();
