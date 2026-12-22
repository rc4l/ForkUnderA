#!/usr/bin/env node
// [rc4l] Readies a release's browser build for the launch workflow's choice of place: the page staged into work/site, and work/wrangler.json to deploy it with.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { launchTarget, readConfig, siteUrl, standaloneConfig } from './config.mjs';
import { stageDemo } from './stage.mjs';

// [rc4l] The deploy's config file, the stage it uploads, and the address the page is served at.
export function readyLaunch({ choice, distDir, workDir, config = readConfig() }) {
  const target = launchTarget(config, choice);
  const site = path.join(workDir, 'site');
  stageDemo({ distDir, outDir: site, folder: target.page });
  const file = path.join(workDir, 'wrangler.json');
  fs.writeFileSync(file, JSON.stringify(standaloneConfig(target.config, site), null, 1));
  return { file, site, url: `${siteUrl(config)}/${target.page}/` };
}

// [rc4l] Prints only url=<address>, so the workflow can add it to the step's outputs as it is.
if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const [choice, distDir, workDir] = process.argv.slice(2);
  if (!workDir) {
    console.error('usage: launch.mjs <Demo|INSTANCE-N> <unpacked browser build> <work folder>');
    process.exit(2);
  }
  console.log(`url=${readyLaunch({ choice, distDir: path.resolve(distDir), workDir: path.resolve(workDir) }).url}`);
}
