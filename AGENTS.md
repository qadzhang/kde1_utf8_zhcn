# AGENTS.md — 本项目工作章程

> 本文件是所有在本仓库工作的 AI 代理与人类协作者的入口说明。开始任何工作前必须先读完本文件。

## 1. 项目使命

把 **KDE 1.1.2**（KDE 1 系列最终版，1999-09-13 发布）在 **Debian 12 (bookworm)** 上跑起来，并通过**路线乙：UTF-8 现代化补丁**实现完整的简体中文桌面体验。

**总体目标（验收标准，八条缺一不可）：**

1. **流畅稳定运行**：宿主系统保持 UTF-8 不变，zh_CN 环境的 KDE 1 桌面必须流畅、稳定运行——不崩溃、不乱码、不卡顿。
2. **现代输入法稳定接入**：中文输入按现代输入法框架运行——**fcitx5 与 fcitx 两代框架都必须稳定、完美运行**（经 XIM 通道接入，缺一不可）。
3. **浏览器内核跟进**：KDE 1 自带浏览器（kfm）的 HTML 内核过于古老，以 **WebKit2GTK 为新内核**（Debian 12 官方包，完整现代 CSS / JIT JS / HTTPS），与 1999 年原始渲染器构成**新旧双内核可切换**（新内核看现代网页，旧内核保持历史原貌）；CEF（Chromium）为备选路线；Firefox/Gecko 无维护中的嵌入接口，已排除。
4. **全面中文化与英文对齐**：菜单、帮助、提示等**所有**界面内容全面中文化，覆盖率与英文原文对齐——不是"部分翻译"，而是与英文功能完全对等。**kvt 终端内的中文内容（文件名、命令输出等）显示正常；与系统现代应用（浏览器、现代 Qt/GTK 程序）之间可双向复制粘贴中文文本**。**翻译质量硬性要求**：禁止闭门自造译法——每条新增/修订翻译必须 ① 上网检索通行、准确的中文译法；② **对齐当今 KDE 6（Plasma 6 / KDE Gear）的 zh_CN 官方翻译术语**，保证用词与现代 KDE 一致（用户从 KDE 6 切换到本项目不应感到术语跳变）；③ 1999 年自带的 GB2312 旧翻译仅作参考底稿，其术语与现代 KDE 冲突时以现代术语为准。
   **界面语言是独立、可选的资源（不写死在程序里）**：全部界面文字经翻译目录（gettext）交付，中文译文独立成语言包 `kde1-l10n-zh-cn`；语言可在登录时决定（缺省跟随登录语言），也可事后在控制中心「区域设置」里改选任何已安装的语言（英文为源语言、始终可选）；没装或没选中文就是英文。覆盖率以 `tests/static/i18n_coverage.py` 为门禁（源码里每条送交翻译的字符串都必须有 zh_CN 译文或登记豁免）。**帮助正文同样全面中文化**：373 页中文手册（门禁 `tests/static/help_coverage.py`——每个英文帮助页都有结构完好的中文页，没有成句未译的英文）；TQt 库自带的界面文字（打印对话框、输入框右键菜单、颜色/字体对话框的标准按钮）不经过 gettext，译文在语言包的 `LC_MESSAGES/qt.qm`（源文件 `kdelibs/po/<语言>/tqt3_<语言>.ts`）。
5. **Debian 软件包交付（唯一正式安装方式）**：正式安装**只经 deb 包**（dpkg / apt）——源码包（sdeb：.dsc + .orig.tar.* + .debian.tar.*）与二进制 .deb 包都要产出，且**分目录存放**（`dist/src/` 与 `dist/deb/`，不得混放）。**.deb 须开箱即用、零手工配置**，包内容至少含：① `/usr/kde1` 全树（各模块经 DESTDIR 暂存收编）；② `/usr/share/xsessions/kde1.desktop` 会话入口；③ **startkde 包装启动脚本**（内部完成 PATH / LD_LIBRARY_PATH / KDEDIR 环境设置后 exec 真正的 startkde——用户不需要写 `.xinitrc`、不需要 export 任何变量）；④ TQt3 运行库与工具（libtqt-mt、tqmoc 等）；⑤ 运行时依赖声明（libxft / fontconfig / libwebkit2gtk、中文字体等）。安装后 lightdm 会话菜单即出现 KDE 1。**安装/卸载走 dpkg 标准生命周期**：`apt install` 安装、`apt remove` 干净移除、不留任何游离于包管理之外的文件；按模块拆分：`kde1-core`（tqt3+kdelibs+kdebase，桌面必需，**不含任何译文**）、`kde1-games`/`kde1-graphics`/`kde1-utils`/`kde1-network`/`kde1-toys` 五个可选应用包、各语言包 `kde1-l10n-<语言>`（译文独立成包、`Architecture: all`，简体中文为 `kde1-l10n-zh-cn`，每种语言可单独装卸）、`kde1` 元包（会话入口 + startkde 包装，Recommends 各可选包与简体中文语言包、Suggests 其余语言包，均可单独不装）。源码包的构建规则（`debian/rules`）与 `package.sh` 共用同一套拆包逻辑（`package.sh --stage-only`）。`build.sh` 仅负责开发期构建与 `./staging` 暂存运行验证，**不得 sudo 直接安装到系统**。
6. **现代系统集成**：图形登录由**系统显示管理器管理**（本机为 lightdm，方式与 XFCE 等现代桌面一致）——KDE 1 会话出现在 lightdm 会话菜单、选择后直接进入桌面，**不依赖手工 `startx`**；桌面事件音效**接入现代音频栈**（PipeWire/PulseAudio），1999 年的 `/dev/dsp`（OSS）失效路径必须解决（padsp/osspd 兼容层或原生补丁），提示音正常发声；**XDG 用户目录兼容**——桌面/模板等用户目录与宿主现代桌面共用同一套（经 `~/.config/user-dirs.dirs`，中文系统即 `~/桌面`、`~/模板`），回收站对齐 freedesktop 标准（`~/.local/share/Trash`），不得另建 1999 年的 `~/Desktop` 体系。
7. **打印接入 CUPS**：KDE1 的打印（Qt1 QPrinter 经 `lpr` 命令提交）必须正常接入现代 CUPS 打印体系——经 `cups-bsd` 兼容层（提供 `/usr/bin/lpr`）零代码打通，deb 依赖声明完整；实测打印任务能进入 CUPS 队列并产出。
8. **全面 UTF-8 融合**：多字节感知**不止于编辑部件，而是所有模块全面的接入、融合**——Qt 内核与各 KDE 模块中一切按字节处理文本的路径（光标移动、退格/删除、选区、字符串截断/省略、字符计数与长度限制、宽度测量与对齐、表格/列表列宽、文件名与标题显示、查找替换等），在中文文本上**一律按 UTF-8 字符边界精确操作**：不切断字符、不产生错位、计数与宽度准确。验收口径：KDE 1 作为整体**完美运行于 UTF-8 系统**，用户在任何模块、任何文本交互处都感知不到"这是单字节时代的程序"（该目标 1999 年 CLE 补丁未达成，本项目必须达成）。

