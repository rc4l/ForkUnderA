import { test } from 'node:test';
import assert from 'node:assert/strict';
import path from 'node:path';
import { DEMO_CHOICE, DEMO_DIR, launchTarget, parseJsonc, readConfig, siteDir, siteUrl, standaloneConfig } from '../demo/config.mjs';

test('a JSONC file reads with its comment lines left out', () => {
  assert.deepEqual(parseJsonc('// a comment\n{\n  // another\n  "a": 1\n}\n'), { a: 1 });
  assert.throws(() => parseJsonc('{ "a": 1 } // trailing'), SyntaxError);
});

test('the site folder and address come from the deploy\'s own config', () => {
  const config = readConfig();
  assert.equal(siteDir(config), path.resolve(DEMO_DIR, config.assets.directory));
  assert.match(siteUrl(config), /^https:\/\/[a-z0-9.-]+$/);
});

test('a config with no custom domain says so', () => {
  assert.equal(siteUrl({ routes: [{ pattern: 'a.example/*' }, { pattern: 'b.example', custom_domain: true }] }), 'https://b.example');
  assert.throws(() => siteUrl({ routes: [{ pattern: 'a.example/*' }] }), /no custom domain/);
  assert.throws(() => siteUrl({}), /no custom domain/);
});

const live = { name: 'fua-demo', main: 'worker.mjs', assets: { directory: 'site', binding: 'ASSETS' }, routes: [{ pattern: 'a.example', custom_domain: true }] };

test('a launch to the demo goes to its own Worker and page, entered at the bare address', () => {
  assert.deepEqual(launchTarget(live, DEMO_CHOICE), { config: live, page: 'demo', entry: '/' });
});

test('a launch to an instance has a Worker of its own on routes alone, so it can never take the demo\'s domain', () => {
  const { config, page, entry } = launchTarget(live, 'INSTANCE-3');
  assert.deepEqual(config, { ...live, name: 'fua-demo-instance-3', routes: ['a.example/instance-3', 'a.example/instance-3/*'] });
  assert.equal(page, 'instance-3');
  assert.equal(entry, '/instance-3/');
  assert.equal(launchTarget(live, 'INSTANCE-12').page, 'instance-12');
});

test('a launch to anywhere else is refused', () => {
  for (const choice of ['instance-1', 'INSTANCE-0', 'INSTANCE-', 'INSTANCE-1/..', 'demo', '']) assert.throws(() => launchTarget(live, choice), /neither Demo nor INSTANCE-<number>/);
});

test('a config made to deploy from anywhere names its Worker and its stage by full path, keeping the rest', () => {
  const config = standaloneConfig(live, 'work/site', '/repo/demo');
  assert.equal(config.main, path.resolve('/repo/demo', 'worker.mjs'));
  assert.deepEqual(config.assets, { directory: path.resolve('work/site'), binding: 'ASSETS' });
  assert.deepEqual(config.routes, live.routes);
  assert.equal(standaloneConfig(live, 'x').main, path.join(DEMO_DIR, 'worker.mjs'));
});
