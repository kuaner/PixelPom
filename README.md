# PixelPom · 像素桌面时钟

把一块 **JC3248W535** 触摸屏装进 18° 后仰的 3D 打印外壳，做成带番茄钟、倒计时和闹钟的桌面时钟。配好 Wi-Fi 后，时钟会自动校时，也可以每天更新壁纸。平时只需供电，电脑可以关机。

[下载刷机页](https://github.com/kuaner/PixelPom/releases/latest/download/PixelPom-Installer.html) · [3MF 工程](model/jc3248w535-case.3mf) · [STL](model/jc3248w535-case.stl) · [OpenSCAD 定制](model/README.md#makerworld) · [使用说明](firmware/README.md) · [开发指南](AGENTS.md) · [English](#english)

<img src="model/makerworld/covers/pixelpom-4x3-zh-en.jpg" width="640" alt="PixelPom 橙色外壳和灯塔像素表盘的桌面渲染图">

## 从零组装

1. **核对开发板。** 本项目使用 JC3248W535，ESP32-S3、16 MB Flash、8 MB PSRAM 和 3.5 英寸 AXS15231B 触摸屏。横放时让 SD 卡口朝上。
2. **打印外壳。** 用 Bambu Studio 打开 [3MF 工程](model/jc3248w535-case.3mf)，或将 [STL](model/jc3248w535-case.stl) 按毫米导入切片软件。背面贴热床，内腔朝上。打印参数、螺丝选择与安装顺序见[外壳说明](model/README.md)。
3. **刷入固件。** 在 [PixelPom-Installer.html](firmware/PixelPom-Installer.html) 文件页点 **Download raw file**。用电脑上的 Chrome 或 Edge 打开保存的 HTML，通过 USB-C 数据线连接开发板。刷写会覆盖原固件，请先保存需要的数据。单文件已包含固件、网页和刷机工具。
4. **配置时钟。** 关闭刷机弹窗，在同一网页连接时钟，设置时区和 2.4 GHz Wi-Fi。要启用每日壁纸，在时钟上点「设置 → 网络 → 更新壁纸」。[查看操作图和常见问题](firmware/README.md)。

## 动手改一版

| 想改什么 | 从这里开始 |
| --- | --- |
| 在线调节倾角、喇叭和防滑垫 | [MakerWorld 参数说明](model/README.md#makerworld) · [单文件 OpenSCAD](model/jc3248w535-case.scad) |
| 修改接口开孔、螺柱或基础尺寸 | [外壳参数和导出方法](model/README.md) · [case.py](model/case.py) |
| 表盘、触摸交互、番茄钟 | [desk.c](firmware/src/desk.c) · [clock_engine.c](firmware/src/clock_engine.c) |
| 内置像素壁纸和字形 | [绘图脚本](firmware/tools/art/) · [资源生成脚本](firmware/tools/assets.py) |
| 网页、配置和离线安装器 | [网页源码](firmware/web/src/) · [单文件打包脚本](firmware/web/server/offline.mjs) |

从 [AGENTS.md](AGENTS.md) 了解每项修改需要重建哪些文件。仓库还提供 [MakerWorld 封面与外壳海报](model/makerworld/)。

## English

PixelPom turns a JC3248W535 into a bilingual pixel art desk clock with a Pomodoro timer, countdown and alarms. Once configured, the clock syncs time over Wi-Fi and can fetch daily wallpapers on its own.

1. Check your board has an ESP32-S3, 16 MB flash, 8 MB PSRAM and the 3.5-inch AXS15231B touchscreen. Keep the microSD slot at the top.
2. Open the [Bambu Studio project](model/jc3248w535-case.3mf), print the [STL](model/jc3248w535-case.stl) or adjust the tilt, speaker and feet with the [OpenSCAD Customizer file](model/jc3248w535-case.scad). Use millimetres with the back on the bed. See the [assembly guide](model/README.md#english).
3. Select **Download raw file** on the [installer page](firmware/PixelPom-Installer.html). Open the saved HTML in desktop Chrome or Edge. Back up any data you need before flashing. See the [English setup guide](firmware/README.md#english-quick-start) for installation, language selection and Wi-Fi.
4. To customize the enclosure, firmware or web app, start with the [developer guide](AGENTS.md). The [third-party notices](firmware/web/public/licenses/index.txt) cover the drivers, libraries, installer and fonts.
