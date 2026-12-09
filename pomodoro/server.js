import http from 'node:http';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const __filename = fileURLToPath(import.meta.url);
const __dirname = path.dirname(__filename);
const ROOT_DIR = path.resolve(__dirname);

const MIME_TYPES = {
  '.html': 'text/html; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.mjs': 'text/javascript; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.svg': 'image/svg+xml',
  '.png': 'image/png',
  '.ico': 'image/x-icon',
  '.txt': 'text/plain; charset=utf-8',
};

const BLOCKED_PREFIXES = ['/tests', '/.git', '/.sleepytoken'];
const BLOCKED_FILES = new Set([
  '/server.js',
  '/package.json',
  '/TASK.md',
  '/SPEC.md',
  '/NOTES.md',
  '/GRILL.md',
  '/DONE.md',
  '/README.md',
]);

export function resolveSafePath(rawUrlPath, rootDir = ROOT_DIR) {
  let pathname;
  try {
    pathname = decodeURIComponent(rawUrlPath.split('?')[0]);
  } catch {
    return null;
  }

  if (pathname.includes('\0')) return null;

  // Reject explicit dot-segments in the raw path before normalization
  const rawSegments = pathname.split('/');
  if (rawSegments.some((seg) => seg === '..')) {
    return null;
  }

  const target = pathname === '/' ? '/index.html' : pathname;

  if (
    BLOCKED_FILES.has(target) ||
    BLOCKED_PREFIXES.some((prefix) => target === prefix || target.startsWith(`${prefix}/`))
  ) {
    return null;
  }

  const resolved = path.resolve(rootDir, `.${target}`);
  const relative = path.relative(rootDir, resolved);
  if (relative.startsWith('..') || path.isAbsolute(relative)) {
    return null;
  }

  return resolved;
}

export function createServer(rootDir = ROOT_DIR) {
  return http.createServer(async (req, res) => {
    const method = req.method || 'GET';
    if (method !== 'GET' && method !== 'HEAD') {
      res.writeHead(405, { 'Content-Type': 'text/plain; charset=utf-8', Allow: 'GET, HEAD' });
      res.end('Method Not Allowed');
      return;
    }

    const filePath = resolveSafePath(req.url || '/', rootDir);
    if (!filePath) {
      res.writeHead(403, { 'Content-Type': 'text/plain; charset=utf-8' });
      res.end('Forbidden');
      return;
    }

    try {
      const stat = await fs.stat(filePath);
      if (!stat.isFile()) {
        res.writeHead(404, { 'Content-Type': 'text/plain; charset=utf-8' });
        res.end('Not Found');
        return;
      }

      const ext = path.extname(filePath).toLowerCase();
      const contentType = MIME_TYPES[ext] || 'application/octet-stream';
      res.writeHead(200, {
        'Content-Type': contentType,
        'Content-Length': stat.size,
        'Cache-Control': 'no-cache',
        'X-Content-Type-Options': 'nosniff',
      });

      if (method === 'HEAD') {
        res.end();
        return;
      }

      const content = await fs.readFile(filePath);
      res.end(content);
    } catch (err) {
      if (err && (err.code === 'ENOENT' || err.code === 'ENOTDIR')) {
        res.writeHead(404, { 'Content-Type': 'text/plain; charset=utf-8' });
        res.end('Not Found');
      } else {
        res.writeHead(500, { 'Content-Type': 'text/plain; charset=utf-8' });
        res.end('Internal Server Error');
      }
    }
  });
}

const isMain = process.argv[1] && path.resolve(process.argv[1]) === __filename;
if (isMain) {
  const port = Number(process.env.PORT) || 3000;
  const host = process.env.HOST || '127.0.0.1';
  const server = createServer(ROOT_DIR);
  server.listen(port, host, () => {
    console.log(`Calendario + Pomodoro Studio corriendo en http://${host}:${port}`);
  });
}
