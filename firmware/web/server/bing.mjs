// A same-origin bridge for the Bing archive, which does not send CORS headers.
// Each of the eight slots holds one metadata request and at most one 2 MiB JPEG.
const hosts = ['www.bing.com', 'cn.bing.com']
const cache = new Array(8)
const maxImage = 2 * 1024 * 1024

async function download(host, path, type, limit) {
  const response = await fetch(`https://${host}${path}`, {
    signal: AbortSignal.timeout(4200),
    redirect: 'error',
    headers: { Accept: type, 'Accept-Language': 'zh-CN' },
  })
  if (
    !response.ok ||
    response.headers.get('content-type')?.split(';')[0] !== type ||
    Number(response.headers.get('content-length')) > limit
  ) {
    await response.body?.cancel()
    throw new Error('Invalid Bing response')
  }
  const chunks = []
  let bytes = 0
  for await (const chunk of response.body) {
    bytes += chunk.length
    if (bytes > limit) throw new Error('Bing response too large')
    chunks.push(chunk)
  }
  return Buffer.concat(chunks, bytes)
}

async function withFallback(read) {
  try {
    return await read(hosts[0])
  } catch {
    return read(hosts[1])
  }
}

async function metadata(day) {
  const path = `/HPImageArchive.aspx?format=js&idx=${day}&n=1&mkt=zh-CN`
  return withFallback(async (host) => {
    const data = await download(host, path, 'application/json', 48 * 1024)
    const item = JSON.parse(data).images?.[0]
    // Only rebuild a fixed Bing thumbnail path from its identifier. Never follow
    // the archive's URLs or let the browser supply an arbitrary upstream path.
    const id = /^\/th\?id=(OHR\.[A-Za-z0-9_-]{1,120})$/.exec(item?.urlbase)?.[1]
    if (!id || !/^\d{8}$/.test(item.enddate) || typeof item.copyright !== 'string') {
      throw new Error('Invalid Bing archive entry')
    }
    const link = new URL(item.copyrightlink || '/', 'https://www.bing.com')
    // In the zh-CN archive, enddate is the local calendar day (UTC+8).
    const date = item.enddate.replace(/^(....)(..)(..)$/, '$1-$2-$3')
    return {
      id,
      permitted: item.wp === true,
      info: {
        date,
        title: String(item.title || 'Bing 每日壁纸').slice(0, 140),
        copyright: item.copyright.slice(0, 500),
        link:
          hosts.includes(link.hostname) && link.protocol === 'https:' && link.pathname === '/search'
            ? `https://www.bing.com/search${link.search}`
            : 'https://www.bing.com/',
      },
    }
  })
}

function entry(day) {
  const now = Date.now()
  if (cache[day]?.expires > now) return cache[day]
  const midnight = now + 86_400_000 - ((now + 8 * 3_600_000) % 86_400_000)
  const current = { expires: Math.min(midnight, now + 20 * 60_000) }
  current.metadata = metadata(day).catch((error) => {
    current.expires = Date.now() + 5000
    throw error
  })
  cache[day] = current
  return current
}

async function photo(id) {
  return withFallback(async (host) => {
    const data = await download(host, `/th?id=${id}_1366x768.jpg`, 'image/jpeg', maxImage)
    if (
      data.length < 2048 ||
      data[0] !== 255 ||
      data[1] !== 216 ||
      data[2] !== 255 ||
      data.at(-2) !== 255 ||
      data.at(-1) !== 217
    ) {
      throw new Error('Invalid Bing JPEG')
    }
    return data
  })
}

/** Connect/Vite middleware for GET /api/bing?day=0[&image=1&date=YYYY-MM-DD]. */
export async function bingMiddleware(req, res, next) {
  if (req.url?.split('?')[0] !== '/api/bing') return next()
  const query = new URL(req.url, 'http://localhost').searchParams
  const day = query.get('day') ?? '0'
  const image = query.get('image')
  const date = query.get('date')
  res.setHeader('X-Content-Type-Options', 'nosniff')
  res.setHeader('Cache-Control', 'no-store')
  function send(status, body) {
    const jpeg = Buffer.isBuffer(body)
    const data = jpeg ? body : Buffer.from(JSON.stringify(body))
    res.writeHead(status, {
      'Content-Type': jpeg ? 'image/jpeg' : 'application/json; charset=utf-8',
      'Content-Length': data.length,
    })
    res.end(req.method === 'HEAD' ? undefined : data)
  }
  if (!['GET', 'HEAD'].includes(req.method)) {
    res.setHeader('Allow', 'GET, HEAD')
    return send(405, { error: '只支持读取壁纸。' })
  }
  if (
    !/^[0-7]$/.test(day) ||
    (image !== null && image !== '1') ||
    (date !== null && !/^\d{4}-\d{2}-\d{2}$/.test(date)) ||
    [...query.keys()].some((k) => !['day', 'image', 'date'].includes(k) || query.getAll(k).length > 1)
  ) {
    return send(400, { error: '请选择今天或此前七天的壁纸。' })
  }
  try {
    const slot = entry(Number(day))
    const { info, id, permitted } = await slot.metadata
    if (!permitted) return send(403, { error: 'Bing 未开放这张图用作壁纸，请换一天。' })
    if (date && date !== info.date) return send(409, { error: 'Bing 壁纸已更新，请重新获取。' })
    if (!image) return send(200, info)
    slot.photo ??= photo(id).catch((error) => {
      slot.photo = undefined
      throw error
    })
    return send(200, await slot.photo)
  } catch {
    return send(502, { error: '暂时无法连接 Bing，请稍后重试，或选择本地照片。' })
  }
}
