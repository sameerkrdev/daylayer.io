#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-or-later
// Makes the two packages of extensions/browser: one for Chromium browsers and one for Firefox, as
// folders and .zip files. Usage: scripts/package-browser-extension.mjs <folder that does not exist>
// It publishes nothing. extensions/browser itself also loads in both, with a warning about the
// manifest keys of the other.
import { execFileSync } from "node:child_process";
import { cpSync, existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const target = process.argv[2] && resolve(process.argv[2]);
if (!target || existsSync(target)) {
    console.error("Give a folder that does not exist yet.");
    process.exit(2);
}
const source = fileURLToPath(new URL("../extensions/browser", import.meta.url));
const manifest = JSON.parse(readFileSync(join(source, "manifest.json"), "utf8"));
const { service_worker, scripts, type } = manifest.background;
const { browser_specific_settings, key, minimum_chrome_version, ...shared } = manifest;
const packages = {
    chromium: { ...shared, key, minimum_chrome_version, background: { service_worker, type } },
    firefox: { ...shared, browser_specific_settings, background: { scripts, type } },
};
for (const [name, content] of Object.entries(packages)) {
    const folder = join(target, name);
    mkdirSync(folder, { recursive: true });
    cpSync(source, folder, { recursive: true });
    writeFileSync(join(folder, "manifest.json"), `${JSON.stringify(content, null, 4)}\n`);
    execFileSync("zip", ["-q", "-r", "-X", join(target, `daylayer-${name}-${manifest.version}.zip`), "."], { cwd: folder });
    console.log(folder);
}
