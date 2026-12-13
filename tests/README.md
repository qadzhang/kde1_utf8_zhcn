# tests/ — 测试体系

本目录是 KDE1 Revival 的测试体系。两类测试、一个原则：

- **GUI 测试**（`gui/`）全部跑在**虚拟显示器 :95 的沙箱会话**里，绝不碰真实桌面。
- **静态门禁**（`static/`）只读源码，不运行程序，不需要显示。
- **原则：断言的是不变量，不是期望输出。** 1999 年的软件没有「正确截图」可比对，所以每个测试断言的都是「操作结束后状态恢复」「进程不该死」「选哪种语言就出哪种译文」「同一交互在两条渲染路径下结果一致」这类性质——不依赖任何人工编写的黄金样本，也就没有 oracle 问题。

## 目录

| 文件 | 作用 | 何时跑 |
|---|---|---|
| `gui/sim.sh` | 虚拟屏沙箱：Xvfb `:95` + 私有 dbus + HOME 副本 + 一套完整的 KDE1 会话（副本的会话任务清单固定为一条 kvt 恢复任务，会话恢复测试的前提不随真机状态变） | 所有 GUI 测试的前置 |
| `gui/run.sh` | 在沙箱会话环境（同一 HOME、同一语言、同一私有总线、强制 `:95`）里执行一条命令 | 单独启动某个程序复现问题时 |
| `gui/run_all.sh` | 一条命令跑完全部 GUI 测试（回归电池、冒烟巡检、延迟门禁、终端模糊、合成器差分、带 AddressSanitizer 的终端模糊——与普通轮同一种子，ASan 轮的 200 份语料包含普通轮的 24 份），逐项打印退出码，任一项失败则退出码为 1 | 发版前；改动 kdelibs/kdeui、kwm、合成器、kvt 或 TQt 补丁之后 |
| `gui/verify_installed.sh` | 安装树终验：被测对象换成系统里已安装的 `/usr/kde1` 与官方包装脚本 `/usr/bin/startkde-kde1`，跑回归电池、冒烟巡检、延迟门禁后关沙箱 | 每次 dpkg/apt 安装新打的包之后 |
| `gui/battery.py` | GUI 测试库：移动/点击/按键/拖动/截图/残影比对/断言收集，以及「等到某条件成立」的原语 `wait_until`（判定画面内容的断言必须用它等画面真正出现，不赌固定的 sleep） | 被各测试脚本 import |
| `gui/regression.py` | 回归电池：每个修过的缺陷一条永久测试（登录、残影、kfm 自愈、控制中心模块存活、kvt 设置、迷你命令行、合成器统计、译文查找、语言选择、截图工具；kvt 的转义序列解析 / 键盘序列 / 颜色 / 粘贴 / 鼠标 / 字符单元格列宽；沙箱与真机的隔离；会话恢复的终端窗口尺寸；StatusNotifierItem 托盘——注册出格子且中心像素是指示器颜色、NewIcon 换色、Passive 隐藏、dbusmenu 菜单的键盘选中回发 Event、退出回收、两个 watcher 总线名、12 条目、XEmbed 客户端嵌入与回收、慢应答下连点两次右键菜单条目不翻倍——判定不靠图像，用「向终端询问光标位置（DSR）」和「子进程在 raw 模式下收下的原始输入」做判据；面板的桌面切换按钮——切到哪个桌面面板与任务栏都还在、内联重命名框收得到按键、按钮上的名字上下不贴边；主面板任务条——开关关闭时主面板里没有任务按钮、打开后一个窗口一个按钮且等宽、排在启动器之后托盘之前、点按钮激活/最小化/恢复、关窗按钮消失、放不下的进「更多任务」按钮并能从列表选回、任务挤满时任务条右缘不压托盘） | 发版前；每修一个缺陷往里加一条 |
| `gui/smoke.py` | 冒烟巡检 + 随机交互：遍历安装树里全部程序，启动、随机点击/拉菜单，盯崩溃与 Qt 连接失败告警；沙箱会话本体（kwm/kpanel）在开始前与每个程序之后都必须健在（死亡立即以失败中止），`NOWIN_OK` 名单外「活着却不建窗」计失败 | 发版前；改动 kdelibs/kdeui 之后 |
| `gui/differential.py` | 差分：合成器开/关两种渲染路径下跑同一批断言，并逐像素比较两种模式的全屏画面 | 改动合成器、kwm、TQt 补丁 004/006/007 之后 |
| `gui/latency.py` | 延迟门禁：K 菜单、桌面右键菜单、程序窗口「从点击到画面出现」的端到端计时 | 改动合成器、kpanel、kwm、TQt 事件/绘制路径之后 |
| `gui/xprobe.c` | 延迟门禁的像素探针（Xlib 取根窗 1×1，不抓服务器）；`latency.py` 现场编译 | 随 `latency.py` |
| `gui/xgrab.c` | 键盘抓取辅助程序的源码：`xgrab <秒数>` 对根窗 XGrabKeyboard 并持有指定秒数，用来模拟「别的客户抢到键盘期间」（回归电池 `t_kwm_grab_retry` 用；`regression.py` 的 `ensure_xgrab` 现场编译到 `$ROOT/tools/`） | 随 `regression.py` |
| `gui/xwithdraw.c` | ICCCM 合成撤回探针：`xwithdraw early\|iconic\|late` 分别在刚映射未完成、最小化态、正常映射后调用 `XWithdrawWindow`，核对 500ms 后窗口未映射、父窗退回根窗且屏幕无残留（回归电池 `t_kwm_withdraw_synthetic` 用；`ensure_xwithdraw` 现场编译到 `$ROOT/tools/`） | 随 `regression.py` |
| `gui/kvt_fuzz.py` | 终端模糊：向 kvt 灌随机转义序列与畸形 UTF-8，之后 reset、清屏打印的同一行文字画面，以及键入一行后的标记行画面，都必须与干净启动时一致（`K1T_FUZZ_N` 语料份数，缺省 24；`K1T_FUZZ_SEED` 随机种子） | 改动 kvt 的 screen.c / xsetup.c / command.c 之后 |
| `gui/i18nprobe.cpp` | 译文查找探针：用固定 msgid 直接探「选某种语言时出什么译文」 | 随 `regression.py` |
| `gui/ksavefileprobe.cpp` | 安全保存（KSaveFile）的无头探针：新文件 / 覆盖更短的内容 / 写到一半放弃 / 写入失败（RLIMIT_FSIZE 模拟磁盘满）/ 符号链接 / 硬链接 / 目录不可写，各做一遍并核对内容、权限与残留的临时文件 | 随 `regression.py` 的 `t_ksavefile` |
| `gui/tqtcatprobe.cpp` | TQt 库自带界面文字的译文探针：构造 KApplication 后逐条调用 `TQApplication::translate`（中文与英文两种会话各跑一遍） | 随 `regression.py` 的 `t_tqt_catalog` |
| `gui/fontmetprobe.cpp` | 字体度量探针：构造 KApplication 后对应用字体、粗体、等宽、点名的拉丁字体、6 像素小字各量一遍 `maxWidth()`（中文与英文两种会话各跑一遍；英文会话里主字体是拉丁字体、汉字靠回退字体） | 随 `regression.py` 的 `t_font_max_width` |
| `gui/tour.py` | 界面巡检：逐个启动程序（各用一份沙箱 HOME 副本）、截下它的窗口、拼成缩略图总览，stderr 另存日志；给人翻看启动画面上的毛病（视图没显示、工具栏一片黑块、标题被压住、状态栏乱码） | 新纳入一批程序、动了字体与布局底座之后（手工跑） |
| `gui/sni_fake_item.py` | 仿 ZCode 形态的假 StatusNotifierItem（PyGObject/Gio.DBus）：well-known 名注册、IconName 等读取报错、仅一张 1024x1024 像素图、Title 为空、带 ToolTip、菜单走 com.canonical.dbusmenu（含惰性子菜单）；另给控制接口换色/切状态/读交互日志（含 `AboutToShow:id` / `GetLayout:parent:depth`）/`SetMenuDelay(ms)` 把 AboutToShow/GetLayout 的应答各推迟这么多毫秒（仿慢指示器；日志仍在收到请求时记） | 随 `regression.py` 的 `t_sni_tray` |
| `gui/clients.sh` | 列出 :95 上可见的受管窗口及几何/类名/标题 | 被测试库调用 |
| `gui/kvt_asan.sh` | 按构建树里 kvt 目标的参数另编一份带 AddressSanitizer 的 kvt（不碰构建树），供终端模糊测试查内存错误 | 改过 kvt 的 screen.c 之后 |
| `static/qt3_semantics_scan.py` | 静态门禁一：Qt1 写法在 TQt3 下变语义的十二类文本模式（悬垂引用、失效信号签名、字节/码元混用、字体句柄、类名字符串……） | 任何源码改动之后 |
| `static/qt3_signal_slot_scan.py` | 静态门禁二：全部 `SIGNAL()/SLOT()` 字符串引用的名字，在 KDE1 或 TQt3 的声明里必须存在 | 改动任何连接之后 |
| `static/i18n_coverage.py` | 静态门禁三：源码里每条送交翻译的字符串都必须有 zh_CN 译文（译文非空且不带 fuzzy 标记——msgfmt 不编入 fuzzy 条目；或登记豁免） | 新增/改动界面字符串之后 |
| `static/help_coverage.py` | 静态门禁四：英文帮助页逐页都有结构完好的中文页（骨架一致、行内标签不增不减、没有成句未译的英文、术语写法合规）；实现全在 `tools/help-xlate.py check --strict`，豁免表 `tools/help-keep.txt` | 改动帮助页或译文之后 |
| `static/data_files.py` | 门禁五：对照上游 Makefile.am 的安装声明（`xxx_DATA`、`install-data-local` 里一条一条的命令与两种 for 循环），逐个核对安装树里的数据文件（图标、位图、音效、kdelnk……）都在；缺省核对 `$K1T_PREFIX`，再不然核对暂存区 | 改过任何 CMakeLists 的安装规则、纳入新的上游目录之后；回归电池的 `t_data_files` 每次都跑（对正式安装树的那一遍在 `verify_installed.sh` 里） |