路线乙（2026-08 底座已换 TQt3）：宿主系统保持 UTF-8 不变；**GUI 底座为 TQt3 r14.1.6**（Trinity 维护的 Qt3 分支，GPLv2——彻底解决 Qt1 专有许可证不可修改分发的问题）。TQt3 原生 Unicode（TQString 内部 UTF-16）+ fontconfig/Xft 抗锯齿渲染 + 原生 XIM 支持，与当今 KDE/XFCE 同一套字体体系。KDE1 六模块经 `port/` 迁移脚手架（strangler fig 模式：编译期 -include 注入 Q→TQ 名字映射，逐模块显式 TQ 化后摘除）完成编译迁移；`TQTextCodec::setCodecForCStrings(UTF-8)` 全局开关统一字符串编码语义。po 翻译文件 UTF-8。目标效果：菜单、按钮、对话框正常显示中文，系统其余部分零改动。

## 2. 代码来历（详见 README.md「代码来历」）

- 上游源头：KDE 团队 1999 年发布的 KDE 1.1.2；GUI 底座为 TQt3（Trinity Desktop 对 Qt 3.3.8 的维护性分支，GPLv2）。
- 直接来源：KDE1 源码来自 GitHub `NishiOwO/kde1` 元仓库；TQt3 来自 Trinity 官方 Gitea（地址与版本见 README「底座」节）。
- 本仓库于 2026-08 移除原 git 历史与子模块结构整合为普通目录树；同年 8 月底完成 Qt1→TQt3 底座更换（历史已重写清除 qt1）。

## 3. 目录结构

