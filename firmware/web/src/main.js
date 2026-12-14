import { asset, local } from './paths.js'
import { decorate } from './art.js'
import { scenes, sceneName, createPreview, play, stopSound } from './clock.js'
import { initLanguage, lang, t } from './i18n.js'
import { studio } from './studio.js'
import { rgb565 } from './wallpaper.js'
import { PixelPort } from './serial.js'

const $ = (id) => document.getElementById(id)
const form = $('settings'),
  f = form.elements
const pad = (v) => String(v).padStart(2, '0')
const iso = () => Math.floor(Date.now() / 1000)
const size = (s) => new TextEncoder().encode(s).length
const tabs = ['display', 'timing', 'alarms']
const numbers = ['focus', 'short', 'long', 'rounds', 'brightness', 'volume', 'tone', 'scene', 'tz']
const flags = ['night', 'seconds', 'autoNext', 'flip']
const deviceLanguage = $('device-language')
const messages = new Map()
const msg = (zh, en) => () => t(zh, en)
function message(id, label) {
  messages.set(id, label)
  $(id).textContent = label()
}
let board = null,
  preview,
  custom,
  daily,
  posting = false,
  saving = false,
  selection = null,
  toastTimeout,
  testTimer,
  poll
const serial = new PixelPort(() => {
  disconnected()
  report(msg('USB 连接已断开，请重新连接。', 'USB disconnected. Reconnect the clock.'), true)
})
function toast(label) {
  clearTimeout(toastTimeout)
  $('toast').hidden = false
  message('toast', label)
  toastTimeout = setTimeout(() => ($('toast').hidden = true), 3300)
}
function report(label, error = false) {
  for (const id of ['result', 'save-hint']) {
    message(id, label)
    $(id).classList.toggle('error', error)
  }
}
function tab(name) {
  for (const key of tabs) $(key).hidden = key !== name
  for (const b of document.querySelectorAll('.tabs button'))
    b.setAttribute('aria-pressed', b.dataset.tab === name)
}
function populate() {
  for (let i = 0; i < 8; i++) f.scene.add(new Option(sceneName(i), i))
  scenes.forEach(([key], i) => {
    const b = document.createElement('button')
    b.className = 'scene'
    b.dataset.scene = i
    b.innerHTML = `<span class="frame"><img src="${asset(`/scenes/${key}.png`)}" alt="" width="240" height="160" style="height:auto"></span>`
    b.append(sceneName(i))
    b.onclick = () => {
      choose(i)
      preview?.show(0)
      if ($('screen').getBoundingClientRect().top < 0)
        document.querySelector('.demo').scrollIntoView({ block: 'center' })
    }
    $('scenes').append(b)
  })
  for (let z = -720; z <= 840; z += 15) {
    const name = `UTC${z < 0 ? '−' : '+'}${pad(Math.floor(Math.abs(z) / 60))}:${pad(Math.abs(z) % 60)}`
    f.tz.add(new Option(name, z))
  }
  f.tz.value = -new Date().getTimezoneOffset()
  ;['07:30', '12:30', '18:00'].forEach((time, i) => {
    const row = document.createElement('div')
    row.className = 'alarm-row'
    row.innerHTML = `<label class="check"><input type="checkbox" name="alarm${i}"><span></span></label><input type="time" name="time${i}" value="${time}" required><div class="days">${Array.from({ length: 7 }, (_, j) => `<label><input type="checkbox" name="day${i}_${j}" ${j < 5 || i === 1 ? 'checked' : ''}><span></span></label>`).join('')}</div>`
    $('alarm-list').append(row)
  })
  document
    .querySelectorAll('[data-tab]')
    .forEach((b) => b.addEventListener('click', () => tab(b.dataset.tab)))
  decorate()
}
function translateFields() {
  for (const option of f.scene.options) option.text = sceneName(+option.value)
  for (const b of document.querySelectorAll('.scene')) b.lastChild.data = sceneName(+b.dataset.scene)
  f.tz.querySelector('[value="480"]').text = t('UTC+08:00 北京 / 上海', 'UTC+08:00 Beijing / Shanghai')
  const days = ['Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday', 'Sunday']
  for (let i = 0; i < 3; i++) {
    const title = `${t('闹钟', 'Alarm')} ${i + 1}`
    f[`alarm${i}`].nextElementSibling.textContent = title
    f[`time${i}`].setAttribute('aria-label', title + t(' 时间', ' time'))
    days.forEach((day, j) => {
      const el = f[`day${i}_${j}`],
        weekday = '一二三四五六日'[j]
      el.setAttribute('aria-label', `${title} ${t('周' + weekday, day)}`)
      el.nextElementSibling.textContent = t(weekday, day.slice(0, 2))
    })
  }
  if (local)
    document.querySelector('[data-bing]').firstChild.textContent = t(
      '设置 Bing 每日更新 ',
      'Set up daily Bing wallpaper ',
    )
}
function showLanguage(code) {
  deviceLanguage.value = code
  preview?.language(code)
}
function selectLanguage(code) {
  if (saving) return showLanguage(deviceLanguage.value)
  showLanguage(code)
  if (board && board.config.lang !== code)
    report(
      msg(
        '语言已在预览中切换，点击「保存全部设置」写入时钟。',
        'Language preview updated. Click “Save all settings” to apply it to the clock.',
      ),
    )
  else if (board) report(msg('已恢复时钟当前语言。', 'Reverted to the current clock language.'))
}
deviceLanguage.onchange = () => selectLanguage(deviceLanguage.value)
function choose(id, pending = true) {
  if (saving && pending) return
  if (pending) selection = id
  f.scene.value = id
  for (const b of document.querySelectorAll('.scene')) b.setAttribute('aria-pressed', +b.dataset.scene === id)
  const image = id === 6 ? custom : id === 7 ? daily : id
  preview
    ?.picture(image ?? 0, id)
    .catch(() => toast(msg('无法读取预览图片。', 'Could not load the preview image.')))
  if (board && pending)
    report(() =>
      t(
        `已选择${sceneName(id)}，点击「保存全部设置」写入时钟。`,
        `${sceneName(id)} selected. Click “Save all settings” to apply it to the clock.`,
      ),
    )
}
function collect() {
  const c = {}
  for (const k of numbers) c[k] = Number(f[k].value)
  for (const k of flags) c[k] = f[k].checked
  c.countdown = Number(f.minutes.value) * 60 + Number(f.secs.value)
  c.alarms = [0, 1, 2].map((i) => {
    const [hour, minute] = f['time' + i].value.split(':').map(Number)
    const days = Array.from({ length: 7 }, (_, j) => (f[`day${i}_${j}`].checked ? 1 << j : 0)).reduce(
      (a, b) => a + b,
    )
    return { enabled: f['alarm' + i].checked, hour, minute, days }
  })
  return c
}
function updatePreview() {
  for (const key of ['brightness', 'volume']) f[key].nextElementSibling.value = `${f[key].value}%`
  if (!form.checkValidity()) return
  const c = collect()
  if (c.countdown > 0) preview?.apply(c)
}
function loadSettings(state) {
  const c = state.config
  showLanguage(c.lang)
  for (const k of numbers) f[k].value = c[k]
  for (const k of flags) f[k].checked = !!c[k]
  f.minutes.value = Math.floor(c.countdown / 60)
  f.secs.value = c.countdown % 60
  c.alarms.forEach((a, i) => {
    f['alarm' + i].checked = a.enabled
    f['time' + i].value = `${pad(a.hour)}:${pad(a.minute)}`
    for (let j = 0; j < 7; j++) f[`day${i}_${j}`].checked = !!(a.days & (1 << j))
  })
  loadWifi(c.ssid)
  choose(selection ?? c.scene, false)
  updatePreview()
}
function loadWifi(ssid) {
  f.password.value = ''
  f.ssid.value = ssid
  f.forget.checked = false
  f.password.disabled = f.ssid.disabled = false
  $('forget-row').hidden = !ssid
  wifiLabel()
}
function wifiLabel() {
  $('wifi').textContent = f.forget.checked
    ? t('确认忘记网络', 'Confirm forget network')
    : t('仅保存 Wi-Fi', 'Save Wi-Fi only')
}
function timeStatus(state) {
  if (state.syncing) return t('NTP 校时中', 'Syncing with NTP')
  if (state.ntp)
    return state.online ? t('NTP 已同步', 'NTP synced') : t('沿用上次 NTP 时间', 'Using last NTP sync')
  if (state.config.ssid) return t('等待 NTP 自动校时', 'Waiting for NTP sync')
  return state.synced ? t('已用电脑校时', 'Synced with computer') : t('等待校时', 'Waiting for time sync')
}
function wallpaperStatus(state) {
  if (state.downloading) return t('每日图下载中', 'Downloading daily wallpaper')
  if (state.downloadFailed) return t('下载失败，稍后自动重试', 'Download failed. Retrying later')
  if (state.today) return t('今日壁纸已更新', "Today's wallpaper is ready")
  return state.daily
    ? t('每日图已缓存', 'Daily wallpaper cached')
    : t('等待每日图', 'Waiting for daily wallpaper')
}
function status(state) {
  if (board && deviceLanguage.value === board.config.lang && state.config.lang !== board.config.lang)
    showLanguage(state.config.lang)
  board = state
  connectionLabel()
}
function connectionLabel() {
  const state = board
  $('state').classList.toggle('on', !!state)
  if (!state) {
    $('state').textContent = t('未连接', 'Disconnected')
    $('connection').textContent =
      !window.isSecureContext || !navigator.serial || /Android/.test(navigator.userAgent)
        ? t(
            'USB 配置请在电脑上使用 Chrome 或 Edge，打开 HTTPS 网站、本机地址或单文件版。',
            'For USB setup, open the HTTPS site, localhost or the single HTML file in desktop Chrome or Edge.',
          )
        : t(
            '先关闭刷机弹窗，再选择同一串口。连接后会读取设备设置。',
            'Close the installer, then select the same serial port to load the clock settings.',
          )
    return
  }
  $('state').textContent = `${t('已连接', 'Connected')} · v${state.version}`
  let net = state.online
    ? t('Wi-Fi 已连接', 'Wi-Fi connected')
    : state.config.ssid
      ? t('Wi-Fi 尚未连接', 'Wi-Fi disconnected')
      : t('离线模式', 'Offline mode')
  if (state.networkInitialized === false)
    net = t('网络初始化失败，请重启时钟', 'Network unavailable. Restart the clock')
  const detail = [net, timeStatus(state)]
  if (state.config.scene === 7) detail.push(wallpaperStatus(state))
  detail.push(state.audio ? t('音频驱动已就绪', 'Audio driver ready') : t('音频未就绪', 'Audio unavailable'))
  $('connection').textContent = detail.join(' · ')
}
function controls() {
  const linked = serial.connected
  $('connect').disabled = posting
  $('connect').querySelector('span').textContent = linked
    ? t('断开连接', 'Disconnect')
    : t('连接时钟', 'Connect clock')
  $('flash').disabled = linked || posting
  $('flash-help').textContent = linked
    ? t(
        '配置串口正在使用。再次刷机前请先断开设备配置。',
        'Disconnect the clock from device settings before installing firmware.',
      )
    : ''
  for (const id of ['save', 'sync', 'refresh', 'stop', 'sound', 'wifi', 'speaker-test'])
    $(id).disabled = !linked || posting
  $('controls').disabled = saving
}
function disconnected() {
  clearTimeout(poll)
  cancelTest()
  board = null
  showLanguage(lang())
  loadWifi('')
  connectionLabel()
  controls()
}
async function run(action) {
  if (posting) return
  posting = true
  controls()
  try {
    await action()
  } catch (e) {
    const error = e.localizedMessage ?? msg('操作失败，请重试。', 'Something went wrong. Try again.')
    report(error, true)
    toast(error)
  } finally {
    posting = false
    saving = false
    $('progress').hidden = true
    controls()
  }
}
function checkLater() {
  clearTimeout(poll)
  if (!serial.connected || !board?.config.ssid) return
  const waiting = !board.online || !board.ntp || board.syncing || (board.config.scene === 7 && !board.today)
  poll = setTimeout(
    async () => {
      if (!serial.connected) return
      if (!posting && !document.hidden) {
        try {
          const state = await serial.request('get')
          if (!posting && serial.connected) status(state)
        } catch {
          /* manual refresh remains available */
        }
      }
      checkLater()
    },
    waiting ? 5000 : 15000,
  )
}
$('connect').onclick = () =>
  run(async () => {
    if (serial.connected) {
      await serial.close()
      disconnected()
      report(msg('已断开配置连接。桌面时钟需要持续供电。', 'Disconnected. Keep the clock plugged in.'))
      return
    }
    report(
      msg(
        '请选择时钟的 USB 串口，等待设备响应…',
        'Select the USB serial port and wait for the clock to respond…',
      ),
    )
    const state = await serial.connect()
    status(state)
    loadSettings(state)
    const selected = selection
    report(
      selected === null
        ? msg(
            '已读取时钟设置。只配网可点「仅保存 Wi-Fi」。',
            'Clock settings loaded. To change just the network, click “Save Wi-Fi only”.',
          )
        : () =>
            t(
              `已读取设备，保留了刚选的${sceneName(selected)}。请保存。`,
              `Clock settings loaded. Save to apply ${sceneName(selected)}.`,
            ),
    )
    checkLater()
  })
