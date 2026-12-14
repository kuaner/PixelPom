import { t } from './i18n.js'

// The device shares its serial console with firmware boot logs. Only parse
// newline-terminated PP1 replies matching a live request on this connection.
const encoder = new TextEncoder()
const messages = {
  invalid: ['配置内容无效，请检查输入范围。', 'Invalid settings. Check the allowed ranges.'],
  write: ['设备写入失败，请重新尝试。', 'Could not save to the clock. Try again.'],
  unknown: ['时钟无法识别这条指令。', 'The clock did not recognize this command.'],
  offset: ['壁纸数据顺序不正确，请重新上传。', 'Wallpaper data arrived out of order. Upload it again.'],
  crc: ['壁纸校验失败，请重新上传。', 'Wallpaper verification failed. Upload it again.'],
  busy: ['设备正忙，请稍后再试。', 'The clock is busy. Try again in a moment.'],
  audio: ['设备音频输出未就绪，请重启设备。', 'Audio output is unavailable. Restart the clock.'],
  timeout: ['设备响应超时，请检查连接后重试。', 'The clock timed out. Check the connection and try again.'],
  closed: ['串口已断开，请重新连接设备。', 'The serial port disconnected. Reconnect the clock.'],
  unsupported: [
    '请用电脑上的 Chrome 或 Edge 打开 HTTPS 页面，再连接设备。',
    'Open the HTTPS site in Chrome or Edge on a computer to connect the clock.',
  ],
  NotFoundError: ['未选择串口。', 'No serial port selected.'],
  SecurityError: [
    '浏览器未允许访问串口，请检查网站权限。',
    'Serial access blocked. Check site permissions.',
  ],
  open: [
    '无法打开串口，请关闭其他占用串口的程序后重试。',
    'Could not open the serial port. Close other apps using it and try again.',
  ],
  boot: [
    '未收到像素时钟的响应，请确认已刷入固件并选择正确的串口。',
    'No response from PixelPom. Check that the firmware is installed and the correct serial port is selected.',
  ],
  image: ['壁纸需要 76800 字节的像素数据。', 'A wallpaper requires 76,800 bytes of pixel data.'],
  device: ['设备操作失败，请重试。', 'The operation failed. Try again.'],
}

class PortError extends Error {
  constructor(code) {
    // Never interpolate raw replies, request contents, or browser exceptions.
    if (typeof code !== 'string' || !Object.hasOwn(messages, code)) code = 'device'
    const localizedMessage = () => t(...messages[code])
    super(localizedMessage())
    this.code = code
    this.localizedMessage = localizedMessage
  }
}

function crc32(bytes) {
  let crc = 0xffffffff
  for (const byte of bytes) {
    crc ^= byte
    for (let bit = 0; bit < 8; bit++) crc = (crc >>> 1) ^ (crc & 1 ? 0xedb88320 : 0)
  }
  return (crc ^ 0xffffffff) >>> 0
}

export class PixelPort {
  #session = null
  #closing = null
  #nextId = 1
  #onDisconnect

  constructor(onDisconnect) {
    this.#onDisconnect = onDisconnect
  }

  get connected() {
    return !!this.#session?.ready
  }

