// Run after npm ci in web. Uses a locally installed Chrome or CHROME_PATH.
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { test } from 'node:test'
import { chromium } from '../web/node_modules/playwright-core/index.mjs'

test('local photos stay offline and produce deterministic, display-ready pixels', async t => {
  const options = process.env.CHROME_PATH ? { executablePath: process.env.CHROME_PATH } : { channel: 'chrome' }
  const browser = await chromium.launch(options)
  t.after(() => browser.close())
  const page = await browser.newPage()
  const requests = []
  await page.route('**/*', route => {
    requests.push(route.request().url())
    return route.abort()
  })
  const source = await readFile(new URL('../web/src/wallpaper.js', import.meta.url), 'utf8')
  const i18n = await readFile(new URL('../web/src/i18n.js', import.meta.url))
  const module = source.replace('./i18n.js', `data:text/javascript;base64,${i18n.toString('base64')}`)
  const result = await page.evaluate(async module => {
    const { pixelate, rgb565 } = await import(module)
    const canvas = document.createElement('canvas')
    canvas.width = 240
    canvas.height = 480
    const ctx = canvas.getContext('2d')
    // A portrait whose top/bottom red areas should be cropped away.
    ctx.fillStyle = 'red'
    ctx.fillRect(0, 0, 240, 480)
    const grad = ctx.createLinearGradient(0, 160, 240, 320)
    grad.addColorStop(0, '#102043')
    grad.addColorStop(0.5, '#01b898')
    grad.addColorStop(1, '#c2f8fc')
    ctx.fillStyle = grad
    ctx.fillRect(0, 160, 240, 160)
    const png = await new Promise(resolve => canvas.toBlob(resolve))
    const file = new File([png], 'photo.png', { type: 'image/png' })
    const opts = { detail: 0.5, colors: 16, dither: 1 }
    const preview = await pixelate(file, opts)
    const bytes = rgb565(preview)
    const words = new Uint16Array(bytes.buffer)
    const colors = [...new Set(words)]
    const again = rgb565(await pixelate(file, opts))
    const flat = rgb565(await pixelate(file, { ...opts, dither: 0 }))
    const dark = rgb565(await pixelate(file, { darkness: 1 }))
    canvas.height = 160
    for (const [index, color] of ['#f00', '#0f0', '#00f'].entries()) {
      ctx.fillStyle = color
      ctx.fillRect(index, 0, 1, 1)
    }
    const errors = []
    for (const call of [pixelate(new Blob(['bad'])), pixelate(file, { signal: AbortSignal.abort() })]) {
      try { await call } catch (error) { errors.push(error.name) }
    }
    return {
      width: preview.width, height: preview.height, size: bytes.length, count: colors.length,
      cropped: colors.every(c => (c >> 11) <= (c & 31)),
      doubled: words.every((v, i) => v === words[i - (i % 2) - (Math.floor(i / 240) % 2) * 240]),
      repeatable: bytes.every((v, i) => v === again[i]),
      dither: bytes.some((v, i) => v !== flat[i]), black: dark.every(v => v === 0),
      little: [...rgb565(canvas).slice(0, 6)], big: [...rgb565(canvas, false).slice(0, 6)], errors,
    }
  }, `data:text/javascript;base64,${Buffer.from(module).toString('base64')}`)
  assert.deepEqual(requests, [])
  assert.deepEqual(result, {
    width: 240, height: 160, size: 76800, count: 16,
    cropped: true, doubled: true, repeatable: true, dither: true, black: true,
    little: [0, 248, 224, 7, 31, 0], big: [248, 0, 7, 224, 0, 31],
    errors: ['Error', 'AbortError'],
  })
})