## 跑法

```bash
# ── 静态门禁（不需要显示；任一失败即退出码 1）──
python3 tests/static/qt3_semantics_scan.py -q
python3 tests/static/qt3_signal_slot_scan.py
python3 tests/static/i18n_coverage.py
python3 tests/static/help_coverage.py
python3 tests/static/data_files.py $PWD/staging/usr/kde1                          # 数据文件齐全性（对安装树核对；不给参数时用 K1T_PREFIX / 暂存区）

# ── GUI 测试（先起沙箱；被测安装树由 K1T_PREFIX 指定，缺省 /usr/kde1）──
K1T_PREFIX=$PWD/staging/usr/kde1 tests/gui/sim.sh start 1920x992 xfce   # 沙箱会话（xfce 模式=沿用宿主的 XDG 目录布局）
K1T_PREFIX=$PWD/staging/usr/kde1 python3 tests/gui/regression.py         # 回归电池（可 --only 子串,子串）
K1T_PREFIX=$PWD/staging/usr/kde1 python3 tests/gui/smoke.py              # 冒烟巡检（--seed 改随机种子）
K1T_PREFIX=$PWD/staging/usr/kde1 python3 tests/gui/latency.py            # 延迟门禁
K1T_PREFIX=$PWD/staging/usr/kde1 python3 tests/gui/tour.py kcalc1 kedit "kwrite1|/tmp/示例.txt"   # 界面巡检（手工）：总览图在 $K1T_ROOT/tour/
K1T_PREFIX=$PWD/staging/usr/kde1 python3 tests/gui/kvt_fuzz.py           # 终端模糊
K1T_PREFIX=$PWD/staging/usr/kde1 python3 tests/gui/differential.py       # 差分（会自行重启沙箱两次）
K1T_PREFIX=$PWD/staging/usr/kde1 tests/gui/kvt_asan.sh                       # 另编带 AddressSanitizer 的 kvt（随后用 K1T_PREFIX=/tmp/k1sim/asanprefix 跑模糊测试）
tests/gui/sim.sh stop

# ── 或者一条命令跑完上面全部（各项输出在 $K1T_ROOT/final_*.log，末尾汇总退出码；脚本本身不关沙箱）──
K1T_PREFIX=$PWD/staging/usr/kde1 tests/gui/run_all.sh; tests/gui/sim.sh stop

# ── 打包安装之后：对着系统里的安装树与官方包装脚本再验一遍（回归 / 冒烟 / 延迟，跑完自动关沙箱）──
tests/gui/verify_installed.sh
```

