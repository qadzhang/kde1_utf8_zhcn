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
| `gui/run_all.sh` | 一条命令跑完全部 GUI 测试（回归电池、冒烟巡检、延迟门禁、终端模糊、合成器差分、带 AddressSanitizer 的终端模糊），逐项打印退出码，任一项失败则退出码为 1 | 发版前；改动 kdelibs/kdeui、kwm、合成器、kvt 或 TQt 补丁之后 |
| `gui/verify_installed.sh` | 安装树终验：被测对象换成系统里已安装的 `/usr/kde1` 与官方包装脚本 `/usr/bin/startkde-kde1`，跑回归电池、冒烟巡检、延迟门禁后关沙箱 | 每次 dpkg/apt 安装新打的包之后 |
| `gui/battery.py` | GUI 测试库：移动/点击/按键/拖动/截图/残影比对/断言收集，以及「等到某条件成立」的原语 `wait_until`（判定画面内容的断言必须用它等画面真正出现，不赌固定的 sleep） | 被各测试脚本 import |
| `gui/regression.py` | 回归电池：每个修过的缺陷一条永久测试（登录、残影、kfm 自愈、控制中心模块存活、kvt 设置、迷你命令行、合成器统计、译文查找、语言选择、截图工具；kvt 的转义序列解析 / 键盘序列 / 颜色 / 粘贴 / 鼠标 / 字符单元格列宽；沙箱与真机的隔离；会话恢复的终端窗口尺寸——判定不靠图像，用「向终端询问光标位置（DSR）」和「子进程在 raw 模式下收下的原始输入」做判据；面板的桌面切换按钮——切到哪个桌面面板与任务栏都还在、内联重命名框收得到按键、按钮上的名字上下不贴边） | 发版前；每修一个缺陷往里加一条 |
| `gui/smoke.py` | 冒烟巡检 + 随机交互：遍历安装树里全部程序，启动、随机点击/拉菜单，盯崩溃与 Qt 连接失败告警 | 发版前；改动 kdelibs/kdeui 之后 |
| `gui/differential.py` | 差分：合成器开/关两种渲染路径下跑同一批断言，并逐像素比较两种模式的全屏画面 | 改动合成器、kwm、TQt 补丁 004/006/007 之后 |
| `gui/latency.py` | 延迟门禁：K 菜单、桌面右键菜单、程序窗口「从点击到画面出现」的端到端计时 | 改动合成器、kpanel、kwm、TQt 事件/绘制路径之后 |
| `gui/xprobe.c` | 延迟门禁的像素探针（Xlib 取根窗 1×1，不抓服务器）；`latency.py` 现场编译 | 随 `latency.py` |
| `gui/kvt_fuzz.py` | 终端模糊：向 kvt 灌随机转义序列与畸形 UTF-8，之后 reset、清屏打印的同一行文字画面，以及键入一行后的标记行画面，都必须与干净启动时一致（`K1T_FUZZ_N` 语料份数，缺省 24；`K1T_FUZZ_SEED` 随机种子） | 改动 kvt 的 screen.c / xsetup.c / command.c 之后 |
| `gui/i18nprobe.cpp` | 译文查找探针：用固定 msgid 直接探「选某种语言时出什么译文」 | 随 `regression.py` |
| `gui/clients.sh` | 列出 :95 上可见的受管窗口及几何/类名/标题 | 被测试库调用 |
| `gui/kvt_asan.sh` | 按构建树里 kvt 目标的参数另编一份带 AddressSanitizer 的 kvt（不碰构建树），供终端模糊测试查内存错误 | 改过 kvt 的 screen.c 之后 |
| `static/qt3_semantics_scan.py` | 静态门禁一：Qt1 写法在 TQt3 下变语义的十类文本模式（悬垂引用、失效信号签名、字节/码元混用、字体句柄、类名字符串……） | 任何源码改动之后 |
| `static/qt3_signal_slot_scan.py` | 静态门禁二：全部 `SIGNAL()/SLOT()` 字符串引用的名字，在 KDE1 或 TQt3 的声明里必须存在 | 改动任何连接之后 |
| `static/i18n_coverage.py` | 静态门禁三：源码里每条送交翻译的字符串都必须有 zh_CN 译文（或登记豁免） | 新增/改动界面字符串之后 |

