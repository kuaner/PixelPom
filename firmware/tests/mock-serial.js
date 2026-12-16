// Load in Playwright via page.addInitScript({ path: '.../mock-serial.js' }).
// This test fixture stays outside web/ and never runs on the published site.
(() => {
  const encoder = new TextEncoder()
  const crcTable = Uint32Array.from({ length: 256 }, (_, n) => {
    for (let i = 0; i < 8; i++) n = (n & 1) ? (n >>> 1) ^ 0xedb88320 : n >>> 1
    return n
  })
  const inRange = (v, min, max) => Number.isInteger(v) && v >= min && v <= max
  const ranges = {
    focus: [1, 99], short: [1, 99], long: [1, 99], rounds: [1, 12], countdown: [1, 5999],
    brightness: [5, 100], volume: [0, 100], tone: [0, 2], scene: [0, 7], tz: [-720, 840],
  }

  // Match src/config.c, including the complete set of required fields.
  function validConfig(c, previousSSID) {
    if (!c || Object.entries(ranges).some(([k, range]) => !inRange(c[k], ...range))) return false
    if ('lang' in c && !['zh', 'en'].includes(c.lang)) return false
    if (['night', 'seconds', 'autoNext', 'flip'].some(k => typeof c[k] !== 'boolean')) return false
    if (!Array.isArray(c.alarms) || c.alarms.length !== 3 || !c.alarms.every(a =>
      a && inRange(a.hour, 0, 23) && inRange(a.minute, 0, 59) &&
      typeof a.enabled === 'boolean' && inRange(a.days, a.enabled ? 1 : 0, 127))) return false
    if (c.forget) return c.scene !== 7
    const ssid = c.ssid === undefined ? previousSSID : c.ssid
    if (typeof ssid !== 'string' || encoder.encode(ssid).length > 32 || (c.scene === 7 && !ssid)) return false
    if (ssid !== previousSSID && !ssid) return false
    if (c.password === undefined) return ssid === previousSSID
    if (typeof c.password !== 'string' || c.ssid === undefined) return false
    const count = encoder.encode(c.password).length
    return !count || (!!ssid && count >= 8 && count <= 63)
  }

  class MockPort extends EventTarget {
    state = {
      version: '1.3.0', online: false, synced: false, custom: false, daily: false, audio: true,
      networkInitialized: true, ntp: false, today: false, audioTests: 0, audioErrors: 0,
      config: {
        lang: 'zh',
        focus: 25, short: 5, long: 15, rounds: 4, autoNext: false, countdown: 600,
        alarms: [
          { hour: 7, minute: 30, days: 31, enabled: false },
          { hour: 12, minute: 30, days: 127, enabled: false },
          { hour: 18, minute: 0, days: 31, enabled: false },
        ],
        brightness: 75, volume: 35, tone: 0, scene: 0, tz: 480, night: true, seconds: false, flip: false, ssid: '',
      },
    }
    calls = []
    dropNext = 0
    errorNext = ''
    opened = false

    async open(options) {
      if (this.opened) throw new DOMException('In use', 'InvalidStateError')
      this.options = options
      this.opened = true
      this.readable = new ReadableStream({ start: controller => { this.input = controller } })
      this.writable = new WritableStream({ write: data => this.receive(data) })
      this.sendRaw('ESP-ROM:esp32s3\r\nPP1 bad JSON\r\n')
    }

    async setSignals(signals) { this.signals = signals }

    async close() {
      if (this.readable.locked || this.writable.locked) throw new Error('Serial stream still locked')
      this.opened = false
      this.transfer = null
    }

    disconnect() {
      this.input.close()
      this.dispatchEvent(new Event('disconnect'))
    }

    sendRaw(line) { this.input.enqueue(encoder.encode(line)) }

    receive(data) {
      const line = new TextDecoder().decode(data)
      if (!line.startsWith('PP1 ') || !line.endsWith('\n')) throw new Error('Bad PP1 frame')
      const req = JSON.parse(line.slice(4))
      const { id, cmd, offset } = req
      // Do not retain user credentials or raw requests, even in test history.
      this.calls.push({ id, cmd, offset })
      if (this.dropNext > 0) { this.dropNext--; return }
      const result = this.errorNext ? { error: this.errorNext } : this.respond(req)
      this.errorNext = ''
      const lineOut = encoder.encode(`PP1 ${JSON.stringify({ id, ok: !result.error, ...result })}\r\n`)
      // Split the prefix and, when possible, a multibyte character.
      const split = lineOut.findIndex(byte => byte >= 0xc0)
      const end = split < 0 ? Math.floor(lineOut.length / 2) : split + 1
      this.input.enqueue(lineOut.slice(0, 2))
      this.input.enqueue(lineOut.slice(2, end))
      this.input.enqueue(lineOut.slice(end))
    }

    respond(req) {
      const config = this.state.config
      switch (req.cmd) {
        case 'get': return this.state
        case 'wifi': {
          if (req.unix !== undefined || !req.config ||
            Object.keys(req.config).some(k => !['ssid', 'password', 'forget'].includes(k))) return { error: 'invalid' }
          const { ssid, forget } = req.config
          if (!forget && (!ssid || !validConfig({ ...config, ...req.config }, config.ssid))) return { error: 'invalid' }
          config.ssid = forget ? '' : ssid
          this.state.online = !!config.ssid
          return this.state
        }
        case 'set':
          if (!validConfig(req.config, config.ssid)) return { error: 'invalid' }
          for (const key of Object.keys(config)) {
            if (Object.hasOwn(req.config, key)) config[key] = req.config[key]
          }
          if (req.config.forget) config.ssid = ''
          this.state.online = !!config.ssid
          if (req.unix) this.state.synced = true
          return this.state
        case 'sync':
          if (!inRange(req.tz, ...ranges.tz)) return { error: 'invalid' }
          config.tz = req.tz
          this.state.synced = true
          return this.state
        case 'preview':
          if (!inRange(req.tone, ...ranges.tone) || !inRange(req.volume, ...ranges.volume)) return { error: 'invalid' }
          if (!this.state.audio) return { error: 'audio' }
          this.preview = { tone: req.tone, volume: req.volume }
          return {}
        case 'speakerTest':
          if (!this.state.audio) return { error: 'audio' }
          this.state.audioTests++
          Object.assign(this.state, { bclkHz: 1536000, lrclkHz: 48000, dataEdges: 4321 })
          return {}
        case 'stop': this.preview = null; return {}
        case 'begin':
          this.transfer = { crc: req.crc, bytes: new Uint8Array(76800), offset: 0 }
          return {}
        case 'chunk': {
          const image = this.transfer
          if (!image || req.offset !== image.offset) return { error: 'offset' }
          const part = Uint8Array.from(atob(req.data), c => c.charCodeAt(0))
          if (!part.length || part.length > 768 || image.offset + part.length > image.bytes.length) {
            return { error: 'invalid' }
          }
          image.bytes.set(part, image.offset)
          image.offset += part.length
          return {}
        }
        case 'finish': {
          const image = this.transfer
          if (!image || image.offset !== image.bytes.length) return { error: 'offset' }
          let crc = 0xffffffff
          for (const b of image.bytes) crc = (crc >>> 8) ^ crcTable[(crc ^ b) & 255]
          if ((~crc >>> 0) !== image.crc) return { error: 'crc' }
          this.bytes = image.bytes
          this.transfer = null
          this.state.custom = true
          return {}
        }
        default: return { error: 'unknown' }
      }
    }
  }

  const port = globalThis.pixelMock = new MockPort()
  const serial = new EventTarget()
  serial.requestPort = async () => port
  serial.getPorts = async () => [port]
  Object.defineProperty(navigator, 'serial', { configurable: true, value: serial })
})()