沙箱环境变量：`K1T_ROOT`（沙箱根目录，缺省 `/tmp/k1sim`）、`K1T_PREFIX`（被测安装树）、`K1T_GEOM`（分辨率）、`K1T_MODE`（`xfce` 缺省：灌入真机 :0 实测留下的 X 资源；`fresh`：不灌——两种模式的 HOME 都是真机配置的快照副本，`fresh` 不是全新 HOME）、`K1T_COMPOSITOR=0`（关闭合成器）、`K1T_STATS=<秒>`（合成器统计间隔）、`K1T_TRACE=1`（合成器逐事件追踪）、`K1T_SNI_TRACE=1`（kpanel 托盘 host 的 DBus 注册/属性请求/应答路由写进会话日志）、`K1T_LANG`（会话语言，缺省 `zh_CN.UTF-8`；设为 `en_US.UTF-8` 可验证英文桌面）、`K1T_FUZZ_N` / `K1T_FUZZ_SEED` / `K1T_FUZZ_SETTLE`（终端模糊的语料份数、随机种子、等一个画面稳定的上限秒数；`run_all.sh` 的 ASan 轮份数另由 `K1T_FUZZ_N_ASAN` 给，缺省 200）、`K1T_LAT_REPEAT`（延迟门禁每项重复次数）、`K1T_DIFF_SUBSET`（差分测试跑回归电池的哪些子集）。

