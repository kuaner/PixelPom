import { t } from './i18n.js'

const width = 240
const height = 160
const unavailable = [
  '暂时无法获取 Bing 壁纸，请稍后重试，或选择本地照片。',
  'Could not load the Bing wallpaper. Try again later or choose a local photo.',
]
// The bridge identifies each failure by HTTP status, independently of its response language.
const bingErrors = {
  400: ['请选择今天或此前七天的壁纸。', 'Choose today or one of the previous seven days.'],
  403: [
    'Bing 未开放这张图用作壁纸，请换一天。',
    'Bing does not allow this image as wallpaper. Try another day.',
  ],
  405: ['只支持读取壁纸。', 'Wallpapers are read-only.'],
  409: ['Bing 壁纸已更新，请重新获取。', 'The Bing wallpaper has changed. Load it again.'],
  502: [
    '暂时无法连接 Bing，请稍后重试，或选择本地照片。',
    'Could not reach Bing. Try again later or choose a local photo.',
  ],
}

function imageError(zh, en, Type = Error) {
  const localizedMessage = () => t(zh, en)
  return Object.assign(new Type(localizedMessage()), { localizedMessage })
}

async function request(url, signal, image = false) {
  let failure = unavailable
  try {
    const response = await fetch(url.href, { signal, redirect: 'error' })
    const type = response.headers.get('content-type')?.split(';')[0]
    if (!response.ok) {
      failure = bingErrors[response.status] ?? unavailable
    } else if (!image && type === 'application/json') {
      const data = await response.json()
      if (/^\d{4}-\d{2}-\d{2}$/.test(data.date)) return data
    } else if (image && type === 'image/jpeg') {
      const blob = await response.blob()
      if (blob.size) return { blob }
    }
  } catch {
    signal?.throwIfAborted()
  }
  throw imageError(...failure)
}

/** Load one day in the zh-CN archive. Show copyright and link with the preview. */
export async function fetchBing(day = 0, { signal, base = '/api/bing' } = {}) {
  if (!['number', 'string'].includes(typeof day) || !/^[0-7]$/.test(day)) {
    throw imageError(...bingErrors[400], RangeError)
  }
  const url = new URL(base, globalThis.location?.href)
  url.searchParams.set('day', day)
  const info = await request(url, signal)
  url.searchParams.set('image', '1')
  url.searchParams.set('date', info.date)
  const photo = await request(url, signal, true)
  return { ...info, blob: photo.blob }
}

const clamp = (x, min, max) => Math.min(max, Math.max(min, x))
const fraction = (x) => clamp(Number(x) || 0, 0, 1)
const weights = [3, 5, 2]
const bayer = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5]

// Repeatedly split the group with the greatest total weighted variance at
// its mean. This adapts the palette to the actual photo, including dark ones.
function palette(data, count) {
  function group(points) {
    const sum = [0, 0, 0]
    const square = [0, 0, 0]
    for (const i of points) {
      for (let c = 0; c < 3; c++) {
        const v = data[i + c]
        sum[c] += v
        square[c] += v * v
      }
    }
    const mean = sum.map((v) => v / points.length)
    const error = square.map((v, c) => weights[c] * (v - sum[c] * mean[c]))
    const cost = Math.max(...error)
    return { points, mean, cost, axis: error.indexOf(cost) }
  }
  const groups = [group(Array.from({ length: data.length / 4 }, (_, i) => i * 4))]
  while (groups.length < count) {
    groups.sort((a, b) => a.cost - b.cost)
    const { points, mean, cost, axis } = groups.at(-1)
    if (cost <= 0) break
    const low = [],
      high = []
    for (const i of points) (data[i + axis] < mean[axis] ? low : high).push(i)
    groups.pop()
    groups.push(group(low), group(high))
  }
  // Snap the preview to colors the board can reproduce in RGB565.
  return groups.map(({ mean }) =>
    mean.map((value, c) => {
      const levels = c === 1 ? 63 : 31
      return Math.round((Math.round((value * levels) / 255) * 255) / levels)
    }),
  )
}

