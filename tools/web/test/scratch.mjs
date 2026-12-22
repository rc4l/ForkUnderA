// [rc4l] Temporary folders for the tests: scratch() makes an empty one, and scratchFiles({ 'data/a.pk3': body }) one holding those files.
import fs from 'node:fs';
import path from 'node:path';
import { tempDir } from '../../fuactl/src/tempdir.mjs';

// [Doruk-Aksoy] Removed when the test file's process ends with code 0, kept after a failure.
export function scratch(prefix = 'fua-test-') {
  return tempDir(prefix);
}

export function scratchFiles(files, prefix) {
  const dir = scratch(prefix);
  for (const [name, body] of Object.entries(files)) {
    fs.mkdirSync(path.dirname(path.join(dir, name)), { recursive: true });
    fs.writeFileSync(path.join(dir, name), body);
  }
  return dir;
}