**沙箱与真机的隔离**（`sim.sh` 启动时自动做，`run.sh` 沿用）：
- **总线**：私有会话总线地址记在 `$K1T_ROOT/bus_addr`，`run.sh` 只从这里（或 :95 的 kpanel environ）取，取不到就拒绝运行——地址留空时 libdbus 会回落到 `~/.dbus/session-bus-address` 指向的真机总线。系统总线地址（`DBUS_SYSTEM_BUS_ADDRESS`）指向 `$K1T_ROOT` 下一个不存在的套接字，会话里任何程序对系统总线的访问立即失败，不会落到真机的系统总线。
- **打印**：会话 PATH 最前面放 `lpr` / `lp` / `lpq` / `lpstat` / `lprm` 的桩——打印作业落进 `$K1T_ROOT/print/`（`jobs.log` 记每次调用），队列查询恒为空，随机点击不可能把作业送进系统 CUPS。验收「打印接入 CUPS」时设 `K1T_REAL_PRINT=1` 取消。
- **声音**：在用户的音频服务器上挂一个空输出设备 `k1sim_null`，会话的音频流（padsp → PulseAudio 协议）都进它——音频代码路径照常走通，提示音却不从音箱放出来；`sim.sh stop` 时卸载。本机有音频服务器却挂不上空设备时 `sim.sh start` 以失败中止（否则提示音会从真机音箱放出）；没有音频服务器的机器只警告并继续（padsp 连不上，不会出声）。要人工听提示音时设 `K1T_AUDIO=1`。
- **文件**：HOME 副本里抹掉 kfm 书签、帮助历史和「最近文档」——这些条目记着真机上的绝对路径，随机点击点开改动的就是真机文件；副本的 `~/.kde/share/autostart` 只留隐藏文件（kfm 启动时会执行里面的每个条目），邮件/新闻组/拨号的账户配置（`kmailrc` `kornrc` `kbiffrc` `kppprc` `krnrc`）不进副本（冒烟巡检启动这些程序时不带真机账户），桌面/模板里 `Exec` 为绝对路径的启动器被剔除（启动时会逐个打印提示）。副本之外的真机目录一律不碰。

## 各测试断言的不变量

