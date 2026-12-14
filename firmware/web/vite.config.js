import { defineConfig } from 'vite'
import { bingMiddleware } from './server/bing.mjs'
import { cpSync, mkdirSync } from 'node:fs'
// Use the official self-contained ES modules, including the chip stubs and
// install dialog. Keep them local so a first-time install needs no CDN.
mkdirSync('public/tools', { recursive: true })
cpSync('node_modules/esp-web-tools/dist/web', 'public/tools', { recursive: true })
function wire(server) {
  server.middlewares.use(bingMiddleware)
}
export default defineConfig({
  plugins: [{ name: 'bing-daily', configureServer: wire, configurePreviewServer: wire }],
  build: { assetsInlineLimit: 0 },
})
