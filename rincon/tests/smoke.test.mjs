import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import http from 'node:http';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { createStaticServer, resolveSafePath } from '../serve.mjs';

const __filename = fileURLToPath(import.meta.url);
const __dirname = path.dirname(__filename);
const ROOT = path.resolve(__dirname, '..');

test('static safety: zero external URLs in app files and classic scripts in index.html', async () => {
  const files = [
    'index.html',
    'styles.css',
    'src/state.js',
    'src/sky.js',
    'src/audio.js',
    'src/scene.js',
    'src/app.js'
  ];

  for (const rel of files) {
    const content = await fs.readFile(path.join(ROOT, rel), 'utf8');
    assert.equal(/https?:\/\//i.test(content), false, `External URL found in ${rel}`);
  }

  const html = await fs.readFile(path.join(ROOT, 'index.html'), 'utf8');
  assert.equal(/type\s*=\s*["']module["']/i.test(html), false, 'index.html must not use type="module" for file:// compatibility');

  // Verify every local script and stylesheet reference exists
  const assetRefs = [];
  for (const m of html.matchAll(/(?:src|href)=["']([^"']+)["']/gi)) {
    assetRefs.push(m[1]);
  }
  assert.ok(assetRefs.length >= 6, 'Expected stylesheet and 5 script refs in index.html');

  for (const ref of assetRefs) {
    const full = path.join(ROOT, ref);
    const stat = await fs.stat(full);
    assert.equal(stat.isFile(), true, `Missing referenced asset: ${ref}`);
  }
});

test('resolveSafePath blocks path traversal', () => {
  assert.equal(resolveSafePath(ROOT, '/../TASK.md'), null);
  assert.equal(resolveSafePath(ROOT, '/%2e%2e/TASK.md'), null);
  assert.equal(resolveSafePath(ROOT, '/src/../../etc/passwd'), null);
  assert.equal(resolveSafePath(ROOT, '/index.html\0.png'), null);
  assert.ok(resolveSafePath(ROOT, '/').endsWith('index.html'));
});

test('serve.mjs serves all app assets with 200 OK and rejects traversal', async () => {
  const server = createStaticServer(ROOT);
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
  const { port } = server.address();
  const base = `http://127.0.0.1:${port}`;

  try {
    const expected = [
      ['/', 'text/html'],
      ['/styles.css', 'text/css'],
      ['/src/state.js', 'application/javascript'],
      ['/src/sky.js', 'application/javascript'],
      ['/src/audio.js', 'application/javascript'],
      ['/src/scene.js', 'application/javascript'],
      ['/src/app.js', 'application/javascript']
    ];

    for (const [route, mime] of expected) {
      const res = await fetch(base + route);
      assert.equal(res.status, 200, `Expected 200 for ${route}`);
      assert.ok((res.headers.get('content-type') || '').includes(mime), `Unexpected MIME for ${route}`);
    }

    // Use raw http.request so the client does not normalize dot segments before sending
    const rawStatus = (rawPath) => new Promise((resolve, reject) => {
      const req = http.request({ host: '127.0.0.1', port, path: rawPath, method: 'GET' }, (res) => {
        res.resume();
        resolve(res.statusCode);
      });
      req.on('error', reject);
      req.end();
    });

    assert.equal(await rawStatus('/../TASK.md'), 403);
    assert.equal(await rawStatus('/%2e%2e/TASK.md'), 403);

    const missingRes = await fetch(base + '/no-existe.js');
    assert.equal(missingRes.status, 404);
  } finally {
    await new Promise((resolve) => server.close(resolve));
  }
});