- **残影 = 0**（`regression.py` 的 `t_residue`、`differential.py`）：菜单开/关、拖动窗口前后，画面与操作前的参考帧逐像素一致。比对时屏蔽时钟区、面板隐藏手柄悬停区和当前窗口本身。
- **进程不该死、Qt 不该报连接失败**（`smoke.py`）：随机交互后进程仍活着；stderr 不含 `No such signal` / `No such slot` / `Incompatible sender/receiver`。
- **选哪种语言就出哪种译文**（`regression.py` 的 `t_language`、`t_kcmlocale`）：登录语言为英文则英文、为中文则中文；`KDE_LANG` 优先于登录语言；控制中心写出的配置优先于两者；旧配置值 `C:C:C` 等同「跟随登录语言」。
- **同一输入，两条渲染路径结果一致**（`differential.py`）：合成器开与关两种模式下同一批断言都通过，且全屏画面逐像素差异 < 1%。
- **输入到看见不超过上限**（`latency.py`）：菜单从点击到画面出现 ≤ 400 毫秒，程序窗口从启动到画面出现 ≤ 2500 毫秒（含进程启动本身）。
- **灌过什么都一样**（`kvt_fuzz.py`）：终端被灌过任意转义序列/畸形字节后，发 reset、清屏再打印的同一行文字，画面与没灌过时一致；随后键入一行，终端把它读进去后打印的标记行也与没灌过时一致；进程始终活着。同步靠子进程落地的完成标记，不靠定时等待。
- **一列就是一列**（`regression.py` 的 `t_kvt_cells`）：汉字占 2 列、ASCII 占 1 列、零宽字符不占列，到列宽才折行；鼠标选区复制出来是原样的 UTF-8。
- **托盘图标一个不丢**（`regression.py` 的 `t_sni_tray`）：现代 StatusNotifierItem 指示器（含只给一张 1024x1024 像素图的 Electron 形态）注册后面板出现格子、颜色正确；随 NewIcon/NewStatus 更新；右键菜单由 dbusmenu 异步生成、键盘选中回发 Event；退出即回收；两个 watcher 总线名都由 kpanel 持有；放不下的图标进溢出按钮；XEmbed 客户端（nm-applet）嵌入并在退出后回收槽位。同一进程导出两个指示器对象（`sni_fake_item.py --extra /ItemB:颜色`，各带自己的 dbusmenu 对象）时信号按（发送者, 对象路径）归属：对第二个对象换色 / 切状态 / 设标签只有第二个格子变、第一个不动，第二个对象的菜单照常可用。慢应答（`SetMenuDelay 600`）下对同一格子连点两次右键，菜单会话销毁必须连带作废它在途的 AboutToShow/GetLayout：假指示器日志里 `GetLayout:0:-1` 恰 1 条、菜单高度与单击参照相同、Down×i+Return 的 Event 序列等于布局可点条目顺序 [1, 6, 7]。「旧会话地址被新会话复用」取决于分配器状态（glibc tcache 满不满），所以先让 15 个别的格子各挂一个慢会话（`--extra`，延迟 8s 超过 host 超时、菜单永不弹出）把会话尺寸的空闲块排空，再连点——未修的 host 必现翻倍（沙箱 4/4），修后恒只请求一次。
- **面板属于所有桌面**（`regression.py` 的 `t_desktop_buttons`、`t_desktop_switch`）：点桌面按钮或按 Ctrl+F<n> 切到别的虚拟桌面，面板与任务栏必须还在（KWM_WIN_STICKY 标记），会话进程一个不死；点当前桌面的按钮弹出的重命名框必须收得到按键（Esc 能关、桌面不变）；按钮上的名字上下离边框至少 1 像素、竖向笔画至少 2 像素。
- **面板里的任务一个不丢**（`regression.py` 的 `t_panel_tasks`）：面板设置「在面板中显示任务」（`[kpanel] ShowTasksInPanel`）缺省关，关着时主面板里没有任务按钮；打开后（改 HOME 副本 kpanelrc + `kwmcom kpanel:restart`）主面板里一个窗口一个按钮、等宽、排在启动器之后托盘/时钟之前，点非活动窗口的按钮激活它、点活动窗口的按钮最小化、再点恢复，关窗按钮消失；窗口多到放不下时出现「更多任务」按钮，列表里选得到被收起的任务。定位全靠按钮窗口上的 `_KDE1_PANEL_TASK`（值 = 任务窗口 id）与 `_KDE1_TASK_MORE` X 属性和 xwininfo 子窗树的绝对坐标；主面板按「含 `_KDE1_TASK_MORE` 子窗的 kpanel 窗口」认——独立任务栏在任务多时会增高成多行，按高度认会认错。任务挤满不变量：长标题（自然宽度远大于可用宽度/任务数）+ 任务数 1、2、5、7、9 时任务条最右像素（含「更多」按钮，若映射）严格在托盘区左缘之左——`max(x + w) ≤ dock_area.x`；托盘由一个假 SNI 条目钉住，dock_area 的几何经其子窗口（条目）的父窗取（`panel_dock_area()`），K = 7、9 另核对按钮宽 == (avail − (K−1)) / K 证明落在「按钮填满」区间——原排布 w = avail/n 在此区间末按钮压托盘 1..n−1 像素。子窗口坐标只用 xwininfo 的绝对值：本机 xdotool getwindowgeometry 对子窗口把偏移算两遍。
- **名字存在**（`qt3_signal_slot_scan.py`）：`SIGNAL()/SLOT()` 字符串里的名字必须在 KDE1 或 TQt3 的 signals/slots 段里有声明。
- **译文存在**（`i18n_coverage.py`）：按运行时真实的查找链（程序目录 → kde 回退目录）核对。
- **帮助正文按语言打开且逐页齐全**（`help_coverage.py` 与 `regression.py` 的 `t_help_zh`）：中文会话里 kedit 按 F1 与直接启动帮助浏览器，打开的都是 `HTML/zh_CN.UTF-8/` 下的中文页、窗口标题是译过的；英文环境（`KDE_LANG=en`）打开 `HTML/en/` 下的英文页。
- **TQt 库自带的界面文字也走译文**（`regression.py` 的 `t_tqt_catalog`）：中文会话里输入框右键菜单、消息框按钮、打印与颜色对话框的标准文字查得到汉字译文（饱和度不再是「星期六」），英文会话里每条原样返回。
- **保存写到一半失败，原文件原封不动**（`regression.py` 的 `t_ksavefile`）：中文文件名与内容、新内容比旧的短、权限保持、写到一半放弃、磁盘满、符号链接、硬链接、目录不可写各做一遍——内容、权限正确，目录里没有残留的临时文件。
- **KNotes 发送便签不执行收件人里的 shell 片段**（`regression.py` 的 `t_knotes_mail`）：正文区右键弹的是便签自己的菜单；邮件命令桩收到的参数里，主题整体是一个参数、收件人里的 `$(touch …)` 原样是数据且标记文件没有被创建，标准输入是便签正文的 UTF-8。
- **联机协议分几次到达也读全**（`regression.py` 的 `t_ksirtet_net_client`、`t_ksirtet_net_server`）：开局消息、ready、名字、每一帧状态都拆成两段、隔着比定时周期还长的时间发——客户端照常开局并每轮回状态、服务器收全名字并把正确的对手名字广播出去。
- **解锁核对密码走自带的 PAM 服务**（`regression.py` 的 `t_kcheckpass_pam`）：`kcheckpass1` 内嵌的服务名是 `kde1`，安装树对应位置有 `/etc/pam.d/kde1`（四个标准认证栈），错误密码被拒绝，strace 里找的是 `/etc/pam.d/kde1`。
- **分辨率变了桌面当场跟随**（`regression.py` 的 `t_screen_resize`）：`xrandr --fb 1280x720` 之后面板宽度等于屏幕宽度、下沿贴底，工作区域同步更新，会话各进程都在；恢复原尺寸后面板与工作区域复原。
- **对局中途的操作不出事**（`regression.py` 的 `t_games_scenario_*`）：kasteroids 按住射击键连发的同时掉头再推进，精灵最多的时候不崩；kabalone 在电脑取着期间点悔棋——悔回之后轮到电脑就由电脑接着走（原来会停下来等用户替电脑走子，人机角色错位），手里还没放下的拖动作废（原来松开时会在原位与目标格各留一枚棋子）；kreversi 电脑思考期间的存档、读档、停止思考与继续、退出；kpoker 发牌动画中途按 F2，挂着的发牌定时器真的停了；konquest 把舰队拖到棋盘外（三种鼠标键、五个方向），不留残留高亮。这些时间窗只有几毫秒，人手点不进去，用例靠 XTEST 注入输入事件，并按可观察的结果判定是否命中。
- **关窗不是关描述符**（`qt3_semantics_scan.py` 的 R11）：QWidget 派生类的成员函数里不出现裸写的 `close(fd)`——它解析到的是 `TQWidget::close(bool alsoDelete)`，等于关窗并删除自己；要关描述符必须写 `::close(fd)`。类归属按全仓 `class` 定义连同 `tqt3/` 头文件的继承链判定（项目里的类名写 `QFoo`、TQt 头文件里写 `TQFoo`，当成同一个），`close(TRUE)` 这类有意关窗不报。
- **译文不当 printf 格式串**（`qt3_semantics_scan.py` 的 R12）：源码里不出现 `x.sprintf(i18n(...), ...)` 与 `sprintf(buf, i18n(...), ...)`——TQString::sprintf 会把中文译文弄成乱码，C 的 sprintf 会被超长译文冲出定长缓冲；带译文的格式串一律经 `kde_sprintf`。调用跨行（`s.sprintf(` 与 `i18n(` 各在一行）的也要查到：四川省斗的状态栏整行方框就是这么漏过去的。
- **最大字符宽度等于一个汉字的宽度**（`regression.py` 的 `t_font_max_width`，探针 `gui/fontmetprobe.cpp`）：应用字体、粗体、等宽、点名的拉丁字体、6 像素小字的 `fontMetrics().maxWidth()` 都等于「拉丁区里最宽的字符」与「一个汉字」中较大的那个；输入框的最小宽度放得下一个字符；连查 2000 次不到 200 毫秒。中文与英文两种会话各量一遍（TQt 补丁 013；没打补丁的库量出 48）。
- **闹钟预填的「现在」设得上**（`regression.py` 的 `t_knotes_alarm`）：便签菜单「设置闹钟」打开的对话框里Shift+Tab、Shift+Tab 绕到「设置」、回车——到点后提醒框出现；响铃期间主线程没有睡进 nanosleep（/proc/<pid>/wchan 采样）；提醒框关得掉。对话框的尺寸由布局定，用例按「新出现的窗口」找它。
- **启动画面没有缺图、视图在该在的地方**（`regression.py` 的 `t_startup_view`）：逐个启动巡检过的程序，stderr 里没有「找不到位图」「工具栏按钮像素图为空」「超出允许的最大尺寸」「Row out of range」；画图程序打开图片后主窗口里有画布视图；karchie 启动后只有一个窗口（视图嵌在主窗口里）；ksirc 欢迎窗口上划过鼠标，文字没有被整页选中。
- **上游声明要装的数据文件都在**（`regression.py` 的 `t_data_files`，门禁 `static/data_files.py`）：对照上游 Makefile.am 的安装声明核对被测安装树，缺 0 个，且没有认不出的自定义安装命令。对正式安装树的那一遍在 `verify_installed.sh` 里（它不设 K1T_PREFIX）。
- **kwm 接纳 ICCCM 发往根窗的合成撤回通知**（`regression.py` 的 `t_kwm_withdraw_synthetic`，探针 `gui/xwithdraw.c`）：刚 `XMapWindow` 立即 `XWithdrawWindow`（`early`）、最小化态 `XWithdrawWindow`（`iconic`）与正常映射后 `XWithdrawWindow`（`late`），500ms 后窗口均为 `IsUnmapped`、父窗退回根窗且屏幕不残留窗口画面。

