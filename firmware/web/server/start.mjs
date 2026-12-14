// Production server for the pre-built folder. No runtime npm dependencies.
import { createServer } from 'node:http'
import { readFile } from 'node:fs/promises'
import { fileURLToPath, pathToFileURL } from 'node:url'
import { resolve, sep, extname } from 'node:path'
import { bingMiddleware } from './bing.mjs'

const root = fileURLToPath(new URL('../dist', import.meta.url))
const types = {
  '.html': 'text/html; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.wasm': 'application/wasm',
  '.woff2': 'font/woff2',
  '.woff': 'font/woff',
  '.webp': 'image/webp',
  '.png': 'image/png',
  '.svg': 'image/svg+xml',
  '.txt': 'text/plain; charset=utf-8',
  '.ico': 'image/x-icon',
}
export function serve() {
  return createServer(async (req, res) => {
    res.setHeader('X-Content-Type-Options', 'nosniff')
    res.setHeader('Referrer-Policy', 'no-referrer')
    res.setHeader('Cache-Control', 'no-cache')
    try {
      if (req.url.split('?')[0] === '/api/bing') return await bingMiddleware(req, res, () => {})
      if (!['GET', 'HEAD'].includes(req.method)) {
        res.writeHead(405)
        res.end()
        return
      }
      const name = decodeURIComponent(new URL(req.url, 'http://localhost').pathname)
      const file = resolve(root, '.' + (name === '/' ? '/index.html' : name))
      if (!file.startsWith(root + sep)) throw Error('path')
      const data = await readFile(file)
      res.writeHead(200, {
        'Content-Type': types[extname(file)] || 'application/octet-stream',
        'Content-Length': data.length,
      })
      res.end(req.method === 'HEAD' ? undefined : data)
    } catch {
      if (!res.headersSent) res.writeHead(404)
      res.end('Not found')
    }
  })
}
if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const host = process.env.HOST || '127.0.0.1',
    port = Number(process.env.PORT || 5353)
  serve().listen(port, host, () => console.log(`PixelPom  http://${host}:${port}/`))
}
