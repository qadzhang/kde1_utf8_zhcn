# KDE 1.1.2 Revival — 在 Debian 12 上复活 1999 年的桌面，并让它显示中文

![KDE 1 桌面（staging 实拍）](t0_main.png)

## 缘起

我第一次接触 Linux 时还年轻，用的就是 KDE 1。那时便被这套比 Windows 98 还要漂亮的界面深深吸引——它是我 Linux 世界的起点，也成了心里的那道"白月光"。此后时代奔涌向前，无数开发者接续耕耘，开源软件的功能与易用性与日俱增；而 KDE 1 却渐渐从各个发行版里消失，也从我的系统里消失了。每每想起，仍略带伤感。

后来，AI 时代到来。我从 GLM-4.7 一路用到今天，看着模型的能力一步步逼近"能与人协作完成真正工程"的水平，复活白月光终于从怀念变成了可能。但对我而言，**复活不是回到过去，而是把它带到现代**——不是在模拟器里把功能跑起来就算完，而是换上现代的底座与库：TQt3、fontconfig/Xft、fcitx5、WebKit2GTK、PipeWire、CUPS……让这位白月光在今天的系统上重新发光，并且第一次真正说好中文。

---

把 KDE 1 系列的最终版本 **KDE 1.1.2**（1999 年 9 月 13 日发布）在 2026 年的 Debian 12 (bookworm) 上跑起来；在此基础上实施**路线乙（UTF-8 现代化补丁）**，使这个 27 年前的桌面在现代系统上流畅、稳定地运行完整的简体中文（zh-CN）环境。

> 本项目发布版本：**1.2.0 RC1**（复活版版本号，区别于上游 1.1.2；Debian 包版本 `1.2.0~rc1-13`，修订号随每次重新打包递增，以 `debian/changelog` 首条为准——`package.sh` 与 `dpkg-buildpackage` 的版本号都取自这里）。

**总体目标（验收标准，详见 `AGENTS.md` §1）：**

1. **流畅稳定运行**：UTF-8 系统上，zh_CN 的 KDE 1 桌面不崩溃、不乱码、不卡顿。
2. **现代输入法稳定接入**：fcitx5 与 fcitx 两代输入法框架均须稳定、完美运行（经 XIM 通道接入）。
3. **浏览器内核跟进**：kfm 以 **WebKit2GTK 为新内核**（Debian 12 官方包，完整现代 CSS/JIT JS/HTTPS，经 XEmbed 嵌入 kfm 窗口），与 1999 年原始渲染器构成新旧双内核可切换；CEF（Chromium）备选，Firefox/Gecko 无嵌入接口已排除。
4. **全面中文化与英文对齐**：菜单、帮助、提示等所有界面内容全面中文化，覆盖率与英文原文对齐；kvt 终端内中文内容显示正常、可与现代应用双向复制粘贴中文；翻译禁止自造译法，须上网核实通行译法并与当今 KDE 6 的 zh_CN 官方术语一致（1999 年旧 GB2312 翻译仅作底稿）。
5. **Debian 软件包交付（唯一正式安装方式）**：正式安装只经 deb 包（dpkg / apt）——源码包（sdeb）与二进制 `.deb` 包分目录存放（`dist/src/` 与 `dist/deb/`）；.deb 自包含全部系统集成件（xsessions 会话入口、TQt3 运行库等）；`build.sh` 仅做开发期构建与 `./staging` 暂存运行验证，不 sudo 安装到系统。
6. **现代系统集成**：图形登录由系统显示管理器（lightdm）管理——会话菜单可选 KDE 1 直接登录，不依赖手工 startx（方式与 XFCE 等现代桌面一致）；事件音效接入现代音频栈（PipeWire/PulseAudio）正常发声；XDG 用户目录与宿主桌面共用（桌面/模板经 user-dirs.dirs，回收站对齐 freedesktop 标准）。
7. **打印接入 CUPS**：Qt1 的 lpr 打印路径经 cups-bsd 兼容层接入现代 CUPS，实测任务进队列。
8. **全面 UTF-8 融合**：多字节感知不止于编辑部件，而是所有模块全面的接入、融合——Qt 内核与各 KDE 模块中一切按字节处理文本的路径（光标、选区、截断、字符计数、宽度测量、列宽、文件名/标题显示等）一律按 UTF-8 字符边界精确操作；KDE 1 作为整体完美运行于 UTF-8 系统，用户在任何文本交互处感知不到这是单字节时代的程序。