- **一格一字**（`regression.py` 的 `t_kvt_grid_render`）：制表符、中文标点、替换符、希腊字母、DEC 图形字符、汉字之后的绿标记与纯 ASCII 行在同一列，且每一格都有墨迹；Unicode 制表符与 DEC 图形字符集画的方框横竖线都连贯；反显之下留一个孤立的 ESC 再发 reset，反显被关掉；一屏乱码之后 reset + 清屏，文字区与「只印这一行」的参考画面逐像素相同。绿标记用「█0123456789█」——█ 由终端自己画、占满整格，格子的左右上下缘、列宽、行高都由它精确量出，不在截图里搜索暗像素（窗口边框与光标会干扰）。
- **常见操作不致崩溃**（`regression.py` 的 `t_app_crash_guards`）：十六进制编辑器在空文档里敲键、连按翻页与下移；计算器带参数启动；kghostview 没打开文档时按 Ctrl+P 并关掉提示框；kiconedit 在剪贴板是纯文本时按 Ctrl+V——程序都必须还活着、窗口还在。
- **缺字体的 DVI 只报错**（`regression.py` 的 `t_kdvi_missing_font`）：打开一个按 tex.web 的格式定义手造的最小 DVI（字体 cmr10，本机没有 TeX 的像素字体）——kdvi 建出窗口并存活；回车关掉报错框后按 `-` 缩小（字形表重建）、按 `+` 放大、改窗口大小都仍存活；stderr 里没有 kpathsea 的致命报错（解析不了程序名时它在建窗口之前就 `exit(1)`）。
- **解压落下的是选中的那一项**（`regression.py` 的 `t_ark_extract`）：含中文文件名的 tar.gz 在 ark 里「解压到」手输的目录——选「选中的文件」只有那一个文件落下、内容正确；「全部文件」解到含中文和空格的新目录时归档内容齐全；正常退出后 `/tmp` 下不留 ark 的临时目录。
- **kwrite 的中文替换与复制原样**（`regression.py` 的 `t_kwrite_replace_utf8`）：把「甲乙」全部替换成 XY 后正文是「XY丙丁」两行（匹配按 UTF-8 字节进行）；全选复制出来是原样的 UTF-8；粘贴一段中文再复制出来原样。kwrite 的「全选」没有快捷键（Ctrl+A 是到行首），用例走菜单的助记符（Alt+E、S）。
- **klipper 历史菜单选谁就是谁**（`regression.py` 的 `t_klipper_history`）：往剪贴板放两条中文内容后按 Ctrl+Alt+V 弹出历史菜单，下移一格回车 → 剪贴板是最近那条，下移两格 → 是更早那条（历史菜单最新的在最上面）。
- **带文件启动不出事**（`regression.py` 的 `t_apps_open_file`）：kedit、kwrite1 打开中文文本，khexdit 打开二进制，kghostview1 打开 PostScript，kview1 / kpaint1 打开 PNG——各启动后存活 3 秒且窗口在。冒烟巡检不带参数启动，抓不到「一打开文件就崩」。
- **kedit 跳至行数与打印**（`regression.py` 的 `t_kedit_goto_print`）：菜单「跳至行数」输入 4，光标落在第四行；文件名带空格和中文时打印出的作业与文件逐字节相同（沙箱的 lpr 桩逐个带引号追加文件）。
- **游戏与玩具退出得干净**（`regression.py` 的 `t_games_quit`）：kdegames 的 14 个游戏与 kodo、kworldwatch，窗口管理器关窗（点窗口取焦点后 Alt+F4）与 Ctrl+Q 两条路径都正常退出、退出码为 0。

