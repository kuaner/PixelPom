import { asset, local } from './paths.js'
import { fetchBing, pixelate } from './wallpaper.js'
import { sceneName, scenes } from './clock.js'
import { t } from './i18n.js'
const el = (id) => document.getElementById(id)
export function studio(current, select) {
  const box = el('studio'),
    proof = el('proof').getContext('2d'),
    source = el('source'),
    days = el('day'),
    msg = el('work-message'),
    use = el('use-art')
  let token,
    photo,
    canvas,
    sample,
    message,
    revision = 0,
    delay,
    fromBing = false
  const status = (describe, error = false) => {
    message = describe
    msg.textContent = message()
    msg.classList.toggle('error', error)
  }
  const failure = (e) =>
    status(
      e.localizedMessage ??
        (() => t('无法处理图片，请尝试其他照片。', 'Could not process this image. Try another photo.')),
      true,
    )
  function describeSample() {
    if (sample != null)
      source.textContent = `${sceneName(sample)} · ${t('选择照片或 Bing 图片试试', 'Try a photo or a Bing image')}`
  }
  // Keep the selection, preview, file name and original Bing credit across language changes.
  function updateLanguage() {
    days.options[0].text = t('Bing 每日一图', 'Bing daily image')
    days.options[1].text = t('Bing · 今天', 'Bing · Today')
    days.options[2].text = t('Bing · 昨天', 'Bing · Yesterday')
    for (let n = 2; n < 8; n++) days.options[n + 1].text = t(`Bing · ${n} 天前`, `Bing · ${n} days ago`)
    describeSample()
    if (message) msg.textContent = message()
  }
  days.add(new Option('', ''))
  for (let n = 0; n < 8; n++) days.add(new Option('', n))
  updateLanguage()

  async function process() {
    if (!photo || !box.open) return
    const call = ++revision
    use.disabled = true
    try {
      const result = await pixelate(photo, {
        detail: 1 - el('coarse').value / 100,
        darkness: el('shade').value / 100,
        dither: el('dither').value / 100,
        colors: +el('palette').value,
        signal: token.signal,
      })
      if (call !== revision || !box.open) return
      canvas = result
      proof.drawImage(canvas, 0, 0)
      use.disabled = false
      status(() => t('240 × 160 像素 · RGB565 · 75 KiB', '240 × 160 pixels · RGB565 · 75 KiB'))
    } catch (e) {
      if (call === revision && e.name !== 'AbortError') failure(e)
    }
  }
  async function load(day, file) {
    token?.abort()
    token = new AbortController()
    const { signal } = token
    ++revision
    photo = null
    canvas = null
    use.disabled = true
    fromBing = false
    sample = null
    source.replaceChildren()
    proof.clearRect(0, 0, 240, 160)
    status(() =>
      day != null
        ? t('正在获取 Bing 壁纸…', 'Loading Bing wallpaper…')
        : t('正在处理图片…', 'Processing image…'),
    )
    try {
      if (day != null) {
        days.value = day
        const result = await fetchBing(day, { signal })
        signal.throwIfAborted()
        const link = document.createElement('a')
        link.href = result.link
        link.textContent = result.copyright
        link.target = '_blank'
        link.rel = 'noreferrer'
        source.append(`${result.date} `, link)
        photo = result.blob
        fromBing = true
      } else if (file) {
        days.value = ''
        photo = file
        source.textContent = file.name
      } else {
        days.value = ''
        const selected = current()
        const index = scenes[selected] ? selected : 0
        const [key] = scenes[index]
        const blob = await (await fetch(asset(`/scenes/${key}.png`), { signal })).blob()
        signal.throwIfAborted()
        photo = blob
        sample = index
        describeSample()
      }
      await process()
    } catch (e) {
      if (!signal.aborted) {
        failure(e)
        days.value = ''
      }
    }
  }
  days.onchange = () => load(days.value === '' ? null : +days.value)
  el('pick').onclick = () => el('file').click()
  el('file').onchange = ({ target }) => {
    if (target.files[0]) load(null, target.files[0])
    target.value = ''
  }
  for (const id of ['coarse', 'shade', 'palette', 'dither'])
    el(id).oninput = () => {
      use.disabled = true
      revision++
      clearTimeout(delay)
      delay = setTimeout(process, 70)
    }
  document.querySelectorAll('[data-art]').forEach(
    (b) =>
      (b.onclick = () => {
        box.showModal()
        load(!local && b.hasAttribute('data-bing') ? 0 : null)
      }),
  )
  box.querySelector('.close').onclick = () => box.close()
  box.onclose = () => {
    token?.abort()
    revision++
    clearTimeout(delay)
    photo = null
  }
  use.onclick = () => {
    if (!canvas) return
    box.close()
    select(6, canvas)
  }
  el('daily').onclick = () => {
    box.close()
    select(7, fromBing && days.value === '0' ? canvas : null)
  }
  return updateLanguage
}
