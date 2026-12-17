import { test } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { readyLaunch } from '../demo/launch.mjs';
import { readConfig } from '../demo/config.mjs';
import { scratch, scratchFiles } from './scratch.mjs';

const config = { name: 'fua-demo', main: 'worker.mjs', assets: { directory: 'site', binding: 'ASSETS' }, routes: [{ pattern: 'a.example', custom_domain: true }] };

test('a launch to an instance stages the page under its folder and writes its own Worker\'s config', () => {
  const workDir = scratch();
  const got = readyLaunch({ choice: 'INSTANCE-4', distDir: scratchFiles({ 'index.html': '<p>' }), workDir, config });
  assert.deepEqual(got, { file: path.join(workDir, 'wrangler.json'), site: path.join(workDir, 'site'), url: 'https://a.example/instance-4/' });
  assert.equal(fs.readFileSync(path.join(got.site, 'instance-4', 'index.html'), 'utf8'), '<p>');
  const written = JSON.parse(fs.readFileSync(got.file, 'utf8'));
  assert.equal(written.name, 'fua-demo-instance-4');
  assert.deepEqual(written.routes, ['a.example/instance-4', 'a.example/instance-4/*']);
  assert.equal(written.assets.directory, got.site);
  assert.ok(path.isAbsolute(written.main));
});

test('a launch to the demo deploys the demo\'s own config with the release staged under demo/', () => {
  const workDir = scratch();
  const got = readyLaunch({ choice: 'Demo', distDir: scratchFiles({ 'index.html': '<p>' }), workDir });
  const written = JSON.parse(fs.readFileSync(got.file, 'utf8'));
  const live = readConfig();
  assert.equal(written.name, live.name);
  assert.deepEqual(written.routes, live.routes);
  assert.ok(fs.existsSync(path.join(got.site, 'demo', 'index.html')));
  assert.match(got.url, /^https:\/\/[a-z0-9.-]+\/demo\/$/);
});

test('a launch to a place that is not one writes nothing', () => {
  const workDir = scratch();
  assert.throws(() => readyLaunch({ choice: 'INSTANCE-x', distDir: scratchFiles({ 'index.html': '<p>' }), workDir, config }), /neither Demo nor/);
  assert.deepEqual(fs.readdirSync(workDir), []);
});