## 跑法

```bash
# ── 静态门禁（不需要显示；任一失败即退出码 1）──
python3 tests/static/qt3_semantics_scan.py -q
python3 tests/static/qt3_signal_slot_scan.py
python3 tests/static/i18n_coverage.py

# ── GUI 测试（先起沙箱；被测安装树由 K1T_PREFIX 指定，缺省 /usr/kde1）──
K1T_PREFIX=$PWD/staging/usr/kde1 tests/gui/sim.sh start 1920x992 xfce   # 沙箱会话（xfce 模式=沿用宿主的 XDG 目录布局）
K1T_PREFIX=$PWD/staging/usr/kde1 python3 tests/gui/regression.py         # 回归电池（可 --only 子串,子串）
K1T_PREFIX=$PWD/staging/usr/kde1 python3 tests/gui/smoke.py              # 冒烟巡检（--seed 改随机种子）
K1T_PREFIX=$PWD/staging/usr/kde1 python3 tests/gui/latency.py            # 延迟门禁
K1T_PREFIX=$PWD/staging/usr/kde1 python3 tests/gui/kvt_fuzz.py           # 终端模糊
K1T_PREFIX=$PWD/staging/usr/kde1 python3 tests/gui/differential.py       # 差分（会自行重启沙箱两次）
K1T_PREFIX=$PWD/staging/usr/kde1 tests/gui/kvt_asan.sh                       # 另编带 AddressSanitizer 的 kvt（随后用 K1T_PREFIX=/tmp/k1sim/asanprefix 跑模糊测试）
tests/gui/sim.sh stop

# ── 或者一条命令跑完上面全部（各项输出在 $K1T_ROOT/final_*.log，末尾汇总退出码；脚本本身不关沙箱）──
K1T_PREFIX=$PWD/staging/usr/kde1 tests/gui/run_all.sh; tests/gui/sim.sh stop

# ── 打包安装之后：对着系统里的安装树与官方包装脚本再验一遍（回归 / 冒烟 / 延迟，跑完自动关沙箱）──
tests/gui/verify_installed.sh
```

沙箱环境变量：`K1T_ROOT`（沙箱根目录，缺省 `/tmp/k1sim`）、`K1T_PREFIX`（被测安装树）、`K1T_GEOM`（分辨率）、`K1T_COMPOSITOR=0`（关闭合成器）、`K1T_STATS=<秒>`（合成器统计间隔）、`K1T_TRACE=1`（合成器逐事件追踪）、`K1T_LANG`（会话语言，缺省 `zh_CN.UTF-8`；设为 `en_US.UTF-8` 可验证英文桌面）、`K1T_FUZZ_N` / `K1T_FUZZ_SEED`（终端模糊的语料份数与随机种子）。

**沙箱与真机的隔离**（`sim.sh` 启动时自动做，`run.sh` 沿用）：
- **打印**：会话 PATH 最前面放 `lpr` / `lp` / `lpq` / `lpstat` / `lprm` 的桩——打印作业落进 `$K1T_ROOT/print/`（`jobs.log` 记每次调用），队列查询恒为空，随机点击不可能把作业送进系统 CUPS。验收「打印接入 CUPS」时设 `K1T_REAL_PRINT=1` 取消。
- **声音**：在用户的音频服务器上挂一个空输出设备 `k1sim_null`，会话的音频流（padsp → PulseAudio 协议）都进它——音频代码路径照常走通，提示音却不从音箱放出来；`sim.sh stop` 时卸载。要人工听提示音时设 `K1T_AUDIO=1`。
- **文件**：HOME 副本里抹掉 kfm 书签、帮助历史和「最近文档」——这些条目记着真机上的绝对路径，随机点击点开改动的就是真机文件。副本之外的真机目录一律不碰。

## 各测试断言的不变量

