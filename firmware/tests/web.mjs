// From web/ run npm run build && npm test. Uses installed Chrome or CHROME_PATH.
// Only the production server on loopback is reachable. All serial devices are synthetic.
import assert from 'node:assert/strict'
import { once } from 'node:events'
import { readFile } from 'node:fs/promises'
import { after, before, test } from 'node:test'
import { chromium } from '../web/node_modules/playwright-core/index.mjs'
import { serve } from '../web/server/start.mjs'

const server = serve()
const mock = await readFile(new URL('./mock-serial.js', import.meta.url), 'utf8')
let browser, origin

before(async () => {
  server.listen(0, '127.0.0.1')
  await once(server, 'listening')
  origin = `http://127.0.0.1:${server.address().port}`
  const options = process.env.CHROME_PATH ? { executablePath: process.env.CHROME_PATH } : { channel: 'chrome' }
  browser = await chromium.launch(options)
})

after(async () => {
  await browser?.close()
  server.close()
  server.closeAllConnections()
})

async function openPage(t, width = 1360, locale = 'zh-CN') {
  const page = await browser.newPage({
    viewport: { width, height: 900 }, reducedMotion: 'reduce', serviceWorkers: 'block',
    locale, timezoneId: 'Asia/Shanghai',
  })
  page.setDefaultTimeout(8000)
  const errors = [], requests = []
  t.after(async () => {
    await page.close()
    assert.deepEqual(errors, [], 'Unhandled page errors or unexpected network requests')
  })
  page.on('pageerror', error => errors.push(error.stack || error.message))
  page.on('console', message => { if (message.type() === 'error') errors.push(message.text()) })
  page.on('dialog', dialog => {
    errors.push(`Unexpected ${dialog.type()}: ${dialog.message()}`)
    return dialog.dismiss()
  })
  page.on('response', res => {
    if (res.status() >= 400) errors.push(`HTTP ${res.status()} for ${new URL(res.url()).pathname}`)
  })
  page.on('requestfailed', req => {
    if (req.failure()?.errorText !== 'net::ERR_ABORTED') errors.push(`Request failed: ${req.url()}`)
  })
  // Hide both hardware APIs before loading the application or the installer.
  await page.addInitScript({ content: `
    Object.defineProperty(navigator, 'usb', { value: undefined });
    ${mock}
  ` })
  await page.route('**/*', async route => {
    const request = route.request(), url = new URL(request.url())
    requests.push(url.pathname + url.search)
    if (url.origin !== origin || request.method() !== 'GET' || url.pathname.startsWith('/api/') || url.pathname.endsWith('.bin')) {
      errors.push(`Blocked unexpected ${request.method()} ${url.pathname}`)
      return route.abort()
    }
    await route.continue()
  })
  const response = await page.goto(origin)
  assert.equal(response.status(), 200, 'Build the web app before running the browser tests')
  assert(await page.evaluate(() => !!window.pixelMock && Object.hasOwn(navigator, 'serial') &&
    Object.hasOwn(navigator.serial, 'requestPort') && navigator.usb === undefined))
  await page.waitForFunction(() => {
    const canvas = document.querySelector('#screen')
    return canvas?.getContext('2d')?.getImageData(0, 0, 240, 160).data.some(v => v !== 0 && v !== 255)
  })
  assert(requests.includes('/clock.wasm'))
  return { page, requests }
}

const field = (page, name) => page.locator(`#settings [name="${name}"]`)
const click = (page, selector) => page.locator(selector).click()
const tab = (page, name) => click(page, `.tabs [data-tab="${name}"]`)
const report = (page, text) => page.locator('#result').filter({ hasText: text }).waitFor()
const commandCount = (page, cmd) => page.evaluate(cmd => pixelMock.calls.filter(c => c.cmd === cmd).length, cmd)

async function connect(page) {
  await click(page, '#connect')
  await page.locator('#state.on').waitFor()
  assert(await page.locator('#flash').isDisabled())
  assert(await page.locator('#save').isEnabled())
}

async function save(page) {
  const count = await commandCount(page, 'set')
  await click(page, '#save')
  await page.waitForFunction(n => !document.querySelector('#save').disabled &&
    pixelMock.calls.filter(c => c.cmd === 'set').length > n, count)
  await report(page, '已保存')
}