| 目录 | 内容 |
|---|---|
| `tqt3/` | TQt3 r14.1.6 pristine 快照（Trinity 的 Qt3 分支，GPLv2；**绝不直接修改**，修改一律走 `tqt3-patches/`） |
| `tqt3-patches/` | 对 tqt3 的补丁（构建时打入 `tqt3-build/`，补丁集有增删改时自动同步进构建树并增量重编；当前 11 个：qstring 的 TQString==const char* 遵循 codecForCStrings 语义修复 UTF-8 中文比较、启用内建 GIF 编解码、弹窗去除 save-under、Qt1 兼容插入重载遵循 codec、弹窗关闭后强制补发暴露、全部窗口显式 backing_store=NotUseful、菜单项缺省标识恢复 Qt1 语义（= 条目序号）、信号/槽连接的类名别名（QFoo ≡ TQFoo）与编组兼容、剪贴板所有权的真实时间戳、分组框标题由回退字体绘制时下移留出上缘（中文标题不再缺头）、最大字符宽度按拉丁区与全角字符实测（Xft 引擎原来取整副字体里最宽的字形，16 像素的字体量出 48 像素）；数量与清单以 `tqt3-patches/README.md` 为准） |
| `port/` | KDE1→TQt3 迁移脚手架（strangler fig 模式）：`q1compat.h`（Q→TQ 映射 + tq 函数族）、331 个转发头、两个生成器脚本；全部模块显式 TQ 化后整体拆除 |
| `kdelibs/` | KDE 1.1.2 基础库（kdecore、kdeui 等） |
| `kdebase/` | KDE 1.1.2 基础应用（kwm、kcompmgr 会话合成器、kpanel、kfm、kvt、kdm 等）+ 本项目新增的 kspectacle 截图工具（KDE Spectacle 6.8.3 的 KDE 1 移植，取代 1999 年的 ksnapshot）；`doc/` 是帮助正文——各程序的英文页，以及 `zh_CN.UTF-8/` 下由 `tools/help-xlate.py` 生成的 373 页中文页（生成物，不要手改）；`kcheckpass/pam.d/kde1` 是 kcheckpass1 的 PAM 服务配置（随 kde1-core 装到 `/etc/pam.d/`） |
| `kdegames/` `kdegraphics/` `kdeutils/` `kdenetwork/` `kdetoys/` | 其余应用模块（kdegraphics 为 2026-08 新纳入：kview/kpaint/kiconedit/kfract/kdvi/kfax/kghostview；ksnapshot 已由 kdebase 的 kspectacle 取代） |
| `build.sh` | 一键构建脚本（按 tqt3 → kdelibs → kdebase → 各应用模块 顺序；TQt3 的 configure 选项、加固选项与补丁集都计入构建标志指纹，改了任意一项会从 pristine 快照重建整棵 `tqt3-build/`；configure 之后把 dpkg-buildflags 的加固选项追加进 `.qmake.cache`，并把 tqmoc、tqmake、tqlrelease 装进暂存区的 `tqt3/bin/`）；把 TQt3 / kdelibs 的头文件装进暂存区后按内容戳（`k1_stamp_headers`，sha256 清单）决定下游是否重编——头文件内容变了下游必然重编，没变不重编 |
| `package.sh` | 打包脚本：从构建树组装各包内容树并产出 `dist/deb/` 的二进制包与 `dist/src/` 的源码包，包版本号取自 `debian/changelog` 首条（与 `dpkg-buildpackage` 同一个出处），出包前清空两个产物目录、只留本次的包；`--stage-only` 只组装内容树放进 `debian/<包名>/`（供 `dpkg-buildpackage`，两条产出路径共用同一套拆包逻辑）；语言包吸收各模块的译文目录（`.mo` 与 TQt 自带文字的译文 `qt.qm`）和帮助的语言目录，kde1-core 把 `/etc/pam.d/kde1` 登记为管理配置文件（conffile） |
| `tests/` | 测试体系：`gui/`（虚拟屏沙箱 `sim.sh`、回归电池 `regression.py`、冒烟巡检 `smoke.py`、合成器开/关差分 `differential.py`、延迟门禁 `latency.py`、终端模糊 `kvt_fuzz.py`、假 StatusNotifierItem 指示器 `sni_fake_item.py`（托盘回归的对手方）、一键全量 `run_all.sh`、安装树终验 `verify_installed.sh`）、`static/`（Qt1→TQt3 语义扫描、信号/槽名核对、翻译覆盖率、帮助覆盖率、数据文件齐全性五道门禁——最后一道对照上游 Makefile.am 的安装清单核对安装树）、`gui/tour.py`（界面巡检：逐个启动程序截图、拼成缩略图总览，给人翻看）；用法见 `tests/README.md` |
| `tools/` | 维护脚本（均为按需运行的辅助工具，不参与构建）：译文类——`po-surgery.py`（po 去重 / 原位翻译替换 / fuzzy 清理）、`po-standard-terms.py`（po 标准词批量补齐）、`apply-manual-translations.py`（人工译文表写入）；帮助正文类——`help-xlate.py`（帮助正文的清点 / 切页 / 写页 / 校验，译文在 `~/.cache/k1work/help/`）、`help-keep.txt`（不必翻译的页面与单元的豁免表）；源码类——`l1sub.py`（Latin-1 历史源码的安全替换）、`fix_format_security.py`（按 GCC 报告把非字面量格式串改为 `"%s"` 传参）、`fix_format_args.py`（给当成字符串用的 TQString 实参补 `.utf8().data()`）、`add_attribution.py`（给修改过的源文件与 CMake 文件补署名头；已有旧型号署名的在原块之后追加）；测试类——`utf8-boundary-fuzz.c`、`utf8-metamorphic-test.cpp`（UTF-8 边界模糊与编码路径蜕变测试） |
| `clean.sh` | 清理脚本（删除各模块 `build/` 目录与 `staging/` 暂存区；模块清单必须与 `build.sh` 保持同步） |
| `sandbox.sh` | 开发期后台桌面沙箱（Xvfb `:99` + fcitx5 私有总线 + x11vnc 仅 127.0.0.1:5901），Remmina 连入即可体验 staging 版桌面，不扰宿主会话与 lightdm |
| `staging/` | 开发期安装暂存区（`build.sh` 以 DESTDIR 重定向 `make install` 所得，布局对应最终 `/usr/kde1`；由 `clean.sh` 清理） |
| `dist/src/` | 打包产物：Debian 源码包 sdeb（`.dsc` / `.orig.tar.*` / `.debian.tar.*`，由打包脚本生成，分目录存放见 §1 目标 5） |
| `dist/deb/` | 打包产物：二进制 `.deb` 包（由 `package.sh` 生成；含核心包、五个应用包、各语言包与元包） |
| `README.md` | 项目说明（来历、版权、构建、中文支持方案） |
| `CHANGELOG.md` | **全项目唯一的修改历史记录处** |

## 4. 构建与运行（Debian 12）

```bash
# 依赖——构建必需（libglu 为 tqt3 OpenGL 扩展；
# libssl 为 kdebase 所需；pkg-config 为各模块 CMake 探测所需；
# libxft/libfontconfig/libfreetype 为路线乙 fontconfig+Xft 字体栈；
# libxcomposite/libxdamage/libxfixes/libxrandr 为会话合成器 kcompmgr；
# libwebkit2gtk 为 kfm 新内核；
# libkpathsea/libgif/libncurses/libpulse/libpam0g/libsystemd/libxss 为各模块 CMake
# 实际探测的开发包——kdvi、kpaint、kvt、maudio、kcheckpass/屏保、kde1-screenlockinvoker，
# 缺则对应组件构建失败或被静默跳过（kvt、kde1-screenlockinvoker）；
# 清单与 debian/control 的 Build-Depends 一致，改一处必须同步另一处）
sudo apt install build-essential cmake git pkg-config \
     libx11-dev libxext-dev libxmu-dev libxpm-dev libjpeg-dev libpng-dev \
     zlib1g-dev libtiff-dev libssl-dev libglu1-mesa-dev \
     libxft-dev libfontconfig1-dev libfreetype-dev libxcomposite-dev libxdamage-dev \
     libxfixes-dev libxrandr-dev libwebkit2gtk-4.1-dev \
     libkpathsea-dev libgif-dev libncurses-dev libpulse-dev libpam0g-dev libsystemd-dev libxss-dev

# 依赖——运行与测试推荐（中文字体/输入法、padsp 音效转发、无头验证工具；strace 供回归电池跟踪 kcheckpass1 找的是哪个 PAM 服务文件）
sudo apt install fonts-noto-cjk fcitx5 fcitx5-chinese-addons \
     fcitx pulseaudio-utils \
     xvfb gettext x11-utils x11-xserver-utils imagemagick xdotool \
     xterm dbus-x11 strace

# 构建：只编译并把安装结果经 DESTDIR 重定向到 ./staging 暂存区
# （零提权、不写入任何系统目录；正式安装一律走 deb 包，见 §1 目标 5）
./build.sh --prefix=/usr/kde1

# 开发期运行（直接从暂存区起，无需安装）：
#   export PATH=<仓库>/staging/usr/kde1/bin:$PATH
#   export LD_LIBRARY_PATH=<仓库>/staging/usr/kde1/lib:<仓库>/staging/usr/kde1/tqt3/lib
#   export KDEDIR=<仓库>/staging/usr/kde1
#   （~/.xinitrc 末行 exec startkde，控制台 startx）

# 后台桌面沙箱（不注销宿主会话即可体验/验证；Remmina 等客户端 VNC 连 127.0.0.1:5901）：
./sandbox.sh start     # 起沙箱（Xvfb :99 + fcitx5 + x11vnc + 音效转发）
./sandbox.sh status    # 查看各组件状态
./sandbox.sh stop      # 停止并按 PID 定点清理
#
# 正式安装：只使用 dist/deb/ 下的 deb 包（dpkg -i / apt install），
# 安装后在 lightdm 会话菜单选择 KDE 1 登录。
```

