# JC3248W535 · 一体式桌面外壳

[Bambu Studio 3MF](jc3248w535-case.3mf) · [默认 STL](jc3248w535-case.stl) · [在线定制用 OpenSCAD](jc3248w535-case.scad) · [Python 源码](case.py) · [English](#english)

<img src="makerworld/posters/jc3248w535-zh-en.jpg" width="640" alt="一体外壳正面和背面渲染图">

## 打印与安装

[3MF 工程](jc3248w535-case.3mf)使用 Bambu Lab X2D 和 0.4 mm 喷嘴，外壳的对象设置为 4 道墙、100% 填充。切片前请核对打印机、耗材和对象设置。下面的 30% 填充建议供自行导入 STL 时参考。

成品外形约 **95.0 × 68.42 × 34.50 mm**。STL 已按打印方向摆放。导入切片软件时选择毫米，保持比例 100%，平整的后壁朝下，开口朝上。可从 0.4 mm 喷嘴、PLA、首层 0.20 mm、其余 0.16 mm、4 道墙、顶底各 5 层、30% 螺旋体填充和关闭支撑开始。先在切片预览中确认首层和 USB-C 孔口。

1. 断电，保留屏幕黑框和带 BOOT / RST 开口的小后盖。屏幕横放，SD 卡口向上。
2. 如装喇叭，将 15 × 10 × 3.5 mm 椭圆喇叭放进定位圈，振膜朝出音孔，接线端向下。给线材留出弯曲余量，接到 [Speak 接口](../firmware/docs/speaker-connector.png)，避开电池接口。
3. 四角对齐后，先松装对角两颗 M2 螺丝。确认螺丝能压紧壳体且不会顶到底，再交替拧紧四颗。螺丝长度取决于实际螺柱深度和头型，原厂螺丝可能不合适。可在底部贴三片 9.8 × 23.8 mm 椭圆防滑垫。
4. 检查 USB-C 插头能插到底，卡槽无遮挡。背面共用长孔可用直径不超过 2 mm 的绝缘细杆轻触 BOOT 和 RST。背面的小圆孔用于出音。此版没有电源开关孔或散热缝。

## MakerWorld

**发布者**下载 [jc3248w535-case.scad](jc3248w535-case.scad)，在 MakerWorld 模型发布页的模型文件区添加这个 `.scad`，可同时提供默认 STL。按平台提示完成脚本校验，在预览里调一次参数，确认可以生成后再发布。脚本独立运行，无需另传 Python、STL 依赖或字体。参见 [MakerWorld 官方说明](https://wiki.bambulab.com/en/makerworld/release-note/makerworld-release-notes)中的 *Integration of Parametric Model Maker into model page*。

**使用者**在已启用参数化功能的模型页点「自定义 / Customize」，按手头零件的实测尺寸填写参数，预览后下载生成的模型。也可在 [MakerLab](https://makerworld.com/en/makerlab/parametricModelMaker) 或桌面 OpenSCAD 打开脚本。桌面版打开「视图 → 自定义器」，调完参数后按 F6 渲染，再导出 STL。

![三种后仰角、喇叭安装位和底部脚垫槽的渲染对照](makerworld/customizer.jpg)

| 参数 | 可调范围 | 默认值 |
| --- | --- | --- |
| 屏幕后仰 | 从竖直向后 10°–30°，每次 1° | 18° |
| 喇叭形状 | 关闭、椭圆、圆形、矩形 | 椭圆 |
| 喇叭宽 × 长 × 厚 | 8–30 × 8–32 × 2–8 mm | 10 × 15 × 3.5 mm |
| 喇叭单边间隙 | 0.1–0.5 mm | 0.2 mm |
| 底面布局 | 平底、两片或三片椭圆垫、两片或三片矩形垫、四角圆垫 | 三片椭圆垫 |
| 防滑垫宽 × 长 | 5–14 × 6–32 mm | 9.8 × 23.8 mm |
| 凹槽深度、左右中心距、单边间隙 | 0.2–1.6 mm、40–64 mm、0–0.5 mm | 1 mm、60 mm、0.2 mm |

- 喇叭宽度沿屏幕水平方向，长度沿竖直方向。脚垫长度沿桌面前后方向。圆形零件在宽度栏填直径，长度栏会被忽略。脚垫槽深度应小于脚垫厚度，例如 1.5 mm 厚的脚垫设 1 mm 深，贴好后会露出 0.5 mm。
- 输入零件本身的尺寸，脚本会在两侧各加一次间隙。喇叭厚度控制定位圈高度。关闭喇叭会移除定位圈、凹槽和出音孔，关闭脚垫会得到平底。
- 大角度时底座会增高，给下方螺丝刀通道留空间。脚垫较长时后壁会向后延伸。较宽的喇叭会向中间移动，避开 USB-C 导槽。打印前请核对接线端、线长、背板凸起和切片预览。

## 用 Python 修改外壳

以四个安装孔的中心为原点，从屏幕正面看，X 向右，Y 向上，Z 朝向观察者。坐标单位是毫米。修改 [case.py](case.py) 顶部的参数，脚本会计算倾斜板面到后壁的投影。

| 位置 | 参数 | 默认值 |
| --- | --- | --- |
| 后仰角、抬高、前托 | `TILT`, `LIFT`, `FRONT_FOOT` | 18°、8.5、6.0 |
| 壁厚、贴床倒角 | `WALL`, `BED_CHAMFER` | 2.0、0.4 |
| 四角孔距、螺丝通孔直径 | `BOSS_DX`, `BOSS_DY`, `SCREW_HOLE_D` | 84.5 × 52.5、2.3 |
| USB-C 通道 | `USBC_W`, `USBC_H`, `USBC_R` | 8.0 × 14.5、R2.2 |
| BOOT / RST 共用孔 | `KEY_X`, `KEY_Y`, `KEY_W`, `KEY_H` | 中心 (34.55, −17.90)，6.5 × 3.0 |
| 喇叭与单边间隙 | `SPK_L`, `SPK_W`, `SPK_T`, `SPK_CLEAR` | 15 × 10 × 3.5、0.2 |

在仓库根目录运行下方命令。以 Python 3.12 为例，Windows 可用 `py -3.12` 创建虚拟环境，再运行 `.venv\Scripts\Activate.ps1` 激活。

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r model/requirements.txt
python model/case.py --output my-case.stl
```

例如，将 `SPK_CLEAR` 从 `0.2` 改为 `0.3`，喇叭槽的总长和总宽会各增加 0.2 mm。脚本会检查壳体连通性、简化的板件间隙、按键、USB-C 通道和喇叭位。改动后请检查切片并试装。只做几何检查可用 `--check`，不带参数运行会更新仓库中的正式 STL。

## English

The [Bambu Studio project](jc3248w535-case.3mf) targets a Bambu Lab X2D with a 0.4 mm nozzle. Its object settings specify four walls and 100% infill. Check your printer, filament and object settings before slicing. The 30% infill suggestion below applies to the standalone STL.

Use [jc3248w535-case.scad](jc3248w535-case.scad) as a standalone model file for MakerWorld. Upload it with the model, validate the script and preview the controls before publishing. Visitors can choose **Customize** on the published model page. In desktop OpenSCAD, open **View → Customizer**, adjust the values, press **F6**, then export the STL.

Tilt is measured from vertical (10–30°). Enter actual part dimensions in millimetres. Use width for the diameter of round parts. Speaker length runs vertically and foot length runs front to back. Allowance is added on each side. Keep recess depth below pad thickness. Switch the speaker or feet off for a solid back or flat base. The base adjusts for screw access and pad length. Larger speakers shift away from the USB-C duct. Check cable routing and slicer clearance before printing.

Print the [STL](jc3248w535-case.stl) at 100% scale in millimetres, flat back down and cavity up. Start with a 0.4 mm nozzle, PLA, 0.20 mm first layer, 0.16 mm subsequent layers, four walls, five top and bottom layers, 30% gyroid infill and no supports. Inspect the first layer and USB-C lip in your slicer.

Disconnect power. Keep the black bezel and the inner cover with the shared BOOT / RST opening. Place the microSD slot at the top. The optional 15 × 10 × 3.5 mm oval speaker faces the rear grille with its wires pointing down. Use the [Speak connector](../firmware/docs/speaker-connector.png). Check screw length against the actual thread depth and head shape before tightening four M2 screws in a diagonal pattern.

Edit the constants at the top of [case.py](case.py). Run the shell commands above from the repository root to create a separate STL. `--check` validates geometry without writing a file. Running the generator without arguments replaces the supplied STL. See [AGENTS.md](../AGENTS.md) for coordinates, fit checks and firmware development.
