// From firmware/ run `node tests/test_protocol.mjs`. Set IDF_PATH to use
// another local ESP-IDF checkout containing the cJSON and Mbed TLS sources.
import assert from 'node:assert/strict'
import { execFileSync, spawn } from 'node:child_process'
import { once } from 'node:events'
import { mkdtempSync, readFileSync, rmSync } from 'node:fs'
import { homedir, tmpdir } from 'node:os'
import { join, resolve } from 'node:path'
import { createInterface } from 'node:readline'
import { fileURLToPath } from 'node:url'
import { PixelPort } from '../web/src/serial.js'

const root = fileURLToPath(new URL('../', import.meta.url))
const idf = resolve(process.env.IDF_PATH || join(homedir(), '.platformio/packages/framework-espidf@3.50201.240515'))
const json = join(idf, 'components/json/cJSON')
const tls = join(idf, 'components/mbedtls/mbedtls')
const temp = mkdtempSync(join(tmpdir(), 'pixelpom-pp1-'))
const exe = join(temp, 'board')
const picture = join(temp, 'image.rgb565')

function compile() {
  execFileSync(process.env.CC || 'cc', [
    '-std=gnu11', '-Wall', '-Wextra', '-Werror', '-Wno-deprecated-declarations',
    '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
    '-Dsettimeofday=pixelpom_test_settimeofday', '-Isrc', `-I${json}`, `-I${tls}/include`,
    'tests/protocol_board.c', 'src/protocol.c', 'src/config.c',
    'src/desk.c', 'src/clock_engine.c',
    `${json}/cJSON.c`, `${tls}/library/base64.c`, '-lm', '-o', exe,
  ], { cwd: root, stdio: 'inherit' })
  // Refuse to execute if the host clock-setting syscall is still linked.
  const imports = execFileSync('nm', ['-u', exe], { encoding: 'utf8' })
  assert.doesNotMatch(imports, /(?:^|\s)_*settimeofday\b/m)
}

