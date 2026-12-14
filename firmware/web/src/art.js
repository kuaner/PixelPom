// Pixel icons use the same small, hard-edged strokes as the hardware UI.
const paths = {
  clock:
    'M5 1h6v1h2v1h1v2h1v6h-1v2h-1v1h-2v1H5v-1H3v-1H2v-2H1V5h1V3h1V2h2zm0 2v1H4v1H3v6h1v1h1v1h6v-1h1v-1h1V5h-1V4h-1V3H5zm2 1h2v4h2v2H7z',
  sliders: 'M1 3h3V1h2v2h9v2H6v2H4V5H1zm0 8h8V9h2v2h4v2h-4v2H9v-2H1z',
  chip: 'M4 0h2v2h4V0h2v2h2v2h2v2h-2v4h2v2h-2v2h-2v2h-2v-2H6v2H4v-2H2v-2H0v-2h2V6H0V4h2V2h2zm0 4v8h8V4zm2 2h4v4H6z',
  download: 'M7 1h2v6h2V5h2v2h-2v2H9v2H7V9H5V7H3V5h2v2h2zM1 10h2v3h10v-3h2v5H1z',
  play: 'M3 1h2v1h2v2h2v1h2v2h2v2h-2v2H9v1H7v2H5v1H3z',
  tomato:
    'M6 0h2v2h2V1h3v2h-2v1h2v1h2v2h1v5h-2v2h-2v1H4v-1H2v-2H0V7h1V5h2V4h2V3H3V1h3zm-2 6v1H2v4h1v1h2v1h6v-1h2v-1h1V7h-2V6H9v1H7V6z',
  sand: 'M2 1h12v2h-1v3h-2v1H9v2h2v1h2v3h1v2H2v-2h1v-3h2V9h2V7H5V6H3V3H2zm3 2v2h2v1h2V5h2V3zm0 10h6v-1H9v-2H7v2H5z',
  magic:
    'M3 1h1v2h2v1H4v2H3V4H1V3h2zm9 8h1v2h2v1h-2v2h-1v-2h-2v-1h2zm-1-7h2v1h1v1h1v2h-2v2h-2v2H9v2H7v2H5v2H3v-1H2v-1H1v-2h2v-2h2V8h2V6h2V4h2zm0 3v1h-1v1h2V6h1V5z',
  arrow: 'M8 2h2v2h2v2h2v1h1v2h-1v1h-2v2h-2v2H8v-2h2v-2h2V9H1V7h11V6h-2V4H8z',
  mountain: 'M1 2h14v1h1v11H0V3h1zm1 2v7h1V9h2V7h2V5h2v2h2v2h1V8h2V4zm3 8h6v-2H9V8H7v2H5z',
  usb: 'M7 0h2v1h1v1h1v1H9v5h2V5h4v4h-2v1H9v2h1v3H6v-3h1v-1H4v-1H3V8H2V5h3v3H4v1h3V3H5V2h1V1h1z',
  touch: 'M6 1h4v1h1v6h2v1h2v5h-2v2H6v-1H4v-2H2v-3h3V2h1zm1 2v9H5v1h2v1h5v-1h1v-3H9V3z',
  save: 'M1 1h11v1h1v1h1v1h1v11H1zm2 2v10h1V8h8v5h1V5h-2V3h-1v3H4V3zm3 7v3h4v-3z',
}
export function decorate() {
  for (const i of document.querySelectorAll('[data-icon]')) {
    i.setAttribute('aria-hidden', 'true')
    i.innerHTML = `<svg viewBox="0 0 16 16" fill="currentColor" fill-rule="evenodd"><path d="${paths[i.dataset.icon]}"/></svg>`
  }
  const sprites = {
    focus: [
      '     ooooooo    ',
      '    oyowwwoyo   ',
      '    owwwwwwwo   ',
      '    owwwwwwwo   ',
      '  ooooooooooooo ',
      ' oyyyyyyyyyyyyo ',
      ' owwowwwwwowwwo ',
      ' oooooooooooooo ',
      ' obbbbbbbbbbbbo ',
      ' obboooooooobbo ',
      ' obbowwwwwwoobo ',
      ' ooowrrrrrrwooo ',
      '    owwwwwwwo   ',
      '    oooooooo    ',
    ],
    tea: [
      '     y    y     ',
      '    y    y      ',
      '     y    y     ',
      '                ',
      '  ooooooooooo   ',
      ' owwwwwwwwwwwo  ',
      ' oobbbbbbbboooo ',
      ' owwwwwwwwwowwo ',
      ' owwrrwrrwwowwo ',
      ' owwrrrrrwwooo  ',
      '  owwrrrwwbo    ',
      '  obbwrwbbo     ',
      ' ooobbbbboooo   ',
      ' owwwwwwwwwwo   ',
      '  oooooooooo    ',
    ],
    tree: [
      '       oo       ',
      '      oggo      ',
      '      oggo      ',
      '     oggggo     ',
      '    oggggddo    ',
      '     ogggdo     ',
      '    oggggddo    ',
      '   ogggggdddo   ',
      '    ogggdddo    ',
      '   ogggggdddo   ',
      '  ogggggdddddo  ',
      ' oooooooooooooo ',
      '      oyy o     ',
      '      oyyo      ',
      '    oooooooo    ',
    ],
  }
  for (const el of document.querySelectorAll('[data-sprite]')) {
    const c = document.createElement('canvas')
    c.width = c.height = 16
    const ctx = c.getContext('2d')
    sprites[el.dataset.sprite].forEach((line, y) =>
      [...line].forEach((ch, x) => {
        if (ch === ' ') return
        ctx.fillStyle = {
          o: '#202c43',
          b: '#83b8ce',
          w: '#fff9df',
          y: '#ffb35e',
          r: '#fa6949',
          g: '#80cc8c',
          d: '#379386',
        }[ch]
        ctx.fillRect(x, y, 1, 1)
      }),
    )
    el.append(c)
  }
}