## 代码来历

本仓库的代码是历史遗产的延续，不是重新实现：

- **上游源头**：KDE 团队 1999 年发布的 KDE 1.1.2（KDE 1 系列最后一版）。
- **GUI 底座（2026-08 起为 TQt3）**：Trinity Desktop Project 维护的 Qt3 分支 **TQt3**，
  本仓库快照为 **r14.1.6**（commit 3a07835，2026-04-11）。
  - **git 地址**：`https://mirror.git.trinitydesktop.org/gitea/TDE/tqt3`（分支/tag 形如 `r14.1.6`）
  - **许可证**：GPLv2 / GPLv3 / QPL 三选一，本项目选择 **GPLv2** 侧（与 KDE 模块许可兼容；QPL 与 GPL 不兼容故排除）。相比 Qt1 的专有「Qt Free Edition License」（修改分发无纸面授权），TQt3 彻底解决合规问题。
  - **更新方式**：`tqt3/` 是 pristine 快照、绝不直接修改；要升级时从上述地址拉取新 tag 替换 `tqt3/`，重跑 `port/gen_q1compat.sh` 与 `port/gen_fwheaders.sh`，删 `tqt3-build/` 重建；若上游变更导致编译失败，在 `tqt3-patches/` 新增补丁（构建时打入，按文件名序）。