test('WASM clock, Pomodoro controls and wallpaper selection work on a narrow screen', async t => {
  const { page } = await openPage(t, 390)
  assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth))
  assert.equal(await page.locator('#scenes .scene').count(), 6)
  assert(await page.evaluate(() => Array.from(document.images).every(im => im.complete && im.naturalWidth > 0)))
  await click(page, '#try')
  await page.locator('[data-mode="1"][aria-pressed="true"]').waitFor()
  const screen = page.locator('#screen')
  const button = () => screen.evaluate(el => [...el.getContext('2d').getImageData(100, 95, 40, 28).data])
  const initial = await button()
  await screen.press('Enter')
  assert.notDeepEqual(await button(), initial, 'Start must change to pause')
  await screen.press('Space')
  assert.deepEqual(await button(), initial, 'Pause must restore the start control')
  await click(page, '[data-mode="2"]')
  await page.locator('[data-mode="2"][aria-pressed="true"]').waitFor()
  await click(page, '[data-scene="3"]')
  await page.locator('[data-mode="0"][aria-pressed="true"]').waitFor()
  assert.equal(await field(page, 'scene').inputValue(), '3')
  await connect(page)
  assert.equal(await field(page, 'scene').inputValue(), '3', 'Keep a wallpaper selected before connecting')
  await save(page)
  assert.equal(await page.evaluate(() => pixelMock.state.config.scene), 3)
})

test('ESP Web Tools opens the local PixelPom manifest, then releases the mock port without installing', async t => {
  const { page, requests } = await openPage(t)
  await page.locator('#flasher[install-supported]').waitFor()
  const manifestResponse = page.waitForResponse(`${origin}/firmware/manifest.json`)
  await click(page, '#flash')
  const response = await manifestResponse
  assert(response.ok())
  const manifest = await response.json()
  assert.equal(manifest.name, 'PixelPom')
  assert.equal(manifest.new_install_prompt_erase, true)
  assert.equal(manifest.new_install_improv_wait_time, 0)
  assert.deepEqual(manifest.builds.map(b => b.chipFamily), ['ESP32-S3'])
  assert.deepEqual(manifest.builds[0].parts.map(p => [p.path, p.offset]), [
    ['bootloader.bin', 0], ['partitions.bin', 0x8000], ['ota_data_initial.bin', 0xe000], ['firmware.bin', 0x10000],
  ])
  const dialog = page.locator('ewt-install-dialog')
  await dialog.getByText('Install PixelPom', { exact: true }).waitFor()
  assert(await dialog.evaluate(el => el.port === window.pixelMock && pixelMock.opened))
  assert(requests.some(path => path.startsWith('/tools/install-dialog-')))
  await dialog.locator('ew-icon-button[slot="headline"]').click()
  await page.waitForFunction(() => !pixelMock.opened && !document.querySelector('ewt-install-dialog'))
  assert.equal(await page.evaluate(() => pixelMock.calls.length), 0)
  await connect(page)
  await click(page, '#connect')
  await report(page, '已断开')
  assert(await page.locator('#flash').isEnabled())
})