## 5. 编码与文档规范

### 5.1 统一中文 UTF-8

- 所有**新增或完全改写**的源码文件、配置文件、脚本、文档一律以 **UTF-8（无 BOM）、LF 行尾**保存。
- C/C++ 源码不需要 Python 式 `coding` 声明行：GCC 默认按 UTF-8 处理输入源码，无需任何等价物；不要往源文件里加编码声明注释。
- **历史文件禁止转码**：`kde*/` 原始源码为 ASCII/Latin-1（个别为 Latin-1 带高位字节），po 翻译文件转 UTF-8 已完成——一律保持现状编码，禁止任何形式的批量转码重存（会产生无意义巨型 diff，且违反对历史代码的最小改动原则）。`tqt3/` 为上游 pristine 快照，除 `tqt3-patches/` 补丁外禁止任何修改。
- 所有**注释、提交说明（git commit message）、构建脚本输出信息、诊断日志文本**均**使用中文**。
- 界面文字一律经翻译目录交付：源码里写英文原文并包在 `i18n()` / `klocale->translate()` 里，译文在 po——新增一条就要补 zh_CN 译文，否则翻译覆盖率门禁不过。不要在代码里直接写中文字面量当界面文字：TQt3 底座下它虽然能正确上屏，却绕过了语言包、没法切回英文。代码里直接写中文的地方只应是**注释与 stderr 日志**（现代终端按 UTF-8 显示 stderr）。带译文的格式串用 `kde_sprintf`（`port/q1compat.h`），不要把译文交给 `sprintf` 或 `TQString::sprintf`（语义扫描的 R12 守护）。
- 控制台输出中文时确保终端为 UTF-8：本机已生成 `zh_CN.utf8` locale，必要时运行前执行 `export LANG=zh_CN.UTF-8`。构建 27 年前的工具链组件（lex/yacc/老 configure）如遇 locale 相关报错，构建命令前缀 `LC_ALL=C`（仅限构建期，不影响运行期 UTF-8）。
- 日志输出规范（本项目各层的"logging 模块"等价物，禁止用裸 printf 散落各处）：
  - **Qt 层**：TQt3 自带 `tqDebug()` / `tqWarning()` / `tqFatal()`（printf 风格，stderr）。KDE1 代码中的裸 `debug()/warning()/fatal()` 调用已在迁移中显式化为 tq 前缀。示例：
    ```cpp
    tqWarning("KWM 通信失败: %s", cmd);
    ```
  - **KDE 应用层**：`kdelibs/kdecore/kdebug.h` 提供 `kdebug( level, area, fmt, ... )` 与 `KDEBUG*/KASSERT*` 宏。注意：KDE 1.1.2 **没有** `kdDebug`（那是 KDE 2 之后的接口），不要写错年代。
  - **脚本层**：`echo "..." >&2`，排查时可临时 `set -x`。
  - 原则：错误信息必须包含**失败位置与原因**；临时调试输出交付前清理（见 §5.2.3）。

- **窗口部件成员函数里的同名系统调用**：在 QWidget 派生类的成员函数里调用与 TQt 成员同名的系统函数（如 `close()`）必须带作用域——写 `::close(fd)`。裸写会解析到 `TQWidget::close(bool alsoDelete)`，等于关窗并删除自己：编译照过，函数里紧接着再用 `this` 就崩（kedit 打开任何文件必崩即此因）。`tests/static/qt3_semantics_scan.py` 的 R11 守护。
- **Qt1 → TQt3 的三处语义差异**（编译照过、功能静默失效，都是上机巡检才暴露的）：① `isVisible()`——Qt1 是「没有被藏起来」，窗口还没显示时照样成立；TQt3 要等窗口真正映射之后才成立。构造期里判断「某个部件开没开」必须用 `!isHidden()`（扫雷因此没把菜单栏的高度算进窗口，菜单栏压住状态区；kasteroids 在 2026-08-31 用 showEvent 重算布局绕过的是同一个问题）。② `QDialog(父窗口)` 在 TQt3 一律是独立的顶层窗口，不随父窗口显示、也不进父窗口的布局——当容器或主窗口视图用的类必须从 QWidget 派生，不能图省事从 QDialog 派生（画图程序的画布因此从来不显示）。③ 可执行文件改名带了「1」后缀、又没给 KApplication 传应用名的程序，图标加载器按 `apps/<去掉 1 的名字>/` 再找一遍自己的位图（kdelibs/kdecore/kiconloader.cpp；黑盒子的棋盘位图因此一张也找不到）。回归电池的 `t_startup_view` 守护后两处里巡检到的那些。

### 5.2 注释规范：5W1H + 伪代码（强制）

