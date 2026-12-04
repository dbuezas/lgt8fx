#!/usr/bin/env node
const fs = require("fs"); //Load the filesystem module
const { execSync } = require("child_process");

const package = "package_lgt8fx_index.json";
const folder = "lgt8f";

const json = JSON.parse(fs.readFileSync(package));
const { platforms } = json.packages[0];
const [major, minor, patch] = platforms[0].version.split(".");

const newVersion = [major, minor, parseFloat(patch) + 1].join(".");

// platform.txt carries the same version as the board index (the IDE shows it).
const platformTxt = `${folder}/platform.txt`;
fs.writeFileSync(
  platformTxt,
  fs
    .readFileSync(platformTxt, "utf8")
    .replace(/^version=.*$/m, `version=${newVersion}`)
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