## 豁免表

前三道静态门禁各有一张已甄别的豁免表（`known_issues*.txt`），每项带理由；数据文件齐全性门禁的豁免写在 `tests/static/data_files.py` 的 `EXEMPT`（整个目录）、`EXEMPT_FILE`（单个文件）、`CUSTOM_EXEMPT`（install-data-local 里有意不照办的命令）三张表里，每项带理由；帮助覆盖率门禁的豁免表是 `tools/help-keep.txt`（`PAGE <页面>` 整页不译、`<单元原文>` 单元保留英文，每项带理由；信箱网址、按键名、人名产品名这几类由工具自动认出，不必登记）。**真缺陷不进豁免表——直接修**；只有确认是误报（文本模式「形似而实非」）或本就不该翻译的字符串才登记。两条防「一张表把新发现整体合法化」的规矩：

- 语义扫描的豁免按出现次数对账：同一条目（规则|文件|片段）在同文件里出现 N 次，表里就要有 N 行，每行只豁免一次出现——把一行已豁免的写法复制到同文件另一处不会自动豁免。`--emit-known` 重生成时，表里已有具体理由的条目原样保留，本次新出现的发现只写「TODO 待甄别」占位，扫描器把 TODO 理由视同未豁免（退出码 1），直到人工把理由写明。
- 信号/槽扫描的豁免键是「引用所在相对路径|名字」：登记 kdvi.cpp 的宏参数 `s`，不等于放过任何文件里叫 `s` 的信号/槽；不带文件的名字级豁免会被拒绝。`--emit-known` 同样对新发现只写 TODO 占位。扫描器抹掉 `#if 0 … #endif` 时只抹 `#if 0` 的那一支，`#else`/`#elif` 分支是活代码、照常检查。
- 翻译覆盖率的豁免表（`known_issues_i18n.txt`）里理由以 TODO 开头的条目同样视同未豁免：门禁退出码仍是 1，只是把这些「已知、已指派但尚未补译」的串单独标为【待办】并带上理由（谁、改哪个 po、建议译文），补上译文后删掉该行。源码提取按文件真实编码给 `xgettext --from-code`（能按 UTF-8 解码用 UTF-8，否则 ISO-8859-1）——写死的 `latin1` 不是合法编码名，曾让全部带中文注释的源文件（56 个、1735 条界面串）在门禁眼里不存在。
- 翻译覆盖率门禁（2026-12 起）对**可执行目标的源文件**按该程序运行时真实加载的翻译目录核对，不再按与 .pot 的交集归类；译文与英文原文去首尾空白后一字不差的条目**不算已翻译**，除非在 `known_issues_i18n.txt` 里登记并写明理由（豁免表的键就是去首尾空白的源串，po 转义写法；以 `#` 开头的键写成「#<TAB>理由」，不会被当成注释）；译文里出现替换符 U+FFFD 直接判损坏。`--full` 让缺译条目完整输出不截断，补译时照抄 msgid 用。

## `tools/` 下的手工测试工具

