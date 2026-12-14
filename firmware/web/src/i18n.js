// The website and the clock each have their own language preference.
const storageKey = 'pixelpom.language'

function preferredLanguage() {
  if (typeof document === 'undefined') return 'zh'
  try {
    const saved = localStorage.getItem(storageKey)
    if (saved === 'zh' || saved === 'en') return saved
  } catch {
    // A private browser window or a local HTML file may have no storage.
  }
  return /^zh(?:-|$)/i.test(navigator.language) ? 'zh' : 'en'
}

let current = preferredLanguage()

export function lang() {
  return current
}

export function t(zh, en) {
  return current === 'zh' ? zh : en
}

export function initLanguage(onChange) {
  if (typeof document === 'undefined') return

  // Each data-en marks one direct text node. Keep the actual node so icons,
  // controls, slots and any live status that replaces it remain untouched.
  const render = []
  for (const el of document.querySelectorAll('[data-en]')) {
    const text = [...el.childNodes].find((n) => n.nodeType === Node.TEXT_NODE && n.data.trim())
    if (!text) continue
    const zh = text.data
    render.push(() => {
      text.data = t(zh, el.dataset.en)
    })
  }
  for (const name of ['aria-label', 'alt', 'placeholder', 'content', 'title']) {
    const key = `data-en-${name}`
    for (const el of document.querySelectorAll(`[${key}]`)) {
      const zh = el.getAttribute(name)
      render.push(() => el.setAttribute(name, t(zh, el.getAttribute(key))))
    }
  }

  function apply() {
    document.documentElement.lang = t('zh-CN', 'en')
    for (const translate of render) translate()
  }

  apply()
  document.getElementById('language').onclick = () => {
    current = t('en', 'zh')
    try {
      localStorage.setItem(storageKey, current)
    } catch {
      // The selection still works for this visit.
    }
    apply()
    onChange?.()
  }
}
