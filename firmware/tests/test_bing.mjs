// Offline integration test. The real HTTP bridge runs on loopback and all
// upstream requests receive synthetic responses, including the JPEG markers.
import assert from 'node:assert/strict'
import { createServer } from 'node:http'
import { after, test } from 'node:test'
import { bingMiddleware } from '../web/server/bing.mjs'
import { fetchBing } from '../web/src/wallpaper.js'

const server = createServer((req, res) => bingMiddleware(req, res, () => res.end('other route')))
await new Promise(resolve => server.listen(0, '127.0.0.1', resolve))
const origin = `http://127.0.0.1:${server.address().port}`
const base = `${origin}/api/bing`
const original = globalThis.fetch
const upstream = []
const jpeg = new Uint8Array(3000)
jpeg.set([255, 216, 255])
jpeg.set([255, 217], jpeg.length - 2)
globalThis.fetch = async (input, init) => {
  const url = new URL(input)
  if (url.origin === origin) return original(input, init)
  upstream.push({ url, init })
  const index = url.searchParams.get('idx')
  if (url.pathname === '/HPImageArchive.aspx') {
    if (index === '5' && url.hostname === 'www.bing.com') throw new Error('offline')
    const item = {
      title: 'Sample', copyright: 'Photo by Example', enddate: '20260201', wp: index !== '1',
      urlbase: index === '2' ? '//example.org/photo' : `/th?id=OHR.Pine${index}_ZH-CN1234`,
      copyrightlink: index === '5' ? 'https://example.org/search' : 'https://www.bing.com/search?q=pine',
    }
    return Response.json({ images: [item] })
  }
  const id = url.searchParams.get('id')
  const body = id.includes('Pine3') ? new Uint8Array(2 * 1024 * 1024 + 1)
             : id.includes('Pine4') ? jpeg.subarray(0, -2) : jpeg
  return new Response(body, { headers: { 'content-type': 'image/jpeg' } })
}
after(() => {
  globalThis.fetch = original
  server.close()
})

test('malformed offsets, duplicate parameters and unknown fields are rejected locally', async () => {
  const count = upstream.length
  for (const query of ['day=-1', 'day=8', 'day=00', 'day=0&day=1', 'url=https://example.org', 'image=2']) {
    assert.equal((await fetch(`${base}?${query}`)).status, 400)
  }
  for (const day of [-1, 1.5, '08', [], null]) await assert.rejects(fetchBing(day, { base }), RangeError)
  assert.equal((await fetch(base, { method: 'POST' })).status, 405)
  assert.equal(await (await fetch(`${origin}/other`)).text(), 'other route')
  assert.equal(upstream.length, count)
})

test('parallel callers share one attributed archive response and one thumbnail', async () => {
  const count = upstream.length
  const entries = await Promise.all(Array.from({ length: 6 }, () => fetchBing(0, { base })))
  for (const entry of entries) {
    assert.equal(entry.title, 'Sample')
    assert.equal(entry.date, '2026-02-01')
    assert.equal(entry.link, 'https://www.bing.com/search?q=pine')
    assert.equal(entry.copyright, 'Photo by Example')
    assert.equal(entry.blob.type, 'image/jpeg')
    assert.equal(entry.blob.size, jpeg.length)
  }
  assert.equal(upstream.length - count, 2)
  assert.equal(upstream.at(-1).url.href, 'https://www.bing.com/th?id=OHR.Pine0_ZH-CN1234_1366x768.jpg')
  assert.equal((await fetch(`${base}?day=0&image=1&date=2026-01-31`)).status, 409)
  const head = await fetch(`${base}?day=0&image=1`, { method: 'HEAD' })
  assert.equal(head.headers.get('content-length'), String(jpeg.length))
  assert.equal(await head.text(), '')
})

test('blocked, foreign, oversized and truncated results are never served as photos', async () => {
  await assert.rejects(fetchBing(1, { base }), /未开放/)
  for (const day of [2, 3, 4]) await assert.rejects(fetchBing(day, { base }), /稍后重试/)
  assert(!upstream.some(({ url }) => url.searchParams.get('id')?.includes('Pine1')))
  assert(upstream.every(({ url, init }) => url.origin === 'https://www.bing.com'
    ? init.redirect === 'error' : url.origin === 'https://cn.bing.com' && init.redirect === 'error'))
})

test('network fallback keeps attribution on Bing and respects cancellation', async () => {
  const entry = await fetchBing(5, { base })
  assert.equal(entry.link, 'https://www.bing.com/')
  assert(upstream.some(({ url }) => url.hostname === 'cn.bing.com' && url.searchParams.get('idx') === '5'))
  await assert.rejects(fetchBing(7, { base, signal: AbortSignal.abort() }), { name: 'AbortError' })
})