所有由 Agent 编写的代码，注释必须同时满足**两条硬性要求**：① 关键逻辑用 **5W1H** 格式详写；② 非平凡函数/算法在实现前先写**伪代码**说明思路。这两条与 §5.1「统一中文 UTF-8」并列，缺一不可。

#### 5.2.1 注释用 5W1H 格式（强制）

- **What（做什么）**：本段代码的功能/目标。
- **Why（为什么）**：设计理由、背景、为什么选这个方案（不是另一个）。
- **Who（谁/对谁）**：调用方/被调用方/责任模块/适用对象。
- **When（何时）**：执行时机、触发条件、生命周期（初始化/每次调用/退出时）。
- **Where（在哪）**：所在文件、所属模块、作用范围、数据来源/去向。
- **How（怎么做）**：实现步骤、关键算法、边界处理、关键函数的数据运行轨迹及函数内部流程。

**适用范围**：新增文件的头注释、类/函数块注释、复杂逻辑段（多字节解析循环、XIM 事件路径、字体回退分支、构建脚本的平台探测等）的段头注释。**简单一行赋值/取值函数不强制 5W1H**，但也不能零注释。

**历史代码的原有英文注释保持原样**——不翻译、不改写、不删除；中文 5W1H 注释只加在**新增或实质改动的代码段**上。

**C++ 合规示例**（贴合底座迁移真实场景）：

```cpp
static QString xdg_home_dir( const char *key, const QString & fallback )
// ┌─ What : 解析 ~/.config/user-dirs.dirs，按 KEY 取现代桌面标准的用户目录路径
// │  Why  : KDE1 体系里 kfm 与 krootwm 各有 1999 年的路径默认值（~/Desktop 等），
// │         须收敛为唯一实现并优先读 XDG 约定（中文系统即 ~/桌面、~/模板）
// │  Who  : kfmpaths.cpp（桌面/模板/回收站）、krootwm（右键菜单）共用
// │  When : 每个 QFontInternal 生命周期内至多一次（结果缓存），程序退出时随 XftFont 关闭
// │  Where: 任意 KDE1 迁移代码；示例为 tqt3-patches 补丁中的实际用法
// │  How  : ① 以当前字族/字号组装 fontconfig 模式名 → ② XftFontOpenName 打开
// │         → ③ 失败则改用 fallback_pattern 重试 → ④ 仍失败返回 0，调用方回退单字节路径
{
    ...
}
```

**反例（不合规）**：只写 `// 打开中文字体` 或零注释——缺 Why/When/How，看不出为什么用 Xft、什么时候触发、失败怎么回退。

#### 5.2.2 实现前先写伪代码（强制）

- **非平凡**函数/算法/流程（含多步逻辑、条件分支、跨平台探测、IO/X11 调用、对历史代码行为的任何改变），**必须先用中文伪代码注释把思路写清楚，再写真实代码**。
- 伪代码用**贴近自然语言 + 缩进**的结构化中文表达，**不纠结具体语法**，但要把步骤、分支、循环、异常路径覆盖全。
- 伪代码注释**保留在最终代码里**（作为块头说明），**不删**——它是给后来者（含 Agent 自己）快速理解逻辑的路标。
- **平凡逻辑**（单行赋值、直接 return、简单取值函数）**不强制**写伪代码，避免过度注释。

**C++ 合规示例**（UTF-8 宽度计算，路线乙核心难点之一）：

```cpp
int qt_mb_text_width( const char *s, int len )
{
    // 伪代码：
    //   1. 逐字节扫描 [s, s+len)：
    //        a. 字节 < 0x80        → ASCII，宽度累加该字符实测宽度，前进 1 字节
    //        b. 字节是 UTF-8 前导字节 → 按前导字节确定本字符长度 k，
    //                                 宽度累加 XftTextExtentsUtf8 实测值，前进 k 字节
    //        c. 字节是孤立的续字节（0x80-0xBF）→ 按替换符 U+FFFD 计宽，
    //                                 同一字符串只告警一次，前进 1 字节
    //   2. 返回累计宽度（单位：像素）
    ...
}
```

#### 5.2.3 注释密度与同步原则

- **宁可多注释，不可零注释**。复杂/安全相关/跨平台/核心渲染逻辑（本项目的多字节渲染、字体回退、XIM 事件处理均属此类），注释行数可与代码行数持平甚至更多。
- 注释要随代码一起改——**改动代码而不更新注释，等同于误导**，比没注释更糟。
- 改动历史代码时：该区域**原有英文注释保留**；若原注释因改动而失真，在其下一行补中文更正说明，不得直接删改原句（保留历史可追溯性）。
- 临时调试用的注释（`// TODO 调试用，待删`、注释掉的旧代码、临时 debug() 输出）**交付前必须清理**。
- git 提交说明用中文：一行主题概括 What，正文（可选）说明 Why 与影响面。

## 6. 工作约定（必须遵守）

1. **禁止日志式记录**：任何 `.md` 文档（AGENTS.md、README.md 及未来新增文档）一律不得出现过程性/流水账内容（"今日完成了…"、"第 X 步…"、"已修复…"等）。所有修改历史只写入 `CHANGELOG.md`，其余文档永远只呈现当前最终状态。
2. **CHANGELOG.md 条目格式**：`日期 + 一行摘要`，新的在最上；一次工作对应一条，不要逐文件罗列。
3. **版权合规**：各源文件头部原有的 Troll Tech / KDE Team 版权声明与许可条款**不得删除、不得改写**（许可文件：`tqt3/LICENSE.GPL2`（TQt3 三选一许可证中我们选择 GPLv2 侧）、各模块 `COPYING` / `COPYING.LIB`、`tqt3-patches/` 补丁头）。对源码的实质性修改，在文件头部原有声明**之后**追加标注，模板：

   ```
   //   Modified for the KDE1 Revival Project, 2026
   //   Maintainer: <维护者姓名> <邮箱>
   //   Modifications written with GLM-5.4 (Z.ai)
   ```

   型号填**实际编写该处修改的模型版本**（当前为 GLM-5.4）；早期修改已标注的 GLM-5.3 保持原样，不追溯改写。同一文件先后由多个型号修改时，各型号的标注块按时间先后并列、互不改写。CMake 文件用 `#` 注释的同款三行、置于文件首；自动生成的文件把署名写在生成器模板里（如 `port/gen_fwheaders.sh`），不手改生成物。落位与补标用 `tools/add_attribution.py`。

