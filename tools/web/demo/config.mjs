// [rc4l] The demo site's wrangler.jsonc, read so the stage and its check take the folder and address the deploy uses from the one place the deploy reads them.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

export const DEMO_DIR = path.dirname(fileURLToPath(import.meta.url));

// [rc4l] A JSONC file's object, where each comment must be a line of its own.
export function parseJsonc(text) {
  return JSON.parse(text.split('\n').filter((l) => !l.trim().startsWith('//')).join('\n'));
}

export function readConfig(file = path.join(DEMO_DIR, 'wrangler.jsonc')) {
  return parseJsonc(fs.readFileSync(file, 'utf8'));
}

// [rc4l] The folder the deploy uploads, which the config names relative to itself.
export function siteDir(config, dir = DEMO_DIR) {
  return path.resolve(dir, config.assets.directory);
}

// [rc4l] The address the deploy serves at, its first custom domain.
export function siteUrl(config) {
  const route = (config.routes ?? []).find((r) => r.custom_domain);
  if (!route) throw new Error('wrangler.jsonc names no custom domain to serve at');
  return `https://${route.pattern}`;
}

// [rc4l] The launch workflow's choice that puts a release on the demo itself, beside its INSTANCE-N ones.
export const DEMO_CHOICE = 'Demo';

// [rc4l] Where a launch goes: the demo's own Worker and page, or INSTANCE-N's Worker on routes alone, which run in front of the demo's domain, with its page at /instance-n/.
export function launchTarget(config, choice) {
  if (choice === DEMO_CHOICE) return { config, page: 'demo', entry: '/' };
  const n = /^INSTANCE-([1-9][0-9]*)$/.exec(choice)?.[1];
  if (!n) throw new Error(`${choice} is neither ${DEMO_CHOICE} nor INSTANCE-<number>`);
  const page = `instance-${n}`;
  const host = new URL(siteUrl(config)).host;
  return { config: { ...config, name: `${config.name}-${page}`, routes: [`${host}/${page}`, `${host}/${page}/*`] }, page, entry: `/${page}/` };
}

// [rc4l] config made to deploy from anywhere: its Worker's entry by full path, and site as the folder it uploads.
export function standaloneConfig(config, site, dir = DEMO_DIR) {
  return { ...config, main: path.resolve(dir, config.main), assets: { ...config.assets, directory: path.resolve(site) } };
}