- **残影 = 0**（`regression.py` 的 `t_residue`、`differential.py`）：菜单开/关、拖动窗口前后，画面与操作前的参考帧逐像素一致。比对时屏蔽时钟区、面板隐藏手柄悬停区和当前窗口本身。
- **进程不该死、Qt 不该报连接失败**（`smoke.py`）：随机交互后进程仍活着；stderr 不含 `No such signal` / `No such slot` / `Incompatible sender/receiver`。
- **选哪种语言就出哪种译文**（`regression.py` 的 `t_language`、`t_kcmlocale`）：登录语言为英文则英文、为中文则中文；`KDE_LANG` 优先于登录语言；控制中心写出的配置优先于两者；旧配置值 `C:C:C` 等同「跟随登录语言」。
- **同一输入，两条渲染路径结果一致**（`differential.py`）：合成器开与关两种模式下同一批断言都通过，且全屏画面逐像素差异 < 1%。
- **输入到看见不超过上限**（`latency.py`）：菜单从点击到画面出现 ≤ 400 毫秒，程序窗口从启动到画面出现 ≤ 2500 毫秒（含进程启动本身）。
- **灌过什么都一样**（`kvt_fuzz.py`）：终端被灌过任意转义序列/畸形字节后，发 reset、清屏再打印的同一行文字，画面与没灌过时一致；随后键入一行，终端把它读进去后打印的标记行也与没灌过时一致；进程始终活着。同步靠子进程落地的完成标记，不靠定时等待。
- **一列就是一列**（`regression.py` 的 `t_kvt_cells`）：汉字占 2 列、ASCII 占 1 列、零宽字符不占列，到列宽才折行；鼠标选区复制出来是原样的 UTF-8。
- **面板属于所有桌面**（`regression.py` 的 `t_desktop_buttons`、`t_desktop_switch`）：点桌面按钮或按 Ctrl+F<n> 切到别的虚拟桌面，面板与任务栏必须还在（KWM_WIN_STICKY 标记），会话进程一个不死；点当前桌面的按钮弹出的重命名框必须收得到按键（Esc 能关、桌面不变）；按钮上的名字上下离边框至少 1 像素、竖向笔画至少 2 像素。
- **名字存在**（`qt3_signal_slot_scan.py`）：`SIGNAL()/SLOT()` 字符串里的名字必须在 KDE1 或 TQt3 的 signals/slots 段里有声明。
- **译文存在**（`i18n_coverage.py`）：按运行时真实的查找链（程序目录 → kde 回退目录）核对。

## 豁免表

三个静态门禁各有一张已甄别的豁免表（`known_issues*.txt`），每项带理由。**真缺陷不进豁免表——直接修**；只有确认是误报（文本模式「形似而实非」）或本就不该翻译的字符串才登记。

## 注意

- 所有 GUI 测试工具把 `DISPLAY` 硬锁为 `:95`：开发 shell 的 `DISPLAY` 是真实桌面，子进程一旦继承就会把合成点击发到用户桌面上。
- `sim.sh start` 返回时桌面已经画完并静止（它等到相隔 1 秒的两张全屏截图相同）：回归电池拿启动后的第一帧当参考帧，壁纸或桌面图标晚几秒才画上来会被当成残影。
- 改过 kvt 的屏幕缓冲（`screen.c`）之后，除回归电池与终端模糊外，再用 `gui/kvt_asan.sh` 编一份带 AddressSanitizer 的 kvt 跑一遍模糊测试——屏幕缓冲的分配大小与搬动逻辑出错时，普通构建往往只是「偶尔花屏」，消毒器构建会直接报出来（报告在 `$K1T_ROOT/asan/Report.*`）。
- 延迟门禁不能用 ImageMagick 的 `import` 轮询像素——它截屏时抓住 X 服务器，会把被测程序的绘制饿住（观测者效应），所以用 `xprobe.c`。
- 冒烟巡检里个别程序需要附加参数（屏幕保护程序 `-setup`、kspectacle `-l`）或有对外动作不做随机交互（`NO_MONKEY` 名单），理由见 `smoke.py` 内注释。
