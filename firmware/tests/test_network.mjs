// Offline only. Run with `node --test tests/test_network.mjs` from firmware/.
import { execFileSync } from 'node:child_process'
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs'
import { homedir, tmpdir } from 'node:os'
import { dirname, join, resolve } from 'node:path'
import { test } from 'node:test'
import { fileURLToPath } from 'node:url'

const root = fileURLToPath(new URL('../', import.meta.url))
const idf = resolve(process.env.IDF_PATH || join(homedir(), '.platformio/packages/framework-espidf@3.50201.240515'))
const json = join(idf, 'components/json/cJSON')

test('firmware Wi-Fi recovery, SNTP, Bing fallback and daily refresh', (t) => {
  const temp = mkdtempSync(join(tmpdir(), 'pixelpom-network-'))
  t.after(() => rmSync(temp, { recursive: true, force: true }))
  // Compile the sources unchanged. Redirect only the device-specific headers.
  for (const header of [
    'esp_timer', 'esp_heap_caps', 'esp_wifi', 'esp_event', 'esp_netif', 'esp_netif_sntp',
    'esp_sntp', 'esp_crt_bundle', 'esp_http_client', 'freertos/FreeRTOS', 'freertos/task', 'freertos/event_groups',
  ]) {
    const file = join(temp, `${header}.h`)
    mkdirSync(dirname(file), { recursive: true })
    writeFileSync(file, '#include "mock.h"\n')
  }
  const exe = join(temp, 'network')
  execFileSync(process.env.CC || 'cc', [
    '-std=gnu11', '-O1', '-Wall', '-Werror', '-Wno-deprecated-declarations', '-pthread',
    '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer',
    `-I${temp}`, '-Itests/network', '-Isrc', `-I${json}`,
    `-I${idf}/components/esp_common/include`, `-I${idf}/components/esp_rom/include`,
    'tests/network/mock.c', 'tests/network/scenarios.c', 'src/network.c', 'src/bing.c',
    `${json}/cJSON.c`, '-lm', '-o', exe,
  ], { cwd: root, stdio: 'inherit' })
  execFileSync(exe, [], { stdio: 'inherit', timeout: 10000 })
})
