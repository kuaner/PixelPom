// Exercise the shipped single-file installer with Chrome offline. The USB
// chooser is replaced before any application or ESP Web Tools code runs.
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { chromium } from '../web/node_modules/playwright-core/index.mjs'

const root = new URL('../', import.meta.url)
const url = new URL('PixelPom-Installer.html', root).href
const mock = await readFile(new URL('tests/mock-serial.js', root), 'utf8')
const firmware = (name) => readFile(new URL(`web/dist/firmware/${name}`, root))
const manifest = JSON.parse(await firmware('manifest.json'))
const browser = await chromium.launch(
  process.env.CHROME_PATH ? { executablePath: process.env.CHROME_PATH } : { channel: 'chrome' },
)
try {
  const page = await browser.newPage({
    viewport: { width: 1420, height: 940 },
    reducedMotion: 'reduce',
    locale: 'zh-CN',
    offline: true,
  })
  page.setDefaultTimeout(6000)
  const errors = []
  page.on('pageerror', (err) => errors.push(err.message.slice(0, 250)))
  page.on('console', (msg) => {
    if (msg.type() === 'error') errors.push(msg.text().slice(0, 250))
  })
  page.on('request', (req) => {
    if (req.url() !== url && !/^(data|blob):/.test(req.url()))
      errors.push(`Unexpected dependency ${req.url().slice(0, 100)}`)
  })
  await page.addInitScript({ content: `Object.defineProperty(navigator,'usb',{value:undefined});\n${mock}` })
  await page.goto(url)
  assert.deepEqual(errors, [])
  assert(
    await page.evaluate(
      () => isSecureContext && !navigator.onLine && !!pixelMock && Object.hasOwn(navigator, 'serial'),
    ),
  )
  await page.waitForFunction(() =>
    document
      .querySelector('#screen')
      .getContext('2d')
      .getImageData(0, 0, 240, 160)
      .data.some((i) => i !== 0 && i !== 255),
  )
  assert(
    await page.evaluate(() => Array.from(document.images).every((i) => i.complete && i.naturalWidth > 0)),
  )
  assert.equal(await page.locator('#scenes img').count(), 6)
  assert(await page.locator('#day').isHidden())
  async function tap(x, y) {
    // Map from the preview's own 240x160 plane into the projected enclosure.
    const point = await page.locator('#screen').evaluate(
      (el, [x, y]) => {
        const p = new DOMMatrix(getComputedStyle(el).transform).transformPoint(new DOMPoint(x, y))
        const box = el.parentNode.getBoundingClientRect()
        return [box.left + p.x / p.w, box.top + p.y / p.w]
      },
      [x, y],
    )
    await page.mouse.click(...point)
  }
  await tap(120, 82)
  await tap(92, 145)
  await page.locator('[data-mode="1"][aria-pressed="true"]').waitFor()
  await tap(150, 145)
  await page.locator('[data-mode="2"][aria-pressed="true"]').waitFor()
  // Adjust only the simulated timer, start it and verify its increment
  // buttons stay hidden when we change languages via the settings form.
  await tap(150, 73)
  await tap(130, 104)
  const timerControls = () => page.locator('#screen').evaluate(el =>
    [...el.getContext('2d').getImageData(5, 65, 50, 15).data])
  const running = await timerControls()
  await page.selectOption('#device-language', 'en')
  await page.locator('#screen[data-language="en"]').waitFor()
  assert.deepEqual(await timerControls(), running, 'Switching language must not reset a running timer')
  await page.locator('#screen').scrollIntoViewIfNeeded()
  await tap(210, 145)
  await page.locator('#screen[data-page="3"]').waitFor()
  await tap(136, 104)
  await page.locator('#screen[data-language="zh"]').waitFor()
  assert.equal(await page.inputValue('#device-language'), 'zh')
  await tap(58, 104)
  await page.locator('#screen[data-page="4"]').waitFor()
  await tap(180, 46)
  await tap(60, 108)
  await page.locator('#screen[data-wallpaper="7"]').waitFor()
  await tap(180, 108)
  await page.locator('#screen[data-wallpaper="0"]').waitFor()
  assert.equal(await page.evaluate(() => pixelMock.calls.length), 0)
  await page.click('#language')
  await page.locator('html[lang="en"] #screen[data-language="en"]').waitFor()
  assert.match(await page.locator('[data-bing]').innerText(), /Set up daily Bing wallpaper/)
  assert.match(await page.locator('#portable-note').textContent(), /local photos/)
  console.log('Offline HTML, fonts, art, WASM clock and projected pointer controls OK')
  const flasher = page.locator('#flasher[install-supported]')
  await flasher.waitFor()
  const parts = await flasher.evaluate(async (b) => {
    const m = await (await fetch(b.manifest)).json()
    return Promise.all(
      m.builds[0].parts.map(async ({ path, offset }) => {
        const response = await fetch(new URL(path, location.href))
        return [
          offset,
          await new Promise((resolve) => {
            const f = new FileReader()
            f.onload = () => resolve(f.result.split(',')[1])
            response.blob().then((blob) => f.readAsDataURL(blob))
          }),
        ]
      }),
    )
  })
  assert.equal(parts.length, 4)
  for (const [i, [offset, data]] of parts.entries()) {
    const part = manifest.builds[0].parts[i]
    assert.equal(part.offset, offset)
    assert(Buffer.from(data, 'base64').equals(await firmware(part.path)), part.path)
  }
  await page.click('#flash')
  const dialog = page.locator('ewt-install-dialog')
  await dialog.getByText('Install PixelPom', { exact: true }).click()
  await dialog.getByText('Erase device', { exact: true }).first().waitFor()
  assert(await dialog.evaluate((el) => el.port === window.pixelMock && pixelMock.opened))
  await dialog.getByText('Back', { exact: true }).click()
  await dialog.locator('ew-icon-button[slot="headline"]').click()
  await page.waitForFunction(() => !pixelMock.opened && !document.querySelector('ewt-install-dialog'))
  console.log('All four embedded flash images match the local build, installer reaches the erase prompt')
  await page.click('#connect')
  await page.locator('#state.on').waitFor()
  assert.equal(await page.inputValue('#device-language'), 'zh')
  await page.selectOption('#device-language', 'en')
  await page.click('#sync')
  await page.locator('#result').filter({ hasText: 'synced with this computer' }).waitFor()
  assert.equal(await page.evaluate(() => pixelMock.state.config.lang), 'zh')
  await page.click('[data-bing]')
  await page.locator('#use-art:enabled').waitFor()
  await page.click('#daily')
  await page.fill('[name=ssid]', 'test-only')
  await page.click('#save')
  await page.locator('#result').filter({ hasText: 'sync via NTP' }).waitFor()
  assert.equal(await page.evaluate(() => pixelMock.state.config.lang), 'en')
  await page.click('#language')
  await page.locator('#result').filter({ hasText: '自动用 NTP 校时' }).waitFor()
  assert.equal(await page.evaluate(() => pixelMock.state.config.scene), 7)
  await page.click('#connect')
  await page.waitForFunction(() => !pixelMock.opened)
  assert.deepEqual(errors, [])
  console.log('Offline device configuration and Bing daily setting through a simulated port OK')
} finally {
  await browser.close()
}
