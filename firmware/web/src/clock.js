import { asset } from './paths.js'
import { rgb565 } from './wallpaper.js'
import { t } from './i18n.js'
export const scenes = [
  ['lighthouse', '灯塔晨曦', 'First Light'],
  ['city', '霓虹天台', 'Neon Rooftop'],
  ['alpine', '山谷列车', 'Alpine Rail'],
  ['moon', '月下鸟居', 'Moonlit Torii'],
  ['desert', '落日沙海', 'Dusk Dunes'],
  ['cafe', '雨夜咖啡', 'Rainy Café'],
]
export function sceneName(index) {
  if (index === 6) return t('自选像素画', 'Custom artwork')
  if (index === 7) return t('Bing 每日更新', 'Daily Bing wallpaper')
  const [, zh, en] = scenes[index] ?? scenes[0]
  return t(zh, en)
}
const tunes = [
  [
    [659, 220],
    [988, 260],
    [1319, 500],
  ],
  [
    [784, 100],
    [988, 100],
    [1175, 145],
    [0, 85],
    [988, 110],
    [1568, 225],
  ],
  [
    [523, 90],
    [659, 90],
    [784, 90],
    [1047, 155],
    [784, 85],
    [1047, 270],
  ],
]
const speakerTest = [
  [523, 700],
  [0, 70],
  [784, 700],
  [0, 70],
  [1047, 700],
]
let audio,
  voices = []
export function stopSound() {
  for (const voice of voices) voice.stop()
  voices = []
}
export function play(tone, volume) {
  playNotes(tunes[tone], ['sine', 'triangle', 'square'][tone], volume)
}
function playNotes(notes, type, volume) {
  stopSound()
  if (!volume || !window.AudioContext) return
  audio ??= new AudioContext()
  audio.resume().catch(() => {})
  let t = audio.currentTime
  for (const [freq, len] of notes) {
    if (freq) {
      const wave = audio.createOscillator(),
        gain = audio.createGain()
      wave.type = type
      wave.frequency.value = freq
      const peak = volume * (type === 'square' ? 0.001 : 0.003)
      const end = t + len / 1000
      gain.gain.setValueAtTime(0, t)
      gain.gain.linearRampToValueAtTime(peak, t + 0.008)
      if (notes === speakerTest) {
        gain.gain.setValueAtTime(peak, end - 0.015)
        gain.gain.linearRampToValueAtTime(0, end)
      } else gain.gain.exponentialRampToValueAtTime(0.0001, end)
      wave.connect(gain)
      gain.connect(audio.destination)
      wave.start(t)
      wave.stop(end)
      voices.push(wave)
    }
    t += len / 1000
  }
}