test('device settings round-trip timers, weekly masks, audio, Wi-Fi, time zone and screen rotation', async t => {
  const { page } = await openPage(t)
  const f = name => field(page, name)
  assert(await page.locator('#save').isDisabled())
  await connect(page)
  assert.equal(await f('focus').inputValue(), '25')
  assert.equal(await f('minutes').inputValue(), '10')
  assert.equal(await f('flip').isChecked(), false)
  await f('flip').check()
  await f('night').uncheck()
  await f('seconds').check()
  await f('brightness').press('ArrowRight')
  await f('tz').selectOption('-210')
  await click(page, '#sync')
  await report(page, '已同步电脑时间')
  assert.equal(await page.evaluate(() => pixelMock.state.config.tz), -210)
  assert.equal(await page.evaluate(() => pixelMock.state.config.flip), false)
  await f('ssid').fill('像素时钟')
  await f('password').fill('short')
  await click(page, '#save')
  await report(page, '8 至 63 字节')
  await f('password').fill('mock-password-only')
  await tab(page, 'timing')
  for (const [k, v] of Object.entries({ focus: 42, short: 7, long: 18, rounds: 3, minutes: 0, secs: 0 })) {
    await f(k).fill(String(v))
  }
  await click(page, '#save')
  await report(page, '最少为 1 秒')
  await f('minutes').fill('2')
  await f('secs').fill('34')
  await f('autoNext').check()
  await f('tone').selectOption('2')
  await f('volume').press('ArrowLeft')
  await click(page, '#listen')
  await click(page, '#sound')
  await report(page, '试听指令')
  assert.deepEqual(await page.evaluate(() => pixelMock.preview), { tone: 2, volume: 34 })
  await click(page, '#stop')
  await report(page, '已停止试听')
  assert.equal(await page.evaluate(() => pixelMock.preview), null)
  await tab(page, 'alarms')
  await f('alarm0').check()
  await f('time0').fill('06:42')
  for (let i = 0; i < 5; i++) await f(`day0_${i}`).uncheck()
  await click(page, '#save')
  await report(page, '至少选一天')
  assert.equal(await commandCount(page, 'set'), 0, 'Local validation must prevent incomplete writes')
  await f('day0_0').check()
  await f('day0_6').check()
  await click(page, '#refresh')
  await report(page, '状态已刷新')
  assert.equal(await f('time0').inputValue(), '06:42')
  await save(page)
  const state = await page.evaluate(() => pixelMock.state)
  assert(state.online && state.synced)
  assert.deepEqual(state.config, {
    focus: 42, short: 7, long: 18, rounds: 3, autoNext: true, countdown: 154,
    brightness: 76, volume: 34, tone: 2, scene: 0, tz: -210,
    night: false, seconds: true, flip: true, ssid: '像素时钟', lang: 'zh',
    alarms: [
      { hour: 6, minute: 42, days: 65, enabled: true },
      { hour: 12, minute: 30, days: 127, enabled: false },
      { hour: 18, minute: 0, days: 31, enabled: false },
    ],
  })
  await tab(page, 'display')
  assert.equal(await f('password').inputValue(), '')
  await f('password').fill('unsaved-test-value')
  await page.evaluate(() => pixelMock.disconnect())
  await report(page, 'USB 连接已断开')
  assert.equal(await f('password').inputValue(), '')
  assert.equal(await f('ssid').inputValue(), '')
  assert(await page.locator('#save').isDisabled())
  assert(await page.locator('#flash').isEnabled())
  await f('flip').uncheck()
  await connect(page)
  assert(await f('flip').isChecked())
  assert.equal(await f('ssid').inputValue(), '像素时钟')
  await f('forget').check()
  assert(await f('password').isDisabled())
  await save(page)
  assert.equal(await page.evaluate(() => pixelMock.state.config.ssid), '')
  assert(await page.locator('#forget-row').isHidden())
})

test('Wi-Fi-only provisioning preserves device changes and runs without a PC timestamp', async t => {
  const { page } = await openPage(t, 390)
  assert(await page.locator('#wifi').isDisabled())
  await connect(page)
  await click(page, '#wifi')
  await report(page, '请先填写网络名称')
  await field(page, 'ssid').fill('专用测试网络')
  await field(page, 'ssid').press('Enter')
  assert(await field(page, 'password').evaluate(el => document.activeElement === el))
  await field(page, 'password').fill('bad')
  await click(page, '#wifi')
  await report(page, '8 至 63 字节')
  assert.equal(await commandCount(page, 'wifi'), 0)
  await field(page, 'password').fill('mock-network-test')
  await field(page, 'tz').selectOption('-210')
  // A tap on the physical screen after connecting must survive provisioning.
  await page.evaluate(() => Object.assign(pixelMock.state.config, { scene: 4, volume: 80, countdown: 10 }))
  const original = await page.evaluate(() => pixelMock.state.config)
  await field(page, 'password').press('Enter')
  await report(page, 'Wi-Fi 已保存')
  assert.equal(await field(page, 'password').inputValue(), '')
  assert.equal(await field(page, 'tz').inputValue(), '-210', 'Keep the unsaved form selection')
  const state = await page.evaluate(() => pixelMock.state)
  assert.deepEqual(state.config, { ...original, ssid: '专用测试网络' })
  assert(!state.synced)
  assert.equal(await commandCount(page, 'sync'), 0)
  assert.equal(await commandCount(page, 'set'), 0)
  await page.evaluate(() => Object.assign(pixelMock.state, { syncing: true, downloading: true }))
  await page.evaluate(() => { pixelMock.state.config.scene = 7 })
  await click(page, '#refresh')
  assert.match(await page.locator('#connection').innerText(), /NTP 校时中.*每日图下载中/)
  await page.evaluate(() => Object.assign(pixelMock.state, { syncing: false, downloading: false, ntp: true, today: true }))
  await click(page, '#refresh')
  assert.match(await page.locator('#connection').innerText(), /NTP 已同步.*今日壁纸已更新/)
  await field(page, 'forget').check()
  await click(page, '#wifi')
  await report(page, '已忘记网络')
  assert.deepEqual(await page.evaluate(() => pixelMock.state.config), { ...original, scene: 7 })
  assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth))
  await tab(page, 'timing')
  await click(page, '#speaker-test')
  await page.locator('#speaker-result').filter({ hasText: '已测到 I²S 信号' }).waitFor()
  assert.equal(await page.evaluate(() => pixelMock.state.config.volume), 80)
  assert.equal(await commandCount(page, 'speakerTest'), 1)
  assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth))
})