- **KDE 源码直接来源**：GitHub 用户 NishiOwO 的 [kde1 元仓库](https://github.com/NishiOwO/kde1)（其上游为 KDE 官方历史仓库 KDE/kde1-kdelibs、KDE/kde1-kdebase 等；历史源码 + CMake 现代适配）。取回时间：2026 年 8 月。
- 2026-08 起本仓库脱离上游，移除原 git 历史与子模块结构，整合为普通目录树；同月底完成底座更换 Qt1→TQt3，git 历史已重写彻底清除 qt1（见 `CHANGELOG.md`）。

## 新增修改由 AI 编写

除上述历史源码外，本仓库的全部**新增修改**（构建调整、项目文档、路线乙中文渲染补丁等）由 **GLM**（智谱 Z.ai 的大语言模型，以 ZCode 编码代理运行；先后为 **GLM-5.3** 与 **GLM-5.4**）编写，由项目维护者审核入库。各文件的实际型号见其文件头标注：源码、构建脚本、迁移脚手架与 TQt 补丁逐文件标注，两个时期都改过的文件两段署名并列（译文 `.po` 不带文件头署名）。新增修改不改变原始文件的版权归属，并按原文件许可发布。

## 版权与维护者

| 部分 | 版权 | 许可 |
|---|---|---|
| `tqt3/` | © Trolltech ASA / Trinity Desktop Project | **GPLv2**（三选一许可证之 GPLv2 侧，见 `tqt3/LICENSE.GPL2`） |
| `tqt3-patches/` | 本项目 | GPLv2（跟随 tqt3） |
| `port/` 脚手架 | 本项目 | 公有领域（CC0 精神，可自由复用） |
| `kdelibs/` 等 KDE 模块 | © KDE 团队 | GPL / LGPL，见各模块 `COPYING`、`COPYING.LIB` |
| 本仓库的新增修改 | 维护者持有 | 遵循所修改文件的原始许可 |

原始版权声明与许可文件全部原样保留；对源码的修改在文件头部追加维护者标注（模板见 `AGENTS.md` 工作约定第 3 条）。

- 维护者：`<维护者姓名> <邮箱>`（待填）
- 修改作者：GLM-5.3 / GLM-5.4（智谱 Z.ai）；各文件的实际型号见文件头标注

## 中文支持：源码考证结论与本项目方案

**历史考证（1999 年原始形态）：**

- KDE 自带 `zh_CN.GB2312` / `zh_TW.Big5` 界面翻译（1999 年王建等翻译，覆盖不全）。
- KCharset 字符集体系无任何 CJK 编码；Qt 1.44 渲染内核为纯单字节路径——汉字无法上屏，是当年根本瓶颈。

**本项目做法（2026-08 起以 TQt3 为底座）：**

宿主系统保持 UTF-8 不动；GUI 底座为 **TQt3**（原生 Unicode：TQString 内部 UTF-16、fontconfig/Xft 抗锯齿渲染、原生 XIM 与 UTF8_STRING 剪贴板支持——**与当今 KDE/XFCE 同一套字体管理与显示**，直接使用现代 TTF/OTF 中文字体）。KDE1 六模块经 `port/` **迁移脚手架**（strangler fig 模式）完成编译迁移：`TQTextCodec::setCodecForCStrings(UTF-8)` 全局开关统一字符串编码语义，例外点（system() 参数/环境变量/QFile 字节流/X11 属性/协议字节）按 Qt1 路线勘定的语义地图逐点复审。po 翻译文件 UTF-8 化并持续补译（对齐 KDE6 术语）；帮助正文 373 页与 TQt 库自带的界面文字也已中文化，分别经 `tests/static/help_coverage.py` 与回归用例 `t_tqt_catalog` 把守；XIM 输入接入 fcitx5 / fcitx。脚手架随模块显式 TQ 化逐步摘除，终态整体拆除——不留在最终架构里。

## 构建与运行（Debian 12 bookworm）

```bash
# 依赖——构建必需（libglu 为 tqt3 OpenGL 扩展；
# libssl 为 kdebase 所需；pkg-config 为各模块 CMake 探测所需；
# libxft/libfontconfig/libfreetype 为 TQt3 fontconfig+Xft 字体栈；
# libxcomposite/libxdamage/libxfixes/libxrandr 为会话合成器 kcompmgr；
# libwebkit2gtk 为 kfm 新内核；
# libkpathsea/libgif/libncurses/libpulse/libpam0g/libsystemd/libxss 为各模块 CMake
# 实际探测的开发包——kdvi、kpaint、kvt、maudio、kcheckpass/屏保、kde1-screenlockinvoker，
# 缺则对应组件构建失败或被静默跳过；清单与 debian/control 的 Build-Depends 一致）
sudo apt install build-essential cmake git pkg-config \
     libx11-dev libxext-dev libxmu-dev libxpm-dev libjpeg-dev libpng-dev \
     zlib1g-dev libtiff-dev libssl-dev libglu1-mesa-dev \
     libxft-dev libfontconfig1-dev libfreetype-dev libxcomposite-dev libxdamage-dev \
     libxfixes-dev libxrandr-dev libwebkit2gtk-4.1-dev \
     libkpathsea-dev libgif-dev libncurses-dev libpulse-dev libpam0g-dev libsystemd-dev libxss-dev

# 依赖——运行与测试推荐（中文字体/输入法、padsp 音效转发、无头验证工具）
sudo apt install fonts-noto-cjk fcitx5 fcitx5-chinese-addons \
     fcitx pulseaudio-utils \
     xvfb gettext x11-utils x11-xserver-utils imagemagick xdotool \
     xterm dbus-x11 strace

./build.sh --prefix=/usr/kde1
```

构建顺序：tqt3 → kdelibs → kdebase → kdegames / kdegraphics / kdeutils / kdenetwork / kdetoys（脚本自动完成）。`build.sh` 只做编译，并把安装结果经 DESTDIR 重定向到仓库内 `./staging` 暂存区——零提权、不写入任何系统目录；需要干净重建时，先执行 `./clean.sh` 清理各模块构建产物（`build/` 目录）与暂存区，再重新运行 `./build.sh`。

编译标志与 Debian 打包是同一套：`build.sh` 统一采用 `dpkg-buildflags` 给出的标志（`-O2`、栈保护、`_FORTIFY_SOURCE`、`-Wformat -Werror=format-security`、relro 链接；KDE1 模块另加 `-fno-strict-aliasing`），非 Debian 环境没有这个工具时不加任何标志。TQt3 的 qmake 不读环境里的编译标志，所以 `build.sh` 在 configure 之后把这组标志里的加固选项（栈保护、`_FORTIFY_SOURCE`、relro 链接）追加进构建树的 `.qmake.cache`（`-g`、`-O2` 由 TQt3 自己的 mkspec 给出；`-Werror=format-security` 不带——它对上游快照代码是一票否决）；TQt3 启用 XRandr，屏幕分辨率在会话中途变化时 TQt 的屏幕尺寸随之更新、桌面当场跟随。configure 选项、加固选项与补丁集都计入构建标志指纹，改了任意一项 `build.sh` 会从 pristine 快照重建整棵 `tqt3-build/`。因此开发期构建出的二进制与从源码包构建出的完全一致；源码包的标准构建路径是解包 `dist/src/` 里的 `.dsc` 后执行 `dpkg-buildpackage -us -uc -b`（`debian/rules` 依次调用 `./build.sh` 与 `./package.sh --stage-only`，与直接出 deb 共用同一套拆包逻辑）。

开发期运行（不安装，直接从暂存区起；`~/.xinitrc` 末行 `exec startkde` 后执行 `startx`）：

```sh
export PATH=<仓库>/staging/usr/kde1/bin:$PATH
export LD_LIBRARY_PATH=<仓库>/staging/usr/kde1/lib
export KDEDIR=<仓库>/staging/usr/kde1
```

正式安装**只通过 deb 包**：安装 `dist/deb/` 下的 `.deb`（dpkg -i / apt install）后，在系统显示管理器（lightdm）的会话菜单选择 KDE 1 直接登录（见总体目标第 5、6 条）。

KDE 1 安装于独立前缀，与本机 Qt5 / Qt6 应用互不干扰。

打包交付：项目最终以标准 Debian 软件包形式发布——源码包（sdeb）存于 `dist/src/`，二进制 `.deb` 包存于 `dist/deb/`，分目录存放。deb **开箱即用、零手工配置**：内置 lightdm 会话入口（`/usr/share/xsessions/kde1.desktop`）与 startkde 环境包装脚本（PATH / LD_LIBRARY_PATH / KDEDIR 自动设置），`apt install` 后在 lightdm 会话菜单选择 KDE 1 即可登录，无需手工 `.xinitrc` 或环境变量；`apt remove` 干净移除。包的划分：

| 包 | 内容 |
|---|---|
| `kde1-core` | TQt3 + kdelibs + kdebase（桌面必需；**不含任何译文**）；另带 kcheckpass1 的 PAM 服务配置 `/etc/pam.d/kde1`（包的管理配置文件，屏幕保护解锁时核对密码用） |
| `kde1-games` `kde1-graphics` `kde1-utils` `kde1-network` `kde1-toys` | 五个可选应用包，按模块各归各包 |
| `kde1-l10n-<语言>` | 该语言的界面译文、帮助正文与 TQt 自带文字的译文，每种语言一个独立包（简体中文为 `kde1-l10n-zh-cn`），可单独安装/卸载 |
| `kde1` | 元包：会话入口 + startkde 包装；推荐安装五个应用包与简体中文语言包，其余语言包仅作建议 |

### 界面语言（中文是独立、可选的语言）

界面语言不写死在程序里：全部界面文字经翻译目录（gettext）交付，缺省**跟随登录语言**（lightdm 里选了哪种语言，KDE 1 就是哪种语言），也可以事后在 **KDE 控制中心 → 区域设置 → 界面语言** 里改选任何已安装的语言——下拉框只列出确实装了译文的语言，英文作为源语言始终可选；更改只对新启动的程序生效，要让面板、桌面也换过来需注销后重新登录。没有安装或没有选中中文语言包时，整个桌面是英文的。

**帮助正文**也按语言分目录：安装树下 `share/doc/kde1/HTML/<语言>/<程序>/` 是各程序的手册，简体中文 373 页全部译出（译法对齐当今 KDE 6 的 zh_CN 官方术语；终端模拟器的技术参考页是面向开发者的转义序列代码表，保持英文）。程序里按 F1 打开的是当前语言的手册，帮助浏览器自己的起始页也按语言选目录，某一页缺失时逐页退回英文。中文页由 `tools/help-xlate.py` 从英文页与人工译文生成（`kdebase/doc/zh_CN.UTF-8/`，不要手改），门禁 `tests/static/help_coverage.py` 保证英文帮助有增改时中文页跟着更新。

**TQt 库自带的界面文字**（打印对话框、输入框右键菜单、颜色/字体对话框的标准按钮）不经过 gettext：译文在语言包的 `LC_MESSAGES/qt.qm`（源文件 `kdelibs/po/<语言>/tqt3_<语言>.ts`，构建时用 tqlrelease 编译，KApplication 启动时装载），没装语言包就照常显示英文。

### 会话合成器

`startkde` 在窗口管理器就绪后拉起会话合成器 `kcompmgr`：各窗口的画面由 X 服务器保存在离屏像素图里，屏幕统一由合成器绘制，不再依赖服务器经典的暴露重填路径（用户真机上「菜单关后桌面不刷新、拖窗留影」的根因）。相关环境变量：`KDE1_COMPOSITOR=0` 关闭合成器（回到经典重绘，用于对照）；`KDE1_COMPOSITOR_STATS=<秒>` 定期向会话日志输出重绘次数与每帧耗时；`KDE1_COMPOSITOR_TRACE=1` 逐事件追踪（排查漏画，量很大）。

### 截图工具

截图工具是 KDE Spectacle 6.8.3 的 KDE 1 移植 **kspectacle**（取代 1999 年的 ksnapshot）：五种截图模式、命令行选项、`org.kde.Spectacle` DBus 接口、保存位置与文件名规则、界面用语全部与 Spectacle 对齐。按 **Print** 键（kwm 全局快捷键）即可开始截图。

### 托盘与面板任务

面板右侧的托盘同时支持两代协议：老的 XEmbed 托盘（nm-applet 这类 GTK 程序）与 **StatusNotifierItem**（SNI——fcitx5 5.x、zcode / workbuddy 这类 Electron 应用经 DBus 注册的现代托盘路径，菜单走 DBusMenu）。kpanel 同时持有 `org.kde.StatusNotifierWatcher` 与 `org.freedesktop.StatusNotifierWatcher` 两个总线名，既是 watcher 也是 host：指示器注册即出现格子，像素图 / 主题图标、Passive（隐藏）/ Active / NeedsAttention 三态、悬停工具提示、左 / 中 / 右键与滚轮的操作、右键弹出的应用菜单（含子菜单）都与现代桌面一致；程序退出即回收格子，嵌入的 XEmbed 客户端退出后也不留空格。图标多时托盘宽度随图标数变化；超过面板长度的 40% 时格子从 24 像素缩到 16 像素；再放不下的进「^」溢出按钮（工具提示「显示隐藏的图标」），点开是弹出面板，点其中的图标即触发该指示器的激活，外点或 Esc 关闭。排障时设 `KDE1_SNI_TRACE=1`，kpanel 把注册、属性请求与应答路由写进会话日志。

**在面板里显示任务**（缺省关闭）：控制中心 → 设置 → 应用程序 → 面板 → 「面板」页 → 「任务栏」组 → 勾选「在面板中显示任务」→ 应用。配置键 `[kpanel] ShowTasksInPanel`（`~/.kde/share/config/kpanelrc`，`on` / `off`）。打开后主面板里每个窗口一个按钮（图标 + 标题，活动窗口高亮），排在应用程序启动器之后、托盘与时钟之前：点非活动窗口的按钮激活它，点活动窗口的按钮最小化、再点恢复，右键弹窗口操作菜单；窗口多时按钮先收窄到只显示图标，再放不下的进条末的「更多任务」按钮（列表里只列被收起的任务，选中即切换过去）；竖直面板只显示图标。它与独立任务栏互不影响——不想再要独立任务栏，把同一组里的位置单选改为「隐藏」即可。

### 终端 kvt

桌面终端 kvt（Konsole 的前身）对齐现代 xterm 的通行行为，现代命令行程序（`ls --color`、vim、htop、tmux、bash 5 的括号粘贴）在里面按预期工作：

- **逐格对齐渲染**：制表符与方块元素由终端直接画满整格（上下左右与邻格无缝），ncurses 类全屏程序画框用的 DEC 特殊图形字符集同样正常显示；「…」「—」「“”」、希腊字母、替换符这类主字体画不成单格宽的字符改用拉丁等宽字体，后面的内容不会错位；清屏之后网格之内不留残影。
- **终端类型**：kvt 自己给子进程声明 `TERM=xterm-256color`（系统没有这一项 terminfo 时退回 `xterm`），不再指望从登录环境继承。
- **颜色**：256 色调色板（`ESC[38;5;Nm`）与 ANSI 亮色（90–97 / 100–107）；真彩色（`ESC[38;2;R;G;Bm`）按最接近的调色板色显示。
- **键序列**与 terminfo 一致：F1–F12、Home/End、Insert/Delete、翻页键、方向键的应用模式；「选项 → 终端…」里仍可换别的键序集。
- **程序可控的模式**：SGR 鼠标上报、备用屏（less / vim 进出时的 `ESC[?1049h`）、括号粘贴（`ESC[?2004h`，多行粘贴不会被 shell 当成一串命令逐行执行）。
- **复制 / 粘贴**：鼠标选中即复制、中键粘贴照旧；另有「编辑」菜单与右键菜单的复制、粘贴，快捷键 Ctrl+Shift+C / Ctrl+Shift+V / Shift+Insert。
- **中文按列宽记账**：屏幕缓冲一字符一格——汉字、全角标点、表情占 2 列，与 `wcwidth` 和全屏程序的列算法一致，`less`、`vim`、`cat` 看中文不再提前折行，光标定位、退格、选区复制都落在字符边界上；零宽字符（组合重音、变体选择符）附着在前一个字符上，复制出来是原样的 UTF-8。
- **UTF-8**：UTF-8 locale 下 pty 置 IUTF8，`read`、`su`、`passwd` 这类逐行输入的程序里退格按整个汉字删；Backspace 键缺省发 DEL，与擦除符、terminfo 一致。
- **健壮性**：任意字节流（`cat` 二进制文件）不会让终端越界、卡死或吞掉后续输出——发 `reset` 即恢复（此前以 ST 结尾的标题序列会让终端吞掉之后的一切输出，连 reset 都救不回）。

未识别的控制序列缺省静默忽略；排查时设 `KVT_SEQ_DEBUG=1`，kvt 把它们报到标准错误。

### 压缩工具 ark、DVI 查看器 kdvi 与 PostScript / PDF 查看器 kghostview

- **ark**：浏览、解压、增删成员都由外部程序完成（GNU tar、gzip / bzip2 / lzop / compress、zip / unzip、lha、ar）。成员名一律作为独立参数交给这些程序（`--` 之后、关闭通配符匹配），压缩文件里一个长得像命令行选项的名字（如 `--to-command=sh`）点上去只会解出它自己；中文文件名正常列出与解压，目标目录可以含中文和空格；「选中的文件」只落下选中的那一项；进度条不再阻塞界面，可以中途取消；回写压缩文件走同目录临时文件再改名，失败不动原压缩文件；临时目录每次随机命名，退出即清理。各格式对应的外部程序见 `kde1-utils` 的 Recommends / Suggests。
- **kdvi**：字体查找走系统的 kpathsea。DVI 的页面正文需要 TeX 的像素字体（PK）——系统装有 TeX Live 时才会显示（必要时勾选「选项 → 生成PK字体」，由 TeX 的 `mktexpk` 现场生成）；没有装时打开 DVI 会提示找不到字体，程序照常运行，改缩放、关掉提示框都不会崩溃。字体文件或 DVI 文件本身损坏时同理：弹一次中文报错框，不再无声退出。
- **kghostview**：渲染交给系统的 ghostscript（经 `execvp` 直接调用，不经 shell）。PostScript 与 PDF 都有页表、可以跳页；PDF 的分页显示依赖 ghostscript 10 的 `--permit-file-read` 放行原文件（缺省的 `-dSAFER` 会拒绝，1999 年的调用方式在新版 ghostscript 下转不出页表）；PDF 可按页范围打印（经 ps2write 转换）。

### 测试

`tests/` 下是本项目的测试体系：虚拟屏沙箱上的回归电池、冒烟巡检、合成器开/关差分、延迟门禁、终端模糊测试，以及五道门禁（Qt1→TQt3 语义扫描、信号/槽名核对、翻译覆盖率、帮助覆盖率、数据文件齐全性——对照上游 Makefile.am 的安装清单核对安装树，漏装的图标、位图、音效在这里被拦下）。`tests/gui/tour.py` 是界面巡检：逐个启动程序、截下窗口、拼成缩略图总览，给人翻看启动画面上的毛病。用法与各测试断言的不变量见 `tests/README.md`。

BSD 备注（继承自上游）：FreeBSD 需创建 `/usr/local/libdata/ldconfig/kde1`（内容为 `/usr/kde1/lib`）并重启 ldconfig，且需加载 `pty` 模块才能使用终端。

## 文档约定

- 本项目**不在任何 md 文档里写日志式记录**；修改历史统一且仅记录于 `CHANGELOG.md`，其余文档只保留当前最终状态。
- AI 代理与协作者的工作章程见 `AGENTS.md`。