4. **新增文件的作者归属**：由 GLM 编写的新增文件，在文件头注明 `Written with <型号> (Z.ai) for the KDE1 Revival Project`（型号同上，按实际编写版本填写）。
5. **语言与编码**：文档用简体中文；代码的编码与注释规范详见 §5（新增代码用中文注释，历史代码注释保持原样）。
6. **路线图推进**：完成一项即在 §7"路线图"把 `[ ]` 改为 `[x]`，并在 CHANGELOG.md 记一条，不在其他任何地方留痕。
7. **KDE1 主动适配现代软件生态（强制）**：现代软件（fcitx5、Electron 应用、GTK/Qt 现代程序等）**不做任何修改或降级配置**来迁就 KDE1——KDE1 一侧实现现代软件依赖的通行协议与标准。已实现：XEmbed 系统托盘（`_NET_SYSTEM_TRAY`/XEMBED，kpanel 指示栏）；StatusNotifierItem（SNI，DBus 协议，fcitx5 5.x 与 Electron 应用的默认托盘路径）——kpanel 同时持有 `org.kde.StatusNotifierWatcher` 与 `org.freedesktop.StatusNotifierWatcher` 两个总线名，既是 watcher 也是 host（像素图/主题图标、三态、工具提示、左中右键与滚轮、dbusmenu 异步菜单），托盘随图标数伸缩、放不下的先进缩小格子再进溢出按钮。凡是"改现代软件配置以适配 KDE1"的做法一律视为错误方向并回退。
8. **外部库一律用现代现行版本与现行 API（强制）**：凡项目代码依赖系统第三方库之处（图像编解码 libpng/libjpeg/libtiff/giflib、音频、X11 扩展等），一律使用 Debian 12 所载现代版本的**现行 API** 直接实现，**禁止**为 1999 年老接口写兼容 shim/宏桥/内嵌库副本。历史代码因旧库产生的缺陷（如 1999 年 PNG 读取不含 gamma/ICC 处理导致色彩错误）一律以现代库能力重写修正——应用二十余年积累的编解码成果，而非迁就 1999 年的调用方式。随源码携带的旧版库副本（如 kfax/libtiffax）同规则逐步淘汰为系统库。
9. **内容同步更新**：同一事实在多处出现时（模块清单、构建顺序、安装前缀、版本号、约定口径、代码与其注释/文档的对应关系等），修改任何一处必须**同步更新其余各处**——代码与文档不一致、章程与实际做法脱节，均视为本次修改未完成。发现存量不一致时，随当前工作一并修正并记入 CHANGELOG.md。

## 7. 路线图（当前状态）

