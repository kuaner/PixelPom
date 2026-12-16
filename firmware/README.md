# PixelPom 像素桌面时钟 · 1.3.0

**[即开即刷](PixelPom-Installer.html)** · [固件镜像](web/public/firmware/) · [中英文设备界面对照](docs/languages.png) · [English quick start](#english-quick-start) · [English web preview](docs/web-en.png)

适用于斑梨电子 JC3248W535。横放时让 **SD 卡口朝上**。开机默认显示灯塔、时间、日期和星期。碰一下屏幕即可打开番茄钟、倒计时和设置。

![时钟和六张像素壁纸的网页预览](docs/web-zh.png)

## 中英文切换

- **时钟**初次使用默认中文。轻触表盘，进入右下角「设置」，点地球图标上的 **English**。切回中文时点 **Settings → 中文**。不用联网。切换后等两秒再断电，正在运行的计时会继续。
- **网页和单文件版**首次打开时跟随浏览器语言，中文浏览器显示中文，其他语言显示英文。点页顶 **中文 / EN** 即可切换。浏览器允许本地存储时会记住选择。网页语言和设备语言各自保存。
- **通过 USB 修改时钟语言**时，先连接时钟，在「时钟与网络 → 设备语言」选择语言，点「保存全部设置」。只切换网页语言或点「仅保存 Wi-Fi」不会改动设备语言。
- ESP Web Tools 安装弹窗沿用英文。串口选择框和日期时间输入控件由浏览器或系统决定语言。照片文件名与 Bing 原始署名保持原文。

## English quick start

1. Download [PixelPom-Installer.html](PixelPom-Installer.html) with GitHub’s **Download raw file** button. Open the saved file in **desktop Chrome or Edge**. It contains both languages and the firmware. Click **中文 / EN** at the top to switch the website language. You can share just this file.
2. Check that the board is a **JC3248W535** with an ESP32-S3, 16 MB of flash and 8 MB of PSRAM. Keep the SD slot at the top. Installation replaces the firmware, so back up your data first. Connect the board with a USB-C data cable and select **Connect and install → Install PixelPom**. **Erase device** deletes all saved data, including Wi-Fi credentials, wallpapers and settings. Keep the board powered until installation finishes, then close the installer.
3. The clock starts in Chinese. Tap the clock face, tap the **bottom-right menu item**, then tap the **globe marked English**. Wait two seconds before unplugging. To switch back, tap **Settings → 中文**. [See both screen layouts](docs/languages.png).
4. In **Device settings**, select **Connect clock** and choose the same serial port. Under **Clock & Wi-Fi**, choose the device language and your UTC offset, enter a 2.4 GHz Wi-Fi network, and click **Save all settings**. **Save Wi-Fi only** leaves the clock language and time zone unchanged. The website language is separate.
5. Once online, the clock syncs via NTP automatically. For daily wallpapers, tap **Settings → Wi-Fi → Update wallpaper** on the clock. The clock keeps working when you close the browser. Without Wi-Fi, use **Sync from computer** after a power loss. Tap **Settings → Test** on the clock to check the speaker.

## 第一次使用

**已刷入本页提供的固件，可直接从第 4 步配置设备。**

1. 确认是 ESP32-S3、16 MB Flash、8 MB 八线 PSRAM、3.5 英寸 AXS15231B 触摸屏的 JC3248W535。使用能传数据的 USB-C 线。想要声音，请在断电时把匹配的喇叭接到板上 `Speak` 接口。
2. 在电脑上用新版 Chrome 或 Edge 打开 [PixelPom-Installer.html](PixelPom-Installer.html)。刷入会覆盖原有固件。先备份需要的数据，再点「连接并刷入」，选择刚插入的串口和 `Install PixelPom`。
3. `Erase device` 会清除所有已保存的数据，包括 Wi-Fi 名称和密码、壁纸及设置。确认备份可用且允许清除数据后再勾选。点 `Next` 并确认安装，等提示完成后关闭刷机弹窗。过程中保持供电。
4. 打开[设备配置](http://127.0.0.1:5353/#configure)，点「连接时钟」，选择同一串口。使用单文件版时直接到页面下方的「设备配置」。在「时钟与网络」中填写 **2.4 GHz Wi-Fi** 名称和密码，点「仅保存 Wi-Fi」。这个按钮保留时钟上的壁纸、时区、闹钟和计时设置。需要改时区等选项时，点「保存全部设置」。
5. 时钟会自行联网。断开配置连接后，只要时钟保持供电，网页和电脑都可以关掉。点时钟右下角的 Wi-Fi 图标，或进入「设置 → 网络」。看到 **Wi-Fi 已连接** 和 **NTP 已同步** 后，即可在时钟上点「更新壁纸」开启每日更新。

表盘右下角的 Wi-Fi 图标会显示连接状态。蓝灰色表示未配网，中心变成黄色表示已配网、正在等待连接，米白色弧线和薄荷绿星点表示已联网。校时状态可在「网络」页查看。[查看六张表盘与网络状态示意](docs/clock-and-wifi.png)

![设备界面示意，左侧是设置和测试音，右侧是已完成校时和今日更新的网络页](docs/device-controls.png)

## 校时与供电

- 默认北京时间 UTC+08:00。保存 Wi-Fi 后，每次上电或重新连上网络都会自动向 NTP 服务器校时，此后每小时校准一次。固件通过 SNTP 依次尝试 `ntp.aliyun.com`、`time.cloudflare.com` 和 `pool.ntp.org`。单个服务器无响应时，切换可能要等十几秒。
- 配好 Wi-Fi 后，设备直接向 NTP 服务器校时，网页保存设置时不再发送电脑时间。断网后设备继续走时并自动重连。若首次开机或重新通电后没有网络，可在网页点「离线时用电脑校时」。未配网时，「保存全部设置」也会同步电脑时间。没有有效时间时，表盘显示横线，每周闹钟等待校时。
- 「Wi-Fi 已连接」表示设备已获得网络地址。「NTP 已同步」表示本次运行收到了网络时间。一直等待时请确认 Wi-Fi 名称、密码、2.4 GHz 频段、DNS 和 UDP 123 出站访问。需要浏览器认证的网络不适合此设备。
- 时区为固定 UTC 偏移，每档 15 分钟。采用夏令时的地区需要手动切换偏移。专注、倒计时与稍后提醒按经过的时长计时，不受校时跳变影响。断电会结束正在进行的计时，保留设置、闹钟计划和壁纸。
- 网络名称和密码经 USB 发给时钟，保存在设备的 NVS 中。固件不会通过配置接口返回密码。同一网络留空密码表示保留原值。更换网络请重新填写密码。勾选「忘记已保存的网络」，再点「确认忘记网络」，可以清除配网信息并保留缓存的壁纸。请将整片 Flash 备份当作私人文件保管。

## 桌面操作

| 页面 | 操作 |
| --- | --- |
| 时钟 | 轻触显示底栏，6 秒后自动收起。底栏收起时可看日期、星期、网络和后台计时。网页可打开秒数。夜间调暗默认开启，22:00 至次日 07:00 亮度上限为 14%。 |
| 番茄 | 选一件事，点「开始」，专注 25 分钟。前三轮各短休 5 分钟，第四轮长休 15 分钟。默认等你点下一次开始，网页可启用自动衔接。中途可暂停、重置或跳过。跳过的专注不计入已完成轮数。 |
| 倒计时 | 可与番茄钟并行。暂停时可按 10 秒或 1 分钟调整。网页允许设置 1 秒到 99 分 59 秒。改动时长会重置对应的计时。 |
| 设置 | 点闹钟行开关对应提醒。下方可以换壁纸、打开网络、调亮度、切换中英文、播测试音、调音量。连续点按结束后留两秒再断电。具体闹钟时间和星期由网页设定。 |
| 网络 | 可从时钟右下角的 Wi-Fi 图标直达。倒计时占用该位置时，从「设置」进入。点「立即校时」重新请求 NTP 时间。点「更新壁纸」开启并刷新 Bing 每日图，点「切回本地」停止更新并恢复本次开机用过的内置图。 |
| 到点提醒 | 轻触「知道了」关闭，或选「稍后 5 分」。单次提醒最长 30 秒。网页可设 3 组每周闹钟、3 种提示音。音量为 0 时仍有画面提醒。 |

若装配方向不同，可在网页勾选「旋转 180°」并保存，屏幕和触控会一起翻转，无需重刷。默认 `LV_DISP_ROT_270` 与上游示例 `LV_DISP_ROT_90` 相差 180°。网页演示保持正向，翻转只作用于真机。

## 换壁纸

- **内置壁纸**包括灯塔晨曦、霓虹天台、山谷列车、月下鸟居、落日沙海和雨夜咖啡。直接在时钟上点「设置 → 换壁纸」即可轮换，无需联网。
- **自选像素画**在「壁纸工坊」中选择本地照片，调节像素大小、压暗程度、色彩数量和抖动纹理。选「只用这张」并保存。浏览器在本地居中裁切到 3:2，转换为 240 × 160、75 KiB 的 RGB565 像素，通过 USB 写入。照片不会发送到网站服务器。
- **Bing 每日更新**由时钟直接完成。在时钟上点一次「网络 → 更新壁纸」即可启用，关机重启后仍会继续。设备通过 HTTPS 读取 Bing 中文站当天允许用作壁纸的图片，按北京时间换日，在板上裁切、缩放、减色和抖动。当天再次点「更新壁纸」会重新获取同一日的图。离线时先保留请求，联网并取得有效时间后再下载。失败时沿用上次缓存，约 15 分钟后重试。首次无缓存时先显示灯塔。「今日已更新」表示缓存日期符合今天。网页工坊的调色参数仅适用于「只用这张」。Bing 图片版权归原作者及授权方所有，使用时请遵守原图许可。

## 两种打开方式

| 方式 | 可用功能 |
| --- | --- |
| 单文件版 | 用桌面 Chrome 或 Edge 打开 [PixelPom-Installer.html](PixelPom-Installer.html)，无需安装开发工具。内含安装器、固件、互动演示、配置、内置图片和本地照片编辑。可以配置设备端每日更新。 |
| 完整版 | 还可以在网页工坊中浏览今天及过去七天的 Bing 图片并查看署名。首次使用需安装 Node.js 20.19+ 或 22.12+ 并构建网页。 |

在本说明所在目录运行以下命令，首次构建并启动完整版。

```sh
cd web
npm ci
npm run build
npm start
```

访问 [本机网页](http://127.0.0.1:5353/) 或 [设备配置](http://127.0.0.1:5353/#configure)，按 Ctrl+C 关闭服务。以后可直接双击 [start-web.command](start-web.command)（macOS）或 [start-web.cmd](start-web.cmd)（Windows）。没有构建网页或找不到 Node.js 时，这两个脚本会打开单文件版。

部署到服务器时把 `web/dist` 和 `web/server` 放在同一父目录，用 Node 服务从根路径提供静态文件和 `/api/bing`。外部访问须在前面配置 HTTPS。浏览器的 Web Serial 需要安全上下文。仅部署静态文件时，在线浏览 Bing 历史图片需要另外转发同源 `/api/bing`。浏览器只通过 USB 配置设备，不需要云账号。

## 连接问题

- 先关闭刷机弹窗、其他网页标签中的串口连接及串口监视器。换用确认可以传数据的线，直接插电脑。普通供电线不会出现串口。
- 若无法进入下载模式，按住背面 BOOT，短按 RST，再松开 BOOT。重新选择串口安装。安装成功后若未自动启动，短按 RST。
- 确认声音时，请在实物上点「设置 → 测试音」。会以固定 40% 音量播放三个升高的音，静音时也能听，测试后保留原闹铃音量。网页的「设备三音测试」还会读取 ESP32 三根 I²S 引脚的信号。网页预览中的按钮只控制模拟器。
- 如果听到测试音，请检查闹铃音量、时间和星期。如果已测到信号却仍无声，请断电检查 [Speak 接口位置](docs/speaker-connector.png)（[开发板背面原图](https://github.com/NorthernMan54/JC3248W535EN/blob/main/docs/IMG_6781.jpg)）、插头端子和线材，必要时换一个确认可用、接口匹配的 4–8 Ω 无源喇叭。切勿插到相似的电池接口。引脚检测无法判断功放或喇叭是否实际出声。

## 源码与构建

`src/desk.c` 与 `src/clock_engine.c` 同时用于设备和网页 WebAssembly 演示。设备将 240 × 160 的 RGB565 像素画放大两倍显示在横屏上。I²S 使用 Philips 格式、48 kHz、16 位双声道，BCLK 为 GPIO42，WS 为 GPIO2，DOUT 为 GPIO41。每次起音前先送 150 ms 静音帧。内置图随固件保存。自选图与每日图分别使用两个交替写入且带 CRC 校验的槽位。

使用 PlatformIO Core 6、`espressif32@6.6.0`、ESP-IDF 5.2.1、LVGL 8.4.0 和 Node.js 24。固件源码已含字形和场景，网页源码已含预览 WASM。在本目录执行以下命令重建固件、完整站点和单文件版。

```sh
npm --prefix web ci
pio run -e jc3248w535
python3 tools/package_firmware.py
npm --prefix web run portable
```

网页使用本地打包的 ESP Web Tools 10.5.2。`web/public/firmware/manifest.json` 列出 ESP32-S3 的四个写入位置。`bootloader.bin` 在 `0x0`，`partitions.bin` 在 `0x8000`，`ota_data_initial.bin` 在 `0xe000`，`firmware.bin` 在 `0x10000`。请勿将单独的应用镜像写到 `0x0`。

修改美术或字形后，先在 Python 虚拟环境安装 `pillow fonttools brotli`，运行 `python3 tools/art/generate.py`、`python3 tools/art/coast.py` 和 `python3 tools/assets.py`。修改共用界面或计时逻辑后，使用带 wasm32 支持的 LLVM Clang 和 wasm-ld 运行 `tools/preview.sh`，再重新构建。修改 `sdkconfig.defaults` 后需重新生成 `sdkconfig.jc3248w535`。

`tools/test.sh --web` 运行原生计时与渲染测试、串口协议、图片转换、完整网页和离线 HTML 测试。需要 C11 编译器、ASan/UBSan、`nm`、Chrome、上述 npm 依赖和包含 cJSON 及 Mbed TLS 的 ESP-IDF 源码，可通过 `IDF_PATH` 和 `CHROME_PATH` 指定。自动化测试使用模拟串口，不会刷写连接的设备。更多开发指引见 [AGENTS.md](../AGENTS.md)。

## 致谢

- [NorthernMan54/JC3248W535EN 板级驱动](https://github.com/NorthernMan54/JC3248W535EN/tree/56161e8269dbb2c32296dcc6e44d4a00f1a2b97e) 和 [ESPHome 的 ESP Web Tools](https://github.com/esphome/esp-web-tools)
- [番茄工作法](https://www.pomodorotechnique.com/) 和 [Todoist 实践指南](https://www.todoist.com/productivity-methods/pomodoro-technique)
- [第三方许可与署名](web/public/licenses/index.txt)，含 Fusion Pixel、Press Start 2P、LVGL、Espressif 组件与刷机工具依赖