$('refresh').onclick = () =>
  run(async () => {
    status(await serial.request('get'))
    report(msg('状态已刷新，保留了正在编辑的内容。', 'Status refreshed. Your edits are intact.'))
  })
$('sync').onclick = () =>
  run(async () => {
    status(await serial.request('sync', { unix: iso(), tz: +f.tz.value }))
    checkLater()
    report(
      msg(
        '已同步电脑时间和时区。下次收到 NTP 时间后将自动校准。',
        'Time and time zone synced with this computer. NTP will adjust the time on the next sync.',
      ),
    )
  })
$('sound').onclick = () =>
  run(async () => {
    cancelTest()
    await serial.request('preview', { tone: +f.tone.value, volume: +f.volume.value })
    report(
      +f.volume.value
        ? msg('已向时钟发送试听指令。', 'Sent a sound preview to the clock.')
        : msg('设备音量为零，请调高后试听。', 'Turn up the clock volume to hear the preview.'),
    )
  })
function cancelTest() {
  clearTimeout(testTimer)
  testTimer = undefined
  $('speaker-result').hidden = true
}
$('speaker-test').onclick = () =>
  run(async () => {
    cancelTest()
    const before = await serial.request('get')
    await serial.request('speakerTest')
    const result = $('speaker-result')
    result.hidden = false
    message(
      'speaker-result',
      msg('时钟正在播放三个逐渐升高的音…', 'Playing three rising tones on the clock…'),
    )
    const timer = setTimeout(async () => {
      try {
        const state = await serial.request('get')
        if (testTimer !== timer || result.hidden) return
        const { bclkHz, lrclkHz, dataEdges } = state
        if (state.audioErrors > before.audioErrors)
          message(
            'speaker-result',
            msg('播放中断。请重启时钟后重试。', 'Playback interrupted. Restart the clock and try again.'),
          )
        else if (state.audioTests === before.audioTests)
          message(
            'speaker-result',
            msg('本次未取得引脚测量结果，请重试。', 'No pin measurements were available. Try again.'),
          )
        else if (Math.abs(lrclkHz - 48000) > 2400 || Math.abs(bclkHz - 1536000) > 76800 || !dataEdges)
          message(
            'speaker-result',
            msg('时钟或数据引脚信号异常，请重试。', 'Unexpected clock or data signal. Try again.'),
          )
        else {
          const clock = (bclkHz / 1e6).toFixed(2),
            rate = (lrclkHz / 1000).toFixed(1)
          message(
            'speaker-result',
            msg(
              `已测到 I²S 信号，位时钟 ${clock} MHz，采样率 ${rate} kHz。若仍无声，请断电检查 Speak 插头和喇叭。`,
              `I²S signal detected at ${clock} MHz with a ${rate} kHz sample rate. If you hear nothing, unplug the clock and check the Speak connector and speaker.`,
            ),
          )
        }
      } catch {
        if (testTimer === timer)
          message(
            'speaker-result',
            msg(
              '未能读取测量结果，请检查 USB 连接。',
              'Could not read the measurements. Check the USB connection.',
            ),
          )
      }
    }, 2550)
    testTimer = timer
  })
