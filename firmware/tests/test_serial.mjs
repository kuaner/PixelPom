// Run with node --test tests/test_serial.mjs from firmware/. No USB required.
import assert from 'node:assert/strict'
import { test } from 'node:test'
import { PixelPort } from '../web/src/serial.js'

if (!globalThis.navigator) globalThis.navigator = {}
await import('./mock-serial.js')
const board = globalThis.pixelMock

test('serial handshake retries boot, tolerates logs and fragmented UTF-8, closes both streams', async () => {
  const port = new PixelPort(() => assert.fail('manual close should not signal a lost device'))
  board.dropNext = 1
  const hello = await port.connect()
  assert.equal(hello.version, '1.2.0')
  assert.equal(hello.config.focus, 25)
  assert.deepEqual(board.calls.map(c => c.cmd), ['get', 'get'])
  assert.equal(board.options.baudRate, 115200)
  assert.deepEqual(board.signals, { dataTerminalReady: false, requestToSend: false })
  assert.equal(port.connected, true)
  await assert.rejects(port.connect(), { code: 'busy' })

  const ssid = '番茄 🍅 PP1 台灯'
  const config = { ...hello.config, ssid, password: 'discard-this-value', focus: 39, forget: false }
  const reply = await port.request('set', { config, unix: 1797112800 })
  assert.equal(reply.config.ssid, ssid)
  assert.equal(reply.config.focus, 39)
  assert.equal(reply.online, true)
  assert(!('password' in reply.config) && !('forget' in reply.config))
  assert(!JSON.stringify(board.calls).includes('discard-this-value'))
  const apply = options => port.request('set', { config: { ...reply.config, ...options }, unix: 1797112800 })
  await assert.rejects(apply({ ssid: 'another network' }), { code: 'invalid' })
  await assert.rejects(apply({ focus: 0 }), { code: 'invalid' })
  await assert.rejects(apply({ alarms: [] }), { code: 'invalid' })
  assert.equal((await apply({ long: 18 })).config.ssid, ssid)
  assert.equal((await apply({ forget: true })).config.ssid, '')
  const [sync, settings] = await Promise.all([
    port.request('sync', { unix: 1797112900, tz: -180 }), port.request('get'),
  ])
  assert.notEqual(sync.id, settings.id)
  assert.equal(settings.config.tz, -180)
  assert.equal(settings.synced, true)
  await port.request('preview', { tone: 1, volume: 45 })
  assert.deepEqual(board.preview, { tone: 1, volume: 45 })
  await port.request('stop')
  assert.equal(board.preview, null)
  await port.close()
  assert(!port.connected && !board.opened && !board.readable.locked && !board.writable.locked)
  await assert.rejects(port.request('get'), { code: 'closed' })
})

test('matched replies only, translated errors and no credential echoes', async () => {
  const port = new PixelPort()
  await port.connect()
  for (const code of ['invalid', 'write', 'unknown', 'offset', 'crc', 'busy', 'audio']) {
    board.errorNext = code
    await assert.rejects(port.request('get'), { code, message: /[\u4e00-\u9fff]/ })
  }
  board.errorNext = 'discard-this-value'
  await assert.rejects(port.request('get'), err => !String(err).includes('discard-this-value') && err.code === 'device')

  board.dropNext = 1
  const response = port.request('get')
  await new Promise(resolve => setTimeout(resolve, 0))
  const { id } = board.calls.at(-1)
  board.sendRaw(`PP1 {"id":${id},"cmd":"get"}\nPP1 {"id":${id - 1},"ok":false,"error":"write"}\n`)
  board.sendRaw(`PP1 {"id":${id},"ok":true,"config":{"password":"discard-this-value","focus":42}}\n`)
  assert.deepEqual((await response).config, { focus: 42 })
  await port.close()
})

test('upload snapshots the selected byte range, verifies CRC32, sequences 100 blocks and completes only on finish', async () => {
  const port = new PixelPort()
  await port.connect()
  await assert.rejects(port.upload(new Uint8Array(76799)), { code: 'image' })
  const view = Uint8Array.from({ length: 76802 }, (_, i) => i * 137 + 71).subarray(1, 76801)
  const snapshot = view.slice()
  const progress = []
  const upload = port.upload(view, fraction => {
    if (fraction === 1) assert.equal(board.state.custom, true)
    progress.push(fraction)
  })
  view.fill(0)
  await assert.rejects(port.upload(view), { code: 'busy' })
  await upload
  assert.deepEqual(board.bytes, snapshot)
  assert.deepEqual(progress, Array.from({ length: 101 }, (_, i) => i / 100))
  assert.deepEqual(board.calls.filter(c => c.cmd === 'chunk').map(c => c.offset),
    Array.from({ length: 100 }, (_, i) => i * 768))
  const failed = []
  await assert.rejects(port.upload(view, fraction => {
    failed.push(fraction)
    if (fraction === 0.99) board.transfer.crc++
  }), { code: 'crc' })
  assert(failed.at(-1) < 1)
  assert.deepEqual(board.bytes, snapshot)
  await port.close()
})

test('USB loss rejects pending work once and permits reconnection', async () => {
  let disconnected = 0
  let signal
  const cleanup = new Promise(resolve => { signal = resolve })
  const port = new PixelPort(() => { disconnected++; signal() })
  await port.connect()
  board.dropNext = 1
  const waiting = port.request('get')
  await new Promise(resolve => setTimeout(resolve, 0))
  board.disconnect()
  await assert.rejects(waiting, { code: 'closed' })
  await cleanup
  assert.equal(disconnected, 1)
  assert(!port.connected && !board.opened)
  await port.connect()
  assert(port.connected)
  await port.close()
  assert.equal(disconnected, 1)
})
