#!/usr/bin/env node
const fs = require("fs"); //Load the filesystem module
const { execSync } = require("child_process");

const package = "package_lgt8fx_index.json";
const folder = "lgt8f";

const json = JSON.parse(fs.readFileSync(package));
const { platforms } = json.packages[0];
// The new version: the one given (`node make.js 3.0.0`; the workflow passes
// its "version" input), else the last one with patch + 1.
const parse = (v) => v.split(".").map(Number);
const last = parse(platforms[0].version);
const wanted = (process.argv[2] || "").trim();
let newVersion;
if (wanted) {
  if (!/^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)$/.test(wanted)) {
    throw new Error(`version must be MAJOR.MINOR.PATCH, got "${wanted}"`);
  }
  const v = parse(wanted);
  const newer = v[0] - last[0] || v[1] - last[1] || v[2] - last[2];
  if (newer <= 0) {
    throw new Error(`${wanted} is not newer than ${platforms[0].version}`);
  }
  newVersion = wanted;
} else {
  newVersion = [last[0], last[1], last[2] + 1].join(".");
}

// Never reuse a version that was released before (a deleted release keeps
// installs out there, which would then look up to date).
if (execSync(`git tag -l v${newVersion}`).toString().trim()) {
  throw new Error(`tag v${newVersion} already exists`);
}

// platform.txt carries the same version as the board index (the IDE shows it).
const platformTxt = `${folder}/platform.txt`;
fs.writeFileSync(
  platformTxt,
  fs
    .readFileSync(platformTxt, "utf8")
    .replace(/^version=.*$/m, `version=${newVersion}`)
);

// The same zip is also the PlatformIO platform (lgt8f/platform.json): give it
// the same version, and regenerate its boards from boards.txt.
const platformJson = `${folder}/platform.json`;
const pio = JSON.parse(fs.readFileSync(platformJson, "utf8"));
pio.version = newVersion;
fs.writeFileSync(platformJson, JSON.stringify(pio, null, 2) + "\n");
require("./platformio-boards.js")();

// The readme's PlatformIO example points to the newest release zip.
fs.writeFileSync(
  "readme.md",
  fs
    .readFileSync("readme.md", "utf8")
    .replace(
      /releases\/download\/v[0-9.]+\/lgt8f-[0-9.]+\.zip/g,
      `releases/download/v${newVersion}/lgt8f-${newVersion}.zip`
    )
);

const archiveFileName = `${folder}-${newVersion}.zip`;
// The zip goes to dist/ (ignored by git): it is uploaded to the GitHub
// release, never committed.
const archivePath = `dist/${archiveFileName}`;
fs.mkdirSync("dist", { recursive: true });
execSync(`zip -r ${archivePath} ${folder}`);
console.warn(`zipped ${archivePath}`);
const size = fs.statSync(archivePath).size.toString();
console.warn(`size ${size}`);
const checksum =
  "SHA-256:" +
  execSync(`shasum -a 256 ${archivePath}`).toString().split(" ")[0];
console.warn(`checksum ${checksum}`);

platforms.unshift({
  name: "LGT8fx Boards",
  architecture: "avr",
  version: newVersion,
  category: "lgt8fx",
  url:
    "https://github.com/dbuezas/lgt8fx/releases/download/v" +
    newVersion +
    "/" +
    archiveFileName,
  archiveFileName,
  checksum,
  size,
  help: {
    online: "https://github.com/dbuezas/LGT8fx/issues",
  },
  // Pin the tools the IDE installs with the core, the same ones as Arduino's
  // own AVR core 1.8.8. Without this, each PC used whatever avr-gcc and
  // avrdude it already had (or none: #312, #329, #332).
  toolsDependencies: [
    { packager: "arduino", name: "avr-gcc", version: "7.3.0-atmel3.6.1-arduino7" },
    { packager: "arduino", name: "avrdude", version: "8.0.0-arduino1" },
    { packager: "arduino", name: "arduinoOTA", version: "1.3.0" },
  ],
  boards: [
    { name: "LGT8F328P-LQFP32 MiniEVB" },
    { name: "LGT8F328P-LQFP48 MiniEVB" },
    { name: "LGT8F328P-LQFP32 wemos-TTGO-XI" },
    { name: "LGT8F328P-SSOP20" },
    { name: "LGT8F328D-LQFP32" },
  ],
});

fs.writeFileSync(package, JSON.stringify(json, 0, 2));
console.log(newVersion);