$('stop').onclick = () =>
  run(async () => {
    cancelTest()
    stopSound()
    await serial.request('stop')
    report(msg('已停止试听。', 'Sound preview stopped.'))
  })
$('listen').onclick = () => {
  if (+f.volume.value) play(+f.tone.value, +f.volume.value)
  else toast(msg('请先调高音量。', 'Turn up the volume first.'))
}
form.oninput = (e) => {
  // The preview can have a running timer adjusted on its own touch screen.
  // Switching its language should never reapply the form's timer values.
  if (!saving && e.target !== deviceLanguage) updatePreview()
}
// Enter in a network field should not submit every setting from an old form.
for (const field of [f.ssid, f.password]) {
  field.onkeydown = (e) => {
    if (e.key !== 'Enter' || e.isComposing) return
    e.preventDefault()
    if (field === f.ssid) f.password.focus()
    else $('wifi').click()
  }
}
f.forget.onchange = () => {
  f.ssid.disabled = f.password.disabled = f.forget.checked
  if (f.forget.checked) f.password.value = ''
  wifiLabel()
}
f.scene.onchange = () => {
  choose(+f.scene.value)
  if (+f.scene.value === 6 && !custom && !board?.custom) document.querySelector('#display [data-art]').click()
}
function fail(pane, field, label) {
  tab(pane)
  field.focus()
  throw Object.assign(new Error(label()), { localizedMessage: label })
}
function wifiSettings(only) {
  if (f.forget.checked) return { forget: true }
  const ssid = f.ssid.value,
    password = f.password.value
  if (size(ssid) > 32)
    fail('display', f.ssid, msg('Wi-Fi 名称不能超过 32 字节。', 'The Wi-Fi name cannot exceed 32 bytes.'))
  if (board.config.ssid && !ssid)
    fail(
      'display',
      f.ssid,
      msg(
        '要移除当前网络，请勾选「忘记已保存的网络」。',
        'To remove this network, check “Forget saved network”.',
      ),
    )
  if (!ssid && (only || password))
    fail('display', f.ssid, msg('请先填写网络名称。', 'Enter a Wi-Fi name first.'))
  if (password && (size(password) < 8 || size(password) > 63))
    fail(
      'display',
      f.password,
      msg(
        '网络密码应为 8 至 63 字节，开放网络请留空。',
        'Use 8 to 63 bytes for the password. Leave it blank for an open network.',
      ),
    )
  return password || ssid !== board.config.ssid ? { ssid, password } : { ssid }
}
$('wifi').onclick = () =>
  run(async () => {
    const config = wifiSettings(true)
    saving = true
    controls()
    const state = await serial.request('wifi', { config })
    status(state)
    loadWifi(state.config.ssid)
    checkLater()
    const text = config.forget
      ? msg('已忘记网络，保留当前壁纸和其他设置。', 'Network forgotten. Wallpaper and other settings kept.')
      : msg(
          'Wi-Fi 已保存。时钟将自行联网校时，可关闭网页。',
          'Wi-Fi saved. The clock will connect and sync automatically. You can close this page.',
        )
    report(text)
    toast(text)
  })