- [x] 源码就位与版本考证（确认 KDE 1.1.2 为系列终版）
- [x] 中文支持源码分析（结论固化于 README.md「中文支持」一节）
- [x] 项目文档体系建立（AGENTS.md / README.md / CHANGELOG.md）
- [x] 依赖安装与全量编译跑通（英文桌面）
- [x] **底座更换 Qt1→TQt3**（2026-08 完成）：TQt3 r14.1.6 GPLv2，port/ 脚手架迁移六模块，setCodecForCStrings 全局 UTF-8；渲染/剪贴板/XIM/字符边界由 TQt3 原生 Unicode 体系提供，原 Qt1 逐点补丁路线随之作废
- [x] 剪贴板：TQt3 原生 UTF8_STRING 支持，与浏览器/现代 Qt/GTK 双向粘贴中文
- [x] 全面 UTF-8 融合：TQString 内部 UTF-16 + 全局 codec 开关，字符边界天然正确（见 §1 目标 8）
- [x] po 翻译文件转 UTF-8 并验证显示
- [x] XIM 输入通道验证
- [x] fcitx5 / fcitx 输入法稳定运行验证（经 XIM 通道接入，两代框架均须通过，见 §1 目标 2）
- [x] kvt 终端中文化：kvt 不经 Qt 渲染路径（基于 xvt 自绘），须单独实现 UTF-8 终端渲染；kfm/kdehelp 中的自绘文本路径一并确认被渲染补丁覆盖
- [x] **终端 kvt 对齐现代 xterm**：解析器按 ECMA-48/DEC 语义处理 OSC（ST/BEL 终止、ESC 取消——此前 ST 结尾的 OSC 会把其后所有输出吞进标题串，连 reset 都救不回）；reset 完整复位；256 色调色板与 ANSI 亮色（真彩色就近归并）；SGR 鼠标、备用屏 1047/1048/1049、括号粘贴；键序列对齐 terminfo 的 `xterm-256color`（TERM 由 kvt 自己声明）；UTF-8 locale 下 pty 置 IUTF8；复制/粘贴有菜单项与快捷键（见 §1 目标 4、8）
- [x] **终端 kvt 屏幕缓冲改为「一字符一格」**：汉字、全角标点、表情占 2 列（原实现一字节一格，汉字被记成 3 列，80 列的终端一行只放得下 26 个汉字），与 wcwidth 和全屏程序的列算法一致；零宽字符附着在前一个字符上，选区复制出原样 UTF-8；输入经流式 UTF-8 解码，畸形字节按替换符计（见 §1 目标 8）
- [x] 图形登录接入：注册 `/usr/share/xsessions/kde1.desktop` 会话入口并适配 startkde 在显示管理器环境下运行，lightdm 会话菜单可直接进入 KDE 1，不依赖手工 startx（见 §1 目标 6）
- [x] 事件音效接入现代音频栈：解决 `/dev/dsp`（OSS）在 Debian 12 上失效的问题（padsp/osspd 兼容层或原生补丁），提示音经 PipeWire/PulseAudio 正常发声（见 §1 目标 6）
- [x] kfm 浏览器内核升级：以 WebKit2GTK 为新内核——kfm 窗口内实现 XEmbed 容器（kfm 侧手写，约一两百行 C）挂载 WebKit 视图（GtkPlug 一侧现成），与 1999 原始渲染器构成新旧双内核可切换；CEF（Chromium）备选，Firefox/Gecko 已排除；实施时先做最小嵌入原型验证，再动 kfm 本体（见 §1 目标 3）
- [x] **界面语言独立化**：中文不写死在程序里，译文从核心包拆出为各语言包（35 个 `kde1-l10n-*`）；控制中心「区域设置」只列出已安装的语言、缺省跟随登录语言、英文显式可选；登录语言为英文时整桌面英文（见 §1 目标 4）
- [x] 截图工具：以 KDE Spectacle 6.8.3 的 KDE 1 移植 kspectacle 取代 ksnapshot（模式/命令行/DBus 接口/命名规则/术语全部对齐；Print 键全局快捷键）
- [x] 测试体系 tests/：虚拟屏沙箱上的回归电池、冒烟巡检（含随机交互）、合成器开/关差分、延迟门禁、终端模糊，以及五道门禁（语义扫描、信号/槽名核对、翻译覆盖率、帮助覆盖率、数据文件齐全性）
- [x] 界面字符串全面中文化：菜单、对话框、提示、消息与菜单项名称的 zh_CN 译文全部到位（597 个源文件、7702 条送交翻译的字符串，门禁 `tests/static/i18n_coverage.py` 退出码 0）；译文独立成各语言包，译法对齐当今 KDE 6 的 zh_CN 官方术语。门禁按程序运行时真实加载的翻译目录核对覆盖；译文照抄英文的条目（中英同形的须登记并写明理由）与含替换符的条目一律不算已翻译（2026-12）
- [x] **帮助正文中文化**（2026-12）：373 页中文手册全部到位（终端模拟器的技术参考页整页豁免、保持英文）；按 F1 打开的是当前语言的手册，帮助浏览器自己的起始页也按语言选目录，缺页逐页退回英文；门禁 `tests/static/help_coverage.py`（结构与英文页逐项一致、无成句未译、术语写法合规），回归用例 `t_help_zh` 守护（见 §1 目标 4）
- [x] **第三十二批：安全保存、TQt 底座与遗留项**（2026-12）：kwrite、kedit、kjots、khexdit、knotes 的保存与 kab 通讯录改走「先写同目录临时文件、写全再改名」（kdelibs 的 KSaveFile——写到一半失败时原文件原封不动，该直接写的场合自动退回）；KNotes 的发送与打印把命令模板和填入的值分开交给 shell、正文区右键弹回便签自己的菜单、闹钟响铃不再阻塞；ksirtet 联机协议逐条读全再处理（TCP 字节流不保留消息边界），开局首帧不再带未初始化的赠行数；kcheckpass 的 PAM 服务改为自带的 `kde1`（`/etc/pam.d/kde1` 随 kde1-core 交付，是包的管理配置文件）；TQt3 底座带上 Debian 的加固选项并启用 XRandr（分辨率中途变化时桌面当场跟随），补丁 012 让分组框的中文标题不再缺头；TQt 库自带的界面文字接上译文通道；源码里写死的界面文字改为经翻译目录交付；界面译文清扫旧术语与他语种残留。对局场景上机实测（`t_games_scenario_*` 六个用例，XTEST 注入对局中途的操作）修掉 kabalone 在电脑取着期间悔棋导致的人机角色错位、拖动中悔棋多出一子、拖动中按提示棋盘错乱，以及 konquest 行星信息面板在现代字体下被裁掉两行、飞船数显示回合开始时的旧值。**界面巡检**（`tests/gui/tour.py` 逐个程序截图看启动画面）又修掉一批只有上机才看得出的毛病：画图程序的画布从来不显示（视图从 QDialog 派生）、karchie 的视图另开一窗、黑盒子的棋盘位图加载不到、KNotes 设置闹钟对话框各字段互相压住且预填的「现在」永远设不上、扫雷的菜单栏压住状态区、四川省斗状态栏整行方框（译文当格式串交给了 sprintf，调用跨了行、语义扫描没查到——R12 已补）、ksirc 的列表框鼠标一划过就整页反白、kbiff / kpm / ktop / knu / kfm 属性对话框的布局与读数；CMake 漏装的三百多个图标与数据文件补齐（kiconedit、kdvi、krn、ksirc、kmail 的工具栏，各程序的小、大图标，kppp 的费率规则……）；TQt 补丁 013 把最大字符宽度改对（原来 16 像素的字体量出 48 像素）；kspectacle 启动即截图去掉先 `show()` 再立即 `hide()` 的闪窗竞态、取消选区不再误弹错误框，kwm 的 `unmapNotify()` 接纳 ICCCM 发往根窗的合成撤回通知。回归用例 `t_ksavefile` / `t_knotes_mail` / `t_knotes_alarm` / `t_ksirtet_net_client` / `t_ksirtet_net_server` / `t_tqt_catalog` / `t_font_max_width` / `t_kcheckpass_pam` / `t_screen_resize` / `t_data_files` / `t_startup_view` / `t_kspectacle_gui` / `t_kwm_withdraw_synthetic` / `t_games_scenario_*` 守护（见 §1 目标 1、4、6）
- [x] **会话合成器 kcompmgr**（2026-11）：KDE1 会话自带 X11 合成管理器——窗口画面由服务器存于离屏像素图、屏幕统一由合成器绘制，不再依赖 X 服务器经典的暴露重填路径（用户真机 VirtualBox VMSVGA 上该路径不可靠：菜单关后背景不刷新、拖窗留影；XFCE 靠 xfwm4 合成器绕开）。startkde 拉起并守护，服务器无 COMPOSITE 扩展时自动回退经典重绘（tqt3-patches 004/006/007 为该回退模式的确定性保障）（见 §1 目标 1）
- [x] 打印接入 CUPS：经 cups-bsd 兼容层打通 Qt1 的 lpr 打印路径，deb 依赖声明，实测打印任务进入 CUPS 队列（见 §1 目标 7）
- [x] XDG 用户目录兼容：KFMPaths 默认值改为经 ~/.config/user-dirs.dirs 解析（桌面=~/桌面、模板=~/模板），Autostart 挪至 ~/.kde/share/autostart，回收站对齐 ~/.local/share/Trash/files；实测 KDE1 桌面与 XFCE 共用 ~/桌面 且不再创建 ~/Desktop（见 §1 目标 6）
- [x] Debian 打包：按模块拆分核心包与可选包，产出源码包与二进制 .deb 包并分目录存放（dist/src/ 与 dist/deb/）；.deb 开箱即用——含 xsessions 会话入口、startkde 环境包装脚本（PATH/LD_LIBRARY_PATH/KDEDIR 自动设置）、TQt3 运行库、运行时依赖声明；apt install 即装、lightdm 即现、apt remove 干净移除（见 §1 目标 5）
- [x] **托盘现代化 + 面板任务选项**（2026-11）：kpanel 托盘按 StatusNotifierItem / StatusNotifierWatcher / dbusmenu 规范重做——同时是 `org.kde` 与 `org.freedesktop` 两个 watcher 总线名的 host，fcitx5 5.x、zcode / workbuddy 等 Electron 应用的指示器直接显示、右键出应用菜单、悬停出工具提示，图标多时先缩小格子再进溢出按钮，XEmbed 客户端退出即回收槽位；面板设置新增「在面板中显示任务」（`[kpanel] ShowTasksInPanel`，缺省关）——主面板里一个窗口一个按钮、放不下的进「更多任务」按钮，独立任务栏仍由任务栏位置独立控制；回归电池 `t_sni_tray` / `t_panel_tasks` 守护（见 §1 目标 1、6；§6 第 7 条）
- [x] **终端 kvt 逐格对齐渲染**（2026-12）：DEC 特殊图形字符集（ncurses 类全屏程序画框用的）换成 Unicode 等价字符，框线不再显示成缺字符方框；制表符、方块元素不用字体、由终端直接画满整格；每个窄字符落在自己的格子起点上，主字体画不成单格宽的（「…」「“」、希腊字母、替换符）改用拉丁等宽字体——中文系统上 fontconfig 的泛型名「monospace」解析到的就是中文字体，须从它的候选列表里逐个挑；字形一律裁进网格，整屏擦除后全量重画；「ESC ESC」按「前一个序列作废、重新起序列」解析（半个 ESC 之后紧跟的 reset 不再丢失）。回归用例 `t_kvt_grid_render` 守护（见 §1 目标 1、4、8）
- [x] **翻译门禁按真实目录核对**（2026-12）：属于可执行目标的源文件，按该程序运行时实际加载的翻译目录判定覆盖（原先按与 .pot 的 msgid 交集归类，会被通用词带偏：kpmdocked、kcmkonsole、kfmexec、kfmwarn 四个自 1999 年起没有任何翻译的程序被算成已翻译）；kpm 的 `TRANS` 宏纳入提取关键字（见 §1 目标 4）
- [x] **图形与工具模块的崩溃防护**（2026-12）：kdvi 打开任何 DVI 都不建窗口即退出（程序名写死成 xdvi 交给现代 kpathsea，找不到文件即 exit）根治，缺字体 / 损坏的 DVI 只报错不崩溃；khexdit 在空文档里敲键、kcalc 带参数启动、kghostview 没打开文档按 Ctrl+P、kiconedit 粘贴纯文本不再崩溃；ark 的成员名作为独立参数交给外部程序，中文文件名与含中文的目标目录正常解压，进度可取消；kfax、kpaint 的越界与悬空指针一并修复。回归用例 `t_app_crash_guards` / `t_kdvi_missing_font` / `t_ark_extract` 守护（见 §1 目标 1）
- [x] **kdeutils 全模块与 kdegames / kdetoys 的稳定性排查**（2026-12）：kwrite 含中文的查找替换把正文改坏、从 kwrite 复制出去的中文是乱码，kedit「跳至行数」从不生效、折行按字节断点、发邮件与打印经 shell 拼命令，klipper 的历史菜单点了不生效，kpm / ktop 在现代内核上解析 /proc 失败，kghostview 的 PDF 分页显示（ghostscript 10 的 `-dSAFER` 拒绝 pdf2dsc）与选页打印，kdvi / kfax 的报错框中文化，kodo 的 10 毫秒指针轮询，ksnake 的高分文件写不进系统目录，以及 kdegames 15 个游戏 102 处——一并修复。语义扫描新增 R11（窗口部件的成员函数里裸写 `close(fd)` 会解析成关窗并删除自己）。回归用例 `t_kwrite_replace_utf8` / `t_klipper_history` / `t_apps_open_file` / `t_kedit_goto_print` / `t_games_quit` 守护（见 §1 目标 1、4、8）

**暂缓项（明确延后，不纳入当前验收）：**

- Xwayland 兼容验证：当前验收环境为 Xorg 会话；Wayland 会话（经 Xwayland 运行 KDE 1）的验证延后处理。

## 8. 维护者

- <维护者姓名> <邮箱>（待填）
- 新增修改由 GLM（Z.ai）编写，维护者审核入库；具体型号（GLM-5.3 / GLM-5.4）见各文件头标注。