  async connect() {
    if (!navigator.serial) throw new PortError('unsupported')
    if (this.#session || this.#closing) throw new PortError('busy')
    const session = { pending: new Map(), ready: false }
    this.#session = session
    try {
      const port = await navigator.serial.requestPort()
      if (session !== this.#session) throw new PortError('closed')
      await port.open({ baudRate: 115200, bufferSize: 4096 })
      if (session !== this.#session) {
        await port.close()
        throw new PortError('closed')
      }
      session.port = port
      session.lost = () => this.#release(session, true)
      port.addEventListener('disconnect', session.lost)
      // On the S3 built-in USB-JTAG port, changing DTR/RTS together on macOS
      // may reset the whole clock, including running timers. Only release boot
      // lines explicitly on external USB-to-UART bridges.
      const info = port.getInfo?.()
      if (info?.usbVendorId !== 0x303a || info.usbProductId !== 0x1001) {
        await port.setSignals({ dataTerminalReady: false, requestToSend: false })
      }
      if (session !== this.#session) throw new PortError('closed')
      session.reader = port.readable.getReader()
      session.writer = port.writable.getWriter()
      this.#read(session)

      // Some USB bridges briefly reset the S3 when the port opens. Only the
      // read-only handshake is safe to retry. Never repeat a timed-out write.
      const until = performance.now() + 7000
      while (performance.now() < until) {
        try {
          const state = await this.#send(session, 'get', {}, Math.min(1000, until - performance.now()))
          if (session !== this.#session) throw new PortError('closed')
          session.ready = true
          return state
        } catch (error) {
          if (error.code !== 'timeout' && error.code !== 'busy') throw error
          await new Promise((resolve) => setTimeout(resolve, 100))
        }
      }
      throw new PortError('boot')
    } catch (error) {
      await this.#release(session, false)
      if (error instanceof PortError) throw error
      throw new PortError(['NotFoundError', 'SecurityError'].includes(error.name) ? error.name : 'open')
    }
  }

  async #read(session) {
    const decoder = new TextDecoder()
    let buffer = ''
    try {
      while (this.#session === session) {
        const { value, done } = await session.reader.read()
        if (done) break
        buffer += decoder.decode(value, { stream: true })
        const lines = buffer.split('\n')
        buffer = lines.pop().slice(-8192)
        for (const line of lines) {
          const start = line.indexOf('PP1 ')
          if (start < 0) continue
          let reply
          try {
            reply = JSON.parse(line.slice(start + 4))
          } catch {
            continue
          }
          if (typeof reply?.ok !== 'boolean') continue
          const request = session.pending.get(reply.id)
          if (!request) continue
          if (reply.ok) {
            delete reply.password
            delete reply.config?.password
            delete reply.config?.forget
            request.resolve(reply)
          } else {
            request.reject(new PortError(reply.error))
          }
        }
      }
    } catch {
      /* USB removal can end or reject the stream. */
    }
    await this.#release(session, true)
  }

  async #send(session, cmd, fields, timeout) {
    if (!session || session !== this.#session) throw new PortError('closed')
    if (!fields || Object.hasOwn(fields, 'id') || Object.hasOwn(fields, 'cmd'))
      throw new PortError('invalid')
    const id = this.#nextId++
    const line = encoder.encode(`PP1 ${JSON.stringify({ id, cmd, ...fields })}\n`)
    let timer
    try {
      return await new Promise((resolve, reject) => {
        session.pending.set(id, { resolve, reject })
        timer = setTimeout(() => reject(new PortError('timeout')), timeout)
        session.writer.write(line).catch(session.lost)
      })
    } finally {
      clearTimeout(timer)
      session.pending.delete(id)
    }
  }

  async request(cmd, fields = {}) {
    if (!this.connected) throw new PortError('closed')
    return this.#send(this.#session, cmd, fields, 5000)
  }

  async upload(bytes, progress = () => {}) {
    const session = this.#session
    if (!this.connected) throw new PortError('closed')
    if (session.uploading) throw new PortError('busy')
    if (bytes?.byteLength !== 76800 || !(ArrayBuffer.isView(bytes) || bytes instanceof ArrayBuffer)) {
      throw new PortError('image')
    }
    // Snapshot the actual byte range, including views into a larger canvas.
    const data = ArrayBuffer.isView(bytes)
      ? new Uint8Array(bytes.buffer, bytes.byteOffset, bytes.byteLength).slice()
      : new Uint8Array(bytes.slice(0))
    session.uploading = true
    try {
      progress(0)
      await this.#send(session, 'begin', { crc: crc32(data) }, 12000)
      for (let offset = 0; offset < data.length; offset += 768) {
        const part = data.subarray(offset, offset + 768)
        await this.#send(session, 'chunk', { offset, data: btoa(String.fromCharCode(...part)) }, 5000)
        if (offset + part.length < data.length) progress((offset + part.length) / data.length)
      }
      const reply = await this.#send(session, 'finish', {}, 12000)
      progress(1)
      return reply
    } finally {
      session.uploading = false
    }
  }

  async close() {
    await this.#release(this.#session, false)
  }

  #release(session, unexpected) {
    if (!session || session !== this.#session) return this.#closing
    this.#session = null
    session.port?.removeEventListener('disconnect', session.lost)
    for (const request of session.pending.values()) request.reject(new PortError('closed'))
    this.#closing = (async () => {
      await Promise.allSettled([session.reader?.cancel(), session.writer?.abort()])
      session.reader?.releaseLock()
      session.writer?.releaseLock()
      try {
        await session.port?.close()
      } catch {
        /* Already unplugged. */
      }
      this.#closing = null
      if (unexpected && session.ready) this.#onDisconnect?.()
    })()
    return this.#closing
  }
}