function validate() {
  const bad = form.querySelector('input:invalid,select:invalid')
  if (bad) {
    tab(bad.closest('.pane').id)
    bad.reportValidity()
    return null
  }
  const config = { ...collect(), ...wifiSettings(false) }
  // Unchanged form fields must not undo a language change made on the clock.
  if (deviceLanguage.value !== board.config.lang) config.lang = deviceLanguage.value
  if (!config.countdown)
    fail('timing', f.secs, msg('倒计时最少为 1 秒。', 'Set the countdown to at least 1 second.'))
  config.alarms.forEach((a, i) => {
    if (a.enabled && !a.days)
      fail(
        'alarms',
        f[`day${i}_0`],
        msg(`请为闹钟 ${i + 1} 至少选一天。`, `Select at least one day for alarm ${i + 1}.`),
      )
  })
  if (config.scene === 7 && !config.ssid)
    fail(
      'display',
      f.ssid,
      msg(
        '每日更新需要 2.4 GHz Wi-Fi，也可以在工坊中选择「只用这张」。',
        'Daily updates require 2.4 GHz Wi-Fi. To keep one image, choose “Use this image” in the studio.',
      ),
    )
  if (config.scene === 6 && !custom && !board.custom)
    fail(
      'display',
      f.scene,
      msg('请先在壁纸工坊选择一张图片。', 'Select an image in the wallpaper studio first.'),
    )
  return config
}
form.onsubmit = (e) => {
  e.preventDefault()
  if (!serial.connected) return
  run(async () => {
    const config = validate()
    if (!config) return
    saving = true
    controls()
    if (config.scene === 6 && custom && (selection === 6 || !board.custom)) {
      $('progress').hidden = false
      await serial.upload(rgb565(custom), (v) => {
        $('progress').value = v
        report(
          msg(
            `正在传送像素画 ${Math.round(v * 100)}%，请保持 USB 连接。`,
            `Uploading artwork ${Math.round(v * 100)}%. Keep the USB cable connected.`,
          ),
        )
      })
    }
    const state = await serial.request('set', config.ssid ? { config } : { config, unix: iso() })
    selection = null
    status(state)
    loadSettings(state)
    checkLater()
    const text = state.ntp
      ? msg('已保存，保留 NTP 时间。', 'Saved. The clock kept its NTP time.')
      : config.ssid
        ? msg('已保存。时钟联网后将自动用 NTP 校时。', 'Saved. The clock will sync via NTP when online.')
        : msg('已保存并校时。', 'Settings saved and time synced.')
    report(text)
    toast(text)
  })
}
function markPage() {
  document.querySelectorAll('nav a').forEach((a) => {
    if (a.hash === (location.hash || '#home')) a.setAttribute('aria-current', 'page')
    else a.removeAttribute('aria-current')
  })
}
window.addEventListener('hashchange', markPage)
function translatePage() {
  translateFields()
  if (!board) showLanguage(lang())
  connectionLabel()
  controls()
  wifiLabel()
  for (const [id, label] of messages) $(id).textContent = label()
  updateStudio()
}
initLanguage(translatePage)
populate()
choose(0, false)
markPage()
if (local) {
  $('day').hidden = true
  $('work-message').after(
    Object.assign(document.createElement('p'), { className: 'sub', id: 'portable-note' }),
  )
  message(
    'portable-note',
    msg(
      '单文件版可制作本地照片，或让联网的时钟自动下载 Bing 壁纸。浏览最近八天请用完整网站。',
      'In this file you can edit local photos or set the clock to download Bing wallpapers over Wi-Fi. Use the full website to browse the last eight days.',
    ),
  )
}
const updateStudio = studio(
  () => +f.scene.value,
  (id, canvas) => {
    if (id === 6) custom = canvas
    else daily = canvas
    choose(id)
    preview?.show(0)
    if (!board)
      report(() =>
        t(
          `已选${sceneName(id)}，连接时钟后保存。`,
          `${sceneName(id)} selected. Connect the clock to save it.`,
        ),
      )
    toast(
      id === 6
        ? msg('已生成自选像素画，保存后写入设备。', 'Custom artwork ready. Save to send it to the clock.')
        : msg(
            '已选每日更新，请在配置中保存 Wi-Fi。',
            'Daily updates selected. Save Wi-Fi in device settings.',
          ),
    )
    tab('display')
    document.querySelector('#configure').scrollIntoView()
  },
)
translatePage()
createPreview($('screen'), (i) => choose(i, false), selectLanguage)
  .then((api) => {
    preview = api
    preview.language(deviceLanguage.value)
    choose(+f.scene.value, false)
    updatePreview()
  })
  .catch(() => toast(msg('时钟预览加载失败，请刷新网页。', 'Could not load the preview. Refresh the page.')))