test('local photo editor sends the exact RGB565 preview only when saved', async t => {
  const { page, requests } = await openPage(t)
  await connect(page)
  await click(page, '#display [data-art]')
  await page.locator('#studio[open]').waitFor()
  const chooser = page.waitForEvent('filechooser')
  await click(page, '#pick')
  await (await chooser).setFiles({
    name: '我的照片.png', mimeType: 'image/png',
    buffer: await readFile(new URL('../web/dist/coast.png', import.meta.url)),
  })
  await page.locator('#source').filter({ hasText: '我的照片.png' }).waitFor()
  await page.locator('#use-art:enabled').waitFor()
  for (const slider of ['coarse', 'shade', 'palette', 'dither']) {
    await page.locator(`#${slider}`).press('ArrowRight')
  }
  await page.locator('#use-art:enabled').waitFor()
  assert.match(await page.locator('#work-message').innerText(), /240 × 160.*RGB565/)
  await click(page, '#use-art')
  assert.equal(await field(page, 'scene').inputValue(), '6')
  assert.equal(await commandCount(page, 'begin'), 0)
  await save(page)
  const result = await page.evaluate(() => {
    const { bytes, calls, state } = pixelMock
    const view = new DataView(bytes.buffer)
    const rgba = document.querySelector('#proof').getContext('2d').getImageData(0, 0, 240, 160).data
    const colors = new Set()
    let mismatches = 0
    for (let j = 0; j < rgba.length; j += 4) {
      const actual = view.getUint16(j / 2, true)
      const expected = (rgba[j] >> 3) * 2048 + (rgba[j + 1] >> 2) * 32 + (rgba[j + 2] >> 3)
      if (actual !== expected) mismatches++
      colors.add(actual)
    }
    return {
      size: bytes.byteLength, colors: colors.size, mismatches, scene: state.config.scene,
      commands: calls.map(c => c.cmd),
    }
  })
  assert.equal(result.size, 76800)
  assert.equal(result.mismatches, 0)
  assert(result.colors > 5 && result.colors <= 52)
  assert.equal(result.scene, 6)
  assert.deepEqual(result.commands, ['get', 'begin', ...Array(100).fill('chunk'), 'finish', 'set'])
  assert.equal(requests.some(url => url.startsWith('/api/')), false)
  assert(await page.locator('#progress').isHidden())
})

test('daily wallpaper shows attribution and requires Wi-Fi before saving the update schedule', async t => {
  const { page } = await openPage(t)
  const jpeg = await page.evaluate(() => {
    const canvas = document.createElement('canvas')
    const ctx = canvas.getContext('2d')
    ctx.drawImage(document.querySelector('[data-scene="3"] img'), 0, 0)
    return canvas.toDataURL('image/jpeg').split(',')[1]
  })
  const archive = []
  // Intercept both archive requests before the local server can contact Bing.
  await page.route(`${origin}/api/bing?*`, async route => {
    const url = new URL(route.request().url())
    archive.push(Object.fromEntries(url.searchParams))
    if (url.searchParams.has('image')) {
      return route.fulfill({ contentType: 'image/jpeg', body: Buffer.from(jpeg, 'base64') })
    }
    return route.fulfill({ json: {
      date: '2026-02-01', title: 'Fixture', copyright: '示例图片署名', link: 'https://www.bing.com/',
    } })
  })
  await connect(page)
  await click(page, '[data-bing]')
  await page.locator('#use-art:enabled').waitFor()
  const link = page.getByRole('link', { name: '示例图片署名' })
  assert.equal(await link.getAttribute('href'), 'https://www.bing.com/')
  assert.deepEqual(archive, [{ day: '0' }, { day: '0', image: '1', date: '2026-02-01' }])
  await click(page, '#daily')
  assert.equal(await field(page, 'scene').inputValue(), '7')
  await click(page, '#save')
  await report(page, '每日更新需要')
  assert.equal(await commandCount(page, 'set'), 0)
  await field(page, 'ssid').fill('Mock network')
  await field(page, 'password').fill('offline-fixture')
  await save(page)
  assert.equal(await page.evaluate(() => pixelMock.state.config.scene), 7)
  assert.equal(await commandCount(page, 'begin'), 0, 'Daily mode must not upload the preview as a custom image')
  assert.match(await page.locator('#connection').innerText(), /等待每日图/)
  assert.match(await page.locator('#connection').innerText(), /等待 NTP 自动校时/)
  assert.equal(await page.evaluate(() => pixelMock.state.synced), false)
  await page.evaluate(() => { pixelMock.state.daily = true; pixelMock.state.ntp = true })
  await click(page, '#refresh')
  await report(page, '状态已刷新')
  assert.match(await page.locator('#connection').innerText(), /NTP 已同步.*每日图已缓存/)
  await click(page, '#save')
  await report(page, '保留 NTP 时间')
  await page.evaluate(() => { pixelMock.state.online = false })
  await click(page, '#refresh')
  await report(page, '状态已刷新')
  assert.match(await page.locator('#connection').innerText(), /沿用上次 NTP 时间/)
})

