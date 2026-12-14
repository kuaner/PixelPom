// Local desktop launcher for the pre-built site. Only bind the loopback interface.
import { spawn } from 'node:child_process'
import { once } from 'node:events'
import { readFile } from 'node:fs/promises'
import { serve } from './start.mjs'

const host = '127.0.0.1'
const page = await readFile(new URL('../dist/index.html', import.meta.url), 'utf8')
async function start() {
  for (let port = 5353; port < 5363; port++) {
    const url = `http://${host}:${port}/`
    const server = serve()
    try {
      server.listen(port, host)
      await once(server, 'listening')
      console.log('服务运行中。按 Ctrl+C 关闭本地服务。')
      return url
    } catch (e) {
      if (e.code !== 'EADDRINUSE') throw e
      try {
        const response = await fetch(url, { signal: AbortSignal.timeout(750), redirect: 'error' })
        if (response.ok && (await response.text()) === page) return url
      } catch {
        /* Try another local port. */
      }
    }
  }
  throw new Error('本机端口被占用，请用 Chrome 或 Edge 打开 PixelPom-Installer.html。')
}
const url = await start()
console.log('PixelPom  ' + url)
if (!process.argv.includes('--no-open')) {
  const programs =
    process.platform === 'darwin'
      ? [['open', '-a', 'Google Chrome'], ['open', '-a', 'Microsoft Edge'], ['open']]
      : process.platform === 'win32'
        ? [
            ['cmd.exe', '/d', '/c', 'start', '', 'msedge'],
            ['rundll32.exe', 'url.dll,FileProtocolHandler'],
          ]
        : [['google-chrome'], ['chromium'], ['xdg-open']]
  for (const [program, ...args] of programs) {
    const child = spawn(program, [...args, url], { stdio: 'ignore', windowsHide: true })
    try {
      if ((await once(child, 'exit'))[0] === 0) break
    } catch {
      /* Try the next browser. */
    }
  }
}
