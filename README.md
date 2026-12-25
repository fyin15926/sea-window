# 海窗 · Sea Window

海窗是一款可以养螃蟹的桌面字符鱼缸。**每到整点，鱼群就游到桌面中央，排成当前时间。**

![黄尾乌尾鮗躲开蓝鳍鲹的追逐，重新聚拢排成 18:00](鱼群报时.gif)

**[下载 Mac 通用版](https://github.com/fyin15926/sea-window/releases/latest/download/SeaWindow-macOS.zip)** · **[下载 Windows x64 试用版](https://github.com/fyin15926/sea-window/releases/download/v1.9-windows-beta.1/SeaWindow-Windows-x64-Beta1.zip)** · [下载独立离线图鉴](https://github.com/fyin15926/sea-window/releases/latest/download/SeaWindow-Guide.html) · [版本说明与源码](https://github.com/fyin15926/sea-window/releases)

**海窗原生 Windows 版**由 [@9iliudar](https://github.com/9iliudar) 开发，感谢他通过 [PR #1](https://github.com/fyin15926/sea-window/pull/1) 把海窗带到 Windows 桌面！

支持 macOS 13 及以上（Apple 芯片和 Intel）及 Windows 10/11 x64（试用版）。两个平台共用字符笔画和模拟逻辑，离线运行，无需连接开发板或安装额外运行环境。

**1.9 新增[鱼群报时](#鱼群报时)**　右键海窗，打开「鱼群报时」，点「立即预览」。三种鱼群随机轮换，有时还会引来一条追赶它们的大鱼。

![海窗运行画面，青蓝和紫色的鱼群游过海草、珊瑚和螃蟹](桌面海窗.gif)

拖动海窗的左右边缘，把海景拉宽。小鱼跟着前排转弯、加速，偶尔从窗边飞快穿过。海底常住着一只螃蟹，选一个品种，看看它怎么找食物、躲避大鱼。

## 安装

### Windows x64（试用版）

1. **[下载 Windows x64 试用版](https://github.com/fyin15926/sea-window/releases/download/v1.9-windows-beta.1/SeaWindow-Windows-x64-Beta1.zip)**，适用于 Windows 10 / 11 x64。压缩包内含程序、中文使用指南和独立离线图鉴。[试用版说明与反馈](https://github.com/fyin15926/sea-window/releases/tag/v1.9-windows-beta.1)
2. 解压到任意可写目录，双击 `SeaWindow.exe`。应用不需要管理员权限，未做商业代码签名。
3. 单击任务栏通知区域的海窗图标打开菜单。隐藏或启用鼠标穿透后也可重新双击 EXE，找回窗口并取消穿透。
4. 「生物对照图鉴」和「此刻的海窗」中的生物条目会用默认浏览器打开随 EXE 内置的离线图鉴。提取到 `%LOCALAPPDATA%\SeaWindow` 的图鉴文件可随时删除。
5. 卸载时从托盘菜单退出，再删除 EXE。窗口位置、偏好和成长记录仅保存在当前用户的 `HKEY_CURRENT_USER\Software\SeaWindow` 下，删除 EXE 不会重置存档。

### macOS

1. 下载上面的 ZIP，解压后将「海窗」拖到「应用程序」文件夹。压缩包里还附有中文使用指南和单文件版生物对照图鉴。
2. 双击打开，在屏幕右下角找到海窗。点屏幕顶部菜单栏的小螃蟹即可管理浮窗。
3. 当前版本使用本地签名，未经 Apple 公证。如果 macOS 提示无法验证开发者，请先确认来源可信，再参考 [Apple 的打开说明](https://support.apple.com/zh-cn/guide/mac-help/mh40616/mac)。

## 操作

| 想做什么 | 怎么操作 |
| --- | --- |
| 鱼群报时 | 右键打开「鱼群报时」，可切换「整点自动报时」或点「立即预览」 |
| 投喂 | 在螃蟹左边或右边单击，星星落向那一侧。小鱼也可能抢先吃掉它 |
| 移动和缩放 | 拖画面中间移动，拖左右边缘调宽，拖右下角等比缩放 |
| 展开海景 | 右键选择「横向视野」，可选比例或「铺满屏宽」 |
| 更换螃蟹 | 右键打开「螃蟹品种」，看缩略图选择品种。下次启动会记住选择，成长记录不变 |
| 认鱼 | 右键打开「此刻的海窗」，选择鱼名可直接查阅它的图鉴 |
| 和螃蟹互动 | 右键查看当前品种的专属动作，也可以选择「唤海马」 |
| 让画面融入桌面 | 切换「透明背景」「保持置顶」「鼠标穿透」 |
| 找回窗口或退出 | 点 Mac 菜单栏或 Windows 系统托盘的图标，可以取消穿透、移回右下角或退出 |

## 鱼群报时

默认每个整点，字符鱼先游到主屏中央，排成当地时间（24 小时制），停留约 3 秒后游出。连接多块显示器时，主屏播完再按系统顺序逐屏报时，每屏约 10 秒，每轮显示同一时间。镜像屏幕只计一次。

相邻两轮会换一种鱼，多块屏幕在同一轮看到同一群。打开「鱼群报时」菜单，点击「最近报时」或「过客」里的鱼名可查看图鉴。

- [黄尾乌尾鮗](https://australian.museum/learn/animals/fishes/yellowtail-fusilier-caesio-cuning-bloch-1791/)拖着金色尾巴在中层结群巡游。偶尔，一条[蓝鳍鲹](https://australian.museum/learn/animals/fishes/bluefin-trevally-caranx-melampygus-cuvier-1833/)从侧下方追来，附近的小鱼分开闪避，再回到队伍中。
- [蓝绿雀鲷](https://aquarium.org/animals/blue-green-chromis/)从下方聚成紧密的小团，短促地冲出去觅食，再向下返回。
- [飞鱼](https://fishesofaustralia.net.au/Home/species/3043)沿上层水域游过，偶尔有几条加速跃出，短暂滑翔后落回水中。

鱼群的动作参考自然习性，拼字、出现概率、体型比例和追逐过程是为了报时设计的动画。

报时全程静音，鼠标可以穿透鱼群。动画窗口不接收键盘焦点，海窗留在原位。暂停、隐藏、屏幕休眠或更改显示器布局时，当前轮次结束，恢复后不补播。

在浮窗右键菜单、Mac 菜单栏或 Windows 托盘中打开「鱼群报时」。关闭自动报时后仍可点「立即预览」，按相同顺序逐屏播放当前时间。

## 六种螃蟹

右键选择「生物对照图鉴」，打开当前螃蟹的条目。也可以双击包里的「海窗生物对照图鉴.html」，用浏览器离线查看 31 个物种，按名称、学名或栖息地查找。图中每个角色与现实原型并排展示，附[图像署名和许可](guide/CREDITS.md)。动植物来自不同海域与潮带，比例和互动经过简化。

- 红螯蟹拾取红树落叶。雄招潮蟹用小螯筛沙，大螯示意。幽灵蟹在自己的洞附近快跑、停步，捡食碎屑。
- 蓝泳蟹划水侧游，经典小螃蟹参考欧洲绿蟹，会主动找贝。两者可抓鱼，保留「装睡伏击」这一拟人动作。
- 拳击蟹握着海葵扫食，面对大鱼会边退边举起海葵防御。
- 所有品种共用进食记录与捕猎经验。切换品种不会清空存档。

部分螃蟹会轮流用两只钳子翻沙，有时会引来觅食的小鱼。吃饱后它偶尔会擦擦眼睛。拉宽海窗，留意它靠近张开的珍珠贝时会发生什么。

## 观察海里的邻居

每次打开海窗，鱼遇见谁、能否接近食物、哪里有掩体，都会改变接下来发生的事。没有按时间表轮播的剧情。

- 黄尾乌尾鮗沿弧线结群游过。蓝鳍鲹追逐落单的小鱼，东星斑会在礁边等候。清洁鱼会接近愿意停下来的大鱼，替它清理嘴边和鳃盖。
- 蓝绿雀鲷受惊时钻回珊瑚，危险过去再探头。雷达鱼悬在洞口附近，库达海马卷尾攀附，等浮游生物靠近。
- 拉到约 2∶1 或更宽，留意成对觅食的人字蝶鱼和沙洞旁的虾虎鱼。虾虎鱼甩尾示警时，枪虾会先缩回洞里。
- 飞鱼偶尔冲出画面上沿。座头鲸有时带着幼鲸经过，幼鲸会自己上浮。鲸不抢投喂的星星。

角色沿用字符画风，体型比例、动作节奏和相遇频率为桌面观赏做了取舍。

螃蟹的成长记录、窗口位置和偏好保存在当前系统用户账户中，不跨系统同步。每次启动都会重新生成海里的访客。隐藏窗口、暂停或显示器休眠时，模拟也会暂停。

## 从源码构建

### Windows x64

需要 Python 3.9+ 和 [Zig 0.14.1](https://ziglang.org/download/)，把 `zig` 加入 PATH。在仓库根目录执行：

```powershell
python -B windows/build.py --test
.\build\SeaWindow.exe
```

产物为 `build/SeaWindow-Windows-x64.zip`，只打包 EXE，不带测试程序或个人成长快照。也可以从其他系统交叉编译；如需独立资源编译器，可传 `--rc 路径` 指向兼容 rc 的可执行文件。

只有在 Windows 上，`--test` 才会实际运行物种与螃蟹行为测试、像素与动画测试和隐藏分层窗口自测。自测不会读写用户的注册表存档。发布前请在 Windows 桌面验证：

- 文字输入时观察整点报时，检查切屏前后输入框能否保持焦点，鱼群能否按主屏优先的顺序逐屏播放。
- 拖动、左右调宽、右下角等比缩放；多屏移动后断开副屏，窗口应仍可见。
- 透明背景下拖动空白处；打开鼠标穿透后，通过托盘或重新运行 EXE 恢复。
- 左右定向投喂，查看「此刻的海窗」中的物种和行为；暂停、隐藏、唤醒、退出重开，确认偏好和成长记录保留。
- 切换六种螃蟹，检查预览、专属动作和共同成长记录。断网打开图鉴，从访客菜单跳到对应物种，检查照片与检索。

### macOS

在安装了 Xcode Command Line Tools 和 Python 3 的 Mac 上运行以下命令。构建脚本只使用系统工具和 Python 标准库。

```bash
git clone https://github.com/fyin15926/sea-window.git
cd sea-window
bash build.sh
open build/海窗.app
```

在源码目录执行 `python3 export_guide.py` 可生成独立的 `build/SeaWindow-Guide.html`。应用内的图鉴直接读取随包附带的资源，只有点击外部资料链接时才需要联网。

运行测试需要登录 macOS 图形桌面。测试使用临时偏好设置，检查报时切屏时的输入焦点与中文组词、拖动、窗口缩放、透明背景、动画和存档恢复。

```bash
bash build.sh --share --test
./build/crab-tests
./build/species-tests
./build/test
```

新克隆的项目默认从零开始养螃蟹。构建分享版时加上 `--share`，会忽略可选的本机成长快照。程序启动时仍会读取当前用户已有的海窗存档。

## 代码导览

- [App.m](App.m) 管理原生浮窗、菜单栏和偏好设置。
- [ShoalClock.c](ShoalClock.c) 控制整点检测、报时鱼种选择、追逐与避让，以及时间数字的编队绘制。
- [Engine.c](Engine.c) 管理模拟、海窗宽度和字符绘制回调，Mac 端使用 Core Graphics。
- [windows/App.c](windows/App.c) 管理 Win32 分层窗口、系统托盘、交互和偏好设置。
- [windows/Raster.c](windows/Raster.c) 将共享的字符笔画绘制到预乘透明度位图。Windows 图标由原版 [Artwork.m](Artwork.m) 生成的图标集封装而成。
- [sea/letters.py](sea/letters.py) 和 [bake.py](bake.py) 提供字符笔画并生成构建所需的绘制数据。
- [sea/shoals.h](sea/shoals.h) 和 [sea/encounters.h](sea/encounters.h) 控制鱼群轨迹、避让和捕猎。
- [sea/habitat.h](sea/habitat.h) 和 [sea/neighbors.h](sea/neighbors.h) 处理栖息地、避险、觅食和共生行为。
- [sea/shore.h](sea/shore.h) 让螃蟹和海床共用同一组珍珠贝位置。
- [sea/crab_habits.h](sea/crab_habits.h) 处理品种习性。[AtlasArt.m](AtlasArt.m) 从引擎生成图鉴字符图。
- [sea/resident.h](sea/resident.h)、[sea/seahorse.h](sea/seahorse.h) 和 [sea/coast.h](sea/coast.h) 负责螃蟹、海马和海床。