export async function createPreview(canvas, onScene, onLanguage) {
  const host = canvas.parentElement
  function resize() {
    host.style.setProperty('--scale', host.getBoundingClientRect().width / 1200)
  }
  new ResizeObserver(resize).observe(host)
  resize()
  const {
    instance: { exports: api },
  } = await WebAssembly.instantiate(await (await fetch(asset('/clock.wasm'))).arrayBuffer())
  const bg = new Uint8Array(api.memory.buffer, api.start(), 76800)
  const ctx = canvas.getContext('2d', { alpha: false })
  const frame = ctx.createImageData(240, 160)
  const menu = [...document.querySelectorAll('[data-mode]')]
  let version = 0,
    alert = false,
    last = -1,
    tone = 0,
    offset = -new Date().getTimezoneOffset()
  function render() {
    const now = new Date(Date.now() + offset * 60000)
    const ptr = api.draw(
      performance.now(),
      now.getUTCFullYear(),
      now.getUTCMonth(),
      now.getUTCDate(),
      now.getUTCDay(),
      now.getUTCHours(),
      now.getUTCMinutes(),
      now.getUTCSeconds(),
    )
    const words = new Uint16Array(api.memory.buffer, ptr, 38400)
    for (let i = 0, j = 0; i < words.length; i++, j += 4) {
      const n = words[i]
      frame.data[j] = ((n >> 11) * 255) / 31
      frame.data[j + 1] = (((n >> 5) & 63) * 255) / 63
      frame.data[j + 2] = ((n & 31) * 255) / 31
      frame.data[j + 3] = 255
    }
    ctx.putImageData(frame, 0, 0)
    const state = api.status()
    const mode = state & 15
    const english = !!(state & 512)
    if (mode === 4 && !(state & 256)) {
      // Match the language of the clock, independent of the website.
      ctx.font = '12px "Fusion Pixel 12px Monospaced SC", monospace'
      ctx.textBaseline = 'top'
      ctx.fillStyle = '#ffd76c'
      ctx.fillText(english ? 'Demo' : '模拟', english ? 85 : 69, 9)
    }
    if (state & 256 && !alert && audio) play(tone, state >> 10)
    if (!(state & 256) && alert) stopSound()
    alert = !!(state & 256)
    if (last !== state) {
      canvas.dataset.page = mode
      canvas.dataset.language = english ? 'en' : 'zh'
      canvas.dataset.wallpaper = (state >> 4) & 15
      for (const b of menu) b.setAttribute('aria-pressed', Number(b.dataset.mode) === (mode === 4 ? 3 : mode))
      last = state
    }
  }
  async function picture(source, id = typeof source === 'number' ? source : 6) {
    const request = ++version
    api.scene(id)
    if (typeof source === 'number') {
      const im = new Image()
      // A board's custom photo or today's Bing cache might not be in the browser.
      im.src = asset(`/scenes/${(scenes[source] ?? scenes[0])[0]}.png`)
      await im.decode()
      if (request !== version) return
      source = document.createElement('canvas')
      source.width = 240
      source.height = 160
      source.getContext('2d').drawImage(im, 0, 0)
    }
    bg.set(rgb565(source))
    render()
  }
  function show(mode) {
    api.show(mode)
    render()
  }
  function tap(x, y) {
    if (window.AudioContext && !audio) {
      audio = new AudioContext()
      audio.resume().catch(() => {})
    }
    render()
    const before = api.status()
    const sound = api.tap(Math.floor(x), Math.floor(y))
    const state = api.status()
    if (sound === 2) playNotes(speakerTest, 'sine', 40)
    else if (sound === 1) play(tone, state >> 10)
    // Only a tap may drive the form. Decoding a photo can synchronously
    // redraw the canvas and must not feed back into another selection.
    if ((before ^ state) & 0xf0) onScene((state >> 4) & 15)
    if ((before ^ state) & 512) onLanguage(state & 512 ? 'en' : 'zh')
    render()
  }
  canvas.addEventListener('click', (e) => tap(e.offsetX, e.offsetY))
  canvas.addEventListener('keydown', (e) => {
    if (['Enter', ' '].includes(e.key)) {
      e.preventDefault()
      tap(121, 104)
    }
    if (e.key === 'Escape') show(0)
  })
  menu.forEach((b) => b.addEventListener('click', () => show(Number(b.dataset.mode))))
  document.querySelector('#try').onclick = () => {
    show(1)
    if (innerWidth <= 720) host.scrollIntoView({ block: 'center' })
  }
  function apply(cfg) {
    tone = cfg.tone
    offset = cfg.tz
    api.timers(
      cfg.focus,
      cfg.short,
      cfg.long,
      cfg.rounds,
      cfg.countdown,
      cfg.autoNext,
      cfg.seconds,
      cfg.volume,
      cfg.tone,
      cfg.brightness,
    )
    cfg.alarms.forEach((a, i) => api.alarm(i, a.hour, a.minute, a.days, a.enabled))
    render()
  }
  await picture(0)
  setInterval(() => {
    if (!document.hidden) render()
  }, 250)
  document.addEventListener('visibilitychange', render)
  function language(code) {
    api.language(code === 'en')
    render()
  }
  return { show, picture, apply, language }
}