`tools/utf8-boundary-fuzz.c`（UTF-8 边界算法模糊/性质测试，纯 C、无依赖）与 `tools/utf8-metamorphic-test.cpp`（TQt3 编码路径的蜕变/差分断言，需链接 staging 的 libtqt-mt）**不在 `run_all.sh` 与五道门禁里，是改动对应源码时手工运行的复刻测试**：两者都是把被测算法的逻辑复刻一份放进测试（前者：ksame 的 `utf8_trim_boundary`、kfm 的 `writeWrapped` 字符切分、kwrite 的 `charLen`/`charLenBefore`；后者：`port/q1compat.h` 的 `kde_sprintf`），不是链接真实目标文件——源码改了而复刻没改，工具照样 ALL PASS（复刻漂移）。改动上述任何一处算法时必须同步改复刻，并手工跑：

```bash
gcc -O2 -o /tmp/utf8-boundary-fuzz tools/utf8-boundary-fuzz.c && /tmp/utf8-boundary-fuzz   # 约 2 秒，ALL PASS 或 FAIL 计数
```

## 注意

- 所有 GUI 测试工具把 `DISPLAY` 硬锁为 `:95`：开发 shell 的 `DISPLAY` 是真实桌面，子进程一旦继承就会把合成点击发到用户桌面上。
- `sim.sh start` 以退出码区分成败：Xvfb 5 秒内连不上、或 kwm/kpanel/kfm 40 秒内没到齐，向 stderr 报失败位置与原因并退出 1（一键脚本据此判沙箱是否就绪）；成功时桌面已经画完并静止（连续两次「相隔 1 秒的两张全屏截图相同」才算静止，至多等 25 秒，超时只警告不失败）：回归电池拿启动后的第一帧当参考帧，壁纸或桌面图标晚几秒才画上来会被当成残影。
- `sim.sh` 的清场按「环境里写着 `DISPLAY=:95`」认进程，但不碰自身的祖先进程链——在 `export DISPLAY=:95` 过的终端里执行 `stop` 不会把自己的 shell/终端杀掉。
- 回归电池与冒烟巡检在同一个沙箱会话里先后运行时，先跑回归（`run_all.sh` 即此顺序）：冒烟的随机交互可能把会话恢复出来的终端关掉，随后跑回归会让 `t_session_restore`（恢复的终端数为 0）与 `t_panel_tasks`（独立任务栏里没有任务按钮）误报；两者在新起的会话上复跑通过，就是这种情况。
- 沙箱 HOME 副本上面板的「在面板中显示任务」固定为关（`sim.sh` 的 `seed_panel_tasks`），与真机上这个选项当时的开关无关：开着时主面板里每开一个窗口就多一个任务按钮，「操作前后画面一致」的断言（`t_residue`、差分测试）全部误报——窗口拖回原位后画面与拖动前的差别正是面板上多出来的那个按钮（2026-12-13 全量跑时两处都挂在这一条上）。要测这个选项本身的 `t_panel_tasks` 自己改副本里的配置、测完改回。同理，用例的前提数据要由用例自己准备：`t_knotes_mail` 自己写便签文件，不依赖沙箱里那张便签碰巧的内容；写死的译文（`t_language` 的「新建截图」）随译文审校一起改。
- 要检验「正常退出」不能用 `xdotool windowclose`——它是直接销毁窗口（XDestroyWindow），不是窗口管理器的关闭请求，客户程序不会走关闭事件；用点击取得焦点后 Alt+F4，由 kwm 发关闭请求。kwm 不支持 `_NET_ACTIVE_WINDOW`，`xdotool windowactivate` 无效。
- 测试里起 xclip 持有剪贴板时把它的输出丢开（`stdout` / `stderr` 指向 `DEVNULL`）：xclip 会派生一个常驻子进程持有选区，子进程若继承了本进程的输出，把输出接在管道上的调用方（`… | tail`）会一直等它关闭管道。
- 改过 kvt 的屏幕缓冲（`screen.c`）之后，除回归电池与终端模糊外，再用 `gui/kvt_asan.sh` 编一份带 AddressSanitizer 的 kvt 跑一遍模糊测试——屏幕缓冲的分配大小与搬动逻辑出错时，普通构建往往只是「偶尔花屏」，消毒器构建会直接报出来（报告在 `$K1T_ROOT/asan/Report.*`）。
- 延迟门禁不能用 ImageMagick 的 `import` 轮询像素——它截屏时抓住 X 服务器，会把被测程序的绘制饿住（观测者效应），所以用 `xprobe.c`。
- 冒烟巡检里个别程序需要附加参数（屏幕保护程序 `-setup`、kspectacle `-l`）或有对外动作不做随机交互（`NO_MONKEY` 名单），理由见 `smoke.py` 内注释。
- 沙箱是单用户的：同一时刻只能有一个测试或驱动进程操作 `:95`。并发做实验会污染结果——托盘/面板任务评审期间边跑全量边手工实验，回归电池就出现过 2 处与改动无关的失败（kcmlocale 默认语言、kspectacle 截图抽样）；要并行做实验，另起一个 DISPLAY。
- 怀疑会话进程（kwm/kpanel/kfm）启动即死时，起沙箱前先 `ulimit -c unlimited`，core 会落在 `$K1T_ROOT/home/core`（本机实测），用 gdb 回溯定位；排查完删掉它。