async function exercise(board) {
  const output = createInterface({ input: board.stdout })[Symbol.asyncIterator]()
  const device = new EventTarget()
  const password = 'synthetic-password-42'
  let meta, input, transport = 0, ms = 1000, fault = 'none', corrupt = false
  async function exchange(frame) {
    board.stdin.write(`${transport} ${ms} ${fault} ${frame}`)
    const raw = (await output.next()).value
    assert(raw && !raw.includes(password) && !raw.includes('"password"'))
    meta = JSON.parse((await output.next()).value)
    return raw
  }
  device.open = async () => {
    device.readable = new ReadableStream({ start: c => { input = c } })
    device.writable = new WritableStream({ async write(bytes) {
      let frame = new TextDecoder().decode(bytes)
      if (corrupt && frame.includes('"cmd":"chunk"')) {
        frame = frame.replace(/"data":"./, '"data":"A')
        corrupt = false
      }
      const raw = await exchange(frame)
      input.enqueue(new TextEncoder().encode(`${raw}\n`))
    } })
  }
  device.setSignals = async () => {}
  device.close = async () => {}
  if (!globalThis.navigator) globalThis.navigator = {}
  Object.defineProperty(navigator, 'serial', { configurable: true, value: { requestPort: async () => device } })

  assert.equal(await exchange('PP1 {"cmd":"get"}\n'), 'IGNORED')
  assert.equal(await exchange('PP1 {"cmd":"get","id":-1}\n'), 'IGNORED')
  const port = new PixelPort()
  const unix = 1797112800
  const request = (cmd, fields) => port.request(cmd, fields)
  const hello = await port.connect()
  assert.equal(hello.version, '1.2.0')
  assert.equal(hello.config.lang, 'zh')
  assert.equal(hello.synced, false)
  assert.equal(hello.config.countdown, 600)
  assert.equal(hello.config.alarms.length, 3)
  assert(!hello.custom && !hello.daily && hello.audio && !hello.online)
  await assert.rejects(request('not-a-command'), { code: 'unknown' })
  await assert.rejects(request('set', { config: hello.config }), { code: 'invalid' })
  await assert.rejects(request('sync', { unix: 2000, tz: 480 }), { code: 'invalid' })
  await assert.rejects(request('sync', { unix, tz: 841 }), { code: 'invalid' })
  assert.equal(meta.commits, 0)
  assert((await request('sync', { unix, tz: 480 })).synced)
  assert.equal(meta.epoch, unix)
  assert.equal(meta.commits, 0)
  fault = 'clock'
  await assert.rejects(request('sync', { unix: unix + 1, tz: 480 }), { code: 'write' })
  assert.equal(meta.epoch, unix)
  fault = 'none'
  const sync = await request('sync', { unix: unix + 1, tz: -180 })
  assert.equal(sync.config.tz, -180)
  assert.equal(meta.commits, 1)

  const config = { ...structuredClone(sync.config), lang: 'en', focus: 45, autoNext: true, ssid: '时钟 🍅' }
  config.alarms[0] = { hour: 8, minute: 59, days: 65, enabled: true }
  const set = patch => request('set', { unix, config: { ...config, ...patch } })
  for (const patch of [
    {}, { password, focus: 0 }, { password, brightness: 4 }, { password, countdown: 6000 },
    { password, lang: 'fr' }, { password, lang: true }, { password, lang: null }, { password, lang: 'EN' },
    { password, rounds: 4.5 }, { password, alarms: [] }, { password, night: 1 },
    { password, alarms: [{ ...config.alarms[0], days: 0 }, ...config.alarms.slice(1)] },
    { password, ssid: '茄'.repeat(11) }, { password: 'short' }, { password: 'x'.repeat(64) },
    { password, scene: 6 }, { scene: 7, forget: true },
  ]) await assert.rejects(set(patch), { code: 'invalid' })
  assert.equal(meta.commits, 1)
  assert.deepEqual((await request('get')).config, sync.config)
  fault = 'flash'
  await assert.rejects(set({ password }), { code: 'write' })
  assert.equal(meta.hasPassword, 0)
  fault = 'none'
  const saved = await set({ password })
  assert(saved.online && saved.synced)
  assert.deepEqual(saved.config, config)
  assert.equal(meta.hasPassword, 1)
  assert.equal((await set({ lang: 'zh' })).config.lang, 'zh')
  assert.equal((await set({ lang: 'en' })).config.lang, 'en')
  // Simulate reception of an SNTP reply independent of the browser clock.
  fault = 'ntp'
  assert.equal((await request('get')).ntp, true)
  fault = 'none'
  assert.equal((await set({ scene: 7 })).config.scene, 7)
  assert.equal(meta.epoch, unix + 123, 'Saving a picture must preserve network time')
  assert.equal((await set({ alarms: sync.config.alarms })).ntp, true)
  assert.equal(meta.epoch, unix + 123, 'Changing alarms must preserve network time')
  assert.equal((await request('sync', { unix, tz: 480 })).ntp, false)
  assert.equal(meta.epoch, unix, 'Explicit time override is still available offline')
  assert.equal(meta.hasPassword, 1)
  const offline = await set({ forget: true })
  assert.equal(offline.config.ssid, '')
  assert.equal(meta.hasPassword, 0)

  const wifi = config => request('wifi', { config })
  const ssid = '番茄桌面 🍅'
  const before = meta.commits
  for (const fields of [
    undefined, null, {}, { forget: false }, { forget: 'yes' }, { forget: true, ssid },
    { forget: true, password }, { password }, { ssid }, { ssid: '', password: '' },
    { ssid: 1, password }, { ssid: '茄'.repeat(11), password }, { ssid, password: false },
    { ssid, password: 'short' }, { ssid, password: 'x'.repeat(64) },
  ]) await assert.rejects(wifi(fields), { code: 'invalid' })
  assert.equal(meta.commits, before)
  fault = 'flash'
  await assert.rejects(wifi({ ssid, password }), { code: 'write' })
  assert.deepEqual((await request('get')).config, offline.config)
  assert.equal(meta.hasPassword, 0)
  // A Wi-Fi save never sets the clock or accepts stale UI values, even when supplied.
  fault = 'clock'
  const paired = await request('wifi', {
    unix: unix + 999, config: { ssid, password, brightness: 5, alarms: [], tz: -120, lang: 'zh' },
  })
  assert.deepEqual(paired.config, { ...offline.config, ssid })
  assert.equal(meta.epoch, unix)
  assert.equal(meta.hasPassword, 1)
  assert.equal(meta.commits, before + 1)
  await assert.rejects(wifi({ ssid: 'new network' }), { code: 'invalid' })
  await assert.rejects(request('sync', { tz: 480 }), { code: 'invalid' })
  await assert.rejects(request('set', { config: paired.config, unix: null }), { code: 'invalid' })
  await assert.rejects(request('set', { config: { ...paired.config, forget: true } }), { code: 'invalid' })
  const daily = { ...paired.config, scene: 7 }
  assert.deepEqual((await request('set', { config: daily })).config, daily)
  assert.equal(meta.epoch, unix, 'A configured clock can wait for SNTP')
  fault = 'tap'
  const tapped = await wifi({ ssid })
  assert.deepEqual(tapped.config, { ...daily, brightness: 60 })
  assert.equal(meta.hasPassword, 1, 'Omitting the password must retain it for the same SSID')
  fault = 'ntp'
  assert.equal((await request('get')).ntp, true)
  fault = 'none'
  const open = await wifi({ ssid: 'open network', password: '' })
  assert.equal(open.config.ssid, 'open network')
  assert.equal(meta.hasPassword, 0)
  assert.deepEqual((await wifi({ ssid, password })).config, tapped.config)
  const forgotten = await wifi({ forget: true })
  assert.deepEqual(forgotten.config, { ...tapped.config, ssid: '' })
  assert.equal(forgotten.online, false)
  assert.equal(forgotten.ntp, true)
  assert.equal(meta.hasPassword, 0)
  assert.equal(meta.epoch, unix + 123)
  assert.deepEqual((await request('get')).config, forgotten.config)

  await assert.rejects(request('preview', { tone: 3, volume: 35 }), { code: 'invalid' })
  await assert.rejects(request('preview', { tone: 254, volume: 40 }), { code: 'invalid' })
  fault = 'audio'
  await assert.rejects(request('preview', { tone: 1, volume: 35 }), { code: 'audio' })
  await assert.rejects(request('speakerTest'), { code: 'audio' })
  fault = 'ringing'
  await assert.rejects(request('preview', { tone: 1, volume: 35 }), { code: 'busy' })
  await assert.rejects(request('speakerTest'), { code: 'busy' })
  await assert.rejects(request('stop'), { code: 'busy' })
  fault = 'none'
  await request('speakerTest', { tone: 0, volume: 100 })
  assert.equal(meta.tone, 254)
  assert.equal(meta.volume, 40, 'The speaker test has a fixed volume')
  assert.deepEqual((await request('get')).config, forgotten.config)
  await request('preview', { tone: 2, volume: 65 })
  assert.equal(meta.tone, 2)
  assert.equal(meta.volume, 65)
  await request('stop')
  assert.equal(meta.tone, -1)

  await assert.rejects(request('begin', { crc: -1 }), { code: 'invalid' })
  await assert.rejects(request('begin', { crc: 2 ** 32 }), { code: 'invalid' })
  await request('begin', { crc: 0xffffffff })
  transport = 1
  await assert.rejects(request('begin', { crc: 0 }), { code: 'busy' })
  await assert.rejects(request('chunk', { offset: 0, data: 'AAAA' }), { code: 'offset' })
  ms += 20001
  await request('begin', { crc: 0 })
  await assert.rejects(request('chunk', { offset: 1, data: 'AAAA' }), { code: 'offset' })
  for (const data of ['!!!!', 'ABC', '', 'A'.repeat(1028)]) {
    await assert.rejects(request('chunk', { offset: 0, data }), { code: 'invalid' })
  }
  await request('chunk', { offset: 0, data: 'AA==' })
  await assert.rejects(request('finish'), { code: 'offset' })
  ms += 20001
  await assert.rejects(request('chunk', { offset: 1, data: 'AA==' }), { code: 'offset' })

  // The fixture's IEEE CRC32 is 0xa1d07b76, above the signed 32-bit range.
  const bytes = Uint8Array.from({ length: 76800 }, (_, i) => i * 137 + 71)
  corrupt = true
  await assert.rejects(port.upload(bytes), { code: 'crc' })
  assert.equal(meta.pictures, 0)
  assert.equal((await request('get')).custom, false)
  await port.upload(bytes)
  assert.equal(meta.pictures, 1)
  assert.deepEqual(readFileSync(picture), Buffer.from(bytes))
  assert.equal((await request('get')).custom, true)
  assert.equal((await set({ password, scene: 6 })).config.scene, 6)
  await assert.rejects(request('finish'), { code: 'offset' })
  fault = 'flash'
  await assert.rejects(port.upload(new Uint8Array(76800)), { code: 'write' })
  assert.equal(meta.pictures, 1)
  assert.deepEqual(readFileSync(picture), Buffer.from(bytes))
  await port.close()
}

try {
  compile()
  const board = spawn(exe, [picture], { stdio: ['pipe', 'pipe', 'inherit'] })
  const exited = once(board, 'exit')
  try {
    await exercise(board)
  } finally {
    board.stdin.end()
    const [code] = await exited
    assert.equal(code, 0)
  }
  console.log('PixelPort ↔ firmware PP1 tests passed, including all 76,800 image bytes')
} finally {
  rmSync(temp, { recursive: true, force: true })
}