function posterize({ width, data }, darkness, dither, count) {
  // Lift shadows toward indigo, warm the highlights and saturate midtones.
  const light = 1 - darkness
  for (let i = 0; i < data.length; i += 4) {
    const luma = (data[i] * 3 + data[i + 1] * 6 + data[i + 2]) / 10
    const contrast = (luma - 128) * 1.08 + 128
    data[i] = light * (contrast + (data[i] - luma) * 1.23 + 9)
    data[i + 1] = light * (contrast + (data[i + 1] - luma) * 1.23 + 6)
    data[i + 2] = light * (contrast + (data[i + 2] - luma) * 1.23 + 21 - luma * 0.09)
  }
  const colors = palette(data, count)
  for (let i = 0; i < data.length; i += 4) {
    let best,
      second,
      d1 = Infinity,
      d2 = Infinity
    for (const color of colors) {
      const r = data[i] - color[0],
        g = data[i + 1] - color[1],
        b = data[i + 2] - color[2]
      const distance = 3 * r * r + 5 * g * g + 2 * b * b
      if (distance < d1) {
        second = best
        d2 = d1
        best = color
        d1 = distance
      } else if (distance < d2) {
        second = color
        d2 = distance
      }
    }
    if (second && dither && d1 > 0) {
      // Project the pixel onto the two nearest colors. A 4x4 ordered pattern
      // mixes them without flickering or adding noise in flat regions.
      let dot = 0,
        norm = 0
      for (let c = 0; c < 3; c++) {
        const delta = second[c] - best[c]
        dot += weights[c] * delta * (data[i + c] - best[c])
        norm += weights[c] * delta * delta
      }
      const p = i / 4
      const threshold = (bayer[((Math.floor(p / width) & 3) << 2) | ((p % width) & 3)] + 0.5) / 16
      if (dot * dither > threshold * norm) best = second
    }
    data.set(best, i)
  }
}

function grid(w, h) {
  const canvas = document.createElement('canvas')
  canvas.width = w
  canvas.height = h
  const context = canvas.getContext('2d', { alpha: false, willReadFrequently: true })
  if (!context)
    throw imageError(
      '浏览器无法处理图片，请尝试使用新版 Chrome 或 Edge。',
      'This browser cannot process images. Try the latest Chrome or Edge.',
    )
  return context
}

/** Process a local File or a Bing Blob entirely in this tab. Returns a 240×160 canvas. */
export async function pixelate(
  blob,
  { darkness = 0.22, detail = 1, dither = 0.35, colors = 48, signal } = {},
) {
  signal?.throwIfAborted()
  if (!(blob instanceof Blob) || !blob.size) throw imageError('请选择一张照片。', 'Choose a photo.')
  if (blob.size > 24 * 1024 * 1024) {
    throw imageError('照片过大，请选择 24 MB 以内的图片。', 'Choose a photo no larger than 24 MB.')
  }
  if (blob.type && !/^image\/(jpe?g|png|webp|avif|bmp|gif)$/i.test(blob.type)) {
    throw imageError(
      '图片格式不支持，请使用 JPG、PNG 或 WebP 照片。',
      'Unsupported image format. Use JPG, PNG or WebP.',
    )
  }
  const factor = Math.max(16, Math.round(fraction(detail) * 80))
  const w = 3 * factor,
    h = 2 * factor
  const ctx = grid(w, h)
  let bitmap
  try {
    bitmap = await createImageBitmap(blob, { imageOrientation: 'from-image' })
    signal?.throwIfAborted()
    const scale = Math.max(w / bitmap.width, h / bitmap.height)
    const sw = w / scale,
      sh = h / scale
    ctx.fillStyle = '#171630'
    ctx.fillRect(0, 0, w, h)
    ctx.imageSmoothingQuality = 'high'
    ctx.drawImage(bitmap, (bitmap.width - sw) / 2, (bitmap.height - sh) / 2, sw, sh, 0, 0, w, h)
  } catch {
    signal?.throwIfAborted()
    throw imageError(
      '无法读取照片，请尝试其他 JPG、PNG 或 WebP 文件。',
      'Could not read this photo. Try another JPG, PNG or WebP file.',
    )
  } finally {
    bitmap?.close()
  }
  const frame = ctx.getImageData(0, 0, w, h)
  posterize(frame, fraction(darkness), fraction(dither), clamp(Math.round(colors) || 48, 8, 96))
  ctx.putImageData(frame, 0, 0)
  if (w === width) return ctx.canvas
  const out = grid(width, height)
  out.imageSmoothingEnabled = false
  out.drawImage(ctx.canvas, 0, 0, width, height)
  return out.canvas
}

/** Row-major RGB565 for serial upload. The ESP32-S3 stores words little-endian. */
export function rgb565(canvas, littleEndian = true) {
  if (canvas.width !== width || canvas.height !== height) {
    throw imageError('壁纸尺寸应为 240×160。', 'The wallpaper must be 240 × 160 pixels.', RangeError)
  }
  const data = canvas.getContext('2d').getImageData(0, 0, width, height).data
  const bytes = new Uint8Array(width * height * 2)
  const view = new DataView(bytes.buffer)
  for (let i = 0; i < data.length; i += 4) {
    const word = ((data[i] & 248) << 8) | ((data[i + 1] & 252) << 3) | (data[i + 2] >> 3)
    view.setUint16(i / 2, word, littleEndian)
  }
  return bytes
}