test('English and Chinese switch in place, with separate device and browser preferences', async t => {
  const { page } = await openPage(t, 390, 'en-US')
  const preview = code => page.locator(`#screen[data-language="${code}"]`).waitFor()
  const language = page.locator('#device-language')
  const switchLanguage = () => click(page, '#language')
  await preview('en')
  assert.equal(await page.locator('html').getAttribute('lang'), 'en')
  assert.match(await page.title(), /Pixel Desk Clock/)
  assert.equal(await page.locator('#scene [value="0"]').textContent(), 'First Light')
  assert.equal(await field(page, 'day2_0').getAttribute('aria-label'), 'Alarm 3 Monday')
  assert.equal(await page.evaluate(() => {
    // Language names use their own script. Look for leftover Chinese text,
    // including in hidden panels and controls such as placeholders.
    const copy = document.body.cloneNode(true)
    for (const el of copy.querySelectorAll('[lang="zh-CN"], script')) el.remove()
    const strings = [copy.textContent]
    for (const el of copy.querySelectorAll('*'))
      for (const attr of ['aria-label', 'title', 'placeholder', 'alt']) strings.push(el.getAttribute(attr))
    return strings.join(' ').match(/\p{Script=Han}+/gu)?.join(',') || ''
  }), '')
  await click(page, '#gallery [data-art]:not([data-bing])')
  await page.locator('#use-art:enabled').waitFor()
  assert.match(await page.locator('#source').innerText(), /First Light/)
  assert.match(await page.locator('#work-message').innerText(), /pixels/)
  assert.match(await page.locator('#day [value="1"]').textContent(), /Yesterday/)
  await click(page, '#studio .close')
  await switchLanguage()
  await preview('zh')
  assert.equal(await page.evaluate(() => pixelMock.calls.length), 0)
  await page.reload()
  await preview('zh')
  assert.match(await page.title(), /像素桌面时钟/)
  await connect(page)
  await field(page, 'ssid').fill('模拟无线网')
  await field(page, 'password').fill('abc')
  await click(page, '#wifi')
  await report(page, '8 至 63 字节')
  await switchLanguage()
  await report(page, '8 to 63 bytes')
  assert.equal(await field(page, 'ssid').inputValue(), '模拟无线网')
  assert.equal(await field(page, 'password').inputValue(), 'abc')
  assert.equal(await language.inputValue(), 'zh')
  await preview('zh')
  await field(page, 'password').fill('mock-only')
  await language.selectOption('en')
  await preview('en')
  await tab(page, 'alarms')
  await field(page, 'time1').fill('10:42')
  await switchLanguage()
  assert.equal(await field(page, 'time1').inputValue(), '10:42')
  assert.equal(await field(page, 'day2_0').getAttribute('aria-label'), '闹钟 3 周一')
  await preview('en')
  assert.deepEqual(await page.evaluate(() => pixelMock.calls.map(c => c.cmd)), ['get'])
  await tab(page, 'display')
  await click(page, '#wifi')
  await report(page, 'Wi-Fi 已保存')
  assert.equal(await page.evaluate(() => pixelMock.state.config.lang), 'zh')
  assert.equal(await language.inputValue(), 'en')
  await save(page)
  assert.equal(await page.evaluate(() => pixelMock.state.config.lang), 'en')
  assert.equal(await page.evaluate(() => pixelMock.state.config.alarms[1].minute), 42)
  await switchLanguage()
  await report(page, 'Saved')
  await page.evaluate(() => { pixelMock.errorNext = 'busy' })
  await click(page, '#refresh')
  await report(page, 'clock is busy')
  await switchLanguage()
  await report(page, '设备正忙')
  // A language change on the physical device must survive unrelated web edits.
  await page.evaluate(() => { pixelMock.state.config.lang = 'zh' })
  await save(page)
  assert.equal(await language.inputValue(), 'zh')
  await preview('zh')
  assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth))
})
