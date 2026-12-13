# CHANGELOG — 修改日志

> 本文件是全项目**唯一**允许记录修改历史的地方。条目新的在最上，一次工作对应一条。其余所有文档（agent.md、README.md 等）禁止出现过程性/日志式内容，只保留当前最终状态。

## 2026-12-13（打包：语言包拆分补上跨包关系声明，升级不再半途中断）

- **语言包声明 `Breaks` / `Replaces`**（`package.sh` 的 `mkctrl_l10n` 与 `debian/control` 的 35 个语言包段同步）：rc1-13 之前五个应用包各自捆绑全部语言的 `.mo`，译文迁进语言包属于「文件在包之间挪动」；按 Debian Policy §7.6.1 须由接收方对让出方的旧版本同时声明 `Breaks` 与 `Replaces`，否则从 rc1-12 升级时 dpkg 在解包阶段报「正试图覆盖 kabalone.mo，它同时被包含于软件包 kde1-games」并中断（实测本机升级即停在此处：7 个包解包未配置）。版本上限固定为 `1.2.0~rc1-13`（译文迁出的首个版本），之后的版本不必再改。
- **修复 `package.sh` 拆出语言包时的目录冲突**：此前对 core 树和应用包树均直接 `mv` 同名语言目录进 `l10n/`，同一语言（如 `br/`、`zh_CN.UTF-8/`）在多个模块里均有文件时因目标非空目录已存在而失败；改为 `l10n_merge_dir` 合并目录内容并删除源目录，去掉只针对 core 的重复搬运循环，空目录清理加容错。
- **验证**：重新打包后 42 个二进制包与源码包产出；六个非语言包不含 `share/locale/kde1`，`kde1-l10n-zh-cn` 含 89 个 `.mo`、`qt.qm` 与 373 页中文手册，`/etc/pam.d/kde1` 登记为管理配置文件；本机从 rc1-12 升级到 rc1-13 完整走通。安装树终验（`verify_installed.sh`）首轮回归 657/659、冒烟 93 项、延迟门禁通过；失败的两项（kpat1 窗口管理器关窗后 6 秒内没退出、kreversi 读档回放没在采样窗口里采到目标局面）在暂存区那轮是通过的，同一会话单独连跑 5 轮 225/225 全过，按低概率时序抖动处理、未改代码。

## 2026-12-13（第三十二批：帮助正文中文化 + 安全保存 + TQt 底座加固与 XRandr + 界面译文审校 + 界面巡检——画布不显示、图标漏装等只有上机才看得出的缺陷）

- **用户诉求**：继续把剩余事项全部做完——帮助正文中文化，以及上一批「已知未动」的各条（KNotes 的邮件与打印、闹钟阻塞、kwrite 保存截断、kab 的保存、ksirtet 联机协议、ksame 的格式串、两个没送翻译的框标题、kmines 计时、kcmkpanel 的分组框标题、TQt3 的加固标志与 XRandr、kcheckpass 的 PAM 服务名）。
- **帮助正文中文化（373 页）**：各程序的 HTML 手册全部译成简体中文（终端模拟器的技术参考页是面向开发者的转义序列代码表，整页豁免、保持英文）。译文在 `kdebase/doc/zh_CN.UTF-8/`，由 `tools/help-xlate.py` 从英文页与人工译文生成：按 CMake 安装规则清点英文页，切页成「块级标签之间的文字 + 行内标签」单元逐单元替换，校验骨架一致、行内标签多重集一致、没有成句未译的英文、术语写法合规。帮助目录按语言选择：程序按 F1 时 `KApplication::invokeHTMLHelp` 先找 `HTML/<语言>/<程序>/index.html`、再找 `<程序>.html`、最后退回 `HTML/default/`；帮助浏览器自己的起始页、「使用帮助」、目录页按语言选目录，缺页逐页退回英文。13 个程序（kdvi、kghostview、kiconedit、kview、kbiff、kfinger、knu、kppp、ksirc、ark、kab、klpq）的英文帮助此前根本没装进安装树，补上安装规则。门禁 `tests/static/help_coverage.py`（严格模式：疑似未翻译与术语变体也判不通过），豁免表 `tools/help-keep.txt`。
- **TQt 库自带的界面文字接上译文通道**：打印对话框、输入框右键菜单、颜色/字体对话框的标准按钮等不经过 gettext——新增 `kdelibs/po/zh_CN.UTF-8/tqt3_zh_CN.ts`（以上游自带的 qt_zh-cn.ts 为底稿，上下文名改成 TQ 前缀，逐条校订并补全到 520 条），构建期用 tqlrelease 编成语言包里的 `LC_MESSAGES/qt.qm`，`KApplication` 构造时装上 TQTranslator。上游那份的错译（饱和度译成「星期六」、按键名译成「Ctrl 键」、「讯息」等）一并改正。
- **写死英文改为经翻译目录交付**：清点出约 250 条直接写成英文字面量的界面文字（ksirc 的偏好设置、kppp 的脚本与连接窗口、krn 的文章对话框、kodo 的右键菜单、kab 的打印对话框、kdebug 的调试对话框、klpq……），逐条包上 `i18n()` / `klocale->translate()` 并补上译文；确认不是界面文字的（配置键名、协议名、发给打印机的命令字、函数名）不动。
- **界面译文审校**：先清扫旧术语 457 条（工具条 / 菜单条 / 状态条 / 标题行 → 工具栏 / 菜单栏 / 状态栏 / 标题栏等），再分四路逐条审校 2555 条——库、工具与玩具 580 条（18 个文件）、桌面核心 816 条（33 个文件）、图形与 samba 224 条（9 个文件）、网络与游戏 935 条（27 个文件）；术语对齐当今 KDE 6 的 zh_CN 译文（archive → 「压缩文件」、raise → 「提升」、wallpaper → 「壁纸」）。帮助正文按界面最终译法同步了 122 处。另修正 kdvi / kghostview / kpaint 里 Zoom in / Zoom out 译反、kedit 的「另存为」是葡萄牙语、kjots 混入捷克语与葡萄牙语句子等。
- **只有上机才发现的缺陷**：① 帮助浏览器直接启动段错误——「按语言选起始页目录」的调用放到了 `KApplication` 构造之前（本批自己引入，回归用例抓到后改成先建应用对象）；② ksirtet 开局后发出的第一帧把未初始化的已消行数送给了服务器（回归用例抓到 0xdbc7a6ba；服务器把它当赠行广播，是个大正数时对手一开局就被塞满整屏）；③ KNotes 正文区右键弹的是 TQt3 编辑框自带的菜单，便签自己的「发送 / 打印 / 闹钟 / 重命名」全点不到（便签菜单在按下时弹出、松开时被顶掉）——改为在正文区右键松开时弹便签菜单；④ kspectacle 启动即截图先 `win->show()` 再在几毫秒内进 `captureInteractive()` 调 `hide()`，撞上 kwm 的 `MapRequest` 竞态——kwm 的 `Manager::unmapNotify()` 原只放行发往框架窗的事件而丢弃了 ICCCM §4.1.4 发往根窗的合成撤回通知，结果主窗口反被 kwm 映射出来截进选区底图，且 TQt 与 X11 映射态脱节导致接受选区后画幅与按钮均不重绘。kspectacle 改为直接截图、取消或失败后再显示空主窗口（选区按 Esc 取消不再误弹错误框），kwm 一并补齐对根窗合成撤回通知的处理——除上面的竞态外，客户端撤回已最小化窗口的那条路径原先也走不通（私有显示上对照实测：旧逻辑下「刚映射即撤回」的窗口被映射出来留在屏幕上、「最小化态撤回」撤不出框架；新逻辑两种情形都正常撤回）。回归用例 `t_kwm_withdraw_synthetic`（探针 `tests/gui/xwithdraw.c`；对回退这一处改动的 kwm 跑，前两种情形按预期失败）与 `t_kspectacle_gui` 守护。
- **安全保存**：kdelibs 新增 KSaveFile——先写同目录的临时文件，写全了再改名覆盖；符号链接写它指向的文件；别人的文件、带硬链接的文件、目录不可写的场合自动退回直接写。kwrite、kedit、kjots、khexdit、knotes 的保存改走它（knotes 原来还不带截断标志往旧文件上写，新内容更短时文件尾留着旧内容的残渣）；kab 的 `ConfigDB::save` 同样改成临时文件再改名，并核对写入结果（原来写失败只记一行日志、照样返回成功）。kjots 保存失败原来没有任何提示，现在弹警告。
- **KNotes**：发送与打印把命令模板交给 `sh -c`、主题 / 收件人 / 便签名经参数传入——收件人里的 `$(…)`、分号、引号都只是数据；正文异步送入、命令失败出声。闹钟响铃改由定时器补响，不再 `sleep`。
- **ksirtet**：TCP 是字节流、不保留消息边界，原来每条消息只 `read` 一次——改为逐条读全再处理（每条连接一个接收缓冲，`fillMessage` / `fillError` / `consumeMessage`），发送循环到写完；去掉对套接字无效的 `fsync`。
- **其余小项**：kcheckpass 的 PAM 服务名改为 `kde1`，`kdebase/kcheckpass/pam.d/kde1` 随 kde1-core 装到 `/etc/pam.d/`（登记为管理配置文件）；ksame 状态栏四处「译文当 printf 格式串」改经 `kde_sprintf`；kreversi「信息」与 konquest「当前排名」两个框标题补上翻译；kmines 计时到 99:59 停住（原来满一小时钉在 60:xx，满 100 分钟数码管错乱）；语义扫描新增 R12（译文当 printf 格式串），按它把 kdehelp、kfind、kioslave、kghostview、krn、kfm 里 21 处带译文的 `sprintf` 改成带长度上限的 `snprintf`、1 处 `TQString::sprintf` 改经 `kde_sprintf`；R12 后来补上跨行调用的识别（四川省斗的状态栏因此漏网，见下条），又查出并修掉 kpager 的「关于」、kghostview 的打印失败提示、kfloppy 的「已挂载」提示与四川省斗的两处。
- **TQt3 底座**：qmake 不读环境里的编译标志，`build.sh` 在 configure 之后把 dpkg-buildflags 的加固选项（栈保护、`_FORTIFY_SOURCE`、relro）追加进构建树的 `.qmake.cache`（实测此前底座库里没有任何栈保护与 `_FORTIFY_SOURCE` 的痕迹）；启用 XRandr（原来写死 `-no-xrandr`，TQt 的屏幕尺寸自登录起永不过期），kpanel 接上 `desktop()->resized()`；configure 选项、加固选项与补丁集计入构建标志指纹。补丁 012：分组框标题由回退字体绘制时下移留出上缘，中文标题不再缺头。补丁 013：最大字符宽度（`TQFontMetrics::maxWidth()`）按实际会用到的字符实测——Xft 引擎原来返回的是整个字体文件里最宽的那个字形的步进，Noto Sans CJK 里有个步进 3 em 的字形，16 像素的字体量出 48 像素（1999 年的 XLFD 核心字体按字符集加载，这个值就是拉丁字符的宽度）。tqlrelease 随 TQt3 工具装进暂存区；kdelibs 自己的构建改用源码里的 cmake 宏（原先取的是暂存区里的旧副本，改了宏自己先编不过）。
- **对局场景上机实测**（第三十一批的游戏修复当时只做了编译与冒烟巡检）：给 kasteroids 连发掉头、kabalone 电脑思考时悔棋、kreversi 思考中存读档、kpoker 发牌中 F2、konquest 拖出棋盘各写了回归用例——这些时间窗只有几毫秒、人手点不进去，用例靠 XTEST 直接注入输入事件、按可观察的结果判定是否命中。实测又挖出三处 kabalone 的缺陷：电脑取着期间点的悔棋，悔回之后轮到电脑，原实现却不看轮到谁、一律等用户走棋（着法表是电脑一方的，状态栏写着「我正在思考…」，实际停下来等用户替电脑走子，人机角色从此错位；取着之前还有一次让出事件循环，与落子同一批到达的按键正是在这里漏过）；手里还没放下的拖动上落了悔棋 / 新局 / 读档，松开时在原位与目标格各留一枚棋子；按住棋子时按提示，高亮还原错位、棋盘错乱。konquest 的行星信息面板高度写死 80 像素（1999 年 12 点位图字体的五行），现在的界面字体一行约 22 像素，「产量」「击杀率」两行被裁掉、「飞船」只剩上半截——改为按布局的高度提示；面板上的飞船数、产量、击伤率原来读的是回合开始时缓存的数字，派走舰队之后再看仍是旧值，改为直读当前值。
- **界面巡检**（新增 `tests/gui/tour.py`：逐个程序启动、截图、拼成缩略图总览。各程序与控制中心各模块的启动画面都是看了图才知道有问题，下面每一条崩溃类与功能类用例都抓不到）：① 画图程序 kpaint 的画布从来不显示——主视图 `MainView` 为了借布局从 QDialog 派生，而带父窗口的 QDialog 在 TQt3 里是独立的顶层窗口，既不随父窗口显示也不进它的布局；karchie 的视图同理，另开一个带标题栏的窗口盖在主窗口上。两处都改回从 QWidget 派生。② KNotes 设置闹钟对话框的各字段互相压住、数字看不见：数字框的宽度按 `fontMetrics().maxWidth()` 算，量出的是 48 像素（病根是上面补丁 013 修的那个度量）；对话框与日期时间区又按 1999 年位图字体的度量写死了坐标。度量改对之后，两处布局交给 TQt 的布局，提醒框的正文补上翻译。扫雷的自定义局对话框、kdehelp 的 man 页表格、TQLineEdit 的最小宽度是同一个病根。③ 闹钟对话框预填的「现在」永远设不上：对话框只填得到时与分，原实现拿它同带秒的当前时刻比，什么都不改直接点「设置」必被「已经错过了约定的时间」拒绝——改为按分钟比。④ CMake 漏装了 313 个上游 Makefile.am 声明要装的数据文件（77 个目录）：图标编辑器的 22 个工具栏按钮是黑块、kbiff 的信箱状态图、krn 与 ksirc 的工具栏图标、kmail 的工具栏、kdvi 的三个工具栏图标、各程序的小图标与大图标、kpanel 的大图标、kppp 各国的电话费率规则……逐项补上安装规则，并新增门禁 `tests/static/data_files.py`（对照上游安装清单核对安装树；对改动前的安装树跑就是这 313 个缺口）。⑤ 黑盒子的棋盘位图一张也找不到：它没给 KApplication 传应用名，应用名成了程序文件名 `kblackbox1`，图标加载器只按 `apps/kblackbox1/` 找。给这类程序补传应用名会连带改掉窗口类名与配置文件名，改为在图标加载器里对带「1」后缀的应用名再按去掉后缀的数据目录找一遍（kab1、kwrite1、kview1 同样受益）。⑥ 扫雷的菜单栏压住状态区（`isVisible()` 在 Qt1 是「没有被藏起来」、在 TQt3 要等窗口真正显示，章程 §5 记了这条与上面 QDialog 的那条）；四川省斗状态栏整行方框（译文当格式串交给了 `TQString::sprintf`，调用跨了行、语义扫描 R12 没查到）；ksirc 的列表框鼠标一划过就整页反白、选中的内容还被送进剪贴板（选区标志 `selecting` 没有初值）；迁移时把部件的尺寸上限写成 0x7fffffff，knu、kfm 的属性对话框、kmenuedit 每次调用都报超限；kbiff 设置对话框的标题被下拉框压住；kpm 信息栏的标题与图例被柱子压住；ktop 的内存数除以 1024 却标着 kB、交换空间的「空闲」读的是已用量；kwrite 状态栏里的中文文件名是百分号编码；kfind 状态栏的初始文字、四川省斗的「完成」菜单项没送交翻译。
- **验证**：五道门禁全部通过（语义扫描 2672 个源文件 82 处全豁免、未豁免 0，R12 含跨行全仓零命中；信号/槽名核对 2837 个名字新发现 0；翻译覆盖率 597 个源文件 7702 条字符串，未豁免缺译 0；帮助覆盖率 373 页中文手册 0 错 0 警告；数据文件齐全性对暂存区核对 2159 个文件缺 0、须人工看 0）。暂存区 GUI 验证全绿：回归电池 659/659 通过，冒烟巡检 93 项通过（EXIT0=2、NOWIN=3），延迟门禁通过（右键菜单上屏中位 7 毫秒，程序窗口启动→上屏中位 138 毫秒），合成器开/关差分通过（不变量 25/25，全屏差异 0.000%），终端模糊（kvt 本批未改动）24 份普通轮零崩溃 + 200 份 ASan 轮零报告。kwm 对 ICCCM 合成撤回通知的处理另做了单变量 A/B（只回退 `unmapNotify` 一处改动的 kwm 对照暂存区的 kwm，带合成器、探针采样屏幕像素）：旧逻辑「刚映射即撤回」后窗口仍映射在框架内、屏幕残留窗口画面，「最小化态撤回」撤不出框架；新逻辑两种情形都退回根窗、屏幕干净。提交后为它补的回归用例 `t_kwm_withdraw_synthetic`（4 项检查）在安装树上单独运行通过——上面的 659/659 是补入这条之前跑的，回归电池现为 663 项。
- **文档同步**：AGENTS.md（§1 目标 4 的帮助正文与 TQt 自带文字、§3 目录表、§4 依赖与 strace、§5 界面文字交付方式与 Qt1→TQt3 的三处语义差异、§7 路线图）、README.md（构建标志、帮助正文、语言包内容、测试）、tests/README.md（第五道门禁、界面巡检工具、新探针、新不变量）、tqt3-patches/README.md（补丁 012、013）、debian/changelog（1.2.0~rc1-13）。
- **留给人工验收**：kcheckpass 用**正确**密码解锁——需要真实口令，自动化只验证了「错误密码被拒绝」与「找的是 /etc/pam.d/kde1」。

## 2026-12-06（提交前整理：清除 5 个孤儿备份文件）

- **清除上游遗留的孤儿备份**：kdeutils 的 kcalc、kedit、kfloppy、kljettool、knotes 下各有一个 `Makefile.in.orig`——1999 年源码包里就带着的补丁备份，对应的 `Makefile.in` 早已不在，构建（CMake）与文档都不引用；从版本库移除。
- **一并核对**：被跟踪的其余文件里没有别的备份文件、目标文件或编辑器残留（`configure.old`、各语言的 `.gmo` 等都是上游源码树的原有内容）；此前几个提交改动的 377 个文件没有 CRLF。

## 2026-12-06（第三十一批：稳定性与流畅性全面排查第四批——kdeutils 全模块 + kdegraphics 遗留项 + kdegames / kdetoys + 三处只有上机才能发现的缺陷 + 语义扫描第 11 条规则）

- **用户诉求**：依据 ai-code-testing 全面排查代码问题，重点是稳定性和流畅性。本批把上一轮审计遗留的疑点清完：kdeutils 全部应用（kwrite、kedit、klipper、knotes、klpq、kcalc、karm、kfloppy、khexdit、kpm、ktop）、kdegraphics 的遗留项（kghostview、kview、kdvi、kfax），以及此前没有审完的 kdegames 与 kdetoys。
- **排查与修复的方法与规模**：四路子代理并行做模式驱动审查（缓冲区边界、悬空指针与二次释放、遍历中删除、TQString 临时对象的指针逃逸、按字节处理中文、外部命令拼接、保存不查结果），只做代码审查与编译验证；主进程逐模块装进暂存区做界面验证，并为上机能验证的修复各配一条回归用例。
- **kwrite**：① 查找 / 替换把 TQString 的 UTF-16 码元数当字节长度用（文档按 UTF-8 字节存）——查找「中文」只落到半个汉字上，替换时按 2 字节删、按 2 字节写，正文被改坏；② 从 kwrite 复制出去的中文是乱码：`text()` / `markedText()` / `currentWord()` 逐字节往 TQString 里写，每个 UTF-8 字节成一个 Latin-1 字符（子代理只核对了字节、没上界面看，是主进程写回归用例时发现的）；③ 保存不核对写入——`IO_Truncate` 已把文件截成 0，磁盘满或配额超限时照样报「已写入」并清掉修改标记；④ 选区里没有一行带前导空白时「减少缩进」解引用空指针；⑤ 查找缓冲三处泄漏、`new[]` 配 `delete`；⑥ 三处 `sprintf` 写 8 字节缓冲；⑦ 松开鼠标时 `killTimer(0)` 把光标闪烁定时器一并杀掉。
- **kedit**：① 折行按字节找断点、按字节估列数，中文段落被过早折断；② 「跳至行数」从不生效（`show()` 之后立刻读结果，TQt3 的 `show()` 不阻塞）；③ 发邮件与打印把主题 / 收件人 / 文件名拼进 shell 命令（`popen` / `system`），改经 KProcess 传参数，邮件改异步；④ 中转文件由固定的 `/tmp/kedit<秒数>` 改为私有临时目录；⑤ 载入文件漏关描述符、`mmap` 不查返回值、命名管道会卡死在 `open`；⑥ URL 对话框返回悬空指针。
- **klipper / knotes / klpq**：klipper 的历史菜单选任何一条都不生效（条目标识是负数、字典键按绝对值存，对不上），淘汰的条目永久留在字典里，带会话恢复启动即空指针；knotes 空名重命名后便笺再也存不上、两处遍历中删闹钟漏项并泄漏、pid 文件损坏时向不相干的进程发 SIGUSR1、保存与闹钟文件写入不查结果、默认宽高取 0 时新建的便笺看不见；klpq 的队列输出含中文时乱码、三处 `system()` 改 KProcess、每次刷新泄漏整表行对象、置顶命令的两个参数被连成一个。
- **kcalc / karm / kfloppy / khexdit / kpm / ktop**：kcalc 栈满时返回数组之后的地址并改写相邻状态、定点显示 `sprintf` 冲出 51 字节缓冲、Inv+Int 读未初始化值、三角函数误报出错；karm / khexdit 的「取文本」函数返回悬空指针（任务名乱码）；kfloppy 不检查格式化命令的退出码、中止后泄漏进程对象、容量常量有误；khexdit 鼠标点到数据区下方空白时光标落到数据之外、同一窗口再开文件时旧缓冲不释放、读不到字节时死循环；kpm / ktop 解析 `/proc` 不查返回值——用户列在现代内核上必然是垃圾值、内核线程的内存列是随机数、`/proc/meminfo` 按七行固定格式取值导致缓冲与缓存恒为 0。
- **kghostview**：文件在查看期间被改写后，页表高亮与画面错位；不分页的文档按 Ctrl+G 照常弹对话框并越界读；打印按页标签取下标（罗马数字页签得到 -1）；`%%Pages: -1` 即退出；`%%Page:` 没有标签时空指针；`%%Begin…` 嵌套两万层直接段错误；**PDF 分页显示**——Debian 12 的 ghostscript 10 缺省 `-dSAFER`，pdf2dsc 被拒，所有 PDF 都转不出页表，放行文件读取后页表与翻页恢复（实测两页 PDF 页表、翻页、渲染正常）；新增 PDF 选页打印（经 ps2write）；报错框里的硬编码英文改走翻译。
- **kdvi / kfax 报错中文化**：kdvi 的 41 条、kfax 的 10 条 C 层报错（「Not all pixel files were found」等）经 C 层翻译钩子接到翻译目录，报错框里显示中文。
- **kdetoys**：kodo 每 10 毫秒轮询一次指针位置（每秒 100 次必须等服务器应答的往返请求，常驻的 CPU 占用，还拖累同会话），改 50 毫秒、去掉空转的速度定时器，显示值没变不重画；配置里的单位下标不查范围，被改坏后每次启动都段错误；kworldwatch 的标注输入框返回悬空指针（标注文字开头是乱码）、春分瞬间的昼夜表写到堆块头、旗标个数被写坏时启动卡死；kodo 的两条译文原是葡萄牙语。kmoon 通读无缺陷。
- **kdegames（15 个游戏 102 处，分六组逐文件通读）**：kasteroids 的精灵库在 `-O2` 下空指针排序段错误、幽灵子弹、满员路径的堆越界；kpat 点空牌堆栈溢出、拖动中切玩法的释放后使用、重开后 Undo 丢牌；kmahjongg 的「Help me」越界读与真彩背景图错乱；ksirtet 多人客户端一连即崩（`gethostbyaddr` 长度传错）、名字切半个汉字、SIGPIPE 杀进程、报错框一闪即逝；kabalone 每步越界写静态区、着法表为空时除零；kreversi 读档不校验致越界、名人堂 `sscanf` 栈溢出；ksnake 配置不夹范围致启动段错误、撒苹果空格不足死循环、高分表野指针；kshisen / ksame / kblackbox / kmines / konquest 的下标越界、未初始化、`sscanf` 不查返回值、`show()` 该是 `exec()` 等一并修复。**ksnake 的高分文件挪到用户目录**（原在系统目录、属于 root，普通用户写不进去，破的纪录一退出就丢；系统里那份只在头一次当底稿拷过去）。几处行为回到设计意图：konquest 的战斗掷点不再恒为 0、kblackbox 的 Done 结果框会显示、kreversi「停止思考」后「继续」可用、kmines 破纪录后不输名字关框则不记这条成绩、kshisen / kreversi 退出改在事件循环返回后释放；kasteroids 的音效开关原先根本不起作用，现在生效、缺省仍为开（与原先的实际行为一致）。
- **实测才暴露的三处**：① 子代理在 kedit 的载入函数里写 `close(fdesc)` 关描述符——那是 TQWidget 派生类的成员函数，裸写解析到 `TQWidget::close(bool alsoDelete)`，等于关窗并删除自己，**打开任何文件必段错误**；冒烟巡检不带参数启动所以一直是「存活」。改 `::close(fdesc)`。② kwrite 复制乱码（见上）。③ 沙箱的 lpr 桩用不带引号的 `cat $files`，文件名带空格时作业落成 0 字节（桩自身的毛病，会掩盖被测程序的打印缺陷），改逐个带引号追加。
- **门禁与回归电池**：① 语义扫描新增 **R11**——QWidget 派生类的成员函数里不出现裸写的 `close(fd)`；类归属按全仓 `class` 定义连同 `tqt3/` 头文件的继承链判定（项目里的类名写 `QFoo`、TQt 头文件里写 `TQFoo`，当成同一个节点），`close(TRUE)` 这类有意关窗不报；上例①就是这条规则的由来。② 豁免表登记 1 处误报（klpq 拼接 lpq 原始字节的 `QCString::data() + 偏移`）。③ 新增 6 个用例：`t_kwrite_replace_utf8`（中文替换、复制出来是原样的 UTF-8、粘贴往返；先红后绿——退回旧语义后正文被改成乱码字符）、`t_klipper_history`（历史菜单选谁剪贴板变成谁）、`t_apps_open_file`（kedit / kwrite1 / khexdit / kghostview1 / kview1 / kpaint1 带文件启动必须存活并建出窗口——kedit 的回归就是它抓的模型）、`t_kedit_goto_print`（跳至行数落到输入的那一行；带空格和中文的文件名打印出的作业与文件逐字节相同）、`t_games_quit`（kdegames 的 14 个游戏与 kodo、kworldwatch 经窗口管理器关窗、Ctrl+Q 两条路径都必须正常退出且退出码为 0——不能用 xdotool windowclose，那是直接销毁窗口而不是关闭请求）。④ `t_kfm_ipc_header` 的复制判定改为等到内容一致：复制由 kioslave 异步执行，目标文件先建出来、内容随后才写完，文件一出现就比内容在负载高时会读到半截（rc1-11 安装树终验 405/406 的那一项，单独重跑 17 次全过）。⑤ `t_ark_extract` 等查看器窗口出现改为最多 6 秒。⑥ 章程 §5 增「窗口部件成员函数里的同名系统调用必须带作用域」一条。
- **验证**：三道静态门禁通过（翻译 579 个源文件、7555 条字符串，缺译文 0；语义扫描 82 处全部已甄别豁免、未豁免 0，新规则 R11 全仓零命中；信号 / 槽名核对通过）；回归电池 450 项（本批新增 6 个用例共 44 项检查）在暂存区上 450/450 通过；冒烟巡检 93 项通过；kghostview 打开两页 PDF 实测页表、翻页与渲染正常；kedit 的「跳至行数」与带空格、中文文件名的打印实测正常。
- **已知未动**：帮助正文约 420 页仍为英文；knotes 的发邮件 / 打印仍把文本代入用户自配的 shell 模板后 `popen`（自伤型，要修得重新设计命令模板）、闹钟到期处理里两次 `sleep(1)` 阻塞整个进程 2 秒；kwrite 保存失败后文件仍是截断状态（没有先写临时文件再改名）；kab 的数据库路径配置在 kdelibs 里未动；kedit 的邮件 / 打印命令改经 KProcess 后，依赖 shell 语法（管道、重定向、`~` 展开）的用户自配命令不再可用；kdegames 各游戏内部的修复做了编译、冒烟巡检与退出路径验证，子代理列出的对局场景（kasteroids 连发子弹掉头、kabalone 电脑思考时悔棋、kreversi 思考中存读档、ksirtet 联机等）没有逐个实测；ksirtet 的多人协议本身脆弱（一条消息一次 read、名字受协议字段所限）、各游戏姓名字段的存储上限仍是 1999 年的定长格式、ksame 四处以译文作 `sprintf` 格式串、kreversi 与 konquest 各有一个没送翻译的框标题、kmines 计时超过 99:59 数码管错乱；上一批遗留：kcheckpass 的 PAM 服务名、应用包捆绑全部语言的 .mo、kcmkpanel 分组框标题被裁、TQt3 未带加固编译标志且关闭 XRandr；Xwayland 兼容验证延后。

## 2026-12-06（第三十批：稳定性与流畅性全面排查第三批——kdegraphics 与 kdeutils 两模块的崩溃、越界与外部命令修复 + kdvi「打开文档即退出」根治 + 回归电池与打包脚本补强 + rc1-11）

- **用户诉求**：依据 ai-code-testing 全面排查代码问题，重点是稳定性和流畅性。本批覆盖 kdegraphics（kdvi、kfax、kiconedit、kpaint、kghostview、kview、kfract）与 kdeutils（ark、kcalc、kedit、khexdit、knotes）。
- **排查与修复的方法与规模**：三个子代理并行做模式驱动审查（缓冲区边界、悬空指针与二次释放、递归爆栈、外部命令拼装、可预测的临时文件名、保存流程不查结果），中途被每周额度上限打断，留下 50 个未经编译的文件；主进程逐个修通编译与链接，补做一批小而高价值的崩溃修复，并给每个崩溃级修复配「先红后绿」的回归用例。
- **kdvi（kdegraphics/kdvi）**：① **打开任何 DVI 都不建窗口、不留提示即退出**——`initDVI` 把程序名写死成 `xdvi` 交给 kpathsea 定位程序目录，现代 kpathsea 找不到这个文件就 `exit(1)`（1999 年的 kpathsea 3.x 只把它当名字用）；改传本程序的真实路径（argv[0]，裸名字按 PATH 解析，都解析不到退到 `/proc/self/exe`）。② **缺字体报错后一改缩放即崩溃**——字体结构只清零一部分，字体文件缺失时 glyph / maxchar 是垃圾值却被当成「已加载」遍历；结构体整体清零，`FONT_LOADED` 改到字体文件打开之后才升，空字形 / 宏数组不遍历。③ **字体文件损坏、读到一半到文件尾时无声 `exit(1)`**——界面 `setjmp` 生效期间致命错误改跳回界面弹报错框（守卫对象管理标志）；同一文件同一条错误只弹一次框，框开着时重入不再嵌套弹框（原来每重画一次弹一个）。④ 零页 DVI 写 `page_offset[-1]`；PK 字形索引的字符码当下标、压缩数无限递归、位图越界；GF 结尾标志死循环、宽高不校验；`\special` 负长度与超过 1 MiB。⑤「转到页」对话框 `show()` 改 `exec()`（栈上对话框立即返回）；新建窗口去执行的程序名 `kdvi` 改 `kdvi1`。手造测试用 DVI 时对照 Knuth 的 tex.web 核对了后导区定义（`post_post q[4] i[1]` 之后直接是至少 4 个 223，`s` / `t` 各 2 字节）。
- **kfax**：安装帮助页依赖的 kfax.tif 与 kfaxlogo.xpm；选项里的横向 / 翻转按选项赋方向位（原来只置位不清位，关不掉）；多条带 TIFF 某条带读不全时释放位图后页节点指针置空（原来再释放一次）；TIFF 目录链成环检测（原来无限加页）、StripByteCounts 先于 StripOffsets 出现时空指针写、分辨率分母为 0 的除零、条带数异常与分配失败的处理、条带缓冲区最小 16 字节（原来堆下溢）；游程缓冲区加边界（写满并入最后一格、二维解码的直接写入与参考行回退有界）；单个游程最多到行尾、空游程不再无限读（原来按 65535 像素的游程写穿位图）；`xmalloc` / `NewImage` 改 size_t、不再死循环、位图尺寸校验。
- **kiconedit**：粘贴判空（剪贴板里没有图像时空指针解引用）并补 `clipboard()->image()` 回退；洪水填充由递归改显式栈并置已修改；保存按目标扩展名选格式（原来恒写 XPM）、`save` / `saveAs` 返回成败、另存为与打开对话框补 PNG / BMP；`copyFile` 截断写并核对读写字节数与 flush；每个窗口一份 KAccel（原来全部窗口共用第一个窗口创建的那份：别的窗口里 Ctrl+C / Ctrl+V 本来就不工作，第一个窗口一关其余窗口退出时还去写已释放的对象）、新增 `maybeSave`（新建 / 打开 / 最近文件 / 退出前问未保存改动）、保存失败时不关窗；崩溃恢复处理器不再在信号处理里 delete 窗口。
- **kpaint**：`setDepth` 不再把栈上临时图的指针发出去；剪切按正确的源矩形填充并标记已修改；析构释放像素图 / 缩放缓冲 / 变换矩阵；调色板控件在非 8 位色图时释放并置空、多处判空；另存为把 URL 转本地路径并检查保存结果，未命名时转另存为、成功才清已修改，新建 / 打开前先问未保存改动；JPEG 标可写、补 PNG / TIFF；**文字工具按字符处理按键**（可以输中文、退格按字符删），落图与选区坐标按缩放换算，选区夹到图像范围。
- **ark**：进程层自建管道并以 close-on-exec 检测 exec 失败，新增取退出状态与 `runOk()`；`runWithProgress`（边读边更新进度、事件循环不冻、可取消）与 `runToFile`（输出写文件并查三处成败）取代阻塞读取；**成员名一律作为独立参数交给外部程序**（`--` 之后、`--no-wildcards`）——归档里一个名叫 `--to-command=sh` 的成员，在列表里点上去 tar 就把它当成选项，把整个归档的内容灌给 sh 执行；tar 压缩程序表补全（纯 .tar、.tbz、.lzo / .tzo、.Z 读用 gzip），列表用 `LC_ALL=C` 与字面引用并逐字段解析；回写归档改「同目录临时文件 + rename」，失败不动原归档；zip 的解包成员名转义通配符、删除与加文件检查退出码；lha / ar 的 `openArch` 如实返回并关管道；临时目录改 `mkdtemp`（原先是 `/tmp/ark.<进程号>`，别的用户可以抢先建它），`mkdir` / `rm` 不再经 `system()`；解压缩对话框取目标路径的原实现返回临时 `TQString` 的内部指针，改按值返回，目标目录按 UTF-8 字节交给 `mkdir`。
- **其余小项**：khexdit——`HexData` 的读写不查下标（空文档的缓冲区是空指针，敲一个十六进制键即段错误；末行连按翻页越界写堆）；kcalc——参数循环多走一轮读到 `argv[argc]`（带参数启动即段错误）、粘贴取临时对象的 `latin1()` 指针、`strcat` 改有界追加；kghostview——没打开文档时按 Ctrl+P 空指针解引用、扫描失败后 `applyViewChanges` 判空、临时文件名改 `mkstemp`、PDF 与 gzip 压缩的 PostScript 改 `fork` / `execvp`（原来 `system()` 执行拼出来的命令行）；kview——没打开图像时另存为 / 复制崩溃、format 为空时一律按 BMP 写而不看扩展名；kfract——24 处 `sprintf` 改 `snprintf`；kedit——保存按 UTF-8 字节写并核对写入结果，关闭后查 IO 状态（失败则备份换回、返回错误，不再把文档标成未修改）；knotes——闹钟到期的条目先收集再处理（遍历中删除即崩溃）。
- **回归电池（tests/gui/regression.py，新增 3 个用例、回归共 406 项）**：`t_app_crash_guards`（khexdit 空文档敲键与连按翻页、`kcalc1 x`、kghostview 无文档 Ctrl+P、kiconedit 粘贴纯文本——程序必须活着且窗口还在）、`t_kdvi_missing_font`（按 tex.web 的格式手造一个缺字体的最小 DVI：kdvi 建出窗口并存活，回车关掉报错框后按 `-` / `+` 缩放、改窗口大小仍存活，stderr 无 kpathsea 致命报错）、`t_ark_extract`（含中文文件名的 tar.gz：「选中的文件」只落下选中项且内容正确，「全部文件」解到含中文和空格的新目录内容齐全，正常退出后 /tmp 不留临时目录）。**先红后绿**：把对应文件退回本批之前重编——khexdit 敲键即死、`kcalc1 x` 退出码 139、kghostview Ctrl+P 即死、kiconedit Ctrl+V 即死（5 项失败）；kdvi 退出码 1 且无窗口（3 项失败）；只退回字体结构的修复时缩放一步即死（2 项失败）；恢复修复后这 12 项全过。另修两处测试自身的缺陷：`xclip` 的常驻子进程继承本进程的输出，把输出接在管道上的调用方会一直等它（改指向 DEVNULL）。
- **打包与文档**：`package.sh` 的包版本原先写死一份（停在 rc1-9），与 `debian/changelog`（rc1-10）各说各话——改以 `debian/changelog` 首条为唯一出处，`dpkg-buildpackage` 与直接打包由此同版本；出包前清空 `dist/deb`、`dist/src`（原来只往里放，重新打包后两个修订号的包并排躺着）；kde1-utils 推荐 `zip` / `unzip`、建议 `binutils` / `lhasa` / `lzop` / `ncompress`（ark 各归档格式调用的外部程序，`debian/control` 与 `package.sh` 同一份）；README 增「归档工具 ark 与 DVI 查看器 kdvi」一节，`tests/README.md` 增三条不变量与两条运行注意事项；本批新增的诊断日志按章程用中文；包版本 `1.2.0~rc1-11`。
- **验证**：三道静态门禁通过（翻译 579 个源文件、7535 条字符串，缺译文 0）；回归 400/400 通过（新增 kdvi 修复后的一次全量）；冒烟 93 项通过。验证中发现并记入 `tests/README.md` 的顺序问题：冒烟的随机交互会关掉会话恢复出来的终端，同一个会话里先冒烟后回归时 `t_session_restore` 与 `t_panel_tasks` 会误报，新起会话复跑 37/37 通过。
- **已知未动**：帮助正文约 420 页仍为英文；kdvi、kfax 的 C 层报错串（「Not all pixel files were found」等）不经 i18n、仍是英文；装了 TeX Live 之后 kdvi 显示正文的效果未验证（本机没有 TeX）；审计清单里本批未触及的项——kedit 自动换行按字节断点与外部命令拼接、kcalc 两项、karm、kfloppy、kfontmanager、kab、khexdit 鼠标松键越界、kghostview 翻页错位与 PDF 选页、kwrite 替换 / 复制 / 保存、knotes 多项、klipper 历史菜单、klpq、kpm / ktop 的 /proc 解析、kdetoys 的 kodo 轮询、kdegames 其余；上一批遗留：kcheckpass 的 PAM 服务名、应用包捆绑全部语言的 .mo、kcmkpanel 分组框标题被裁、TQt3 未带加固编译标志且关闭 XRandr；Xwayland 兼容验证延后。

## 2026-12-06（第二十九批：稳定性与流畅性全面排查第二批——kdebase 的 kwm / kvt / kfm 族与 kdenetwork 61 项修复 + kvt 逐格对齐渲染 + 翻译门禁堵漏与补译 + 打包依赖声明）

- **用户诉求**：依据 ai-code-testing 全面排查代码问题，重点是稳定性和流畅性。本批覆盖 kdebase 的 kwm 族（kwm、kcompmgr、kbgndwm、kaudio、krootwm）、kvt、kfm 族（kfm、kioslave、新内核容器）、kdehelp、kfind、控制中心的显示与音效、kspectacle，以及整个 kdenetwork；kdelibs 的 26 项见第二十八批，kdegraphics / kdeutils / kdetoys 另立条目。
- **排查与修复的方法与规模**：AI 逐模块通读并做模式驱动审查（缓冲区边界、悬空指针、阻塞等待、UTF-8 字节与字符混用、外部命令拼接），产出疑似缺陷清单 → 逐条自我证伪 → 修复 → 独立对抗评审（结论：修复成立，1 项阻断已修）→ 每个崩溃级 / 数据损坏级修复配永久回归用例并先红后绿（新增用例在修复前的二进制上 31 项失败，修复后全过）。共 61 处修复：kwm 族 12、kvt 8、kfm 族 17、kdenetwork 24；另 6 项经评估暂缓。
- **kwm / 桌面族**：Alt+Tab 切换途中目标窗口被销毁后的悬空指针；向 X 服务端抓取失败后的重试；合成器、桌面背景、事件音效的 OSS 路径、桌面右键菜单与截图工具的空指针、越界与错误路径（回归用例 `t_kwm_alttab_destroy`、`t_kwm_grab_retry`、`t_kspectacle_idle`）。
- **kfm 族**：桌面/模板目录入口的 Exec 为空时不崩溃、Exec 里的占位符展开、kfm 与 kfmclient / kioslave 之间消息的头部长度校验、只读目录下的操作、WebKit 新内核下关窗后 kfm 存活且网页视图进程随之退出（`t_kfm_exec_blank`、`t_kfm_exec_placeholders`、`t_kfm_ipc_header`、`t_kioslave_ro_dir`、`t_kfm_webengine`）。
- **kvt 的 8 项**：粘贴空选区、粘贴大量文本不卡死、窗口底部余量带内的鼠标选区越界（ASan：heap-buffer-overflow）、半个转义序列不再冻结界面（原来程序停在 `ESC G T 1;2;3;4;999` 上要冻 17 分钟）、四字节字符占两格、Linux 控制台配色下粗体亮色画成黑色（`t_kvt_paste_empty`、`t_kvt_paste_flood`、`t_kvt_slack_band`、`t_kvt_parser_noblock`、`t_kvt_astral`、`t_kvt_linux_bold`）。
- **kvt 逐格对齐渲染（kdebase/kvt/screen.c、xsetup.c、command.c）**：终端模糊测试 24 份语料 1 份失败，顺藤查出四个用户可见的缺陷——① ncurses 类全屏程序（aptitude、htop、mc 的边框）用的 DEC 特殊图形字符集在 Xft 字体下没有字形，框线全是缺字符方框；② 制表符与「…」「—」「“”」这类字符，中文字体把它们画成两格宽而宽度模型按 1 列算，原实现又把一段窄字符整串交给 Xft 紧排，每过一个这种字符后面的字就右移一格（中文正文、乱码文件名、`tree` 一类工具的输出都会错位）；③ 替换符 U+FFFD 没有字形，缺字符方框画到最后一列时越过网格，落进不属于任何格子的余量带，之后 reset、clear 都擦不掉；④ 缓冲区末尾留着半个 ESC 时，紧接的 reset（ESC c）被当成「ESC + ESC」丢了第二个 ESC，整个 reset 丢失。修法：DEC 图形字符换成 Unicode 等价字符；制表符、方块元素与扫描线不用字体画，直接用 Xlib 画满整格（上下左右与邻格无缝，方向表对照 Unicode 名称逐字核验 125 个字符）；每个窄字符落在自己的格子起点上，主字体画不成单格宽的（「…」「“」、希腊字母、替换符）改用拉丁等宽字体——中文系统上 fontconfig 的泛型名「monospace」固定解析到中文字体，所以要从它的候选列表里逐个打开、取第一个把「“」画成单格宽的；字形一律裁进格子；整屏擦除后强制全量重画；「ESC ESC」按「前一个序列作废、重新起序列」解析。回归用例 `t_kvt_grid_render`（11 项断言，修复前 6 项失败）；终端模糊测试 24 份语料全部通过（残留像素 932 → 0）。
- **kdenetwork 要点**：kmail / krn——邮件与消息的读写一律按 UTF-8 字节数（原把字节缓存 TQCString 的字节数当字符数用，中文被截在字符中间）；PGP 子进程的 `waitpid(0, …)` 等的是任意子进程，改按 pid 等待，写 stdin 补 EINTR 重试；`setProtocol` 里的 `||` 恒真导致设置协议永远失败；打开链接与附件改用 KProcess 传参，不再 `system()` 拼接。kbiff——命令串按无符号字节扫描（中文字节不再被当成负值）、引号未闭合时的越界、连接阶段的有界等待与收发超时。kfinger——输出缓冲封顶、Talk 改 KProcess。knu——固定 256 行缓冲的越界防护。korn——后台执行改 KProcess。ksirc——首次能正常使用：IRC 引擎 dsirc 随包安装（迁移 CMake 时漏掉，没装则 perl 立即退出）；去掉 Perl 4 时代的 getopts.pl；中英文混排的输出先按字节重组行、再解码（原实现按读块解码，跨块的汉字碎成替换符）；昵称与频道名不再被打成「?」；控制接口 puke 的十余处 TQt3 迁移缺陷（指向临时串的悬垂指针、基类、无默认构造、Qt1 的数值旗标）。kwrite——「再次查找」在未搜索过时的空指针崩溃。
- **翻译门禁堵漏与补译（tests/static/i18n_coverage.py、known_issues_i18n.txt、各 po）**：① 属于可执行目标的源文件改按程序运行时真实加载的目录核对（从 CMake 取目标，目录名取 KApplication / KControlApplication 构造函数的第三个参数，以 1 结尾的改名二进制回落到原名）。原实现一律按「与哪个 .pot 的 msgid 重合最多」归类，会被通用词带偏：kpmdocked 被 Exit / Error / Options 带进 ark 域，7 条英文界面串被算成已翻译。同一类假通过共 41 条——kcmkonsole 22、kpmdocked 9、kfmexec 5、kfmwarn 2（这四个程序自 1999 年起没有任何语言的翻译），外加 4 条损坏 / 缺失的条目与 kpm 关于框。② kpm 的 `TRANS` 宏纳入提取关键字（kpm 的 100 条界面串此前从未被核对）。③ 新增两条规则：译文与英文原文一字不差的条目不算已翻译，除非在豁免表登记为中英同形并写明理由（kpm 的关于框、16 个屏幕保护程序名就这样混在「已翻译」里）；译文里出现替换符 U+FFFD 直接判损坏。豁免表的键统一为去首尾空白的源串——旧登记里的换行写成了双重转义、以「#」开头的键被当成注释，这些条目此前永远匹配不上。④ 新建 4 个翻译目录共 38 条（kcmkonsole 22、kfmexec 5、kfmwarn 2、kpmdocked 9，并补 .pot 模板与构建登记）；修正 8 条（Hölzer、Flídr、Jörg、You´re 等 msgid，kdvi 里一条错放的斯洛伐克语译文）；照抄英文的条目逐条审校：补译 38 条（屏幕保护程序名、牌局名、Base64、「未命名」等），101 条登记为中英同形（其中 12 条是新规则启用后接着揪出的作者与版权行、日期格式串、键名、字符集名）；kfax 的 11 个纸张名补译。⑤ 源码里 5 处被历史转码破坏的字符串按其余语言译文与 .pot 还原（kfind、kppp、karchie、kmail 关于框里的人名与撇号、kpm 的版权符）。结果：579 个源文件、7535 条字符串，门禁退出码 0。
- **打包依赖声明（debian/control 与 package.sh 同一份）**：kde1-network 依赖 perl-base（ksirc 的引擎是 perl 脚本），建议 ppp、mail-transport-agent、ping / traceroute / host / finger 对应的包；kde1-graphics 推荐 ghostscript（kghostview 靠它渲染）；kde1-utils 推荐 cups-bsd（klpq 用它的 lpq / lprm）。`package.sh` 生成控制文件时推荐为空不再输出空字段。
- **验证**：三道静态门禁通过；回归电池 388 项（本批新增 17 项）在暂存区上通过——一次全量运行 387/388，失败的 `t_desktop_switch`「kcalc 已被拖到与 xterm 重叠的位置」随后单独复跑三次均 9/9 通过，判为偶发；终端模糊测试 24 份语料全部通过；冒烟巡检 93 项通过。带 AddressSanitizer 的终端模糊测试（200 份语料，无内存错误）是在终端渲染重写之前跑的，重写之后的 ASan 结果随下一批的全量验证补跑。
- **已知未动**：帮助浏览器里约 420 页英文帮助正文仍为英文；kcheckpass 的 PAM 服务名仍是 system-auth（需要 /etc/pam.d/kde1）；应用包仍捆绑全部语言的 .mo，而 kde1-l10n-* 语言包只收核心模块的译文；控制中心「面板」设置的分组框标题被裁切（1999 年的布局）；TQt3 走自己的 configure，不带 Debian 的加固标志，且关闭了 XRandr。

## 2026-11-29（第二十八批：托盘按 StatusNotifierItem 规范重做 + 面板任务选项 + 对抗复审两处修正 + kdelibs 26 项稳定性修复 + 构建/打包脚本与测试体系复核修复 + kwrite1「再次查找」段错误 + build.sh 头文件内容戳）

- **用户诉求**：① 现代应用的托盘图标在 KDE 1 面板上根本不出现——zcode、workbuddy 这类 Electron 应用与 fcitx5 5.x 走 StatusNotifierItem/DBus，1999 年的托盘只认 XEmbed/KWM_DOCKWINDOW，且托盘宽度写死约 84 像素只放得下 3 个图标；② 「面板无法显示运行的任务信息，目前只能靠独立的任务栏显示」——要一个选项放进面板设置。
- **托盘（kdebase/kpanel/snitray.*，按 SNI / StatusNotifierWatcher / dbusmenu 规范重写）**：kpanel 同时持有 `org.kde.StatusNotifierWatcher` 与 `org.freedesktop.StatusNotifierWatcher` 两个总线名，一份对象实现两套同名接口（Register/Unregister Item、Register/Unregister Host、三个属性、PropertiesChanged）——既是 watcher 也是 host，现代指示器直接注册显示。条目按（服务名, 对象路径）+ 属主唯一名跟踪，应答按序号路由、超时清扫；全部 DBus 调用异步、无轮询（QSocketNotifier 驱动，去掉 100ms 定时器）；属性先 GetAll 失败再逐项 Get，逐项类型校验；像素图成块读取、整数倍预缩再平滑缩放、合成面板底色并缓存；Passive / Active / NeedsAttention 三态 + Overlay、全部 item 信号订阅；工具提示；左/中/右键与滚轮映射到 Activate / SecondaryActivate / ContextMenu / Scroll；菜单经 dbusmenu 全异步生成（AboutToShow → GetLayout → popup，惰性子菜单按需拉取，Event 回发，UnknownMethod 时切 org.kde.dbusmenu）。布局：右侧区段（手柄/时钟/托盘）收敛为唯一公式 `layoutRightSection()` 并随分辨率重算；托盘宽度随条目数变化，超过面板长度 40% 时格子 24 → 16 像素，再放不下的进「^」溢出按钮（弹出面板；外点、Esc 关闭，点项即 Activate）；XEmbed 客户端 DestroyNotify 回收槽位，`prepareForSwallowing` 改为有界等待。新增界面串 `Show hidden icons → 显示隐藏的图标`（溢出按钮工具提示，与 KDE6 plasma-workspace 同词）。排障开关 `KDE1_SNI_TRACE=1` 把注册/属性请求/应答路由写进会话日志（沙箱 `K1T_SNI_TRACE=1` 透传）。
- **面板任务（配置键 `[kpanel] ShowTasksInPanel`，"on"/"off"，缺省 off、行为与 1999 年一致）**：控制中心 → 设置 → 应用程序 → 面板 → 「面板」页「任务栏」组新增复选框「在面板中显示任务(&S)」与一段说明（与任务栏位置互不影响；不想再要独立任务栏就把位置设为「隐藏」），沿用「应用 → kpanel:restart」。打开后每个窗口在独立任务栏按钮之外再建一个 `myTaskButton` 镜像按钮直接挂在主面板上（互指 `k1_peer`），窗口增删改/激活/图标变化两处同步；活动态由单一静态指针改为每按钮自记（`k1_active`）；左/右键处理抽成按按钮指针的 `taskButtonClicked/Pressed`，面板按钮经 `sender()` 复用同一套逻辑，右键操作菜单按面板朝向弹出。`layoutPanelTasks()`：起点取启动器末端、终点直接读 `layoutRightSection/layoutDockArea` 排好的托盘左缘（不另写公式），按钮等宽 = 可用宽度/任务数、上限为字体度量的自然宽度、下限只显示图标，放不下的进条末「更多任务」按钮（列表只列被收起的任务，选中即激活）；竖直面板只显示图标。译文依据 l10n.kde.org 术语词典（Tasks→任务、Taskbar→任务栏、in the panel→在面板中、application launcher→应用程序启动器、More→更多）；kcmkpanel 的 `Taskbar` 组标题由「任务条」改为 KDE6 的「任务栏」。
- **顺带：kpanel 桌面数组越界与右键菜单贯穿**：按桌面号索引的 `panelHidden` / `panelHiddenLeft` / `doGeometry_called` 原为 8+1 项，而 kwm 允许到 32 个桌面——多于 8 个时写越界踩进相邻成员（面板隐藏态在桌面间串台），第 9 个桌面起拿不到面板占用的工作区；现按 `K1_MAX_DESKTOPS+1`（32）开、桌面号经 `k1_desktop_slot()` 夹进范围，写死的 `i<=8` 循环改为走到上限/实际桌面数（沙箱 12 桌面实测：12 个按钮、切到桌面 12 面板仍在）。任务按钮右键菜单「关闭」分支缺 `break` 贯穿到「粘滞」——补上。
- **排查与修复的方法与规模**（依据 ai-code-testing：机器化测试为主、独立对抗评审、每个修复配验证）：新功能与三份「疑似缺陷清单」（kdelibs / 构建打包脚本 / 测试体系与维护工具）并行开工，清单逐条读码并在沙箱或临时目录复现后才动手，与事实不符的驳回并写明理由。① 先写测试再交付：托盘与面板任务各配一组回归（`t_sni_tray`、`t_panel_tasks`），断言不变量而不是截图；每条修复都有「未修版可复现失败 → 修后通过」的记录（kdelibs 用临时测试程序（47 项 + fork / accel / kfm 三组），kimgio 用畸形样本 36 项，脚本的每处改动提取成片段单测）。② 独立对抗评审：两个功能交付后由另一代理按规范逐项核对，抓到两处已复现的正确性缺陷——(a) 菜单会话销毁时不摘除指向它的待处理调用，malloc 地址复用后旧会话的应答被错路由进新会话，连点两次右键菜单条目翻倍（`snitray.cpp`）；(b) 任务挤满时每按钮 +1 间距连最后一个也算，末按钮压住托盘 1..n−1 像素（`layout.C`）。修法：(a) 待处理菜单调用改按单调递增的会话代号归属（`SNIMenuSession::gen` / `SNIPending::menuGen`），新增 `dropMenuPendings` / `destroyMenuSession`，6 处会话销毁点（含 `menuReply` 两处回退）统一走它，`menuReply` 做 findRef + 代号双校验；(b) `w = (avail − (n−1)) / n`（竖直同理），任何任务数下任务条末端 ≤ 托盘左缘。回归：`t_sni_tray` ④b（慢应答 600ms + 同格子连点两次右键；先让 15 个慢会话排空分配器使地址复用确定化；判据 AboutToShow×2 / GetLayout:0:-1×1 / 菜单高度 = 单击参照 / Event 序列 [1,6,7]）、`t_panel_tasks` ②b（长标题 K∈{1,2,5,7,9}，经 X 几何取 dock_area，末端 ≤ dock.x，K=7/9 核对落在填满区间）+ ③「更多」按钮末端。红绿验证：临时回退到未修版——④b 红（GetLayout×2、高 166→328），②b K=5/7/9 红（压托盘 4/3/8 像素）；修复版 `--only` 90/90、全量 285/285。③ 修复的规模：kdelibs 26 项、脚本 12 项、测试体系与维护工具 17 项，另有 12 条按说明驳回或留给后续（见末尾）。
- **kdelibs 修复要点**：KProcess——`slotSendData` 按 `write()` 真实返回值推进（EPIPE 等硬错误不再 emit `wroteStdin`，原先 kmail/krn 的槽会同步再写下一块形成无限递归；实测原实现空转直至越界崩溃），`commClose` 非 Block 模式带 1 秒总时限（孙进程持有写端时原永久冻结，Block 模式语义不变）；KFM `waitForKfmDaemon` 的 15 秒自愈等待改为处理事件（排除用户输入），窗口不再假死（定时器触发 0 → 326 次）；KQuickHelp / KApplication::invokeHTMLHelp 的 fork 条件与 exec 方式修正（原 fork()>0 分支把应用本身替换成 kfmclient1 / kdehelp；不再经 `/bin/sh -c`，含空格的 KDEDIR 不拆散，两次 fork 不留僵尸）；KConfig 原子写——同目录临时文件 + 保持权限/属主 + fsync + rename，写穿符号链接，目录不可写时回退原地写；`KConfigBase::writeEntry` 10 个重载返回类型 const char* → TQString（**ABI 变更**，见下）；KURL 三处（`man:` 前缀误判致相对链接 malformed、`setPath` 后解码缓存不刷新、`cd` 的 search_part 长度差一）；KToolBar `slotReadConfig` 缺大括号致 `appearanceChanged` 无条件触发每条工具条重排；KTreeList 上界差一与 `checkItemPath` 判空后仍解引用；KDebug 两处无界 vsprintf、syslog 把消息当格式串、缓存淘汰条件写反（原缓存实际永远 1 条）；libintl fstat 检查与 malloc 失败关 fd；KGlobalAccel 的 NumLock 掩码遍历不全、部分失败后残留抓取；drag / kapp 三处泄漏。kimgio——JPEG 读写改 setjmp/longjmp 出口（libjpeg 致命错误不再终止进程，补 `create` 返回值与扫描线缓冲检查）；TIFF 空 raster 与未校验的 `TIFFGetField`；XV 尺寸未校验（负数/乘法溢出/GB 级分配）与短读泄漏；EPS 的 bbox 未初始化 + `sscanf` 把令牌写回源缓冲致返回值恒为 1（1999 版对任何 EPS 都返回垃圾坐标）、tmpnam → mkstemp、尺寸上限；KProcIO 满缓冲第 1025 字节栈越界写；KAudio::setFilename 中文路径堆溢出（按码元数分配、按 UTF-8 字节复制）。
- **构建/打包脚本要点**：`debian/clean` 目录项补尾斜杠（第二次 dpkg-buildpackage 不再在 clean 阶段中止）；`debian/control` Build-Depends 补 7 个开发包（libkpathsea-dev libgif-dev libncurses-dev libpulse-dev libpam0g-dev libsystemd-dev libxss-dev——逐包 dpkg -L 核实无版本 .so/头文件只随 -dev 包交付），kde1-core Depends 按 staging 全树 ELF 的 NEEDED 汇总补全（libopengl0、libpulse0、libpam0g、libuuid1、libsystemd0、libxss1 及被直接链接的 libglx0/libgtk-3-0 等）并与 package.sh 的同一份清单同步；package.sh——前置检查改认 `build/installed`、拷贝前断言 TQt3 实体库存在、七处 make install 收进 `k1_install_tree`（日志落盘，失败报模块/目标树/日志路径）、源码包的 debian/ 改取 `git archive HEAD`；sandbox.sh——运行目录改 XDG 运行目录（`KDE1_SANDBOX_RUN` 可覆盖，校验属主）、音效由会话全局 LD_PRELOAD 改为进程级 `KDE1_PULSEDSP` 注入（全局预载实测图标拖动全废）、fcitx5 立即启动、kaudioserver PID 按 DISPLAY 过滤、Xvfb 就绪轮询；build.sh——`qt_plgpath` 随 `--prefix`、补丁同步循环 cp 失败即中止（原管道子壳吞掉 exit）。
- **测试体系与维护工具要点**：`sim.sh start` 会话没起来时退出 1 并报缺谁（Xvfb 5 秒、kwm/kpanel/kfm 40 秒）；清场不杀自身祖先进程链；快照剔除 autostart 条目/邮件拨号账户配置/Exec 为绝对路径的启动器；本机有音频服务器却静音失败 → 中止（没有服务器只警告）；系统总线地址指向不可达套接字；`run.sh` 取不到私有总线地址拒绝运行（地址记在 `$K1T_ROOT/bus_addr`——排查期间曾因地址留空让测试 kpanel 回落到真机总线、持有真机 `org.freedesktop.StatusNotifierWatcher` 约 1 分钟，加固后不再可能）；冒烟巡检会话死亡立即失败中止、`NOWIN_OK` 名单外「活着不建窗」计失败；启动探针改 `waitid(WNOWAIT)` 只看不收——变异实测（SIGCHLD 置 SIG_DFL）旧探针 zombies=0 退出 0（死断言）、新探针 zombies=30 退出 1；延迟探针改握手（`xprobe wait` 先打印 `ready <t0>`，Python 读到才发输入，晚于点击的样本作废）；`clients.sh` 每个受管窗 7 个 X 工具进程减到 3 个（输出逐字节相同，快 37%）；`run_all.sh` 两轮模糊同一种子（缺省 20261128）、ASan 轮时限按份数算；语义扫描豁免按出现次数对账 + `--emit-known` 新发现只写 TODO；信号/槽扫描 `#if 0` 的 `#else` 分支按活代码、豁免键改「文件|名字」；**翻译覆盖率门禁的两个漏洞**——① `xgettext --from-code=latin1` 不是合法编码名，xgettext 退回 ASCII 并对含非 ASCII 字节的文件不输出任何 msgid，全部带中文注释的源文件（56 个、1735 条界面串：kfm/kedit/kmail/kiconedit…）从未被核对过而门禁报 100%；改为按文件真实编码（UTF-8 可解则 UTF-8，否则 ISO-8859-1），核对范围 5708 → 7443 条。② 废弃条目（`#~`）前的 `#, fuzzy` 泄漏给下一条活条目（kfm「用 WebKit 新内核浏览」被当成 fuzzy）。暴露出的缺译/坏键全部补齐（kghostview/kpaint/kview/kfax/karchie/kppp/knu/kppplogview/krn/ksirc/kworldwatch 与 kde 回退目录的 kslidescreen 六条；karchie/kppp 的键按现源码对齐——两处 runtests.cpp 里作者名的高位字节在 HEAD 中已是 U+FFFD，另有 19 个源文件同样如此，属历史转码损失，待另行处理）；豁免表引入与另两道门禁一致的 TODO 占位语义（视同未豁免，单独标为【待办】）。tools：术语提炼只读 zh_CN po 并加「译文含汉字或与原文相同」写前守卫、删两版废弃解析器与死变量、ksnapshot→kspectacle；po 反转义改单遍（含字面反斜杠的串不再误解）；人工译文表的存在性检查认多行 msgid；utf8 模糊工具删去已不存在的 kvt 字节级选区契约、README 标明为复刻测试及其漂移风险。
- **build.sh 头文件内容戳**（`k1_stamp_headers`，POSIX sh 包一段 python3）：cmake install 总是重新拷贝并保留源文件 mtime（实测 cmake 3.25 内容相同也拷、mtime 拨回），头文件源 mtime 比下游「在旧头安装之前编出的目标文件」旧时 make 判无需重编 → ABI 不一致的二进制（本轮集成时 kpanel 启动即段错误：`kconfigbase.h` 的 `writeEntry` 返回类型变了，11 个陈旧 .o 以旧约定调用）。现在每次把头文件装进暂存区之后（TQt3 的 include/、kdelibs 的 include/）按 sha256 清单对账：新增/变化的 touch 到现在（下游必然重编），内容没变的恢复成上一轮记下的戳时间（下游编过的不重编、没编的这轮补编）；清单在 `tqt3-build/.header-stamp`、`kdelibs/build/.header-stamp`（已忽略）。首轮无清单视为全部变化——集成时下游模块会全量重编一次，顺带修复此前可能已错配的目标文件。小实验：变化→touch、不变→恢复原戳、新增→touch、删除→出清单、清单写不下→退回全部 touch。
- **kwrite1 崩溃**：从未查找就点「再次查找」(F3) → `KWriteDoc::doSearch` 对空 TQString 转出的 NULL 做 `strlen` 段错误（gdb 实锤 `kwdoc.cpp:1947`，旧二进制 :98 虚拟屏复现）。修法：`doSearch` 入口对空指针/空串直接返回「没找到」（四处调用共用这一道守卫）；`KWrite::searchAgain()` 无查找串直接返回；Edit 菜单「Find &Again」初始禁用，查找/替换对话框被接受后经新信号 `KWrite::newSearch()` → `TopLevel::newSearch()` 启用（与 undo/redo 同一模式）。重编后的二进制按 F3 四次、Ctrl+F 后再 F3 均存活。
- **验证结果**：全量构建 `LC_ALL=C ./build.sh --prefix=/usr/kde1` 退出 0（kdelibs 头变更后 719 个对象重编；删掉 11 个陈旧 .o 后再 9 秒补齐）。三道静态门禁：语义扫描 82 处全豁免、未豁免 0；信号/槽未声明 4 个全为已登记项、新发现 0；翻译覆盖率 576 文件 / 7443 条，缺译文 10 = 已甄别豁免 6 + 登记待办 4（全在 kdebase/po，见下），补齐前退出码为 1。GUI 全量 `tests/gui/run_all.sh`（虚拟屏 :95，staging 版）：回归电池 285/285（复审修复前 271 + 本次新增 14）；延迟门禁通过（K 菜单 121ms、桌面右键菜单 120ms、程序窗口 114ms）；终端模糊 24/24；合成器差分开/关各 25/25、全屏差异 0.000%；ASan 构建 + 200 份模糊零报告；冒烟 92 PASS + 1 CRASH（kwrite1，即上文已修的「再次查找」缺陷；修复后未整体重跑冒烟，只在 :98 虚拟屏定向验证）。托盘溢出路径未进默认 1920 宽的回归（40% 上限需约 50 个带 4MB 像素图的条目），在 800x600 + 24 个假指示器下手工验证：17 个按 16 像素格显示 + 溢出按钮，弹出面板含 7 个图标、点项即 Activate。cppcheck（kpanel/kvt/kwm/kcompmgr，29 文件）332 条：1 error / 19 warning / 19 performance / 293 style，其中确凿高危 6 项（见下）。
- **ABI 变更提示**：`KConfigBase::writeEntry` 返回类型由 const char* 改为 TQString 按值返回，x86-64 多一个隐藏返回槽参数——**全库必须整体重编**；任何「只重编部分模块」的增量流程或外部预编对象都会复现 kpanel 构造函数里 `writeEntry` 的段错误（陈旧 .o 的症状）。`build.sh` 的头文件内容戳正是为此而设；本轮集成时手工删过 kpanel / kcmkpanel 的 11 个陈旧 .o。
- **已知未动**：① 翻译门禁 4 条待办全在 kdebase/po（另一代理在途）：`kcmkeys.po` 缺「Screenshot」（建议「截图」）、`kspectacle.po` 缺覆盖确认框、`kcontrol.po`/`kfind.po` 关于框的 msgid 被 GB2312→UTF-8 转码损坏（Hölzer→H鰈zer、Flídr→Fl韉r）。② 复审的非阻断项：`slotMenuCleanup` 按「根菜单不可见」清扫会误删另一条目刚建的在途会话；`handleReply` 的 GetAll 成功路径不消费 dirty 位；`slotSweep` 对超时调用整组 applyDefault；GetAll/逐项 Get 硬编码 org.kde 接口名（只实现 org.freedesktop 接口属性的条目落空格子）；ItemIsMenu 条目空菜单时左键无响应；从溢出面板右键不关面板。托盘固有限制：TQt3 QPopupMenu 勾选态是整菜单级（radio 只能画成勾选）；XEmbed 客户端保持自己的尺寸（nm-applet 16x16）；竖直面板不绘制 XAyatanaLabel；按名取图不读用户当前图标主题与 Inherits 链、不支持 svg-only；ItemsPropertiesUpdate 只就地更新 label/enabled/toggle-state。③ kcmkpanel「面板」页三个组框标题上沿被标签页边界裁掉一截（1999 年布局本身）；kpanel.po / kcmkpanel.po 其余「任务条」尚未统一为「任务栏」（留待术语定稿）。④ kdelibs 延后：`KProcess::commSetupDoneC` 子进程残留描述符（关闭会改变子进程可见的描述符号）、`KSimpleConfig::writeConfigFile` 同类非原子写（.kdelnk 文件）、kcomposite.cpp `active()` 的 XInternAtom 未走缓存、`kimgio_xv_write` 宽于 128 像素的栈溢出（当前无调用方）、KAudio 构造的 getenv/fscanf 未检查、setCodecForCStrings 设置时机使非 ASCII 路径的应用名按 Latin-1 解码（文档类）。⑤ 脚本延后：多架构硬编码（-L/usr/lib/x86_64-linux-gnu、Architecture: amd64、cmake-3.25）、cmake 模块装进系统目录、PAM 服务名未按 Debian 约定、两份 Depends 合并为单一来源，以及 8 条纯文档类条目（dpkg 路径剥离、pulseaudio-utils 仅 Suggests、Qt 内建对话框串未译、会话图标路径、readme 开发环境缺 tqt3 路径、陈旧交叉引用、sim 的 staging 模式无 padsp、control 重复与格式小疵）。⑥ 测试体系延后：regression.py 的硬编码像素依赖真机配置、安装树终验依赖构建树（compile_probe 要 kdebase/build 的 flags.make）、合成器统计阈值（12 请求/2ms）偏松——严禁放宽。⑦ cppcheck 确凿高危未修（不在本轮范围）：kvt/resources.c:238 `text[n]` 越界读 1 字节、kvt/utmp.c:243 早退路径 FILE 泄漏、pmenu.C `PMenu::parentItem` 与 pfilemenu.C `PFileMenu::id` 构造函数未初始化、tools.C `delete_button` 先解引用后判空、kvt/utmp.c:220 `sscanf("%s")` 无宽度。

## 2026-11-29（第二十七批：GLM-5.3 时期历史修改的署名头追溯补齐 + 面板桌面切换按钮根治（切桌面后面板消失、重命名框收不到按键、汉字过小）+ rc1-9 打包安装）

- **范围与依据**：维护者决定给历史上没逐文件署名的 GLM-5.3 修改追溯补标。口径按 git 历史判定——文件在「首次入库 → `9175da0c`（GLM-5.3 的最后一个提交）」之间有改动的需要 GLM-5.3 标注，其后有改动的需要 GLM-5.4 标注；并用会话库里逐条消息的型号记录核对了编辑者：那段时间只有 GLM-5.3 与 GLM-5.3-Flash 两种，其中 13 个文件只被 Flash 编辑过，沿用早期署名的惯例（已有 7 个先例）统一写 GLM-5.3。
- **补标结果**：在册 3025 个 C/C++ 与 CMake 文件逐一核对。C/C++ 源文件 843 个补上 GLM-5.3 块（其中 112 个两个时期都改过，5.3 块排在既有的 5.4 块之前）；CMake 文件 117 个补 GLM-5.3、7 个补 GLM-5.4。补标后缺 5.3 = 0、缺 5.4 = 0。
- **脚手架、补丁与工具**：`port/` 的两个生成器、331 个转发头、类名映射表与搬运来的 TQtTableView（带本项目修改）补上署名——生成器模板与已入库的生成物同步改，因为生成器依赖已移出仓库的 qt1/include，不能重跑再生成；9 个 TQt 补丁的说明头全部带署名；四个 GLM-5.3 时期的维护工具补上「Written with」行。XDM 的 `Xserv.ws.cpp` 是经 cpp 预处理的模板，按它自己的 XCOMM 注释语法加。`ktreelist.h` 历史上唯一的改动是一行缩进，还原为上游原样，不再需要署名。
- **不属于源码、不加文件头署名的**：译文 `.po` / `.pot`（2043 + 17 个，条目级已有 KDE1 Revival 标记）、`.kdelnk` / `.directory` / 配置与说明文件。
- **面板的虚拟桌面切换按钮（用户真机报障 2026-11-29「点桌面按钮必崩、按钮上的汉字太小」）**：
  - ① 切到桌面 2 后面板与任务栏整个消失——用户回不到原桌面，只能注销（其会话日志末尾正是桌面右键菜单的注销流程；沙箱 :95 复现：切换后两个 kpanel 窗口 IsUnMapped、KWM_WIN_STICKY=0）。kwm 切桌面时收起一切不带粘滞标记的窗口，而 kpanel 从未给自己声明粘滞，全库也没有任何默认配置替它声明。修法：`kpanel_declare_fixture()` 把面板五个顶层窗（主面板、独立任务栏、提示窗、两个「显示面板」手柄）的映射前声明统一为「无装饰、不参与焦点、粘滞」——与 kpager、krootwm 菜单栏同一套 KDE1 原生协议。
  - ② 点当前桌面的按钮弹出的内联重命名框收不到任何按键（Esc 关不掉、打字没反应）。面板对 kwm 声明了「不参与焦点」，X 焦点永不落到面板上，框只能靠键盘抓取拿按键；而 TQt 的 `grabKeyboard()` 不核对 XGrabKeyboard 的返回值就把自己记成抓取者，时间戳过期时静默失败，`grabMouse()` 亦然（实测报 GrabNotViewable）。修法：抓取挪到下一轮事件循环，X 级抓取用 CurrentTime 并核对结果，成功后再调 TQt 的 `grabKeyboard()` / `grabMouse()` 完成事件路由；鼠标抓取失败重试 10 次；重复点击当前桌面按钮时先关掉已有的重命名框（原先会漏掉旧框）。
  - ③ 桌面名「一 二」只有十几像素高、笔画一像素粗。修法：字号取按钮高度 − 6（22 像素的格子里 16 像素，上下各留 3 像素），非 ASCII 的名字加粗，过宽时逐像素收缩；纵向按实际墨迹居中——上游按行框居中，中日韩字体的行框比字高出近一半，「二」的下画被压到离边框 1 像素。
  - 回归电池新增 `t_desktop_buttons`（粘滞标记、点按钮切桌面、切换后面板与任务栏仍在且进程不死、重命名框弹出与 Esc 关闭、名字上下不贴边且笔画 ≥ 2 像素），`t_desktop_switch` 加「切到桌面 2 后面板仍在」。对旧的 rc1-8 面板实测该测试 5 项失败（面板消失等），对新面板 12/12 通过。22 像素是面板两行桌面布局（`DesktopButtonRows=2`）定死的上限；想要更大的字，把控制中心里的桌面按钮行数改成 1，或把面板加高。
- **工具**：`tools/add_attribution.py` 支持 CMake 文件（`#` 风格、置于文件首），并修正「已有旧型号署名时接在它后面」的落位（原先插在型号行与它的说明行之间）。
- **验证**：全量重编通过——补丁集变化使 TQt3 构建树同步补丁并重新链接，6 个模块重编 1303 个目标文件、链接 176 个，插入的署名行零告警；三道静态门禁 0 未豁免。rc1-9 打包（42 个 deb + 源码包）并经 apt 安装后，`dpkg -V` 逐文件核对一致；对系统里的安装树跑一键全量 `tests/gui/run_all.sh`（虚拟屏 :95）：回归电池 195/195、冒烟 93 PASS、延迟门禁 / 终端模糊 / 合成器差分 / ASAN 模糊全部通过，ALL PASS。
- **文档**：README / AGENTS.md 的署名说明恢复为「各文件的实际型号见其文件头标注」（现已属实），并写明 CMake 与自动生成文件的做法；包版本 rc1-9。

## 2026-11-29（第二十六批：提交前整理——垃圾清除、被排序打乱的 .gitignore 复原、工具脚本去硬编码、署名头补齐、测试体系两处确定性缺陷根治）

- **垃圾与误入库文件**：从版本库移除唯一一个被跟踪的字节码缓存 `tools/__pycache__/po-surgery.cpython-311.pyc`；删掉根目录的构建日志 `build-rc8.log` 与各处 `__pycache__/`；`.gitignore` 补上编码代理的本机文件 `.zcodeignore`（打开仓库即生成，不忽略就会作为未跟踪文件混进提交）。各模块 `build/`、`tqt3-build/`、`staging/`（合计约 2 GB）是被忽略、可再生的构建树，保留未删，要彻底清用 `./clean.sh`。
- **`.gitignore` 文件头复原**：第二十四批那次改动把整个文件按行排序了，5W1H 说明被拆散（`┌─ What` 掉到文件底部、How 的续行夹在规则中间）。恢复原有顺序并补全新增规则的说明（dpkg 构建残留、日志、字节码缓存），规则按用途分组。
- **工具脚本去硬编码**：`tools/apply-manual-translations.py`、`tools/po-standard-terms.py` 里写死了旧目录 `/home/user/debain_deb/kde1/`——正是项目已经搬离的位置，搬家后这两个脚本静默找错目录。改为按脚本自身位置推导仓库根；除本文件的历史记录外，全库不再有任何对旧目录的引用。`tests/gui/sim.sh` 的「真机主目录」同样由写死的 `/home/user` 改为调用方自己的 `$HOME`。
- **署名头补齐（依据会话库核实）**：按会话库里每条消息记录的型号，GLM-5.3 的工作窗是 08-27 → 09-25，GLM-5.4 是 11-25 起。据此逐个核对：GLM-5.4 改过却没有 5.4 标注的 10 个源文件（kcookiejar、kvt 的 main.h / screen.h、keditcl1、kquickhelp、kljettool 的 Data.h、snitray、kpanel 与 kwm 的面板/管理器）与 7 个工程文件（`build.sh`、两个 CMakeLists、两个测试脚本、上述两个工具）全部补上；已有 GLM-5.3 署名的，在原块之后追加 5.4 的块，旧标注不动。README / AGENTS 里「各文件的实际型号见其文件头标注」这句话言过其实——全库另有约 730 个文件是 GLM-5.3 时期修改的、历来没有逐文件标注——改为如实表述；要不要给这批历史文件追溯补标，留待维护者决定。
- **文档与事实对齐**：README 的 Debian 包版本还停在 `1.2.0~rc1-1`，实际是 `rc1-8`——改为现值，并注明修订号以 `debian/changelog` 首条为准。`tests/gui/run.sh`、`clients.sh` 补齐署名与 5W1H；库模块 `battery.py` 的权限位由可执行改为普通文件（与其余 .py 一致）。
- **行尾空白**：最近两批改动过的行里有 14 处行尾空白，全部去掉。上游原有行尾空白的历史代码不动；补丁文件里的是 unified diff 的格式（空上下文行），也不动。
- **会话恢复测试的前提改进沙箱（本次冒烟暴露）**：`t_session_restore` 依赖「真机 kwmrc 的会话任务清单里有一条 kvt」，而清单是照搬真机的——真机上注销一次没开终端的会话，这条测试就失败（2026-11-29 实测：上午在真机登录 KDE 1 后注销，清单被写成 `tasks=kmoon,`，回归电池随即 181/182）。改为沙箱启动时把副本 kwmrc 的任务清单固定成一条 kvt 恢复任务并删掉对应的 `kvtrc.<号>`（`sim.sh` 的 `seed_session_tasks`），基线不再随真机状态变；真机文件只读不动。这个基线与此前历次全量通过时的形态相同。
- **kvt 原始输入测试改为完成标记同步（同一轮暴露）**：`kvt_raw_input` 让子进程 `timeout 3 cat` 固定读 3 秒，而 13 个按键发完本身就要 2.5 秒左右，机器一忙（当时 ZCode 自身占着 CPU）最后一个键就落在窗口之外，断言收到的序列被截断。改为：读取进程带 60 秒兜底上限启动并记下自己的进程号，输入发完后由测试结束它，再等子进程落地的完成标记。实现时踩到一个 POSIX 规定并记入注释：不开作业控制的 shell 给后台作业的标准输入是 `/dev/null`，读取进程必须显式接回 `/dev/tty`。
- **验证**：五个受影响模块（kdelibs、kdebase、kdegames、kdenetwork、kdeutils）增量重编全部通过，无新告警（本批对源码只动了注释与行尾空白）；三道静态门禁 0 未豁免；一键全量 `tests/gui/run_all.sh`（虚拟屏 :95、被测为系统已安装的 rc1-8）：冒烟 93 PASS、延迟门禁通过、终端模糊通过、合成器差分 0.000%、ASAN 模糊通过；回归电池在上述两处修复后连跑两遍均 182/182。
- **不重打包**：本批不改变任何编译产物的行为，`dist/` 与系统里的 rc1-8 保持不变（构建自 f85d0133，与本提交只差注释、空白、文档、测试脚本与工具脚本）。

## 2026-11-29（第二十五批：工作树丢失后的恢复与重建 + 项目迁址 + 构建标志与 Debian 打包统一 + 全库格式串与未定义行为清剿，rc1-8 打包安装）

- **丢失范围与依据**：项目目录被整体删除；GitHub 上只到「透明勾边标签根治」那个版本，其后 10 个未推送提交与第二十四批的全部未提交改动（337 个文件）一并丢失。ZCode 会话库完整保留了每次工具调用的输入与输出（本项目始终只有这一位代理在工作），是唯一的完整记录。
- **恢复方法**：以 GitHub 版本为基线重新克隆，把基线之后的 3605 条调用按时间顺序重放到克隆出来的仓库上——Write/Edit 原样落盘，Bash 命令放进 bubblewrap 沙盒执行：根文件系统只读（只有重放树与一个私有 /tmp 可写）、无显示、无 PID 视野、`/run` 换成空目录（系统总线、会话总线、logind 的套接字一概不可见——沙盒里的任何进程都无法关机、重启、挂起主机，也触及不到真机会话的输入法与音频），构建、安装、显示、电源管理、会话入口类工具替换为空操作，下载类命令放开网络；每 25 条调用拍一次快照，全部状态放持久目录，中断后自动续跑。项目随后迁到 `/home/user/debian_new_deb/kde1_utf8_zhcn`，不再依赖旧目录下的任何文件。
- **核对结果**：有记录摘要的 6 个历史提交里 5 个的文件数与增删行数逐项一致；丢失前 09:54 记录的 302 行 `git status`、118 个文件的 diffstat，以及合成器、控制中心「区域设置」、终端 kvt 各文件的 diffstat 全部一致；Debian 打包文件的生成输出与当时的记录逐字一致。
- **重放工具自身的三处失真**（都是靠上面的核对抓出来的）：① 当年报错未生效的 Edit/Write（14 次）最初被当成成功执行，造成重复修改——改为按当时的真实状态跳过；② 靠列构建产物目录来决定语言包清单的打包脚本在沙盒里中途落空，`debian/control`、`debian/rules`、`debian/clean` 没有生成——按记录的目录清单补骨架后原样重放；③ 目录遍历顺序不同使统计脚本的并列项归属变化，6 条译文没有落到原目录——按当时的结果补回，其中一条 msgid 补全为完整的两句。
- **迁址后的适配**：`build.sh` 里 TQt3 运行期插件路径的烧入修正写死了旧路径，搬家后永远匹配不上且不报错——改为按实际构建树路径计算，目标路径与构建树路径都对不上时明确中止。
- **构建标志与 Debian 打包统一（源码包从零构建验证时暴露）**：此前开发期构建不带任何标志（cmake 空配置 = -O0、无加固），而 `dpkg-buildpackage` 之下 debhelper 会导出 `dpkg-buildflags`——源码包按 Debian 标准流程构建时在 kdebase 就编译失败，开发期构建却毫无察觉，装出来的 deb 与用户自己从源码包构建的 deb 也是两种二进制。`build.sh` 现统一采用 `dpkg-buildflags`（-O2 -g、栈保护、`_FORTIFY_SOURCE`、`-Wformat -Werror=format-security`、relro 链接；CPPFLAGS 并入 CFLAGS/CXXFLAGS，因为 cmake 只认这三个环境变量；KDE1 模块另加 `-fno-strict-aliasing`），标志签名记在各构建树的 `.flags-applied` 里、一变即自动重新配置，非 Debian 环境不加任何标志。打包脚本的三处缺陷一并修正：元包 `kde1` 的 `Suggests` 字段开头多一个逗号，dpkg-deb 拒收整个元包（丢失前 rc1-8 尚未打出包，问题没来得及暴露）；源码包描述文件 `.dsc` 的 `Architecture` 写成 `amd64`（规范只允许 `all`/`any`）、`Build-Depends` 是手抄的一份且漏了 `debhelper-compat`——`Binary`/`Build-Depends`/`Standards-Version` 一律改为从 `debian/control` 读取；源码包从 git HEAD 导出而二进制包取自工作树的构建，改动未提交就打包两者会分叉（实测源码包里还是修复前的源码）——现在工作树有未提交改动即拒绝打包。
- **全库格式串缺陷清剿（统一标志后由编译器逐处报出，最终全库 `-Wformat` 警告为零）**：① 把译文或变量直接当 `fprintf`/`printf`/`tqWarning` 的格式串用 138 处——译文里只要出现 `%` 就会被当成格式说明符，Debian 加固把它当错误，改为 `"%s"` 传参；② `%s` 直接传 TQString 对象 36 处（kfind 结果页、kfinger、控制中心显示设置导出、kiconedit、ksirc、krn、kmail、kppp 等）——Qt1 时代这些接口返回 `const char*`，迁到 TQt3 后返回对象，经变参传进去被当成字符串读的是对象指针（乱码或崩溃），补 `.utf8().data()`；另有 9 处 `x.sprintf(<TQString>)` 改为直接赋值；③ 整数宽度/类型与说明符不符 14 处（kikbd 把 int 当 `%2.1f` 打印、写进配置的是垃圾值；`%d` 配 `time_t`/`size_t` 等），显式转换或换成宽度相符的说明符；④ kppp 的 `open()` 带 `O_CREAT` 却没给模式参数（新建文件的权限位是栈上的随机值），补上模式。
- **未定义行为清剿（加固构建下屏幕保护程序 klissie 的「设置」对话框一打开就段错误，AddressSanitizer 定位到越界写全局数组）**：`init_lissie()` 是 1999 年的 K&R 写法——没有返回类型（隐式 int）又没有 `return`，属未定义行为，-O0 下碰巧无害，-O2 下编译器据此把函数里的循环优化坏（对照实验：仅把它改成 `static void` 并补上 `return` 即恢复）。用编译器对全库扫描同类写法，共 5 处，全部修正（klissie、kljettool 的赋值运算符、krn 的 `KpgpBase::setMessage`——调用方把它的返回值当条件用、kmail 的 `main`、`KStandardDirs::operator=`）。
- **测试体系**：新增 `tests/gui/run_all.sh`（一条命令跑完全部 GUI 测试并汇总退出码）与 `tests/gui/verify_installed.sh`（打包安装后对着系统里的安装树与官方包装脚本复验）；回归电池里截图工具「主窗口画幅里显示了截图」的断言原先是窗口一映射就立刻截图取样，全量电池里负载一变就抓到还没画完的空白窗（偶发失败），改为等到画幅里真正出现内容再判定（测试库新增 `wait_until`）。`tools/` 新增三个维护工具：`fix_format_security.py`（按 GCC 报告把非字面量格式串改为 `"%s"` 传参）、`fix_format_args.py`（给当成字符串用的 TQString 实参补 `.utf8().data()`）、`add_attribution.py`（给修改过的源文件补署名头）；本轮修改过的源文件均已按章程补上署名头。
- **新位置全面复验**：全量构建通过；三道静态门禁全过（未豁免 0 处）；`:95` 沙箱全量 GUI 测试——回归电池 182/182、冒烟巡检 93 PASS、延迟门禁通过、终端模糊 24/24、合成器差分 0.000%、带 AddressSanitizer 的终端模糊 200/200 零报告；打包 rc1-8（42 个 deb + 源码包，分目录存放，二进制含栈保护与 relro）并经 apt 安装：8 个包 `dpkg -V` 全过、`/usr/kde1` 下零游离文件、卸载模拟只涉及这 8 个包；安装树终验（沙箱改用已安装的 `/usr/kde1` 与官方包装脚本 `/usr/bin/startkde-kde1`）：回归电池 182/182、冒烟巡检 93 PASS、延迟门禁通过；源码包解包后经 `dpkg-buildpackage -us -uc -b` 从零构建走完全流程，产出同一套 42 个包（另带 Debian 自动生成的调试符号包）。
- **文档与署名**：README 明确新增修改由 GLM-5.3 与 GLM-5.4（智谱 Z.ai）编写、各文件的实际型号见文件头标注；README 的构建一节写明编译标志与源码包的标准构建路径；AGENTS.md 的目录表补 `tests/` 的两个新脚本与 `tools/` 一行；`tests/README.md` 同步。
- **与丢失前的已知差异**：`.zcodeignore`（ZCode 自动生成的忽略文件，53 行）原文无处可查，未重建——「残留/任务栏/图标拖动三族报障架构级根治」那个提交因此比当时少这 1 个文件；重建的提交哈希与当时不同；推送 GitHub 待维护者在本机执行 `git push`。

## 2026-11-28（第二十四批：语言独立化 + 合成器漏画/延迟根治 + Qt1→TQt3 迁移缺陷全面清剿（gettext 哈希、类名字符串、剪贴板时间戳、信号/槽失效）+ kspectacle 取代 ksnapshot + tests/ 测试体系 + 终端 kvt 根治（一字符一格屏幕缓冲、解析器对齐 xterm））

- **界面语言成为独立、可选的资源**：译文不再随核心包走——`kde1-core` 不含任何译文，每种语言一个独立包 `kde1-l10n-<语言>`（35 个，`Architecture: all`；简体中文为 `kde1-l10n-zh-cn`），元包推荐简体中文语言包、其余语言包仅作建议。运行时：缺省跟随登录语言（登录语言为英文时整桌面英文，实测），也可事后在控制中心「区域设置」里改选——该模块重做为单一语言下拉框，只列出确实装了译文的语言（扫描翻译目录，语言名用母语自称），「默认语言」= 跟随登录语言（写 `default`），英文作为源语言显式可选（写 `en`）；旧版写出的 `C:C:C` 归一为「跟随登录语言」（原先只要应用过一次就把登录语言永久盖掉）；`KDE_LANG` 为空串视同未设。源码经清点没有任何绕过翻译机制写死的中文界面串（命中的都是注释、stderr 日志和带 `Name[语言]=` 字段的菜单数据文件）。
- **翻译覆盖**：以 GNU xgettext 精确提取并按运行时真实查找链（程序目录 → kde 回退目录）统计，源码里 5718 条送交翻译的字符串中有 310 条没有中文（整个屏幕保护程序族、ktalkd 的控制模块、显示设置的 Konsole 会话页、主题管理器、kppp 日志查看器等）——全部补齐，其中 92 条直接采用 KDE 官方译文（现行 KDE Gear/Plasma/Frameworks 的 zh_CN 目录 448 个 + KDE 3.5.10 的 zh_CN 目录 545 个建成的术语库），其余按上下文补译并以术语库校对关键词；154 个菜单项数据文件（.kdelnk/.directory：游戏、设置项、「新建」模板、Konsole 会话、非 KDE 程序目录等）补上中文名与注释。新增静态门禁 `tests/static/i18n_coverage.py`（任何界面串缺译文即失败）。尚未完成：帮助浏览器里的 HTML 帮助正文（约 420 页）仍为英文。
- **合成器 kcompmgr 漏画/延迟根治（延迟门禁实测抓到）**：150 次弹菜单有 1 次「菜单窗口已映射，画面上却要等鼠标动一下才出现」。根因是 Xlib 事件循环的两个经典问题叠加——① 层序「可能有变就 XQueryTree 对账」是一次往返，服务器要先做完排队中的全部请求（可能正是 kpanel 画菜单的几百条）才回话；② 任何往返（XQueryTree、抽样帧的 XSync、取属性）都会把途中到达的事件顺带读进 Xlib 的内部队列，而连接上已没有新数据，随后的 `select()` 不会醒（空闲时超时甚至是无限）——这些事件要等到下一次鼠标移动才被处理。真机上「点了菜单要过一会才出来」「关菜单后背景不刷新」同源于此。修法：层序改为纯事件驱动（映射按置顶推断、ConfigureNotify 的 above 字段精确归位、Circulate 置顶/置底，全是指针操作），XQueryTree 退居兜底（事件引用了不认识的兄弟时立即对账；每次映射后等事件队列空下来 80 毫秒再核对一次，往返不落在交互突发中间）；帧后与堵塞前都先确认 Xlib 队列已空（`XEventsQueued`）；弹出窗映射时只做一次往返，形状查询延后到空闲。修复后连续 240 次弹菜单 0 漏画，点击到画面出现 3–31 毫秒，合成器每帧请求 3→1、本进程每帧耗时 0.020→0.003 毫秒。新增事件追踪开关 `KDE1_COMPOSITOR_TRACE=1`（逐事件写会话日志，真机排查用）。
- **KDE1 自带 gettext 的哈希缺陷（影响整个桌面的译文）**：`hash_string()` 写作 `(unsigned long) *str++`——x86-64 上 char 有符号，≥0x80 的字节被符号扩展成 0xFFFF…FFxx，与 msgfmt 生成哈希表时的无符号算法对不上：msgid 含任何非 ASCII 字节（如带省略号的 "Save As…"、"é"、"ö"）的条目永远落到错误的哈希槽、查不到译文（zh_CN 各目录共 13 条受害，含 karchie/kcontrol/kfind/kpm 的关于文字、kcmdisplay 的字体示例）。改一个 `(unsigned char)` 修好；另在 `KLocale::translate()` 里对不是合法 UTF-8 的 msgid（1999 年源文件的 Latin-1 高位字节原样编进程序）先转成 UTF-8 再查找。
- **Qt 类名字符串未迁移（35 处静默失效）**：迁移靠宏把标识符 `QFoo` 映射成 `TQFoo`，但字符串字面量不经过宏展开——`inherits("QLineEdit")`、`queryList("QAccel")`、`child("combo edit", "QLineEdit")`、`isA("QListBox")` 这类按类名查找/判断的代码自迁移以来全部返回「不匹配」（编译一个 TQt3 小程序实测 `inherits("QLineEdit")` 恒为 0）。受害点：kfm 地址栏焦点判断、菜单栏浮动时的快捷键修复、ksirc 的 puke 远程控制插件全部类型分派、kmenuedit/kcontrol/kdm 的输入框查找、korn/kfinger/kmail/krn 的焦点判断。全部改为 `TQ…`（`QTableView` 经 port/ 映射为 `TQtTableView`，故写成 `"TQtTableView"`）；菜单栏里对 `TQAccel::tlwDestroyed()` 的连接在 TQt3 已无此槽（整段停用，TQt3 的加速键管理已不依赖它）。静态扫描器新增规则 R10 拦截同类写法。
- **剪贴板在后台进程里粘不出来（TQt3 补丁 011）**：`TQClipboard::setData()` 用 `tqt_x_time`（本进程最近处理过的带时间戳 X 事件的时间）给所有权盖章，而 `SelectionRequest` 处理把「所有权时间 == CurrentTime」当作「已不拥有选区」回绝一切请求。一个还没处理过任何输入事件的进程（后台截图 `-b -c`、被脚本/快捷键拉起、定时器触发复制）set 完看似取得了所有权，实际任何程序都粘贴不出来（TQt3 原样复现）。补丁在该状态下向自己的属主窗口追加零长度属性、读回服务器生成的 `PropertyNotify` 时间戳再用它盖章。
- **信号/槽连接失效**：TQt3 删掉了带 `const char*` 参数的信号（`QComboBox::activated`、`QToolTipGroup::showTip`、`QLCDNumber::display`、`QLineEdit::textChanged` 等），KDE1 代码里的连接在编译期无声、运行期报 `No such signal/slot`。修 8 处源码（kiconloaderdialog、minicli 的 KURLCompletion、kfinger、kghostview 缩放、kdvi 提示、kmines 状态、kjots 的 `copyText()`→`copy()`、kspectacle 的 `exit_loop()` 槽）；TQt3 补丁 010 让 connect 的类名参数新旧互为别名并放宽通用指针编组校验（冒烟巡检实测 kbiff/kghostview/ktop 的连接因此恢复）。新增静态核对 `tests/static/qt3_signal_slot_scan.py`：2818 个 SIGNAL/SLOT 字符串引用的名字逐一核对声明，未声明的 4 条均为宏参数或死代码（已登记）。
- **kspectacle（取代 ksnapshot）**：KDE Spectacle 6.8.3 的 KDE 1 移植——五种截图模式（全屏/当前屏幕/活动窗口/光标所在窗口/矩形区域）、与 Spectacle 一致的全套命令行选项与中文帮助、`org.kde.Spectacle` DBus 接口（方法 + ScreenshotTaken/ScreenshotFailed 信号 + 单实例转交）、保存位置与文件名规则（`~/图片/屏幕截图/屏幕截图_<日期>_<时间>.png`，自动递增）、通知小窗、Print 键全局快捷键。本批修掉自身的 5 个缺陷：选区覆盖层接受/取消后局部事件循环退不出来（`exit_loop()` 在 TQt3 不是槽）、`-s` DBus 激活模式没申请属主权、DBus 信号没接到总线上、后台模式出错弹模态框让脚本永远挂住、空分组框盖住标签。
- **kvt 终端设置**（用户报障「改颜色啥的都不正常或者没反应点不开」）：根因是 TQt3 的菜单缺省标识从条目序号变成了负数（`activated(int)` 槽按 0 起的序号分发，全部失灵；补丁 009 恢复 Qt1 语义）+ `QFont::handle()` 在 Xft 下恒为 0（字体设置全失效；改为经 Xft 按字体描述选字体，列宽按实测 "M" 宽度，粗体用 Xft 粗体变体）。回归电池逐项验证颜色方案、字号、选项对话框的生效。
- **其它迁移缺陷**：控制中心 kcminfo/kcmkfm 一打开即段错误（`const QFont &` 绑到 TQt3 按值返回的 `font()`/`fontMetrics()`，悬垂引用；khtmlw/krn 同型 5 处一并修）；系统声音模块崩溃（迁移残留的未初始化指针）；kwrite 新建空文档崩溃（`charLenBefore` 把位置截到 0）；控制中心「点多了打不开」（kfm 崩溃后由 startkde 守护循环 1 秒内自动拉起，单实例锁防止拉起风暴，kfm 自身对段错误 `_exit(128+SIGSEGV)` 交守护循环重启）；控制中心各模块标签页标题上缘被裁 2 像素（TQt3 把选中的标签上移绘制，1999 年的 KTabBar 没留余量）；maudio 空闲时约占 6% CPU（主循环固定每 100 微秒轮询共享内存；改为空闲退避至 20 毫秒）。
- **终端 kvt：一字符一格的屏幕缓冲（汉字不再被记成 3 列）**：kvt 自 xvt 继承的屏幕缓冲是「一字节一格」，本项目为了让汉字上屏把它改成逐字节入格、整段交 Xft 紧排——显示对了，列宽却仍按字节算：一个汉字占 3 格，80 列的终端一行只放得下 26 个汉字，`less`/`vim`/`cat` 看中文全部提前折行，光标按列定位、退格、选区也都对不上（光标位置探针实测：打印 2 个汉字后光标在第 7 列而不是第 5 列）。屏幕缓冲改为 KVT_CELL（32 位：UTF-16 码元 + 附着的一个零宽字符），汉字/全角标点/表情占两格，NFD 的组合重音、变体选择符不占列而是附着在前一字符上；输入经流式 UTF-8 状态机解码（多字节序列可跨两次输入到达；过长编码、代理区、孤立续字节、被控制字符打断的半个字符一律按 U+FFFD 计 1 列）；光标永不停在宽字符中间（向右移跳过整字，向左/绝对定位退回第一格，与 VTE 一致），宽字符在最后一列放不下时留空折行，光标落在宽字符上时两格一起反显；擦除/插入/删除/滚动之后收拾被切断的宽字符残半；选区按格取，复制出原样 UTF-8（鼠标拖选「中文ABC混排123」→ 剪贴板逐字节一致）。绘制改为「窄字符连续紧排、宽字符单独画在自己两格的起点上」，CJK 回退字形的宽度不再影响后面的字符对齐网格。
- **终端 kvt：终端模糊测试查出的解析器缺陷**：① OSC（ESC ] …）只认 BEL 终止，不认 ECMA-48 规定的 ST（ESC \）——tmux 与大量现代 TUI 发的都是 ST 结尾的 OSC，对 kvt 来说字符串始终没结束，其后所有输出（包括 ESC c、clear）全被吞进标题串，直到流里再出现一个 BEL；24 份语料 14 份命中，reset 都救不回。现按 DEC 解析器的规则：BEL/ST 终止，ESC 取消并把该转义序列照常处理，CAN/SUB 取消。② `scr_index` 里 xvt 的笔误 `(direction = -1)`（赋值而非比较），以及光标在滚动区之外时行号不钳制——设了滚动区后把光标放到末行发 ESC D，row 越过屏幕缓冲区写内存（堆越界写）。③ DECCOLM（ESC[?3h/l）绕过 TQt 直接改子窗口尺寸，与 TQt 自己的布局打架：开关一轮后文字区从 566×488 变成 564×484、行数 24 → 23；改为与 xterm 缺省一致——不改窗口，只复位边距、清屏、光标归位。④ CSI 参数里任意长的数字串使 int 溢出（有符号溢出是未定义行为）→ 饱和计数；序列中间夹着的 C0 控制字符按语义「执行后继续解析」（原实现把它当成可打印字符塞进屏幕并丢弃整个序列）。⑤ `ESC[7n` 的应答把 DISPLAY 的值当 printf 格式串。⑥ 未识别的 SGR/CSI 每个都往输出打印一行（ls --color、vim 一起动就刷屏）→ 静默忽略，`KVT_SEQ_DEBUG=1` 打开。⑦ RIS（ESC c）补齐挂起的自动换行与应用小键盘模式。⑧ 向上滚动用 memcpy 搬重叠区域（C 标准下的未定义行为，碰巧 glibc 把 memcpy 实现成 memmove 才没事；AddressSanitizer 构建一启动即报）→ memmove。
- **终端 kvt：对齐现代 xterm**：TERM 由 kvt 自己声明（xterm-256color，没有这一项 terminfo 时退回 xterm；旧表首选的是早已过时的 xterm-color）；256 色调色板与 ANSI 亮色 90–107（显示属性字的颜色位从 8 位扩到 9 位；真彩色按最接近的调色板色显示；38/48 的子参数被正确吃掉——原来 ESC[38;2;255;0;0m 里的 0 被当成「SGR 0 全部复位」；ESC[>…m 不再被误当成 SGR）；SGR 鼠标上报（ESC[?1006h——现代 xterm 系 terminfo 的 kmous 就是 ESC[<，不上报这种编码时 ncurses 程序会把鼠标事件当成乱键）、备用屏 1047/1048/1049（less/vim 的进出）、括号粘贴（ESC[?2004h）；F1–F4 改发 ESC O P…S，键序集缺省取「Original XTerm II」（Home = ESC O H、End = ESC O F、Insert = ESC[2~、Delete = ESC[3~，即 terminfo xterm-256color 的 khome/kend/kich1/kdch1；旧缺省的 Delete 发 DEL，等于退格）；Backspace 缺省发 DEL 并让 pty 的擦除符与之一致（旧缺省发 ^H 而擦除符是 ^?，su/passwd/read 这类程序里退格键失灵）；UTF-8 locale 下 pty 置 IUTF8（逐行输入的程序里退格按整个汉字删）；修掉启动时颜色名表与颜色类型不一致造成的数组越界读（粗体彩色文字显示出什么颜色全看内存里挨着的是谁）；新增「编辑」菜单与右键菜单的复制/粘贴，快捷键 Ctrl+Shift+C / Ctrl+Shift+V / Shift+Insert（1999 年只有鼠标中键粘贴一种用法）；会话恢复拿不到可用的几何尺寸时按终端缺省尺寸——此前只要是「恢复」就跳过缺省尺寸，用户没走正常注销后（kwmrc 里留着任务清单而 kvtrc.<会话号> 没存下来）每次登录都冒出一根 160×32767 的细高条窗口（差分测试的全屏对比里现形）。
- **译文**：基础目录里 GB2312 时代遗留的标准动作名「剪下/拷贝/还原」改为今 KDE 术语「剪切/复制/撤销」（与 Ubuntu 中文小组的 KDE 指南及 GNOME/Octave 等通行译法一致）；kpaint「区域拷贝」→「复制区域」，kcmdisplay 一条带着错位快捷键标记的句子重译；kvt 的编辑/复制/粘贴条目补进模板与 zh_CN 目录。文档：AGENTS.md / README.md 的模型署名口径改为「按各文件头标注的实际型号」，§6 条目编号更正。
- **测试体系 tests/**（按 ai-code-testing 方法学分层，断言一律是不变量而非期望输出）：虚拟屏沙箱 `:95`（Xvfb + 私有 dbus + HOME 副本，所有工具把 DISPLAY 硬锁 :95）；回归电池 118 项（登录、残影=0、kfm 崩溃自愈、控制中心模块存活、kvt 设置、迷你命令行、合成器统计、译文查找、语言选择、区域设置、截图工具、启动后无僵尸）；冒烟巡检（98 个程序逐一启动 + 随机点击/拉菜单，盯崩溃与 Qt 连接失败）；合成器开/关差分；延迟门禁（K 菜单/桌面右键菜单/程序窗口从输入到画面出现的端到端计时——不能用 ImageMagick 轮询像素，它截屏时抓住 X 服务器会把被测程序饿住，专用 Xlib 探针 `xprobe.c`）；终端转义序列/畸形 UTF-8 模糊（以子进程落地的完成标记同步，不靠定时等待；比对时屏蔽滚动条；reset 后的固定行与键入一行后的标记行两个画面都要与干净启动时一致；另有 `kvt_asan.sh` 另编一份带 AddressSanitizer 的 kvt 压同一批语料）；三道静态门禁（Qt1→TQt3 语义扫描 R1–R10、信号/槽名核对、翻译覆盖率）各带已甄别的豁免表。沙箱与真机的隔离：会话 PATH 最前面的 lpr/lp 打印桩（作业只落盘，随机点击不可能把作业送进系统 CUPS）、沙箱专用的空音频输出设备（提示音不出音箱而音频路径照常走通）、抹掉 HOME 副本里指向真机路径的书签/帮助历史/最近文档；dbus 测试工具一律走沙箱私有总线；测试库的外部命令缺省 30 秒超时（卡住当场报错而不是无声挂死）；`sim.sh start` 等到画面静止（相隔 1 秒的两张全屏截图相同）才返回——三个会话进程在，不等于壁纸和桌面图标已经画完，紧接着跑的回归电池会把晚画上来的内容当成残影。
- **打包**：`package.sh` 产出核心包、五个应用包、35 个语言包与元包（42 个 deb）及源码包；`package.sh --stage-only` 把各包内容树放进 `debian/<包名>/` 供 `dpkg-buildpackage` 复用同一套拆包逻辑；`debian/control`、`debian/rules`（原先还停在早已不存在的 `kde1-apps` 单包上）、源码包格式（native → quilt，与 orig.tar.xz + debian.tar.xz 的布局一致）同步修正。
- **文档**：AGENTS.md（目标 4/5、目录表、路线图）、README.md（包构成、界面语言、合成器环境变量、截图工具、测试）、`tqt3-patches/README.md`（补丁 010/011，共 9 个）、新增 `tests/README.md`。

## 2026-11-25（第二十三批：真机残影/桌面不刷新的架构级根治——会话合成器 kcompmgr + 四族 Qt1→TQt3/64 位迁移缺陷：对话框无标题栏、中文路径文件名取错、帮助中心段错误、面板抢焦点）

- **取证与结论修正**：用户真机为 VirtualBox 虚拟机（VMSVGA 显卡 + Xorg vmware 驱动，内核 vmwgfx）。只读探针实测真机根窗 backing_store=NotUseful、save-under 未启用——第二十一批「真机 backing-store=WhenMapped」的成因判断不成立；tqt3-patches 004/006/007 及其文档说明已更正为「无合成器的经典重绘模式下的确定性保障」。真机同机 XFCE 无残影的唯一结构差异是 xfwm4 开着合成器；KDE1 会话没有合成器，画面恢复全靠服务器的经典暴露重填（壁纸=根窗背景像素图，由服务器重铺），该路径在这套虚拟显示栈上不可靠——Xvfb 上正常，故历批沙箱"PASS、真机必现"。前两批的「整理窗口后面板跳顶」「时钟乱码」在复刻环境复核确已修好（三项桌面菜单点完面板任务栏不动、时钟单行黑字）。
- **沙箱方法学**：测试脚本的鼠标/键盘事件未显式指定显示时继承开发 shell 的 DISPLAY=:0——本轮有四轮合成点击误落到用户真机 XFCE 桌面（壁纸单击/框选、桌面右键菜单开合、顶栏 x≈100 处单击、数次 Esc；未启动程序、未关窗）。已在测试模块加硬性保护：全部子进程显示强制为 :95 并经显示几何校验。教训：一切作用于 X 的测试代码必须自带显示锁定，不得继承调用方环境。
- **会话合成器 kcompmgr（新增，kdebase/kcompmgr，C/Xlib）**：取得 EWMH 选择权 _NET_WM_CM_S<n>，RedirectSubwindows(root, Automatic) 把窗口画面存于服务器离屏像素图，屏幕统一由合成器经 XRender 画到 Composite 覆盖窗（壁纸平铺 → 按 Z 序叠窗；ARGB 窗 Over 混合；异形窗按边界形状裁剪）。壁纸取自 _XROOTPMAP_ID（kbgndwm 写）；DAMAGE 取内容损伤、Configure/Map/Unmap/Shape/Reparent 事件算让位重绘区，区域运算用 Xlib 客户端 Region（求交判空零往返）。覆盖窗设空输入形状（否则整桌点不动）。生命周期：等 KWM_RUNNING 出现后开工；KWM_RUNNING 被删（注销）宽限 3 秒后退出；退出即由服务器撤销重定向、画面回到经典模式。startkde 以守护子壳拉起，仅对崩溃类退出码重试（≤5 次），SIGKILL/正常退出不再拉起；`KDE1_COMPOSITOR=0` 可关闭。KDE 3.5 的 kdebase 有同位先例 kcompmgr。
- **合成器配套**：kbgndwm 壁纸落地统一发布（_XROOTPMAP_ID/ESETROOT_PMAP_ID + 单调递增的 _KDE1_WALLPAPER_SERIAL），纯色背景改走像素图路径（原先不产生 _XROOTPMAP_ID，合成器无从得知该画什么）；kdelibs 新增 KComposite（active/repairRoot/noteRootDraw/repairNotedRoot），kwm 透明拖动轮廓、krootwm 桌面橡皮筋、KToolBoxManager 工具条轮廓三处 1999 年根窗 XOR 画线在收笔后请合成器重画扫过的区域（覆盖窗与根窗共用像素存储，XOR 线条照常可见，但途中被合成器重绘过的区域再 XOR 擦除会留反色条）。
- **对话框无标题栏（64 位迁移缺陷，kwm/manager.C getMwmHints）**：原 struct PropMotifWmHints 用 int 字段强转 XGetWindowProperty 的数据——32 位格式属性每个值占一个 C long，x86_64 上 long=8 字节而整体错位，TQt3 写入的 {flags=6, functions=0, decorations=0x1e} 被读成 decorations=0，全部带 Motif 提示的瞬态对话框（QMessageBox、QDialog、GTK 文件选择器……）被判为无装饰。改按 long 数组逐项取值，且仅在 flags 含 DECORATIONS 位时解读。实测「布置图标」的 KFM 警告框恢复标准标题栏。
- **中文路径下文件名取错（UTF-8 融合缺陷）**：KURL::filename() 用 findRev 的字符下标去偏移 path_part_decoded.data() 的字节缓冲——路径含中文目录（~/桌面、~/下载等 XDG 目录全是）时取到半个字符开头的残串（实测 "/home/user/桌面/.directory" → "面/.directory"），kfm 的隐藏文件判断因此失效，.directory 被当桌面图标显示。改为按字符 mid() 取后缀并存入新增成员 filename_part_decoded（返回指针保持有效）；childURL() 同款修正。同类"字符下标切字节缓冲"一并清剿：kfm/kiojob.cpp 四处末字符判断（data()[length()-1] → at(length()-1)，原写法在中文目录名下恒判"无结尾斜杠"，影响复制/移动目标判定）、kioslave/file.cpp、kcookiejar.cpp、kdeui/kquickhelp.cpp、keditcl1.cpp 十处。经探针程序复核：修正后中文路径 filename() 取值正确、.directory 不再上桌面。
- **帮助中心一打开即段错误（kdelibs/khtmlw/htmlfont.h）**：HTMLFont::family() 写作 `return font.family();`——Qt1 的 QFont::family() 返回稳定指针，TQt3 按值返回临时 TQString，指针出语句即悬垂，operator== 的 strcmp 逢源必崩（kfm 走同一库全凭运气）。改为把字族存为成员、返回成员缓冲并判空。kdehelp 现正常打开欢迎页。
- **面板不参与焦点（kpanel）**：主面板、任务栏、提示窗与"显示面板"手柄在 noDecoration 之外加 noFocus——焦点跟随鼠标下鼠标移到任务栏不再夺走应用焦点，任务栏按钮对活动窗口首击即最小化（实测点一下图标化、再点恢复）；隐藏面板后留在屏幕边缘的手柄原先未声明装饰，映射时会被 kwm 当普通窗口加标题栏，一并修正。
- **托盘 symbolic 图标（kpanel/snitray.cpp）**：现代状态项的 *-symbolic 单色图标按规范以 alpha 作蒙版染成面板前景色（fcitx5 的 input-keyboard-symbolic 原先找不到 <name>.symbolic.png，退回浅灰彩色键盘压在浅灰面板上成一团灰糊）。现为清晰单色键盘。
- **否决的方案（记录备查）**：曾加 tqt3 补丁 008 令 TQString::ascii() 对 NULL 串返回 ""（恢复 Qt1 语义），实测 KConfig 启动即崩——KDE1 代码大量以 `while ((k = it.currentKey()))` 遍历字典，TQt3 的 currentKey() 按值返回 TQString，"到末尾转成 NULL"正是循环终止条件。已回退并在 tqt3-patches/README 记明：NULL 串的 C 串为 NULL 是移植代码依赖的语义，不得全局更改。
- **验证（复刻环境 1920x1080，staging 构建）**：合成开启后整屏与合成前逐像素一致；K 菜单/桌面右键菜单开合、开窗拖动、最小化→任务栏恢复、标题栏关闭、对话框开关后与基准截图零残差；橡皮筋框选途中 XOR 线条可见、收笔后零残差；分辨率热变更 1920x1080→1600x900 壁纸/面板/图标全部正确重排；注销（kwm 退出）后合成器与守护子壳 3 秒内一并退出；KDE1_COMPOSITOR=0 经典模式同等回归通过。kdehelp 不再崩溃；对话框有标题栏；.directory 不上桌面；托盘图标清晰。
- **未验证项（如实记录）**：残影是否在用户真机上消失无法在本机复刻环境证实（Xvfb 本就不复现），依据是同机 XFCE 合成器路径可用；合成器走的是同一条路径。rc1-7 已打包安装进系统，并以官方会话包装脚本（/usr/bin/startkde-kde1）在复刻环境终验：合成器单实例自动在位、fcitx5 托盘图标清晰、菜单/对话框/拖窗/任务栏首击最小化/恢复/关闭后桌面与启动画面逐像素一致（仅托盘动画区有差），kdehelp 正常打开欢迎页。K 菜单/帮助中心等个别模块菜单仍为英文或旧译法，术语对齐 KDE 6 的工作（§1 目标 4）本批未展开。
- **文档同步**：AGENTS.md §3（kdebase 目录说明、tqt3-patches 清单与数量）、§4（新增构建依赖 libxcomposite-dev/libxdamage-dev/libxfixes-dev/libxrandr-dev）、§7（新增路线图项）；README.md 构建依赖同步；package.sh 运行时依赖补 libxcomposite1/libxdamage1/libxfixes3/libxrandr2、源码包 Build-Depends 同步，版本 rc1-7。

## 2026-09-20（第二十二批：真机报障「点整理桌面后下方任务条跳顶/顶部任务栏消失」根因根治 + 面板时钟乱码根治）

- **根因定位（用户真机截图 + 1080p 虚拟屏复刻）**：用户所述「整理桌面」实为桌面右键菜单「整理窗口」（Unclutter windows）。kwm 的 deskUnclutter/deskCascade 遍历全体客户窗重排（smartPlacement/cascadePlacement），跳过条件仅 iconified/sticky/menubar 三种——kpanel 主面板、任务栏、info_label（均 noDecoration）与 kfm 桌面图标（desktopIcon 位经 dec&255 掩码后同为 0）被当普通窗口卷入：实测直发 KWM 命令 deskUnclutter，底部面板 1920x45 从 +0+1035 跳到 +0+28、任务栏被同位置面板叠压盖没、图标被 smartPlacement 乱扔——与用户描述逐字吻合（1999 原版对 1920 宽全屏面板的 smartPlacement 同样如此，属原版缺陷而非迁移回归；deskCascade 更对 clients.first() 无条件重排）。
- **kwm 修复（manager.C，deskUnclutter/deskCascade 两处）**：跳过谓词追加 getDecoration()==noDecoration（覆盖面板/任务栏/info_label/桌面图标全部"桌面固定件"）；deskCascade 重写遍历——不再对 clients.first() 无条件层叠，统一谓词过滤后首个可重排客户以 re_init=True 起 cascade 原点，普通窗口语义不变。
- **面板时钟乱码根治（kpanel）**：用户真机"时间显示一开始乱码/颜色不对"=时钟 label 多行文本切换缺陷 + 乱码字体族叠加。① set_label_date 弃用按 label 高度切 1/2/3 行文本的 1999 逻辑（setText 后 QLabel 几何不随文本长，首分钟后切多行时日期行被固定高度裁切成一条黑线）——现固定单行时间，星期+日期保留在悬停提示完整展示；② kpanelrc 的 DateFont/DesktopButtonFont 默认值原为 XLFD 串（"*-times-medium-i-normal--12-*"），TQt3 readFontEntry 按 QFont::toString 逗号格式解析成乱码字体族（实测固化 "`@,10,5,unknown,50,0"）——默认值不再写 XLFD，读入后经 QFontDatabase 校验字体族真实存在才采纳；③ 构造期字号收缩循环加 4pt 下限护栏（乱码配置下 pointSize 可能为 -1 致无限自减）。
- **验证**：rc1-6 重编译打包安装；1080p 虚拟屏直发 deskUnclutter/deskCascade 与真实菜单点击三路径实测——面板恒贴底 +0+1035、任务栏独占顶部 +0+0、图标零移动，普通窗口正常重排（unclutter 就位保持、cascade 阶梯排开）；时钟跨分钟 07:17→07:18→07:24 均为干净单行；glm53f 视觉回归 6/6 PASS（整理/层叠/时钟/图标拖动/K菜单残影/最小化恢复）。

## 2026-09-20（第二十一批：残留/任务栏/图标拖动三族报障的架构级根治——backing-store 强制 NotUseful + 面板隐藏态不持久化 + 插件路径唯一化 + 输入形状全矩形）

- **方法论**：按用户指令做架构级修复（拒绝小修小补）。网络检索证实 X11 残留机制（Xlib 手册 Expose 一节、X.Org 2009 立场：backing-store/save-under 从来不是保证，应用必须正确响应 Expose）；在 1920x976 +bs 虚拟屏以已安装二进制复刻真机全链路取证（xev 逐窗事件、被动抓取探针、gdb/strace、会话日志快照）。
- **屏幕残留根治（tqt3-patches/007 + kwm 同款）**：真机 Xorg backing-store=WhenMapped 下窗口 unmap 后服务器自认内容已保存【不发 Expose】→ 客户端永不重绘 → 关窗/最小化/面板移动后屏幕残留、进程死亡后整屏冻结帧（用户三张报障截图的总根）。X11 窗口该属性默认 copy-from-parent，全体窗口静默继承 WhenMapped。补丁 007 在 TQWidget::create() 对全部自建窗口显式设 NotUseful；kwm manage() 对外来客户窗同款。实测：+bs 虚拟屏关闭窗口后原区域干净还原为壁纸（修补丁前必留残影）。
- **任务栏乱跑/点不动根治（面板隐藏态持久化毒源）**：kpanel 把"用户点击边缘手柄隐藏面板"的临时状态写进 kpanelrc（PanelHidden）并跨会话恢复——登录后面板主窗直接 Withdrawn 启动，屏上只剩背衬残影冒充面板，任务栏/手柄点击全部落空，残影与真窗口错位即"任务栏乱跑"。修复：隐藏态不再跨会话恢复（每次会话可见态启动，隐藏仅本次会话内生效）；顺带修正 872 行对已删变量的残留引用。实测：面板主窗 IsViewable、最小化窗口经顶部任务栏按钮点击成功恢复（两轮）。
- **Qt3 插件目录按用户指令全面收敛**：TQt3 的 libraryPaths 默认叠加烧入路径+应用目录+TQSettings（~/.qt/qtrc 被本机 KDE3/Trinity 全家桶写入 libraryPath=/opt/trinity/… 等 4 条），输入法/图像插件跨树重复注册。KApplication::init() 现主动 setLibraryPaths([$KDEDIR]/tqt3/plugins) 整体替换——KDE1 会话不再与 Trinity 冲突；并清理 qtrc 里的历史毒源行。实测会话日志 "Feature xim already defined" 归零。
- **图标"有的拖得动有的拖不动"根治（输入形状全矩形）**：图标窗 Bounding 形状=位图∪字形掩码，输入命中默认继承 Bounding——字形间隙/透明角点击穿透到根窗（变框选），各图标掩码实心度不同造成随机体验。现显式设 Input 形状=全窗口矩形（视觉异形保留）。2026-09-08 曾因"点击穿透"撤销过 Input 方案——当时穿透实为 kwm 对图标窗的被动抓取吞事件所致，本轮 kwm 侧已同步免抓取，两修配套。
- **kwm 按钮抓取治理**：doButtonGrab 对 noDecoration/desktopIcon/kpanel 类窗不装 AnyButton 被动抓取（面板/图标无需 WM 点击处理，ReplayPointer 回放对其子部件不可靠——xev 三层实证）；manage() 读完装饰/类名后重跑 doButtonGrab 撤销构造期误装；buttonPressEventFilter 兜底分支补 ReplayPointer 解冻。
- **布局错位固化根治**：KRootWidget::update() 原在尾部无条件 saveLayout——启动竞态期间任何被扰动的几何都会被写盘固化、下次登录复现错位（4 秒布局重申还会再固化一次）。现仅在图标集合增删时保存；纯位置换算不落盘。
- **构建/打包**：tqt3-patches/004 重复 diff 体去重（历史隐患，重建树时首次暴雷）；全量重建（含 tqt3）+ 打包 1.2.0~rc1-5 安装进系统（旧 rc1-4 清理）。
- **复刻环境回归**：图标单击选中/双击开窗、关窗零残影、刷新 ×3 面板几何稳定（X0Y931 前后一致）、最小化→任务栏恢复两轮成功、输入法候选窗弹出。
- **glm53f 视觉全面回归（rc1-5 终验，8/8 PASS）**：① 图标逐个拖动 8/8 全部成功（输入形状修复实证；个别图标 mouseup 后 1-2 秒几何才提交到位，不影响功能）；② 最小化→任务栏按钮点击恢复 2/2 成功；③ 关窗与最小化后原窗口区域放大目视纯壁纸、零残影（背衬存储修复实证）；④ 刷新 ×3 上下两条几何一字未动；⑤ K 菜单 3 轮开合零残影、菜单项全中文；⑥ kedit 内 fcitx5 预编辑+候选窗（1.中文 2.中温…）+选字"中文"上屏端到端通畅；⑦ 双击主文件夹开窗、中文文件名无乱码、新建文件图标刷新即现、删除即消失；⑧ 六核心进程+fcitx5 全存活，整屏净洁。

## 2026-09-19（第二十批：真机复刻环境复现六项用户报障——动态库插件路径污染根治 + 任务栏恢复链路修复 + 面板/图标点击抓取治理）

- **方法论**：在虚拟屏（1920x976 + backing store，与真机 Xorg 同参数）上以「已安装的 /usr/kde1 二进制 + 官方 startkde-kde1 包装脚本」完整复刻真机登录路径，逐项复现用户六项报障（图标堆左上/菜单残影/图标拖不动/输入法没了/最小化异常/桌面不刷新），全程视觉+事件级取证（截图比对、xev 事件掩码、gdb 守点、被动抓取探针、X_KillClient 日志考古）。
- **动态库插件路径污染根治（打包缺陷，真机会话从开发树加载插件）**：`/usr/kde1/tqt3/lib/libtqt-mt.so` 的烧入插件路径一直是 `/home/user/debain_deb/kde1/tqt3-build/plugins`（build.sh 只修正了 staging 副本，package.sh 却直接从 tqt3-build 拷贝未修正的库）——安装后的会话因此从**开发构建树**加载输入法/图像插件，并与系统 Trinity 目录叠加致插件重复注册（真机会话日志持续刷 `Feature xim already defined`）。修复：package.sh 改从 staging 取库（含修正），并加打包后校验（库内出现开发树路径即报错退出）。实测安装后会话仅剩与系统 Trinity 目录的良性去重告警，输入法插件由我方版本胜出（候选窗实测正常）。
- **任务栏左键点击丢失（"最小化后无法恢复"）定位到三层机制**：① kwm 对每个受管客户装 `AnyButton` 同步被动抓取，点击被冻结后靠 `XAllowEvents(ReplayPointer)` 回放；② 实测面板区域子窗（任务按钮等）**收不到左键的 press/release**（xev 三层——按钮/任务栏框/面板——全零事件；而 Button3 因被显式松开走直投递、右键菜单正常弹出，任务栏右键"窗口操作"菜单实证可达）；③ 据此把任务栏按钮的动作迁移到**按下链路**（与右键菜单同一条已验证可达的路径）：kpanel 的 `taskbarPressed` 现处理左键（活动且当前桌面→图标化，否则→激活/恢复），`taskbarClicked` 由 `k1_taskpress_handled` 徽标抑制重复动作。
- **桌面图标窗点击加固**：kwm `doButtonGrab` 对 desktopIcon 装饰窗（kfm 桌面图标）不再安装 AnyButton 抓取——图标窗不需要 WM 的点击处理（无标题栏/移动/缩放），跳过抓取后单击/双击/拖动直达 kfm 事件路径，消除抓取-回放链路的整类脆弱性（实测单击选中/双击开窗/拖动落格全部正常）。
- **过滤器兜底解冻**：`buttonPressEventFilter` 在"点击落在受管客户窗的非客户子窗且本函数不消费"的兜底分支原为直接 `return false` 且不解冻——补 `XAllowEvents(ReplayPointer)+XUngrabPointer+XSync`，确保任何路径都不再有被冻结而丢失的点击。
- **复现值/未复现值（诚实记录）**：复刻环境实测**通过**——图标单击选中/双击开窗/拖动落格、K 菜单与启动器、刷新桌面（新建文件图标即时出现）、kvt/kedit 中 fcitx5 拼音候选与上屏；**未复现**——菜单残影（K 菜单/右键菜单开合三轮像素零残留）、图标堆积（用户所见为会话进程死亡后的冻结帧：真机会话曾整组进程消失，屏上留下最后画面；另有布局文件被测试拖动固化的错位，已重置）。**未解决**——任务栏左键恢复在复刻环境仍不生效（按钮窗对左键不可达的根因未完全定位；按下链路改造已就位，待真机验证）；kwm 与系统 Trinity TQt3 的插件目录仍会被扫描（系统包合法拥有该目录，需 TQt3 侧路径裁剪补丁，留待专项）。
- **交付**：全量重建并以 `1.2.0~rc1-3` 重新打包（7 个二进制包 + 源码包，旧 rc1-2 已清理），`dpkg -i` 安装进系统并验证：kde1-core 1.2.0~rc1-3、系统库 `qt_plgpath=/usr/kde1/tqt3/plugins`、kwm/kpanel 为最新构建。

## 2026-09-19（第十九批：glm53f 视觉验收驱动的四大缺陷根治——新建崩溃/模态输入死锁/拖放路由/XIM 终端接入）

- **方法论**：glm53f 子代理（配思考档位）在 :99 虚拟桌面执行 14 场景视觉验收——每步操作后截图并亲读图像判定（窗口标题/菜单项/上屏文字），10 PASS / 3 FAIL / 2 功能缺口；主代理对每个 FAIL 复现、gdb/strace/xev 取证、修复、回归。
- **桌面右键"新建→文件夹"确定性静默崩溃 krootwm（T07，2/2 复现）**：根因是又一处 Qt1→Qt3 语义差异——**TQt3 的 QPopupMenu 自动分配 id 为负数**（Qt1 为 0 起正数），activated(int) 传回的 id 被 1999 代码当 templatesList 索引，at(负数) 返回 NULL 指针喂给 strcmp。修复：indexOf 把菜单 id 映射回项序号（krootwm slotNewFile 与 kfm KNewMenu 两处同修）。
- **菜单内弹模态对话框输入死锁（T07 深层/T13 同源）**：修完崩溃后对话框能弹出但 OK/回车全部无效——xev 对话框窗零事件、gdb 栈停在 QDialog::exec。根因：TQt3 弹出菜单的指针/键盘 grab 在 activated 信号返回后才释放，信号内嵌套 exec 模态对话框 = grab 悬挂在已隐藏菜单上、对话框全程收不到输入。修复：singleShot(0) 把对话框推迟到信号返回之后（krootwm slotNewFileDialog/kfm KNewMenu::slotNewFileDialog 两处，Qt 标准规避模式）。回归：新建"最终成功目录"真实落盘、图标上屏。
- **图标间拖放无文件操作语义（T08，中）**：拖 ss 到主文件夹图标只重排不移动。根因：findRootWindow 的壳进程排除（WM_CLASS 含 kwm）跑在 WM_STATE 客户端甄别/框架下钻**之前**——而所有被管理窗（含桌面图标、kfm 文件窗）都 reparent 进 WM_CLASS="kwm" 的 kwm 框架窗，几何命中必中框架、被当壳丢弃、退回根窗广播变成图标重定位（拖文件进任何窗口同病）。修复：先"有 WM_STATE 即客户端/无则下钻一层找客户端"，壳排除只施于最终候选窗（kpanel 隐形工作窗仍被正确排除）。
- **kvt 无法经 fcitx5 输入中文（T11，严重）**：同屏 xterm 探针正常、kvt 按键原样 ASCII 上屏——kvt 已有 imEndEvent 提交钩子与 -inputstyle root 注入，但 TQt3 里部件必须显式 setInputMethodEnabled(true) 才会成为输入上下文宿主，否则 x11ProcessEvent 键路径的 getInputContext() 恒空、按键不经 XIM 过滤。修复：kVt 构造 setInputMethodEnabled(true) + setMicroFocusHint 触发 IC 惰性创建。回归：kvt 内拼音预编辑→候选窗（1.中文 2.周文…）→选字"中文"上屏全链路通。
- **kfm WebKit 内核切换崩溃链（T10，部分根治）**：三层修复——① webview 子进程 XInitThreads+GDK_BACKEND=x11（原 XCB 线程序列断言中止）；② fork 子进程关闭全部继承 fd（含 kfm 的 X 套接字，防连接状态纠缠）；③ slotWebEngine 弃同步 view->repaint() 改 XClearArea 异步 Expose（gdb 栈实证 repaint 在 Paint 分发路径 SEGV）。回归：连续 5 次切换 kfm 全程存活、SEGV/XCB 断言零发生。**遗留**：webview 子进程仍以 BadWindow 早退、WebKit 视图未真正上屏；且首次切换偶发 kfmlib 自愈拉起第二个 kfm 进程——双内核渲染链路需下批专项（XEmbed socket 语义与子进程存活时序）。
- **回收站右键无"清空回收站"（T09，中）**：Trash.kdelnk 图标是 Type=Application 条目（Exec 含 trash:/），isTrash 只认指向回收站目录的 file: URL 故判否。修复：openPopupMenu 读条目 Exec 含 trash:/ 即按回收站图标处理；空置检查改 opendir(KFMPaths::TrashPath())（原对 .kdelnk 路径 opendir 必败、"清空"永可用）。
- **其余**：ksirc/puke 7 文件同型丢失 else 修复（带父构造被无父构造覆盖=泄漏+父子关系断）。
- **回归汇总**：新建文件夹全链路（对话框/落盘/图标）、kvt fcitx5 输入、刷新桌面/K 菜单/双击/拖动/排列（第一轮已验）保持通过；会话日志 0 SEGV/0 X 错误。

## 2026-09-19（第十八批：全库"丢失 else"系统性根治 + 双击主文件夹/XIM 通道/登录图标错位三大功能修复 + 构建系统增量失效修复）

- **方法论**：glm53f 代理类型因思考档位配置无法启动，功能测试改由通用后台代理在 :99 虚拟桌面执行 13 场景手册（截图/像素对比/窗几何取证），源码审查由 Explore 代理对照 1999 基线（6f2ba0cd）逐 diff 核对修改段；两路发现交叉定位。
- **底座迁移成批丢失 `else`（全库系统性缺陷，70+ 处）**：TQt3 底座迁移提交曾整批删除纯 `else` 行——凡其后为副作用语句的全部成为实锤功能缺陷。脚本对照基线自动恢复 71 处（51 文件）+ 手工修复 4 处，高危三连：① kfmgui readProperties 四组"每目录视图配置"读出即被全局默认覆盖（长/短视图、隐藏文件、HTML 视图局部设置全失效）；② kfmview 橡皮筋框选的 stopAutoScrollY 无条件执行（框选拖到窗口上下边缘自动滚动失效）；③ kwm doPlacement 的 randomPlacement 无条件执行（Smart/Cascade 窗口放置策略全失效）。其余：kpanel 时钟恒 24 小时制且日期行恒丢、文件属性串执行位恒 '-'、书签图标全变 www.xpm、kcharsetsdata 显式字符集转换每字符重复追加、kfilesimpleview 方向键行号复位、kppp 月度统计 ≥1MB 恒空串、kcontrol/kdm/kdehelp/kmenuedit/kdenetwork/kdeutils 各处共 60+。
- **双击主文件夹无反应根治（1999 原生缺陷）**：applnk/Home.kdelnk 的 `Exec=kfmclient1 folder %u file:$HOME`——kfm 的 Exec 由 fork+execvp 直发全程无 shell，`$HOME` 从未有人展开（1999 年同样如此），execvp 收到字面 "$HOME" 路径 stat 必败。kbind.cpp runCmd 分词前展开 $HOME：双击打开与拖文件进主文件夹（folder 子命令多参数→moveClient 的正确语义）一并恢复。沙箱实测：单击仅选中、双击开窗（带标准标题栏、中文文件名正常）、双击回收站开 XDG trash 窗。
- **XIM 通道整体缺失根治（fcitx5/fcitx 全失效的直接根因）**：TQt3 的 XIM 输入法是插件（inputmethods/libqxim.so），而 build.sh 与 package.sh 都只拷 imageformats 插件——所有 KDE1 程序无 XIM，kedit 按键直落、无候选窗。两处补拷 inputmethods 后实测：kedit 中 Ctrl+Space 激活 fcitx5 → 拼音预编辑 → 候选窗（你好/尼豪/…）→ 选字上屏，全链路通。
- **登录图标错位确定性自愈**：会话启动三方竞态（kfm/kpanel/kwm 相差 1-2 秒）下图标偶发被挪到错误网格且此后不自愈（实测同一布局文件一次登录整齐、一次主文件夹漂到第 2 列，需手动刷新才复位）。KRootWidget 构造尾部加 4 秒一次性 QTimer 重申布局（update() 幂等），竞态窗口内无论谁动过图标统一按布局文件复位。
- **构建系统增量失效修复**：build.sh 的 built/installed 标记一次性生效后永不再跑 make——首次构建后的任何源码修改被无声跳过（实测改 55 个源文件重跑，staging 产物纹丝不动）。改为每次都跑 make（时间戳增量）与 make install，仅缓存 configured；头部注释同步。
- **其余修复**：① kbind kfm_ico_decode_bmp 掩码尺寸失配——img smoothScale 到 32 后掩码仍按原始 48/64 构建，setMask 被 TQt3 尺寸校验拒绝、带透明 ICO 图标透明度全丢（掩码同步缩放）；② kwm/kpanel 的 _XEMBED_INFO 按 XA_CARDINAL 请求恒读空（GTK/Electron 把类型写成该原子自身）→ 改 AnyPropertyType、写回沿原子类型；③ kwm main.C 三条点击探针 fprintf 清理（每击鼠标刷 2-3 行 stderr）；④ startDrag 四处调用方改传 strlen 字节数（UTF-16 字符数当字节传的残留）；⑤ kfmpaths 默认图标补齐弃 system("cp '…'")（注入面+sprintf 编码坑）改 QFile 读写拷贝；⑥ kapp.cpp DND 属性缓冲 1999 原生泄漏（XFree 补齐）；⑦ kwm.cpp 标题属性按长度构串（NUL 不保证的越界读）；⑧ root.cpp 1999 原生"打开方式"多选 bug（循环变量 s 从未使用）+ 三段死代码清理；⑨ bg.cpp 壁纸缓存键 sprintf→QString 拼接（中文壁纸名 UTF-8 安全）。
- **史实澄清**：历批 CHANGELOG 所称"kwm 内置 kfm 看门狗"实为 kdelibs/kfmlib 的 KFM 客户端自愈（IPC 发现服务端死亡即 system("kfm -d &") 拉起），kwm 本身无看门狗；手动杀 kfm 后若无任何 kfmclient 调用者，桌面图标不会自动恢复。
- **回归**（:99 虚拟桌面全电池）：刷新桌面×3 像素级稳定（AE 仅登录自愈一次归位差）、K 菜单开合×3 零残影、单击选中/双击开窗、图标拖动组保形语义正确、排列图标（含确认框交互）、fcitx5 选字上屏、六核心进程+fcitx5 全存活、会话日志 0 个 X 错误。

## 2026-09-07（第十七批：双击平台机制化 + kfm 滚轮支持 + ICO 图标 32px 标准）

- **双击可靠性**：弃手搓时序判定，改接 Qt 的 MouseButtonDblClick（mouseDoubleClickEvent 承接 openURL，单击仅选中），kfm 启动时 QApplication::setDoubleClickInterval(800) 全局放宽（默认 500，容纳 VNC 转发链路抖动）。复刻环境连测 3 组双击全开。
- **kfm 滚轮**：KHTMLView 为 Qt1 血统部件（早于鼠标滚轮时代）无 wheelEvent——新增：delta/40=行数映射到垂直滚动条 setValue（经既有 valueChanged→slotScrollVert 链生效）。探针实证：悬停激活窗口后 Wheel 事件可达（指针瞬移未激活时事件被 kwm 被动抓取吞掉，真鼠标连续移动天然满足激活）；/usr/share/doc 大目录实测 4 格滚动内容位移生效（壁纸目录无反应系内容未溢出、滚动条 max=0 属正常）。
- **ICO 图标 32px 标准**：kfm 自带桌面图标均为 32px xpm，ICO 子图（钉钉 48/64）超 32 时 smoothScale 到 32，视觉与原生图标一致。
- 注：测试会话经多次杀进程迭代后 kfm 僵尸 pid 文件与 kwm 看门狗复活竞态频发，开发期重启 kfm 的正确姿势：删 pid 文件后杀一次（kwm 自动复活），或整机重启会话。

## 2026-09-07（第十六批：透明勾边标签根治——KCharsetConversionResult 双绘制路径分叉 + 掩码同光栅化器）

- **用户否决回退方案**（默认切色块标签），要求按 KDE3/xfdesktop 的细节水准修复勾边路径本身。
- **首字左半裁剪根因（双绘制路径分叉）**：paintEvent 画标签用 `(const char*)conversion` 取 QString 走 drawText(QString) 路径（完好）；而掩码与描边此前用 `conversion` 对象版 drawText(KCharsetConversionResult)——该路径按 charset 分段换字体，首段 CJK 的左半笔划被裁（真机/VNC 实测"主"字左半不显示）。两路径字形光栅不一致，掩码与绘制永远对不齐。
- **掩码同光栅化器（对齐现代工具包做法）**：KDE3 kdesktop（单图标视图控件）与 xfdesktop（单表面 pango）都不做逐字形 XShape 掩码、以 alpha 通道保证形状与绘制对齐；本项目保留 KDE1 逐图标异形窗架构的等价物：标签掩码改为"QPixmap 上以与 paintEvent 完全同款的字体与 9 向偏移画白字（Xft 光栅化）→ convertToImage 亮度阈值化 → QBitmap"——掩码与屏幕绘制出自同一光栅化器同一绘制路径，逐点对齐。勾边默认样式保持 Style=1。
- **双击判定容差放宽**：500ms/6px → 800ms/12px（VNC/Remmina 转发链路两击间隔与抖动实测超限，用户 VNC 双击失效）。
- **验证**（真包装复刻环境）："主文件夹"四字完整白字黑边；拖动精确落格 ((0,0)→(3,3))；双击钉钉启动。
- 注：kwm 内置 kfm 看门狗（kfm 死亡即自动复活）——开发期手动重启 kfm 必产生双进程竞态，正确做法是杀一次让 kwm 复活或整机重启会话。

## 2026-09-07（第十五批：拖放广播投递根治——真机"图标拖不动"的总根因）

- **定位方法**：构建"真机完全复刻环境"（真 startkde-kde1 包装脚本 + /usr/kde1 包 + 1920x976 +bs Xvfb + VNC），探针逐步收窄断点（交付前全部清理，含一批以转义字节形态漏删的旧探针）。
- **总根因（kdelibs drag.cpp rootDropEvent）**：桌面拖放的 drop 经根窗广播（DndRootProtocol）送达 KRootWidget 的 drop zone——但其宿主窗是**永不映射的隐藏窗**，而 1999 年的广播实现**跳过所有未映射窗**→广播永远送不到接收者。历史会话"偶尔能拖动"纯系图标窗恰未被 WM 装框、作为根子窗顶替接收的偶然（kwm 装框时机竞态即"时灵时不灵"）。修复：广播不再跳过未映射窗（XSendEvent 对未映射窗合法送达其客户端，无 DND 处理器的进程收下即弃）。
- **findRootWindow 壳进程窗口排除**：kpanel 持有大量隐形工作窗（实测数十个 960x390、有 WM_STATE 的映射窗）几何覆盖桌面中部，几何命中后 drop 消息石沉大海——按 WM_CLASS 排除 kpanel/kwm/krootwm/kbgndwm/kaudioserver/kwmsound/kcminit（图标窗与 kfm 文件窗类名 kfm 不受影响，命 中即视同裸桌面走根窗广播）。
- **padsp 预载收窄**：会话包装脚本原以全局 LD_PRELOAD 注入 libpulsedsp（其 libc 钩子有干扰嫌疑且属粗放用法）——改为仅 kaudioserver 进程级注入（wrapper 导出 KDE1_PULSEDSP，startkde 拉起 kaudioserver 时注入），其余进程零预载。
- **验证**（真包装复刻环境）：三轮拖动全部精确落格（(0,0)→(3,3)，后两轮点空格正确框选）；双击钉钉启动 Electron；kaudioserver 存活；kfm/kaudioserver 的 LD_PRELOAD 均已隔离。

## 2026-09-07（第十四批：桌面图标统一双击打开 + 用户实测四反馈处置）

- **双击打开统一交互**（用户实测：钉钉单击即开、其余图标双击，行为不一致且单击即开与拖动互相干扰——轻拖被当点击误开窗口、遮挡桌面后拖动全废）：KRootIcon 记录两次按下时刻/位置（500ms 内、位移 <6px 判双击），单击只选中，双击才 openURL；拖动路径不受影响（阈值判定先接管）。沙箱实测：单击零窗口弹出、双击 Home 开 kfm 窗、双击钉钉启动 Electron。
- **图标"复制"叠影**：系历轮自动化拖动测试把 Home/Trash/模板/钉钉/sss 拖至第 7 列（x≈650 中部竖排），视觉似另一堆图标的复制——布局文件重置为整齐两列；测试残留 exec-test.desktop 清除。
- **勾边"消失"**：:97 终版构建实测勾边完好（白字黑边），真机所见为旧会话未注销重登（修复在 00:17 之后的包里）。
- 注：拖动时灵时不灵问题与单击误开窗口同源（误开的窗口遮挡落点），双击化后消除；如仍有残留再行取证。

## 2026-09-07（第十三批：现代 .desktop/ICO 全面接入 + 1999 悬垂指针/图像处理器覆盖两大陈年根因 + 图标交互三修）

- **方法论**：glm53f 子代理在 :98 地毯式扫描（12 场景 5 PASS/7 FAIL）+ 用户 VNC 连入 :97 实测反馈，探针逐层取证（全部于交付前清理）。:97 以 /usr/kde1 包+fcitx5+dbus 完整复刻真机登录。
- **现代 .desktop 全链路**（钉钉报障三连根因）：① magic 规则 + openKConfig 接受 `[Desktop Entry]` 组头与组名回退（1999 只认 `# KDE Config File` 头 + `[KDE Desktop Entry]` 组）；② initFilename 认 .desktop 后缀 → Name=钉钉 正确显示；③ **带 +x 的 .desktop 不再被判可执行文件**（deepin/玲珑应用安装即 777，原逻辑把 INI 文本当 shell 逐行执行，sh 报 `%u: not found`）——检测桌面条目文件头放行到内容 magic 路径。
- **kimgio PNG 处理器撤销注册**（陈年根因一）：kfm HTML 组件初始化时 kimgioRegister() 以 1998 文件版 PNG 处理器覆盖 TQt3 内建——文件加载侥幸可用，loadFromData 被劫持到 fopen(垃圾文件名) 必败。撤销后内建 PNG（文件+内存双通道）恢复。
- **getPixmapFile 悬垂指针**（陈年根因二，1999 原生 bug）：返回栈上局部 QString 的 data()——短路径靠堆内存侥幸，长路径（现代应用绝对路径 Icon）返回即覆写成垃圾串。KFolderType/KDELnkMimeType 增加成员 QString 终身持有。
- **ICO 图标支持**：kfm_load_ico 容器解析（≤64px 子图优先：PNG 直读 + BMP 子图自研解码 32/24/8bpp；仅有大图时 PNG smoothScale 48——256 大图曾顶穿 88px 网格数学出屏）。钉钉 logo.ico 64px 正确上屏。
- **图标交互三修**：① ShapeInput 全矩形命中区（视觉仍异形透明，命中含字形间隙与图文间隙——"鼠标不容易点中"根治）；② 拖动落点重写为"松手即落点"（原增量+半格放大取整保形平移，抓中部恒偏半图标）；③ 宽标签居中负偏移钳制（215px 钉钉名曾算出 x=-63 出屏）。
- **运行期插件路径烧入修正**：Qt3 configure 以 $TQTDIR（构建树）生成 qt_plgpath，与系统 TDE 插件目录叠加致图像/输入法处理器重复注册——build.sh 安装步骤二进制改写为 /usr/kde1/tqt3/plugins。
- **验证**（:97 复刻环境）：钉钉双击真实启动（Elevator→Electron 8 进程、零 sh 报错）；图标拖动精确落格；exec-test.desktop 执行链通；任务栏贴边。

## 2026-09-04（第十二批：+bs 真机级沙箱定位四连根因——壁纸进程启动即亡/拖放三重死路/图标 URL 编码错配/画布架构拆除）

- **方法论**：用户 VNC 连入 +bs Xvfb 虚拟桌面实测反馈问题，探针逐层取证（kwm/kfm/drag.cpp 临时 fprintf，交付前清理）。+bs（backing store WHEN MAPPED）与真机服务器行为一致，此前 Xvfb 默认无 backing store 导致"沙箱不复现、真机必现"。
- **kbgndwm 启动即亡（真机"壁纸设置无效、永远黑背景"根因）**：bg.cpp 的 `static TQPixmap kbg_root_pm` 文件级静态对象在 main() 前、TQApplication 未构造时初始化，TQPaintDevice 构造直接 tqFatal 退出——kbgndwm 整个会话不在场，壁纸命令全部无响应；根窗背景 pixmap 随进程死亡被 X server 释放、背景变 None → 黑屏。改为函数内惰性指针（首次调用必然在 TQApplication 之后），刻意不 delete。
- **画布方案整体拆除（回归 KDE1 原生根窗背景架构）**：KDE3 kdesktop 是"壁纸+图标合一窗"、twin DesktopLayer 只为这一个窗口兜底（tdebase kdesktop/bgmanager.cpp、twin/layers.cpp 实读确认）；本项目的画布（kbgndwm 壁纸窗 + kfm 独立图标窗）是两种架构的杂交，erase-pixmap 与 QPixmapCache 隐式共享 X 句柄、暴露修复填出垃圾纯色（+bs 沙箱复现：K 菜单开合整屏纯色化）。拆除后壁纸=根窗 X 背景（服务端填充，零客户参与）：kbg_apply_wallpaper 深拷贝进持久 pixmap（Image 往返）→ XSetWindowBackgroundPixmap + XClearArea 整屏填充；_XROOTPMAP_ID/ESETROOT 属性改引持久句柄不再悬垂。kwm 的 KWM_KEEP_AT_BOTTOM/bottom_windows（DesktopLayer 协议）随之移除。
- **拖放三重死路（真机"图标无法拖动"根因，kdelibs drag.cpp）**：① startDrag 收到 QString::length()（TQt3 为 UTF-16 字符数）当字节长度 memcpy——中文 URL 在多字节序列中间截断（探针实锤接收端收到 'file:/home/user/桌<残字节>'），改为 strlen 实测字节长度；② findRootWindow 用 XTranslateCoordinates 纯几何命中：拖拽幽灵窗自命中 + kwm 残留空框架窗（几何覆盖桌面）命中后 drop 消息石沉大海——排除自命中、未映射窗，并以 WM_STATE 属性甄别客户端窗（框架窗下钻一层取其客户端子窗，皆无则 None 走根窗广播）；③ mouseReleaseEvent 把 drop 发给 dndLastWindow（其跟踪赋值 1999 年即被注释、恒 0，XSendEvent(0) 被静默吞）——改投松手时指针下的真实窗口。
- **kwm doButtonGrab 回退**：恒抓 AnyButton/AnyModifier（第九批为 FFM 点击置顶引入）让每次点击经 kwm 冻结→ReplayPointer 回放，真机拖放的 release 投递不稳。回退 1999 语义（未激活窗恒抓、激活窗只留 Alt 组合），拖放事件流不再经 kwm 中转。
- **图标 URL 编码错配（kfm root.cpp）**：update() 对文件名 encodeURL（%XX 形态）而 desktopDir/布局文件/拖放目录判定全是原始字节串——XDG 中文目录（~/桌面）引爆 strcmp 处处失配，图标拖动被误路由进"复制"分支。图标 URL 恢复 RAW（1999 年纯 ASCII 下 encodeURL 本是空操作）；slotDropEvent 目录比较前 decodeURL 兜底仍编码的数据源（kfm 视图拖出）。
- **回归（+bs 沙箱全链路）**：K 菜单/右键菜单开合与刷新桌面像素级零差异；图标拖动 RAW 与曾编码文件名均精确落格并持久化（(5,4) 与落点换算网格一致）；壁纸矩阵（换内置壁纸/纯色/换回/0 字节坏文件）kbgndwm 全程存活且即时生效。

## 2026-09-04（第十一批：真机（本机 :0）菜单残影根治 + 图标网格适配中文）

- **环境澄清**：用户确认测试环境即本机真实显示器（退出 XFCE 后经 lightdm 登录 KDE1，Xorg vmware 驱动 1920x976，backing-store WHEN MAPPED）——Xvfb（backing-store NO）与真机的服务器行为差异确为"沙箱不复现、真机必现"类问题的分野。
- **僵尸菜单残影（tqt3-patches/006-popup-hide-force-expose.patch）**：真机 K 菜单（经 krootwm 的 kpanel:go+x+y 在点击处弹出）关闭后，菜单像素烙在桌面壁纸与图标上。补丁 004 已去除 Qt 弹窗 save-under 请求，但真机恢复仍走服务器位图路径且 vmware 驱动下不可靠。补丁 006 在 TQWidget::hideWindow() 对 WType_Popup 窗 XWithdrawWindow 之后 XSync 等卸载生效，向根窗全部可见 InputOutput 子窗与根窗自身在弹窗矩形内 XClearArea(exposures=True)——协议保证必发 Expose，与服务器行为完全解耦（004 去依赖、006 主动兜底）。沙箱像素级验证：K 菜单开→关后全屏与初始态零差异。
- **桌面图标纵向压叠（config-kfm.h 网格默认值）**：KRootIcon 窗高 = 48px 图 + 5 + 字体 ascent+descent + 4；TQt3/Xft 现代中文字体下实测约 74px，超过 1999 年西文位图字体时代的 70px 默认网格，相邻图标互相压叠。DEFAULT_GRID_WIDTH/HEIGHT 70→88。
- **壁纸配置**：真机测试期间控制中心操作把 desktop0rc 的 UseWallpaper 关为 false（纯色背景），恢复为 absolute_zero.jpg 平铺。
- 附：坏区域三道防线回归通过（80x60 坏区域下刷新布局不动）。

## 2026-09-04（第十批：刷新桌面黑屏/图标挤作一列/拖拽残影根治）

- **定位**：用户真机症状（刷新桌面黑屏、图标挤在一起、拖动一圈圈、菜单点击不消失）在 Xvfb 沙箱全部无法复现；比对发现用户屏幕分辨率在 VirtualBox 自适应下持续变化（截图 1920x948 vs 宿主 1920x976），锁定"分辨率热变更"相关路径。逐条实证后确认两处根因：
- **图标挤成一列（kpanel 坏工作区域 + kfm 无防御）**：kpanel 的 1999 年 doGeometry 公式混用 QApplication::desktop() 过期缓存（TQt3 -no-xrandr 下永不过期）与面板参考几何，分辨率变化后可算出极小/负值区域写入 KWM_WINDOW_REGION_N；kfm"刷新桌面"update() 按坏区域把全部图标判越界，findFreePlace 从 (0,0) 起把图标挤进一列并 saveLayout 固化（用户真机布局文件实存全 0 列坏布局）。三道防线：① kdelibs KWM::setWindowRegion 写入口拒收宽/高非正值；② kfm KRootWidget::getWindowRegion 弃用不足四格的坏区域回退全屏几何；③ kfm update() 检测"同列数超一列容量"的坏布局指纹自动 rearrangeIcons 自愈（列优先装箱自动换列，误报率为零）。沙箱实测：手工写入 80x60 坏区域后刷新桌面，图标布局保持不动。
- **刷新黑屏/残影/菜单僵死（kwm refreshScreen 黑窗 hack）**：1999 年实现映射一个全屏黑窗再销毁，靠服务器在销毁后给被遮窗发 Expose 逼全员重绘——该机制依赖服务器 backing store 决策：Xvfb（无 backing store）下总发 Expose 故沙箱不复现；真机 Xorg（vmware/vbox 驱动，backing-store WHEN MAPPED）下内容保留行为各异，实测映射后桌面发黑、留下条纹残影，黑窗的映射/销毁还会打断 Qt 弹出菜单的 grab 时序（菜单点击不消失）。改为对根窗全部 InputOutput 子窗与根窗自身逐个 XClearArea(exposures=True)——X 协议保证必发 Expose，与 backing store 完全解耦；InputOnly 窗（fcitx 输入窗等）跳过以免 BadMatch。原 backing_store 临时改写作废逻辑一并删除。沙箱实测：刷新后壁纸/图标/面板完好，session.log 零 BadMatch。

## 2026-09-04（第九批：按用户指令移植 KDE3 架构——kwin 分层堆叠与首击拦截）

- **方法论**：用户指出问题依旧并要求参考 KDE3（/home/user/debain_deb/kde3，Trinity 3.5.10 源码）彻底改写。取证：用户 09-03/09-04 多次全新登录测的已是新包，问题在其环境真实存在——第八批的"点击置顶验证"实为边框假阳性（点击恰落在 kwm 框架边框，走的是标题栏绑定路径）。
- **点击内容不置顶——真根因（client.C doButtonGrab）**：1999 年 kwm 只对"未激活"窗口在客户窗上装 XGrabButton(AnyButton, AnyModifier, GrabModeSync)（点击先冻结给 kwm 执行 CommandWindow* 绑定后 ReplayPointer 回放），激活窗只留 Alt 组合——纯点击直达应用。用户 kwmrc 为焦点跟随鼠标，悬停即激活：被遮挡的已激活窗口点内容 kwm 永远收不到（git 考古实锤该机制为 1999 原生设计，非迁移丢失）。对齐 kwin 的首击拦截：doButtonGrab 改为恒抓 AnyButton/AnyModifier；配合 buttonPressEventFilter 的已激活提升分支（第八批已加，此前事件根本到不了）。沙箱实测：点击被遮挡窗口内容区（避开边框）堆叠翻转置顶。
- **桌面层协议（kwin DesktopLayer 移植，根治图标互压）**：新 KWM_KEEP_AT_BOTTOM 客户端消息；kbgndwm 画布注册为桌面层；kwm 的 raiseClient/lowerClient 等一切堆叠操作收尾统一 enforceBottomWindows()——画布恒处绝对最底，桌面图标窗恒在其上。终结第八批"kbgndwm 1s 自愈 XLowerWindow 与 kwm 图标压底互搏"（真机持续操作下图标时隐时现的根源）；destroyNotify 同法清理。沙箱实测：提升/降低压力 3 轮后画布仍最底、图标全数可见。
- **kpanel:go 菜单（krootwm GO 路径）**：Qt1 时代的 popup+手动 XGrabPointer hack 改 exec(QPoint)（同 show_popup 修复）；krootwm/kfm 全量弹窗审计确认均为标准 popup(pos) 无僵尸模式。

## 2026-09-02（第八批：桌面图标恢复 + 僵尸菜单根治 + 焦点跟随鼠标点击置顶）

- **桌面图标消失（画布回归）修复**：kwm 维护堆叠时把桌面图标窗（desktopIcon）压到最底，kbgndwm 画布（非管理窗）若压在其下即盖住全部图标（用户实测）。kbgndwm 轮询新增画布压底自愈：XQueryTree 取根窗子窗自底向上序列，最底非画布即 XLowerWindow 归位——图标恒在画布之上、壁纸之上，其余窗口之下。沙箱实测图标全数恢复。
- **"开始菜单不消失"（僵尸菜单）根治**：kpanel 的 show_popup 沿用 Qt1 流程"预 show 在 (-1000,-1000) 量尺寸 → move 到目标位 → exec()"——TQt3 的 QPopupMenu::popup() 开头 `if (isVisible()) return;`，预显示过的菜单不再建立指针/键盘抓取，exec() 事件循环空转退出：菜单留屏，外部点击/Escape 全部无效（用户实测；与早期"菜单留背影"报障同根）。改为 TQt3 正规入口 exec(QPoint) 一步完成显示/抓取/模态循环/关闭；尺寸经 sizeHint() 获取。沙箱实测：点桌面空白即关闭，悬停子菜单正常弹出。
- **焦点跟随鼠标（FocusFollowsMouse）下点击内容不置顶修复**：用户 kwmrc 为 FFM——悬停即激活，kwm 原版仅在窗口"未激活"时执行鼠标绑定（Activate, raise and pass click），已激活的被遮挡窗口点击内容无任何处理，永远无法提升（用户实测"点击可激活但不置顶"；标题栏有自己的绑定所以能提升）。补 else 分支对齐现代桌面语义：无修饰键左键点击已激活但非顶层的窗口 → raiseClient。沙箱（用户同款 FFM 配置）实测点击后堆叠翻转置顶。

## 2026-09-02（第七批：按用户指令移植 KDE3 kdesktop 画布配方——背景/菜单/刷新三症根治 + XIM 崩溃窗口消除）

- **方法论**：Xvfb 沙箱与真机 Xorg 测试床均无法复现用户报障（同操作全绿），唯一硬差异是用户 lightdm 会话登录时的段错误风暴（journal 实锤：kcmdisplay 于 libX11 段错误 + 11 个被限流同类）。按用户指令拉取 KDE3 血统的 Trinity kdesktop 源码（bgmanager.cpp）对照移植。
- **KDE3 kdesktop 配方移植（"兼容层"）**：TDE 源码证实桌面画面由 kdesktop 自有全屏窗口承载：`m_pDesktop->setErasePixmap(*ep); m_pDesktop->repaint();`——而非依赖根窗的服务端背景填充（vmware 类驱动上不可靠）。kbgndwm 据此重写画布：① bg.cpp 五处上屏点统一经 kbg_apply_wallpaper()：根窗背景照设（kfm 透明等消费方），同时设画布 erase-pixmap 并立即 repaint；② 画布隐藏创建（override_redirect、仅 Exposure|StructureNotify——点击穿透实测正常），首次渲染完成时映射并 XLowerWindow 压底；③ 延迟渲染（startTimer(0)）的落点直接推送画布——根除上一版轮询式同步在 pixmap 替换瞬间的悬垂指针崩溃（此前真机 gdb 实锤段错误点）；④ 分辨率变化画布先行 resize+repaint 保持画面连续，精渲染完成后换新。真机 Xorg（vmware 驱动、用户 5120x2880 原图）全套验收：全新会话画布可见承载壁纸、右键菜单点击穿透、刷新桌面零黑屏、K 菜单开合零残留、xrandr 热改分辨率往返画面连续。上一版 setBackgroundPixmap 画布在同测试床整屏黑——erase-pixmap+repaint 配方即差异所在。
- **XIM 崩溃窗口消除（startkde 包装）**：原脚本导出 XMODIFIERS=@im=fcitx 后 sleep 4 才启动 fcitx5——登录进程在 libX11 段错误的风暴期与此窗口精确重合（kcmdisplay 崩溃时间 = 登录瞬间，fcitx5 +4s 才存在）。改为立即启动：SNI 托盘经 DBus watcher 名监听自动重试停靠（kpanel 上线即挂），无需延迟。真机全新会话验证：零新增段错误。

## 2026-09-01（第六批：真实 Xorg 实机复现推翻画布方案——壁纸/菜单/刷新三症同根根治）

- **方法论升级**：Xvfb 沙箱自始至终无法复现用户报障（同操作在沙箱全绿），本批在真机上以 root 起真实 Xorg（vboxvideo 驱动）+ lightdm 同款 startkde 完整会话，终于稳定复现：**登录即整屏黑**（仅面板可见），与用户"点刷新桌面就黑掉、菜单残留"同源。
- **实锤链条**：① 杀 kbgndwm（撤掉全屏画布）→ 壁纸在根窗上完美显示——根窗背景机制本身完好，第四批引入的全屏 OR 画布才是黑屏元凶（vboxvideo 真机环境下画布的 Qt/X 双层背景填充失效，盖黑根窗）；② 手动重启 kbgndwm 于真实会话 → timerEvent 内画布同步段错误（背景 pixmap 替换后引用悬垂句柄）——用户会话中 kbgndwm 随时可能崩溃，画布消失后状态不可预期。
- **修复：整体拆除画布方案，回归 1999 纯根背景架构**：kbgndwm 只做两件事——启动/换桌面时经 qApp->desktop()->setBackgroundPixmap 设根窗背景（X 服务器端暴露填充，实测真机完好）；1 秒轮询 XGetGeometry，分辨率热变更时清缓存重渲染 + XClearArea 全屏重铺。删除画布成员/创建块/每 tick 同步/过渡帧全部相关代码。
- **真实 Xorg 全套验收（vboxvideo，5120x2880 用户原图 Scaled 模式）**：登录壁纸 ✓；kwmcom refreshScreen（即"刷新桌面"）壁纸完好 ✓；K 菜单开合零残留 ✓；**xrandr 热改 1280x720 → 3 秒内壁纸按新尺寸重渲染铺满 ✓；回切 1920x976 同样 ✓**（此前 Xvfb 固定分辨率永远无法验证的场景）。

## 2026-09-01（第五批：真机复检跟进——kview 标题 URL 乱码、壁纸刷新提速）

- **kview 标题栏 URL 编码乱码修复**：KFM 传给 kview 的 URL 按规范百分号编码，kview 原样拼进窗口标题——中文文件名显示为 %E6%88%AA...（kwm 任务栏同源）。viewer.cpp 新增字节级 percent 解码（%XX→字节，结果按 UTF-8 解码），标题显示"file:/home/user/截图01.jpg (kview)"。实测通过。
- **壁纸刷新提速（真机"背景刷新还是有问题"观感治理）**：kbgndwm 轮询 2s→200ms（XGetGeometry 单往返，开销可忽略）；分辨率变化瞬间先把旧壁纸 QWMatrix xForm 拉伸到新尺寸设为画布背景（毫秒级过渡帧），再触发精渲染替换——消除 5120x2880 级壁纸精渲染秒级耗时期间的黑窗/错位窗口期。

## 2026-09-01（第四批：真机会话复检四项——壁纸画布化、ksnapshot 可保存、fcitx 菜单字符集、主题管理器汉化）

- **壁纸/桌面背景架构升级为全屏画布（对齐 Trinity kdesktop 的桌面窗口方案，上网调研确认）**：1999 年 kbgndwm 只设一次根窗背景，暴露填充语义脆弱（动态分辨率/驱动差异下出现大片黑区与错位斑块，真机截图实测）。kbgndwm 现创建覆盖全屏的 override-redirect 画布窗：壁纸渲染结果同时设为画布与根窗的背景（双份兜底），暴露区由 X 服务器按画布自身背景属性填充；画布不选按钮事件掩码，点击全部穿透到根窗（krootwm 桌面菜单实测不受影响）；映射后 XLowerWindow 压底。连带修复画布首启灰屏（KBackground::apply 对图片壁纸走 startTimer(0) 延迟渲染，画布同步必须在事件循环后补齐——timerEvent 每 tick 无条件同步画布的 Qt/X 双层背景）。Xvfb 无法运行中改分辨率，已用 1920x976 全新会话+点击穿透+kpanel:restart 验证；真机中途改分辨率场景留待用户复检。
- **ksnapshot 无法保存根治（kdelibs/kimgio 的 JPEG 写是 1999 年空桩）**：`kdelibs/kimgio/jpeg.cpp` 的 `kimgio_jpeg_write` 仅 fprintf 后返回——libkimgio 把它注册为 "JPEG" 格式处理器后覆盖 Qt 内置编码器，ksnapshot 保存 JPEG 必然"文件已建、零字节、返回失败"（沙箱复现 0 字节文件；独立测试证明 Qt 内置 JPEG 编码正常）。改用现行 libjpeg 压缩 API 真实现（质量 75）。另给 ksnapshot 格式表补入 PNG（Qt/kimgio 均为真实现，无损截图首选）。
- **fcitx 托盘指示器菜单字符集（方块）修复**：SNITray::menuFill 用 `text += *p` 逐字节构造标签——UTF-8 多字节序列每字节被当独立 Latin-1 码位（中文全部变方块）。改 `TQString::fromUtf8` 整串解码，DBusMenu 助记符按约定 "__"→"_" 转义后 "_"→"&"。
- **主题管理器全页汉化**：kcontrol/themes 模块（kthememgr）此前**没有任何中文 po**——新增 `kthememgr.po`（106 条全译，术语对齐 KDE6 zh_CN），注册进 zh_CN po 构建；`kthememgr.kdelnk` 补 Name/Comment 中文字段（模块树显示"主题管理器"）。沙箱实测：标题/选项卡（安装器/内容/关于）/按钮（添加/保存/另存为/创建/删除/确定/应用/取消）全部中文。

## 2026-09-01（第三批：用户三项复现报障根治——任务栏宽度截断、字体清单问号、桌面壁纸"背影"）

- **任务栏/面板宽度截断（改分辨率后永远停在旧宽度）三层根治**：① kwm 的伪会话代理重放——kwmrc `proxyprops=` 持久化了旧分辨率会话的面板几何，kwm manage() 匹配 WM_COMMAND 后无条件重放，把面板窗口强改回旧尺寸（xtrace 协议抓包 + 删除该行实测坐实：1920 屏面板被钉死 1280x45@915，删除即 1920x45@0,931）；修复为 **USPosition 窗口跳过几何重放**（应用明确声明位置的场景，尊重应用；命中条目仍消费以自净），getWMNormalHints 相应提前。② kpanel 全部布局尺寸改经 `kpanel_screen_size()`（XGetGeometry 直查根窗真值）——TQt3 `-no-xrandr` 下 `QApplication::desktop()` 宽高为构造期一次性缓存（qdesktopwidget_x11.cpp `d->rects`），热改分辨率后永不过期，轮询自愈重启后面板仍按旧宽布局。③ kpanel 面板/任务栏/tooltip 三个 chrome 顶层窗声明 `KWM_WIN_DECORATION=noDecoration`（KDE1 原生协议），杜绝会话启动竞态下被 kwm 加框+智能摆位（复现过一次：任务栏被框成 "kpanel<2>" 推离屏幕顶缘）。沙箱三连重启 + 投毒 kwmrc 回归 + `kpanel:restart` 重启链全部验收通过；1920x976 场景面板/任务栏满宽贴边。
- **桌面壁纸"背影"残留（弹窗关闭后桌面错位斑块）根治**：kbgndwm 渲染壁纸的尺寸取自同一 desktop() 过期缓存——热改分辨率后根窗背景 pixmap 仍是旧尺寸，任何暴露重填（弹窗 unmap、窗口关闭）都按错位平铺填充；kbgndwm 新增 2 秒 XGetGeometry 根窗监视（与 kpanel 同款），变化即 `QPixmapCache::clear()` + 按新尺寸重渲染重设根窗背景 + `XClearArea` 全屏重铺；渲染尺寸一律改走 `kbg_root_size()`（bg.cpp 文件局部真值助手）。
- **控制中心字体清单汉字变 "?????" 根治（两层）**：① fontchooser.cpp（kcmdisplay）与 htmlopts.cpp（kcmkfm）的 getFontList 把字族名经 `font.latin1()` 存入 QStrList——非 ASCII 字族名（Noto CJK/文泉驿本地化名）逐字符打成 '?'；改存 `utf8()` 字节（codecForCStrings=UTF-8 下无损往返，strcmp 两侧同码）。② TQt3 的 Qt1 兼容插入重载 `TQComboBox::insertItem(const char*)`/`insertStrList` 与 `TQListBox` 同族六处硬编码 `TQString::fromLatin1`，无视全局 UTF-8 codec——新增 `tqt3-patches/005-compat-insert-follows-codec.patch` 改为 `fromAscii`（遵循 codecForCStrings，未设 codec 时行为不变，纯 ASCII 零影响）。实测字体清单文泉驿系列中文名完整显示。
- **杂项**：kcmdisplay 简体中文 po 中 `&Fonts` 误译 "&Fonty" 更正为 "字体(&F)"；sandbox.sh 支持 `KDE1_SANDBOX_GEOM` 覆盖沙箱分辨率（大屏场景验证用）。

## 2026-09-01（第二批：用户八项报障底层根治——Qt1→Qt3 语义差异全项目清剿 + 托盘交互补全）

- **问题6 窗口激活不置顶（层级永远等于打开顺序）根治**：kwm 的 raiseClient 把 top_windows（dock 窗名单）直接拼进 XRestackWindows 数组——kpanel 把 kbgndwm/kwmsound 图标嵌入面板后这些窗不再是根子窗且永不销毁，残留名单使 X 协议的兄弟窗校验失败、**全体置顶操作静默失效**（gdb 断点实证 raiseClient 已执行而堆叠不变；XRestackWindows 数组序语义经实验确认为自顶向下）。三层修复：reparentNotify 维护 top_windows（嵌入面板即移出、返回根即恢复）+ raiseClient 组数组时防御性过滤非根子窗 + 实测验证（点 kfm 标题栏 550ms 内从底层升顶、Alt+Tab/点击激活全链恢复）。
- **问题4 kedit 滚轮滚动内容逐格消失/载入正文空白——Qt1→Qt3 视口事件路由断裂（本轮最大根因）**：KEdit 覆写 eventFilter 直接 return FALSE，**遮蔽了 TQScrollView::eventFilter**——TQt3 中它是视口（viewport）全部事件（重绘/鼠标/滚轮）的总路由，被遮蔽即全部静默丢弃：载入后正文永不绘制（空白）、滚轮滚动暴露带不重绘（内容逐格消失）、鼠标选择失灵。Qt1 的 QTableView 家族无此路由，1999 年的覆写才无害。实证链条：kedit 载入 148 行文档不显示→输入单字符仅显示该字符→构造最小复现器二分（裸 TQMultiLineEdit 正常/子类化即坏/子类+基类转发的 eventFilter 即好）→锁定遮蔽。修复：eventFilter 交回基类（kdeutils/kdelibs 两份 KEdit + kfind 的 MyQListBox 同族同修）。
- **问题4 续：repaint/viewport 语义断裂全项目清剿**：Qt1 的 QTableView 家族内容画在自己身上（repaint() 即全量重绘），TQt3 起画在 viewport() 子窗（对部件本体 repaint() 只重绘画框）。q1compat.h 新增公共助手 kde1_full_repaint（视口类部件先 viewport()->repaint() 再画框），全项目审计替换 18 处：knotes 便笺载入、kjots 编辑器与主题列表、kfind 结果列表、klpq 状态列表、ktop 进程表、ksirc 主窗、themes 安装器列表、kedit/kdelibs-KEdit 的 repaintAll 与载入收尾。
- **问题4 续：kedit 配置字族校验**：历史 keditrc 存有损坏字族名（UTF-8 替换符开头乱码），fontconfig 无匹配时 TQt3 静默回退度量异常的兜底字体、正文被巨型字形铺成全黑——readSettings 增加 QFontInfo 实际字族与请求字族一致性校验，不一致回退默认族。另 kedit 增加 wheelEvent 接管（按行滚动+内容区同步全量重绘）。
- **问题3/5 图标遮挡变黑/显示底层三重根治**：① tqt3-patches 新增 **004**——弹出菜单与工具窗不再请求 X11 save-under（X.Org 官方声明 save-under/backing-store 从非保证且有实现缺陷、现代工具链已弃用；实验实证本机 server 在 OR 窗卸载后暴露区填黑）；② kfm 桌面图标窗改 NoBackground（默认黑背景像素是"变黑"的直接来源，paintEvent 本就全量重绘无需衬底）+ XShape 空掩码防护；③ **kfm IPC use-after-free 根治**——kpanel 每次 K 菜单点击即断开 IPC，kfm 端在模态错误框的嵌套事件循环里 closeEvent→delete this 释放仍在调用栈上的对象（kfm 崩溃/半死→图标永不重绘→一切遮挡黑块滞留、菜单全失效的统一根源）——kfmserver_ipc/kioserver_ipc/kfmclient_ipc 共 15 处 delete this 改 deleteLater。
- **问题1 现代 XDG 菜单应用无法启动 + 之后全部菜单失效根治**：四重叠加——① gen-xdg-apps.py 生成的 kdelnk 缺 `Type=Application`（kfm 按 Type 分派，缺失走错误框不启动）已补；② 上述 IPC use-after-free（点一次 Modern 条目→弹错→kfm 崩→此后 KFM::init 探测不到 kfm→所有菜单静默无效）已修；③ KFM::init 自愈——kfm 未运行时自动后台拉起 kfm -d（$KDEDIR/bin 解析绝对路径）+3 秒短轮询，替换 1999 年 allowRestart 门控+sleep(10) 的死代码阻塞路径；magic 文件异常改 stderr 告警不再模态弹窗；④ kbind 占位符补 %F/%U（现代 desktop 条目普遍携带，原样透传成为字面参数）。实测 kfmclient exec Modern/uxterm 条目：uxterm 启动、kfm 存活。
- **问题2 面板浮空/宽度截断/指示区消失根治**：TQt3 以 -no-xrandr 构建，Qt 的屏幕宽高永不过期更新——面板 1999 年只在构造时按当时屏幕布局一次，VMware 动态改分辨率后即浮空错位（实测面板按旧屏 1288 宽摆放、新屏 1920）。修复：kpanel 增 2 秒周期 XGetGeometry 直查根窗几何，变化即整面板 restart 重建（复用既有重启路径，托盘/任务栏状态自恢复）；kwm 全部 32 处 QApplication::desktop() 取值改为 XGetGeometry 实时助手（kwmScreenGeometry，200ms 缓存+根窗 ConfigureNotify 失效），分辨率热变更下钳制/最大化/摆位/Alt+Tab 全部即时正确。
- **问题7 控制中心字体页看不到系统字体根治**：fontchooser.cpp 与 htmlopts.cpp 的字体枚举仍走 1999 年 XListFonts（XLFD）——现代 fontconfig 字体（Noto CJK 等）完全不在其列。改 TQFontDatabase::families()（等宽判定用 i/M/W advance 相等法，对齐 kfontdialog/konsole 先例），死代码 XLFD 版一并退役。实测字体下拉 20+ 字族。
- **问题8 kpaint 工具栏乱色块根治**：CMake 化时遗漏 toolpics 的安装规则（Makefile.am 有、CMakeLists 无）——line/rectangle/spraycan 等 16 个工具 XPM 从未进包，运行期 new QPixmap(空路径) 得空图。补安装规则 + text.cpp 的 largetext.xpm 路径修正（原指从未安装的全局 toolbar 文件，改 kpaint/toolbar 并从 kdvi/pix 安装该文件）。
- **fcitx5 托盘"看得见点不着"+白框底图根治**：① 白框——SNI 图标窗默认白底像素 + symbolic 图标透明像素直接落屏（RGB 残值为白），渲染前按 alpha 把前景合成到面板底色、空窗底色改面板灰；② 右键无反应——fcitx5 的菜单走 com.canonical.dbusmenu 协议（调 ContextMenu 方法毫无反应），kpanel 实现**最小 DBusMenu 代理**：查 Menu 属性→AboutToShow→GetLayout 递归渲染 TQPopupMenu（label/type/icon-name/enabled/toggle/separator/子菜单，VARIANT 包 STRUCT 双层 recurse——单层即触发 libdbus 断言 abort，实测修复）→条目点击回发 Event(clicked)。实测：右键弹出 fcitx5 七项中文菜单、点击有响应、kpanel 全程稳定。
- **Qt1→Qt3 视口鼠标事件路由族修复**：官方 porting 指引确认 Qt2 起视口事件改走 viewportXxxEvent——ktop 进程表右键杀进程菜单、ksirc 聊天文本拖选（两处列表）、kfm 目录列表双击导航共 4 类覆写静默失效，全部改 viewport* 处理器。
- 全量重编 tqt3（含 004 补丁）+六模块并刷新 staging；沙箱回归逐项通过（置顶/滚轮/菜单启动/托盘右键/字体页/kpaint 图标）；重打包 7 deb + sdeb。

## 2026-09-01（用户八项报障根治 + minelnk 关联大修 + ai-code-testing 全项目二次排查 + 现代 XDG 应用菜单）

- **问题1 颜色错误（窗口边条红黑/kfract/PNG 色错）根治**：Qt1→TQt3 字节序语义差异四处同族修复——kwm/gradientFill.C 与 ksirc/KMDIMgrBase.cpp 的渐变生成由字节级 R,G,B,X 逐字节写入改为 qRgb 值级写入；kimgio/pngr.cpp 读写双向补 `png_set_bgr`/filler(0xff)（顺带恢复被注释的调色板 PLTE 写出）、tiffr.cpp 启用 TIFFGetR 通道重组、kpixmap.cpp 的 kdither_32_to_8 INDEXOF 字节序分支交换（8bpp 潜伏）。视觉验证：标题条蓝白渐变、RGB 测试图无交换、PNG 读写往返程序 PASS。
- **问题2 ksnapshot 修复**：字体方块（QFont("courier") 硬编码）→默认族；保存类型失效根因是 formatBox 的 `activated(const char*)` 信号在 TQt3 不存在（kdegraphics 纳入时漏网）——改 activated(int)+槽取文本；formats.cpp 的 numFormats=5→7（XPM/PNM 原本进不了格式表）、GIF/PNM 改走 TQt3 内置（原空 handler 覆盖内置反废掉读写）；delayEdit/filenameEdit 的 textChanged 同修。
- **问题3 注销窗口鼠标点不动根治**：processSaveYourself 结尾 XAllowEvents(Replay) 改 XUngrabPointer/XUngrabKeyboard（主动 grab 的 Replay 不解除，root grab 悬挂吞鼠标）；四对话框（logout/warning/taskmgr/minicli）grabMouse 改裸 XGrabPointer(CurrentTime, confine)（TQt3 的 grabMouse 携带过期 tqt_x_time 必被 GrabInvalidTime 拒绝）；showLogout 的 while 重试加安全阀防死循环。实测鼠标点击"注销"按钮成功注销会话。
- **问题4 现代软件菜单**：新增 gen-xdg-apps.py（startkde 每次登录把 /usr/share/applications 的 XDG desktop 条目幂等转换为 ~/.kde/share/applnk/Modern/ 子树，含中文双键/图标解析复制/Terminal 包装）；kpanel parseMenus 将 Modern 子树提升为 K 菜单**顶层**分类「现代应用」。实测 K 菜单出现该分类且全中文；xdg-open 链路实证（SystemOpen→kview 打开 png）。
- **问题5 fcitx5 SNI 托盘根治（三重根因）**：①对象路径——按总线名注册时默认 "/"，fcitx5 的 item 在 /StatusNotifierItem，图标 Get 恒 error；②Get 应答的 VARIANT 容器缺类型签名——libdbus 断言直接 abort 整个 kpanel；③dbus_connection_flush 在 filter 栈内死锁 + libdbus 缓冲滞留使 QSocketNotifier 失效——改 zero-timer 延迟冲刷 + 100ms 周期 dispatch 兜底。另补 IconName 回退链（空 IconPixmap 数组→按名查图标；全主题扫描+symbolic 后缀剥离，fcitx5 的 input-keyboard-symbolic 命中 Tango）；点击转发 Activate/ContextMenu/SecondaryActivate（左键切换输入法、右键弹 fcitx5 菜单）；XEmbed 右键不再被 kpanel 退出菜单截走（改 Shift+右键）。实测：图标渲染、左右键 dbus 调用送达、面板重启后自动重连。
- **问题6 跨桌面直接运行**：七个模块 CMake 统一 CMAKE_INSTALL_RPATH 烧入 /usr/kde1/lib 与 /usr/kde1/tqt3/lib——XFCE 等环境直接运行 /usr/kde1/bin 程序不再报 libtqt-mt.so.3 缺失。
- **问题7 窗口划过图标变黑**：全项目 grab 泄漏根治（问题3 同源）后沙箱复测拖动窗口扫过图标区 0 差异像素；疑为 grab 悬挂冻结事件路由导致图标收不到重绘。真机表现待用户确认。
- **问题8 音效桥**：libpulsedsp 预载方案实测通过（/dev/dsp 直写测试在 PulseAudio 侧出现 sink-input）；sandbox.sh 与 startkde-kde1 补 XDG_RUNTIME_DIR 探测（干净环境缺失时 padsp 静默丢流）。
- **minelnk 文件关联大修（参考现代系统）**：51 个 mimelnk 补 Comment[zh_CN]（对齐现代 KDE 类型描述术语）；DefaultApp 补 12 处（text/html→kfm 双内核、C/C++/shell 源码→kwrite）；新建 applnk/Internet/kfm.kdelnk（text/html 默认程序须存在于 applnk 树）；kpaint 补 MimeType 声明（此前 90/102 条目无声明致"打开方式"列表近乎全空）。
- **ai-code-testing 全项目静态审查批量修复（三路并行审查 + 逐一实修）**：①信号静默失效约 40 处（kdelibs 8 + kdebase 14 + 五模块 19——knu Go 键、kppp DNS、kljettool 全部 13 处、kfontmanager 4 处、kfm 地址栏补全双向、htmlopts 字体设置、useragentdlg、kwrite 高亮配置等，全部 activated(int)/textChanged(TQString)/highlighted 适配）；②varargs 传 TQString 对象 4 处（krootprop×2/kconfigbase 字体落盘/netpbm——编译静默通过运行期读对象指针为垃圾，新识别缺陷族）；③UTF-8 堆溢出 7 处（kfm 中文链接 href/target、kcharsets copy()、kdehelp selection/书签、kmenuedit DnD——length() 按 UTF-16 码元分配而 strcpy 按 UTF-8 字节复制）；④翻译格式串 sprintf 乱码 30+ 处（kfax 7/kghostview 3/kiojob 5/scrnsave/karm/knotes/klpq 等统一改 kde_sprintf）；⑤QFont 西文字族硬编码 25 处清零（kwrite/kedit 正文 courier、控制中心标题 times、ksirc/korn 设计器文件等——中文环境 tofu 根源之一）；⑥健壮性：kicongrid kdither 深度守卫+字节序、kshisen lighten 32bpp 假设越界、karchie 烧录路径、kdehelp fopen 空指针、useragentdlg 悬垂指针、kfm cp 引号。
- **验证体系**：全部修复经沙箱实测闭环——颜色（视觉模型核验蓝白渐变/RGB 无交换）、注销（真注销成功）、SNI（dbus 方法调用实证）、音效（PulseAudio sink-input 实证）、9 应用批量视觉回归（菜单全中文无乱码）。
- 重打包 7 deb + sdeb；kdelibs/kdebase/kdenetwork/kdegames/kdegraphics/kdeutils/kdetoys 全量重编装载。

## 2026-08-31（第五批：全项目 UTF-8/健壮性二次审查 + 翻译补齐 + 逐应用视觉验收）

- **二次审查修复（上批未提交改动的复检）**：① kwrite 视图层 UTF-8 修复此前误写入不被编译的上游死副本（kwrite_view.cpp 等 6 个文件，CMake 实际编译 kwview.cpp），已移植到 kwview.cpp 并删除全部死副本；② kwdoc.cpp 三个测宽/定位函数补空行/行尾守卫（TextLine 空行时 getText() 返回 NULL，&getText()[z] 野指针读段错误）；③ kquickhelp 换行分支补 return（多行 WhatsThis 首行后内容全部不渲染）；④ kdetoys/kdeutils/kdenetwork/kdegraphics 四份 common/config.h 的 13 个目录宏残留 /opt/kde1 → KDEDIR 拼接；⑤ kfwin 缩进、kvt 死变量、fuzz 产物 ELF 入 .gitignore。
- **启动可用性修复（5 个应用此前启动即卡死/弹错）**：① kiconedit 自装的消息处理器把每条 TQt 警告弹成模态框——UTF-8 环境下 KCharset 警告必然出现，启动即卡死；改为仅写 stderr，主窗口恢复出现。② kdelibs/kab 断言开关 `!NDEBUG||DEBUG` 与 TQt3 ntqglobal.h 的全局 `#define DEBUG` 撞名致 NDEBUG 永久失效（空库启动断言恒假弹"发现了一个缺陷"框）——断言改由专属 KAB_DEBUG 显式开启（两份 debug.h 同改），生产构建关闭；kab 断言弹窗文案由三段拼接改单条 %s 格式串走 kde_sprintf。③ kppp 的 CMake 化遗漏 pixmaps/Rules 运行时资源安装规则，启动即弹"Could not load modemboth.xpm"——补齐安装。④ ksirc 同漏 relnotes/ksirc.pl/filters.pl/sirc.help.gz 安装，欢迎窗恒报"Unable to open release notes file!!"——补齐并把 relnotes 数据文件中文化。⑤ kfloppy 弃内嵌 kmke2fs（章程 §6.8 禁内嵌旧库）改探测系统 mke2fs 绝对路径，配套新文案。
- **kasteroids HUD 裁切根治**：KFixedTopWidget::updateRects 依赖 kmenubar->isVisible()，而构造期窗口未显示恒为 false——布局按"无菜单栏"算死，菜单栏永久叠进 HUD 行（中文标签只剩下半截）。补 showEvent 触发显示后重算；HUD 字体 24pt→14pt（1999 位图字体实高 26px vs Xft 48px，回到原视觉比例）；弃失效的 freeze 改 view/mainWin 定尺寸。kcalc 单选钮 37px 硬编码宽度致 Hex/Dec/Oct/Bin 截断——按字体度量动态计算并级联窗宽。klpq 首启对话框加宽修中文截断。kedit 状态栏、kdvi/kghostview 状态栏残留词条补译。
- **翻译补齐（覆盖率静态分析驱动）**：新增 tools/po-standard-terms.py（全仓库 po 频次提炼术语表 + KDE6 权威兜底）、po-surgery.py（msgid 去重/原位替换/fuzzy 清理/gettext 0.21 废弃条目冲突处理）、apply-manual-translations.py——标准词批补约 430 条 + 应用特有人工翻译约 130 条 + 空 msgstr/fuzzy 修复；新建 kodo.po；kasteroids "Ships"→"飞船数" 等术语校正；全部 po 过 msgfmt。
- **硬编码清扫**：28 个文件 QFont("helvetica/times/courier/fixed"…) 西文字面族 → 默认族（无 CJK 字形渲染 tofu）；scrnsave 屏保目录 /usr/local/kde/bin → 运行时解析；删除 kghostview 死副本 main.h 与 1999 内嵌 config/ 目录。
- **健壮性（ai-code-testing 适配执行）**：模糊测试工具扩至 5 契约 × 200 万畸形样本（新增 kwrite charLen/charLenBefore 划分与往返契约），抓出并修复 2 个真缺陷——charLen 前导字节声明长度未按实际续字节收敛（畸形流吞后续 ASCII）、charLenBefore 与 charLen 往返不对称（光标漂移）；蜕变测试 ALL PASS；静态分析修复 kpgp 两处崩溃级缺陷（char 当 const char* 追加野指针、setMessage 缺 return 的 UB）。
- **文档同步**：AGENTS.md 补丁数量口径与 tqt3-patches/README.md 对齐（2 个）。
- **打包依赖全量核对与修订**：对 staging 全部 ELF 做 ldd 直链扫描 + dpkg -S 反查——kde1-core Depends 从 11 项补齐至 30 项（新增 libsm6/libice6/libxrender1/libxinerama1/libxcursor1/libxi6（TQt3 会话与 X 扩展）、libgl1/libglu1-mesa（TQt3 OpenGL）、libgif7（kpaint）、libwebp7（kimgio）、libdbus-1-3（kpanel SNI 托盘）、libcrypt1（kcheckpass/kdm）、libtinfo6（kvt）、libgdbm6（krn）、libkpathsea6（kdvi TeTeX 字体查找）、libssl3、libstdc++6/libgcc-s1）；kde1 元包的 fcitx5|fcitx 与 pulseaudio-utils 从 Recommends 降为 Suggests（startkde-kde1 包装脚本对二者均为条件守卫，未装即跳过；OSS 音效桥另备 osspd 备选）——输入法与音效桥属运行时可选增强，非桌面必需。

## 2026-08-31（第四批：对接 GitHub 远端 kde1_utf8_zhcn）

- 远端 `https://github.com/qadzhang/kde1_utf8_zhcn` 建仓初始提交（GPLv2 LICENSE）以 `--allow-unrelated-histories` 合并入库：根目录 LICENSE 为 GPLv2，与本项目许可口径一致（tqt3 选 GPLv2 侧、KDE 模块 GPL/LGPL，见 README 版权表）；本地分支 master 更名 main 与远端对齐，源码历史（含本日历史重写）完整保留。

## 2026-08-31（第三批：git 历史重写——tqt3-build 路径从全部历史清除）

- **历史重写（filter-branch index-filter）**：上一批只把 tqt3-build 移出了索引，6697 条路径仍存在于 2026-08 底座迁移以来的历史提交中；本批对全部历史重写剔除该路径——历史中 `git log -- tqt3-build` 命中归零，重写后 HEAD 树与重写前逐字节一致（工作区零变化）。全部 commit hash 已变（含上一批两次提交），若已有远端需 force push。
- **陈旧 stash 清理**：删除 2026-08"重写作者身份前的临时暂存"stash（kcharsetsdata/krootwm 等 Qt1 时期改动，已被 TQt3 路线取代）；diff 导出留档于仓库外 `kde1-old-stash-20260831.patch`。重写前完整历史备份 bundle 同在仓库外。
- 说明：tqt3-build 文件内容与 tqt3/ 快照共享同一批对象（delta 存储），本次清理的是历史路径与语义污染（clone/翻历史不再见构建目录），仓库体积基本持平。

## 2026-08-31（第二批：git 仓库卫生整理——tqt3-build 误入库清除 + 忽略规则误伤修复）

- **tqt3-build/ 移出版本库**：该目录是 tqt3 快照的构建副本（build.sh 生成、clean.sh 清理），因 tqt3 上游 .gitignore 只挡了 Makefile/bin 等，6696 个源码副本文件曾被误跟踪；git rm --cached 清出索引并在根 .gitignore 显式声明 tqt3-build/——随之 git archive 导出的源码包不再携带冗余副本。
- **误伤的上游源码文件强制入库（23 个）**：根 .gitignore 撤销 *.deb/*.tar.gz 等全局规则（打包产物只在 dist/，目录级忽略已覆盖；全局规则误伤 kdebase/pics/locolor-icons.tar.gz 上游资源）；kdebase/kdelibs 上游 .gitignore 的 Makefile 规则误伤的 4 个 1999 年原生 Makefile（bsd-port、konsole/tests、mediatool/Documentation）、tqt3/.gitignore 误伤的 18 个快照原生文件（Makefile、bin/tqtrename140、tutorial/t1–t15 的 .pro）均 git add -f 入库——保证 clone 后源码树完整可构建。

## 2026-08-31（版本口径 1.2.0 RC1 + README「缘起」）

- **版本进入 RC：口径统一为 1.2.0 RC1**：kapp.h 的 KDE_VERSION_STRING 改 `1.2.0rc1`（无空格写法——kfm 的 User-Agent 以该宏拼接，UA 串中空格非法）；package.sh 包版本改 Debian 规范写法 `1.2.0~rc1-1`（`~` 保证 dpkg 排序早于将来的正式版 `1.2.0-1`，升级路径正确）；package.sh / debian/control 各包描述、kde1.desktop 会话名（lightdm 菜单显示 KDE 1.2.0 RC1 Revival）、README 版本说明五处同步；kdelibs 起七模块增量重编并全量刷新 staging 与 dist/deb、dist/src 产物（旧 1.2.0-1 产物清除）。
- **README 新增「缘起」一节**：记录项目动机——1999 年初遇 KDE 1 的"白月光"，到 AI 时代（GLM-4.7 用至今）复活白月光；点明"复活不是回到过去，而是把它带到现代"的路线基调。

## 2026-08-30（第三批：包版本口径统一 1.2.0 + 按模块拆包六件套）

- **包版本口径统一为复活版 1.2.0**：kapp.h 的 KDE_VERSION_STRING 上一批已提升为 1.2.0（kcontrol 首页显示随之变化），package.sh/debian/control 的包版本与描述同步（Version 1.2.0-1），Qt 1.44 残留表述清除。
- **拆包方案落地为按模块六件套**：kde1-core（tqt3+kdelibs+kdebase 必需）/ kde1-games / kde1-utils / kde1-network / kde1-toys 四个独立可选包（各 Depends core 版本锁定）/ kde1 元包（Depends core，Recommends 四个可选包与输入法/音效/打印推荐——可选包可单独不装）；kde1-apps 撤销。package.sh、debian/control、.dsc Binary 清单、AGENTS.md §1 目标 5 四处同步。逐包验证内容归属正确无串包（games 无 kcalc 等）。
- **staging 全量刷新 + krn 编译修复**：kdenetwork/krn 补 mimelib 头搜索路径（与 kmail 同款）后编译归零，kdenetwork 随整体刷新入包；staging 120 个二进制与 deb 逐文件 md5 核对一致。
- **实机升级口径确认**：同包名升级 dpkg 按旧清单自动清理旧文件（含 qt1 底座旧版），dpkg -i 三/六包直接覆盖安装。

## 2026-08-30（第二批：控制中心模块拉起 + 背景布局/壁纸三问题闭环）

- **kcontrol 树选模块拉不起（控制中心里点任何设置项无反应）根治**：configlist.cpp 的 execute() 用 KProcess 裸名 execvp 沿 PATH 搜索 kcmdisplay 等模块二进制——非 startkde 包装环境 PATH 不含 /usr/kde1/bin，execve 全部 ENOENT（strace 实证逐路径失败）。修复：KDEDIR 存在且裸名可在 $KDEDIR/bin 命中时直接拼绝对路径，PATH 正常环境行为不变。终验：树选「背景」→ 模块进程拉起 → KWM 吞窗 → 完整背景设置页嵌入控制中心。附带确认 KTreeList 键盘语义（+/− 展开折叠、Return 选中执行，1999 年原生无 Right/Left 分支）。
- **背景设置页布局两处修复（kcmdisplay backgnd.cpp）**：① topLayout 网格构造补显式 spacing 8——TQt3 下默认行距趋零，「颜色」组框标题与上方「桌面」组底边重叠（标题被裁半截）；② 缓存大小 LCD 的 setMinimumHeight(2/3*h) 是 C 整数除法（2/3==0），高度被压零致「1024」段位撕裂，改 h*2/3 并撤掉人为削 20px 宽度。
- **图片壁纸全链路复测通过**（用户报「壁纸打不开/无法切图片壁纸」的闭环）：独立与 kcontrol 嵌入双路实测——壁纸下拉 140 张正常列出 → 选 abnormal_fluid.jpg 预览即变 → 「应用」写 desktop0rc（UseWallpaper=true/Wallpaper=abnormal_fluid.jpg）→ kbgndwm 收 kbgwm_reconfigure 重载 → 桌面整屏上墙；UI 无重置。此链路的 activated(const char*) 信号失效根因已由上一批修复（int 索引槽），本批实测确认。测试配置已还原，调试打点全部清理。

## 2026-08-30（kfontmanager 空列表修复：0 字节 kdefonts 误判"已安装"）

- 早前测试点"应用"生成的 **0 字节 ~/.kde/share/config/kdefonts** 使 loadKDEInstalledFonts() 误判"已有自定义字体列表"——fontconfig 枚举整块被门槛跳过，"可用的X11字体"只剩 X 核心字体、"KDE可用的字体"全空。两处修复：① fontconfig 枚举无条件执行（kdefonts 仅决定"KDE可用"列是否自动填充）；② 文件读到 0 个有效条目时返回 false（空文件视为无自定义列表）。已删测试副产物空文件，双列表实测填满。

## 2026-08-30（全项目 BUG 排查：八个缺陷根治 + 14 处 Qt1 信号静默失效修复 + 30 余应用跑测审计）

- **BUG1 konsole 中文显示（根修）**：VT 默认字体经 fontconfig 按候选序选 CJK 等宽家族（Noto Sans Mono CJK SC 等，konsoleDefaultVTFont）；drawAttrStr 改显式 UTF-8 解码整段绘制（TQString::fromUtf8，规避 char* 隐式转换的字符数截断语义）；font_w 度量改 width('M')（CJK 等宽字体 maxWidth 是全角宽，会使列数减半）。
- **BUG2 kcontrol 树展开不刷新（port 兼容层根修）**：port/src/qttableview 的 setAutoUpdate 原实现联动 setUpdatesEnabled()（置 WState_BlockUpdates），KDE1"setAutoUpdate(FALSE);…;repaint();setAutoUpdate(TRUE)"防闪烁模式的手动 repaint 被静默吞掉——改为纯标志位（Qt1 语义），KTreeList 展开即时刷新，全部 81 处 QTableView 派生控件受益。
- **BUG4 窗口边框/边角拖拉缩放失效**：kwm client.C mouseMoveEvent 光标选择链的 else 在 TQt3 迁移重排时丢失，无条件 set_x_cursor(normal) 覆盖四边/四角光标，mousePressEvent 的 do_resize 恒 0——恢复 else 即愈（实测 frame 708→865 精确跟手）。
- **BUG5 字体选择与 Debian 环境不符**：konsole 字体菜单动态化（TQFontDatabase 家族按实测等宽过滤——TQt3 X11 下 QFontInfo::fixedPitch 恒 0 不可用，改 i/M/W 三字符 advance 相等判定；中文字体自然入列）+ "选择字体..."（KFontDialog）；kfontmanager 字体枚举 fontconfig 化（XListFonts 回退保底）；家族名取 utf8()（latin1 会把 CJK 名变 NULL 致 strcmp 崩溃），utf8() 的 TQCString 临时对象必须保生命周期。
- **BUG6 最大化溢出桌面**：kwm adjustSize 的 PResizeInc 对齐以 geometry_restore 为锚，最大化时 (restore-dx) 为负、整除向零截断致宽度反向膨胀——改 ICCCM 标准锚点（PBaseSize/0）向零取整对齐（实测 kvt 最大化精确铺满工作区）。
- **BUG7 kcmlocale 选简体中文后翻译全丢**：kcmlocale 语言表 zh_CN.GB2312/zh_TW.Big5 更新为 UTF-8 标签；KLocale 语言列表规范化（"C"/空项沉底——kcmlocale 写出的 "C:C:zh_CN.GB2312" 首位 C 使语言循环提前终止）；KLocale 增加 charset 无关最终回退（语言+国家匹配的 zh_CN.UTF-8 目录命中，charset 取目录实际值）。选英文/选简体中文均正常。
- **14 处 Qt1 信号静默失效修复**：TQComboBox 仅 activated(int)（const char* 版不存在），TQListBox 仅 highlighted(int)——KFontDialog×5、KFontChooser×2、kdehelp 字体选项×2、syssound、slidescreen（死 connect 移除，1999 年即未实现）、KFileDialog 位置栏、KFileFilter、kikbd 切换键、backgnd 图案列表、banner 字体、attraction 模式，全部改 activated/highlighted(int)+槽内按索引取文本（局部 combo 经 sender() 取发信对象）。
- **kmail 启动告警弹窗根治**：TQt3 tqWarning 统一加 "[时间戳] " 前缀使 kmail 消息处理器白名单前缀匹配失效；且 Qt 内部告警逐个追补不可持续——Qt 告警一律 stderr+kdebug，不再弹模态框（TQtFatalMsg 路径不变，应用主动 KMsgBox 不受影响）。
- **全应用跑测审计**：zh_CN 沙箱逐应用启动截图——kdebase（kfm/kpanel/kwm/kvt/konsole/kcontrol/kdehelp/kfind/kfontmanager/kmenuedit/kappfinder/krootwm/kikbd）与 kdegames 13 款、kdeutils 8 款、kdenetwork 6 款、kdetoys 3 款全部运行正常；kcontrol 树展开即时刷新、窗口拖拉缩放/最大化恢复正常。翻译补齐：konsole.po 新词条（选择字体）、kfontmanager.po 文案同步、桌面图标中文名（主文件夹/回收站/模板，applnk 源与用户桌面副本双端）。
- **仓库卫生**：删除 port/ 下误存为源码的 404 HTML 残页（src_qttableview.*，真实现位于 port/src/qttableview.*，无引用）；删除 qt1/ 构建残留；README/build.sh/tqt3-patches README 的补丁数口径同步（1→2）。

## 2026-08-30（版本提升 1.2.0 + README 实拍图 + 全线小版本号提升）

- **版本号提升（与 1999 原版区分）**：KDE 主版本 kapp.h 的 KDE_VERSION_STRING/MAJOR/MINOR/RELEASE 统一改为 "1.2.0"/1/2/0（原上游宏 RELEASE=5 与字符串 "1.1.2" 本就不一致，一并修正）；五个模块级 VERSION 提升（kdebase 1.1.2→1.2.0，kdegames/kdeutils/kdenetwork/kdetoys 1.1.2.1→1.2.0.1，源码 config.h.in/common/config.h 与 build 树生成物同步）；实质修复/接入组件的独立版本宏提升——kwm 0.14→0.15（patchlevel 保留）、kreversi 1.0.1→1.1.0、konquest 0.99.1→1.0.0、kmahjongg 0.4.1→0.5.0、kfloppy 1.1.2→1.2.0、karm 0.5→0.6、kljettool 1.1→1.2、karchie 1.1.2→1.2.0。规则统一：次版本 +1、修订位归零、四段版本保留包后缀。全库六模块重编装载。
- **README 加桌面实拍图**：仓库根新增 t0_main.png（staging 桌面 1280x960 实拍），README 标题下以相对路径引用，git 渲染直接显示。

## 2026-08-30（第八批:全应用运行与中文翻译大排查——10 个被注释应用接入 + 13 个新 po + 六个渲染/启动缺陷根治）

- **全应用清点与接入**：清点发现 kdeutils/kdenetwork 有 **10 个应用当年迁移 CMake 时被注释未构建**——ark、kab、karm、klpq、kljettool、karchie、kppp、krn、ksirc（含 7 静态子库+libpuke.so+pws）、ksticker。逐个补写/翻译 CMakeLists（含 KRN 宏、gdbm 兼容头、系统旧库路径隔离——/usr/kde1/lib 残留 Qt1 时代同名库导致链接错库，全部改为仓库 staging 优先并 unset 缓存），并修复约 80 处 Qt1→TQt3 编译错误（iostream.h 族、QString 字节缓冲、setStr/resize、GCI/Bool/Status 宏、带名 new、>? 运算符、CMSGSHDR 弹性成员、C99 inline、QListView updateItem、QTabDialog 重载二义、moc include 补齐等）。ktalkd（talk 守护进程，现代系统无 talk/inetd 生态、非 GUI）保持不接入。
- **13 个应用补齐 zh_CN 翻译（约 680 条）**：kworldwatch/kpm/karchie/kab/kjots/ksokoban/ksmiletris/klipper/kwrite/kbiff/korn/ksirc/konquest——译法上网核实并对齐 KDE6 术语（kill→结束进程、语法高亮、区分大小写、仅整词等，参考 KDE UserBase/apps.kde.org zh-cn 官方页面）。**发现并修复 kdeutils 的 po 子树从未接入 CMake**（上层 add_subdirectory(po) 被注释）——ark/kcalc/kedit 等十余应用翻译自始未随构建安装；现 staging 共 73 个 zh_CN mo 落盘。
- **X11 宏污染连锁根治**：上个会话给 q1compat.h 加的「全局预 include X11」使 Xlib 的 CursorShape/None 等宏击穿全库 TQt3 枚举（ntqnamespace/ntqevent 首轮即炸），已回退；改为定点修复 15 处——kdelibs 三头（kwm/krootprop/ktoolboxmgr）与 kdebase 各 TU 采用「恢复-解析-再摘」护罩（Xutil.h 声明依赖宏形式的 Bool/Status，须在摘宏前解析；shape.h 声明同理），kpanel/kvt/kwm 的 Bool 全局声明 bool 化。教训记入：批量脚本写文件一律临时文件+原子替换（本轮三次编码异常截断源文件，均由 git 恢复）。
- **六个应用运行缺陷逐一视觉定位并根治（gdb+X 窗口树实证）**：① ksirc 启动即退——irclistbox 的 updateTableSize 去掉基类限定后自递归栈溢出，且 TQListBox 已无 QTableView 祖先（改仅置脏标记）；② karchie 启动即退——KAView 三指针成员依赖 BSS 零值，构造早期触碰野指针（显式置空）；③ kmail1 段错误——kmsettings 两处 stricmp(readEntry()) 把 TQString 对象指针当 C 串（改 TQString==）；④ kpat 牌桌全空——dealer 纯虚 show() 遮蔽容器映射、X 窗口 IsUnMapped（pWidget::showEvent 兜底 + 显式 TQWidget::show）；⑤ ktop 列表全空——TaskMan（QTabDialog）同对话框类型位问题 + KTMainWindow::show 不再级联（reparent 重嵌入 + 显式 show）；⑥ kshisen 全英文——KApplication 未传 catalog 名而 CMake 可执行名带 1 后缀找不到 kshisen.mo（补传名）；另 kfloppy 缺辅助程序 kfdformat/kmkdosfs（CMake 启用+修 MAJOR/cdiv 兼容）、knotes 缺 mini 图标+KWM 空 QRect 把便笺压成 1x1（补装+防御）。kfind 的 reparent 修复经重装后验证生效（上批修改从未编译进 staging）。
- **全量视觉回归终验（50+ 应用，视觉模型多轮看图）**：分四批并行截图审计 + 失败项修复后逐个复核——最终全部通过：窗口正常、菜单按钮中文、无乱码方块（ksticker 中文跑马灯、kpat 纸牌、ktop 进程表列名、kworldwatch 昼夜地图+中文日期等均实证上屏）；kljettool 在无 /etc/printcap 的环境按设计退出（环境性，非缺陷）；knotes 为托盘驻留形态。kasteroids HUD（Score/Fuel）等少量游戏内文案与帮助正文英文属「界面全面中文化」路线图后续项。
- **deb 重打包**：全部改动经 package.sh 重新产出 dist/deb 与 dist/src（kde1-core/kde1-apps/kde1 元包 + sdeb）。

## 2026-08-29（第七批：中文目录导航根治——双缺陷叠加 + tqt3 补丁 001 裁决）

- **kfm 中文目录导航根治（用户报告"点击中文目录报服务器上没有这个目录"的完整闭环）**：经 KURL 回环单测、strace 系统调用实证、五层打点（IPC parse/parse_dirEntry/slotDirEntry/manager/newSlave-getSlave）与 gdb 断点，定性为两个叠加缺陷，分别修复并双路终验通过（原始中文 URL 与百分号编码 URL 均正确进入目录列出内容，视觉模型核验）：
  ① **KURL::decodeURL UTF-8 字节流化**（kdelibs/kdecore/kurl.cpp）：原实现逐 QChar 取 latin1()，TQt3 的 TQString 为 UTF-16，中文字符 latin1() 返回 0（NUL），解码产物在第一个中文处截断——KURL("file:/a/公共").path() 只剩 "/a/"（实测），kioslave 因此拿到断头路径。改为对 utf8() 字节流做 %XX 解码后 fromUtf8 还原，顺带修正两个 1999 边界缺陷（孤立 '%' 越界读、'%' 后非十六进制编出假字节，现原样保留）。
  ② **tqt3-patches/002：TQString == const char* 遵循 codecForCStrings**（src/tools/qstring.cpp operator==）：TQt3 原实现逐字节比较（UTF-16 码位 vs (uchar) 单字节），中文经 UTF-8 解码进 TQString 后与其原始字节流永不相等且不受 setCodecForCStrings 影响——kfm 的 KIOJob::slotDirEntry 按 URL 字符串匹配路由目录条目，slave 上报与 lstURL **打印完全相同却比较不等**（实证），条目全部静默失配、窗口内容区空白。补丁使设置了 C 字符串 codec 时先经 codec 解码再比较（fromAscii 内部即 codecForCStrings()->toUnicode），未设 codec 的原生 TQt3 程序走原字节路径行为不变；单测四例（中文等/不等/ASCII/char* 左侧）全过。此为全局性 UTF-8 融合缺陷（验收标准第 8 条范畴），KDE1 代码所有 "TQString == char*" 比较点一并受益。
  - **排查方法教训登记**：中途"slot 未被调用"是误判——不匹配分支的调试输出误用 printf（stdout 重定向到文件时全缓冲），输出憋在缓冲区；stderr（无缓冲）才是打点正确通道。gdb 断点曾证明 slot 实际被调用而日志无输出，两相矛盾才暴露此节。
- **kwm Client::setLabel 的 KWM_WIN_TITLE 字节截断修复（kpanel 任务栏标签 tofu）**：kwm 把窗口名写回 KWM_WIN_TITLE 供模块读取时用 `label.length()+1` 当字节数（同族第三处）——中文 URL 拦腰截断（"公共"→"公"+孤立字节，任务栏标签末尾方框）。gdb 条件断点（XChangeProperty 且 atom==KWM_WIN_TITLE）抓到写入栈为 Client::setLabel，改 `strlen(bytes)+1` 后实测属性完整（公共+斜杠齐整），全量重启终验任务栏标签显示完整 URL。排查附带确认：该属性仅在窗口创建/改名时一次性写入，之后不再刷新。
- **tqt3-patches/001（ntqvariant Bool 宏）删除**：该补丁在枚举后 `#define Bool int` 恢复 X11 宏——宏泄漏后污染 TQt3 自身源码（qvariant.cpp 的 `case Bool:`、`TQVariant::Bool` 全部语法错误），实际从未通过编译验证（时间线考证：staging 库建于补丁打入之前，staging 头文件一直 pristine，六模块全部编译通过——证明 TQt3 构建根本不需要它；C++ 作用域规则下类内枚举器 Bool 与全局 typedef 本就不冲突）。tqt3-build/ 内残留已还原 pristine，全量增量重编通过。
- **libtqt-mt 全量增量重编**（pristine + 002）：qstring.o 重编译并重链接主库，装载 staging；kdelibs（kurl.cpp）与 kdebase kfm 同步重编装载。临时调试打点全部清理（§5.2.3）。
- **文档同步**：AGENTS.md §3 补丁条目、build.sh 注释、tqt3-patches/README.md 由"ntqvariant/空"更新为"当前 1 个：002 qstring UTF-8 比较修复"。
- **遗留登记**：TQString 的 operator</ucstrcmp 系字节比较同样语义存疑（排序场景未见实锤，待审计）；kfm 每窗口约 10 个 X 窗口泄漏（QPopupMenu 构造即建窗/书签子菜单泄漏，上批已记）；`const char*` 信号签名连接失败（KLined::textChanged/setText 等）全库清扫仍待做。

## 2026-08-29（第六批：kfm 目录白屏根治——数据侧三连修）

- **kfm 文件窗口内容区白屏根治（经子代理 gdb 深查定性）**：白屏非渲染缺陷——渲染管线经断点/重绘实证完全健康，根因在数据侧：同 URL 并发多窗口（双击桌面图标连开）时 kioslave 池 FIFO 分发 + KIOJob::slotDirEntry 逐字节 URL 匹配路由，条目整体喂给先绑定的 job，其余 job 零条目零错误"完成"，KFMManager::slotFinished 对零条目写空壳页（writeBeginning+writeEnd）→ 白屏（实证 9 窗 8 白 1 满）。修复三连：① slotFinished 零条目自动重试——opendir 实数确认目标本地目录非空才重发一次 openURL(_refresh)，retryEmptyUsed 防死循环；② slotError 改写最小错误页（原实现静默留白，无从得知出错）；③ KURL::encodeURL UTF-8 化——原逐 QChar 取 latin1()，TQt3 UTF-16 下中文字符得 0 编出 %00%00（实测"下载/"→ file:.../%00%00/），改为对 utf8() 字节流百分号编码（实测"公共"→ %E5%85%AC%E5%85%B1 正确）。
- **实测**：双击桌面图标并发连开两窗全部完整渲染；回收站窗口（freedesktop 路径）正常；诊断过程 kfm 曾被子代理的实验性 gdb inferior call 触发 SIGSEGV 退出（旧空窗口状态已损坏的旁证），按原方式拉起恢复。
- **遗留登记**：中文目录点击导航仍报"服务器上没有这个目录"——编码侧已正确（%E5%85%AC%...），断点在 kioslave 侧对编码 URL 的解码/访问更深处，待下批排查；kioslave 池竞争的治本方案（本地目录进程内枚举，KFMJob::openDir 直出）已在诊断报告中评估，留作备选。

## 2026-08-29（第五批：任务栏中文方块 + 控制中心翻译/可用性三连修）

- **任务栏按钮中文方块根治**：myTaskButton::drawButtonLabel 经 KCharsetConverter 变换字体族后绘制——变换字体在矩形 drawText 排版路径丢字形回退，"文本编辑器"渲染成 5 个方块（ASCII 正常、K 菜单同路径的原字体中文完好）。修复：绕开转换器直接用原字体与原字符串（UTF-8 全局策略下该转换本为恒等变换，仅字体被错误改写）。
- **资源目录运行期解析全面铺开（kapp.cpp 13 个 kde_*dir() 统一改造）**：烧录前缀问题的第二处实锤——kde_localedir() 返回编译期烧录的 /usr/kde1/share/locale/kde1，mo 翻译全部读自机器上旧 deb 的树（旧树有条目的显示中文、没有的显示英文，"大量未翻译"的根因）。新增共享助手 kde_runtime_resource_dir()：优先 $KDEDIR 拼接（剥烧录前缀取后缀），未设置回落烧录值（1999 的 KDEDIR 字面量语义保留）；htmldir/appsdir/icondir/datadir/localedir/cgidir/sounddir/toolbardir/wallpaperdir/bindir/partsdir/configdir/mimedir 全部接入。实测控制中心背景模块界面全面中文（一色背景/壁纸/颜色/预览）。
- **控制中心"点不动"实测已愈**：kcm 模块经 KProcess 启动 + kwm doNotManage 标题豁免 + windowAdd 信号吞入的三段链路在修复后的 kwm（MWM 尊重修复的连带收益）下端到端正常——双击树项模块嵌入显示，无悬空窗口；用户此前遇到的失败与悬空 skcm 窗口系上一轮坏 kwm 所致，本轮会话复测通过。kdelnk 菜单名（本轮前批已译）在树中正常显示中文。

## 2026-08-29（第四批：面板贴边根治 + 标题栏回归修复）

- **面板/任务栏贴屏幕边缘根治（P4 收官）**：kwm 映射期把面板窗口当普通窗口"钳入"工作区——而工作区正是面板自己预留的排除区（0+34+1280x881），顶部任务栏被推到 (0,34)、底部面板被钳到 (0,870)，各向内偏离恰好一个自身高度（kwm 调试打印实测与排除区数值精确吻合）。修复：kwm manage() 的钳制分支增加"边缘贴边窗口豁免"——完全位于屏内且四边之一与屏幕边缘重合的窗口（面板形态）不做钳制（钳制本意是保证可见，贴边窗口本就全可见）。曾试验 kpanel 侧"映射前临时还原全屏工作区"，因 showEvent 触发的 doGeometry 在毫秒间收回区域、纯时序竞态不可靠而放弃（试验记录在 kpanel.C show() 注释）。
- **上一批 kwm 修复的标题栏回归修正**：上批 getMwmHints 按"KWM_WIN_DECORATION 属性存在即跳过 Motif 解读"的判据有误——kwm/libkde 读该属性时对缺失窗口会写回默认值 1，manage 后所有窗口都"带有"属性，kpanel 的 Motif 无边框提示被无视 → 上下面板被画上可点击关闭的标题栏。修正为 manage() 改用裸 XGetWindowProperty 读取（不写回）并记录"客户程序是否自行声明"（Client 新增 kwm_decoration_client_set 成员），getMwmHints 仅对客户声明的窗口豁免——kfm 桌面图标（1280 声明）保持隐藏，kpanel（无声明）继续走 Motif 无边框路径，两者各得其所。
- 终验：顶部任务栏 1280x34+0+0、底部面板 1280x45+0+915（精确贴底），均无边框；任务栏仅真实程序条目；桌面图标正常；临时调试输出全部清理。

## 2026-08-29（第三批：任务栏 kfm 假条目根治——回到 kwm 原生机制）

- **任务栏 "kfm <2>…<9>" 假条目根治（经子代理独立复核修正根因）**：桌面图标窗（KRootIcon）的 KWM 装饰属性 desktopIcon|noFocus 在 manage 时被 kwm 自己覆盖——TQt3 对 WStyle_Customize 窗口一律写 _MOTIF_WM_HINTS(decorations=0)，kwm 的 getMwmHints 据此把 KWM_WIN_DECORATION 回写成 0，回写又触发属性监听链（wants_focus 重算为 true、hidden_for_modules 撤销、WIN_ADD 重发），图标窗被主动推进任务栏。修复双管齐下：①kfm 的 KRootIcon 改为 show() 前写 desktopIcon|noFocus（Qt1 惰性 show 顺序在 TQt3 下失效的时序补偿）；②kwm getMwmHints 增加优先级判定——窗口已带 KWM_WIN_DECORATION 属性时跳过 MWM 解读与回写（KDE 原生提示优先；无 KWM 属性的非 KDE 程序如 StarOffice 行为不变）。活体实验定位：manage 后补写 1280 条目即消失（无覆盖），构造期写入则被覆盖，证明覆盖链在 manage 期。终验：图标窗属性稳定 0x500，任务栏仅剩真实程序，桌面图标显示/点击无回归；kpanel 侧黑名单已撤，仅留自身窗口与 desktopIcon 位双道防御。
- **字符集假设排查（未成立）**：kwm 标题读取路径（getTextProperty/Xmb）经 git diff 零迁移改动、中文标题全程正常、"kfm" 默认窗口名系 TQt3 XStoreName(tqAppName) 行为——任务栏假条目与字符集无关。
- **遗留登记（X 资源卫生，非任务栏问题）**：TQt3 的 QPopupMenu 构造期即建 X 窗（override-redirect 未映射 popup，不进任务栏）+ kfmgui 书签子菜单/析构菜单泄漏 + kapp 通信窗泄漏——每个 kfm 窗口生命周期净漏约 10 个 X 窗口（32 个 640x384 幽灵窗的来源），待后续窗口生命周期清理。

## 2026-08-29（第二批：K 菜单全面汉化 + 翻译格式串乱码根治）

- **K 菜单 applnk 树 167 项全面汉化**：菜单项文字取自 applnk 的 .kdelnk/.directory 的 Name 字段而非 .mo，此前 321 条 po 补译覆盖不到——K 菜单分类与全部应用项因此大面积英文。以运维脚本对 staging 与源码树同步插入 `Name[zh_CN.UTF-8]`/`Name[zh_CN]` 双键（8-28 已验证的策略），译名对齐 KDE6 zh_CN 官方术语（扫雷/黑白棋/空当接龙/四川省/仓库番/便笺/剪贴板/世界时钟/软盘格式化等），KDE6 无对应物者用通行译法（弹珠棋/星际征服/笑脸俄罗斯方块等）。实测 K 菜单两级全中文。
- **kde_appsdir 运行期解析修复（kapp.cpp）**：applnk/locale 等资源目录用编译期烧录的 KDE_APPSDIR 绝对路径，$KDEDIR 环境变量被无视——沙箱（staging 树）与 deb 安装共用二进制时菜单读到烧录前缀下的旧文件（沙箱实测 40 余项菜单读自 /usr/kde1 旧文件）。kde_appsdir 改为优先 `$KDEDIR`（未设置回落烧录前缀，正式 deb 环境行为不变）。
- **翻译格式串乱码根治（kde_sprintf，153 处调用点）**：KDE1 遍布 `sprintf(locale->translate(FMT), …)` 形态——TQString::sprintf 扫描 format 用 const char* 逐字节 Latin1 升位，mo 译文的中文被拆成逐字节假字符（"您"→3 个方框、"电脑"→6 个，kreversi 状态栏/kcalc 组框实测）。在 port/q1compat.h 新增 `kde_sprintf`：format 经 fromUtf8 正确解码、%s 走 fromUtf8、数值字段按 length_mod 取参组 ASCII 子格式串交 vsnprintf；调用点批量改写 153 处（56 文件）。修复过程中发现并修掉初版实现的越界缺陷（fromUtf8 结果的 unicode() 数组未保证 NUL 终止，isNull() 判终止扫进相邻堆块拼出假字符——改用 length() 显式界定）。
- **遗留补充**：kedit 状态栏 "Line/Col" 无中文译文（kedit.mo 缺条目，翻译补齐范畴）；knotes 启动时 mini/knotes.xpm 图标缺失弹错误框（图标资源补齐范畴）；konsole/other/secure.patch 为文档性补丁不参与构建。

## 2026-08-29（沙箱体验周：三连崩溃/死锁根治 + XIM 插件补装）

- **新增 `sandbox.sh`**：Xvfb `:99` + fcitx5（私有会话 DBus，与宿主输入法总线隔离）+ x11vnc（仅 127.0.0.1:5901）+ libpulsedsp 音效转发，一键起停的后台桌面沙箱，Remmina 连入即可体验 staging 版 KDE1 而不扰宿主会话；会话环境与 deb 包装模板 startkde-kde1.in 逐字对齐（补 `TQTDIR` 与 `tqt3/lib` 库路径；音效直接预载 libpulsedsp——Debian 12 的 padsp 命令自带预载路径模板损坏）。AGENTS.md §3/§4 同步。
- **XIM 输入法插件补装（打包回归修复）**：8 月 28 日编译好的 TQt3 输入法插件（libqxim 等四件）一直躺在 `tqt3-build/plugins/inputmethods/` 未被安装——build.sh 的 TQt3 安装清单只拷了 imageformats。补装后 fcitx5 经 XIM 在 TQt3 应用（kedit 实测）恢复激活，`:99` 根窗口 `XIM_SERVERS=@server=fcitx` 注册正常；build.sh 安装清单同步加入 inputmethods。
- **kfm 点击桌面图标必崩（SEGV）根治**：Qt1 的 `QPixmapCache` 是实例级私有缓存，TQt3 的 `TQPixmapCache` 是全进程静态全局缓存且超 1MB 自动回收像素图，而 KRootIcon 等直接持有缓存内裸指针，被回收后点击图标触发 `KRootIcon::init()` 的 `pixmap->width()` 即段错误。改为 kfm 自有 `QDict<QPixmap>`（autoDelete 仅随进程退出生效，运行期永不清理，语义回归 Qt1 私有缓存）。
- **krootwm/kwm 五处 XGrabServer 死锁根治**：桌面空白处左键框选（select_rectangle）、透明拖动、杀窗口模式与注销/任务表/警告三个模态对话框，均为 XGrabServer 冻结全 server 后 XMaskEvent 死等按键释放——1999 年真鼠标的释放走设备直通无事，VNC/XTEST 注入的释放属客户端请求会被 server grab 冻在队列，形成双向死锁，且指针 grab 悬挂后吞掉后续全部点击（"点几下就失效"的真凶）。全部移除 server grab（指针/键盘 grab 保证事件通路，模态性不变）；kwm 其余瞬时竞争保护型 grab 经甄别保留。
- **面板/任务栏贴边定位未遂**：实测确认面板自身 setGeometry 的贴底计算正确，是 kwm 智能摆位把面板框架抬高约一个自身高度；试验 dock 化（KWM_DOCKWINDOW 原子 + manage 分支 XMapWindow 放行）出现"主窗口整体消失 + kbgndwm 隐身模块窗口被误照亮"两个副作用，已整体回退，机理与现状标注在 kpanel.C/main.C/manager.C，待后续以正确途径（kwm 识别面板窗口特征或 kpanel 走 module 协议申报几何）解决。
- **遗留清单（本轮新登记）**：kfm 目录视图内容区空白（文件列表不渲染）；桌面出现 `.directory` 隐藏文件图标（kfm 根桌面未滤点文件）；`const char*` 信号签名在 TQt3 下连接失败（KLined::textChanged/setText、TQLabel::setText 等，Reversi 状态栏等处静默失效）需全库清扫；kwm 拉屏保走烧录绝对路径 `/usr/kde1/bin`（本机旧 Qt1 残留 deb 的二进制，符号不匹配必崩）。

## 2026-08-29（底座更换：Qt1 → TQt3）

- **GUI 底座由 Qt Free Edition 1.44 更换为 TQt3 r14.1.6**（Trinity 维护的 Qt3 分支，GPLv2——解决 Qt1 专有许可证修改分发无授权的合规死结）。`tqt3/` 为 pristine 快照（commit 3a07835），源地址 `https://mirror.git.trinitydesktop.org/gitea/TDE/tqt3`；一切修改走 `tqt3-patches/`（当前 1 个：ntqvariant 的 X11 Bool 宏冲突），构建期打入 `tqt3-build/` 拷贝树。
- **port/ 迁移脚手架**（strangler fig 模式）：`q1compat.h`（600+ 条 Q→TQ 类名映射 + tq 函数族 + QFont/QFontInfo 包装类 + X11 宏防冲突）经 `-include` 注入全部编译单元；331 个转发头（Qt1 短名/缩写名/改名头/attic 控件）；两个生成器脚本可重跑。逐模块显式 TQ 化后摘除，终态整体拆除。
- **六模块全部完成 TQt3 编译迁移并归零**：kdelibs（42 轮轰炸）、kdebase（73 轮）、kdegames（12 轮）、kdeutils（16 轮）、kdenetwork（22 轮）、kdetoys（2 轮）；150 个程序装入 staging。
- **UTF-8 全局策略落地**：`TQTextCodec::setCodecForCStrings(UTF-8)` + `setCodecForLocale(UTF-8)` 于 KApplication::init()——字符串编码语义一个全局决策统一（TQt3 的 ascii()/data() 输出同受此开关驱动，双向边界一致）。
- **运行时崩溃根治三连**：kwm colormapFocus 悬空 else（gdb 定位）、kfm 桌面布局解析 strchr NULL 解引用、kfm SIGPIPE（Qt1 时代 QApplication 默认忽略、TQt3 不再代劳）。
- **staging 实测**（Xvfb :96）：kwm+kfm+kpanel 三件套稳定运行；桌面图标（主文件夹/回收站/模板）中文正常；kfm 文件管理器窗口（中文菜单栏 文件(F)/编辑(E)/查看(V)/转到(G)/书签(B)/选项(O)/帮助(H)、状态栏「文件： 完成」）；kvt 终端（中文菜单 + bash 提示符）。遗留：kpanel pager 按钮字形缺失、Templates/模板双条目、主文件夹图标位图缺失——记录待后续打磨。
- **qt1 彻底移除**：源码删除 + git filter-branch 历史重写（refs/objects 全清，`git rev-list --objects --all` 验证零 qt1 路径）+ 全部文档/脚本/打包配置同步更新（AGENTS/README/clean.sh/package.sh/debian/*）。

## 2026-08-28（第五批：kfm 转到菜单核验）

- 核验 kfm「转到(G)」下拉菜单内容并完成术语统一：向上(U)/后退(B)/前进(F)/主文件夹(H) 四项全中文（Alt+方向键快捷键提示正常），分隔线下动态显示历史记录 URL；「主目录」→「主文件夹」对齐 KDE6/Dolphin 与桌面图标术语。Alt+G 助记键打开菜单视觉核验通过。

## 2026-08-28（第四批：中文边界情况大阅兵与排版引擎 UTF-8 化）

- 边界测试大阅兵（混排/标点/全角/简繁/扩展B区四字节/韩日文/制表符/换行/半遮挡/反显/菜单，全部经视觉模型逐字核验）暴露并根治四类排版缺陷：
  ①**qt_format_text 排版引擎 UTF-8 化**（qpainter.cpp，所有矩形文本排版的中枢）：原按单字节核心字体宽预算断行，UTF-8 中文宽度失真且断点只在空格——改为按 UTF-8 字符粒度（fm.width(p,nbc) Xft 真宽）、多字节余字节零宽 code 编码、**CJK 任意断行 + 英文按空格整词保护**（对齐现代排版）；断点采用**占位槽方案**（多字节字符 code 序列前插 MBPLACE 可牺牲占位，溢出断行时 BEGLINE 行标记覆盖占位而非字符），修复断行丢字；实现**简化避头尾禁则**（，。！？；：、）】》」』…%不得居行首，标准 UTF-8 码点解码判定）。
  ②**裁剪 Region 悬垂**：矩形版 drawText 用过裁剪并 restore 后，基线版 Xft 分支把「空但 isEmpty() 误报非空」的 crgn 传给 XftDrawSetClip 导致后续文本全部被裁空（自绘第 2 行消失）——改为仅 testf(ClipOn) 且非空时传 Region。
  ③**制表符 tofu**：C0 控制字符（\t 等）在 Xft 绘制层经缓冲替换为空格（度量与绘制同源替换），不再画 .notdef 方框。
  ④**QListBox cellHeight 统一** +2（与 QListBoxText::height 一致，缓解视口初始偏移；首行仍有约半行偏移，属 QTableView 深层问题，对 ASCII 同样存在，非中文特有，记遗留）。
- 验证结果：WordBreak 中文任意断行无丢字（400px 三段+QLabel 逐字核对）、英文词完整、混排/标点/全角/简繁/韩日均正常、扩展B区四字节缺字形显示方框不崩溃、半遮挡移回重绘完整、kfm 长文件名折行（apache-maven-3.9.9 三行）无丢字；排版引擎大改后桌面会话四项终验（kfm/图标/面板/无乱码）全过，重打包重装 deb。遗留：QTableView 首行视口偏移、QLabel 超长单行硬裁无省略号（Qt1 原生行为）。

## 2026-08-28（第三批：界面全面中文化推进）

- po 存量缺口批量补译 321 条（msgfmt 全部校验通过，术语对齐现代 KDE：Go→转到、New→新建、Preferences→首选项、Portrait/Landscape→纵向/横向、Traceroute→路由跟踪、Freecell→空当接龙等；专有名词/版权行/数字/尺寸按惯例保留原文）：kfm 的 &Go、konsole 关于与返回码、kdm/klock/kbgndwm、kdegames 十件、kmail+krn 的邮件撰写全链（收件人/抄送/密送/附件/签名/PGP 系列）、kppp 拨号提示、ktop 任务管理器全套、kedit/knotes/kcalc/karm/ark/kljettool/kfinger/knu/ktalkd 等。已重编译 .mo 部署并随 deb 重装。
- 桌面图标标签中文化：①kfm root.cpp 的 initFilename 新增 .kdelnk 显示名读取（1999 原逻辑只对目录图标读 .directory，.kdelnk 文件图标一律显示文件名，Name[zh_CN] 永远无法生效）——只读 KSimpleConfig 取 Name，语言键由 KConfig 按 KLocale::language() 自动匹配；②applnk 的 Home/Trash 追加 Name[zh_CN.UTF-8]/Name[zh_CN] 双键（主文件夹/回收站，Comment 一并补齐）；③kfmpaths 生成 Templates.kdelnk 同步双键（模板）。视觉终验：三个图标显示「主文件夹/回收站/模板」，白字透明无黑框；kfm 菜单「转到(G)」生效，全图无乱码。
- 同批附带：XIM 输入通道补 XNFocusWindow+XSetICFocus（此前 IC 无焦点、fcitx5 从不接管——dbus 确认 Ctrl+Space 后 CurrentInputMethod 可切至 pinyin、按键 XFilterEvent 全部被拦截；候选窗不显示问题挂起待查，经用户指示暂停输入法工作并已恢复物理屏 fcitx5 实例）。

## 2026-08-28（第二批：渲染通道根源修复）

- 控件文字空白问题从根源修复（四个叠加缺陷，全部经视觉模型逐像素复验）：①绘制路径 pointSize 单位错误——qt_xft_font(QFont*) 把 QFont::pointSize() 的磅值当十分之一磅存入 QFontDef，经 /10 后 12pt 字体按 1pt 打开，文字缩成 1 像素墨点；②XftFontOpenName 单字体无按字形回退——实现字形回退链（主字体缺字形的码点自动切换 lang=zh-cn 中文字体与通用兜底字体，度量与绘制同一分段保证量宽=绘制，qmbxft_x11.cpp），Helvetica 等西文字体直接渲染混合中英文；③QFontMetrics 度量基于「实际加载的核心字体」XLFD 写回值（现代系统退化为 bitmap 兜底、字号漂移）——QFontMetrics 增设请求字体副本 xftReq（公共头 ABI 变更，全模块强制重编），spec() 三形态一律返回请求值与绘制路径同源；④height()/leading() 未接 Xft 分支——补齐（链上最大 ascent/descent），修复矩形对齐版 drawText 基线过低导致的中文下半截裁剪。
- KCharsetConverter 在 UTF-8 locale 下强制 NoConversion 透传（kcharsetsdata.cpp 单点修复）：此前 KLocale::charset() 因 UTF-8 不在 1999 字符集注册表而退回 us-ascii，kpanel 桌面按钮/kfm 目录树等所有转换调用点的中文整体变 '?'，透传后一处修复全覆盖，桌面按钮正确显示「一/二/三/四」。
- 1bpp 掩码位图文字通道（qpainter_x11.cpp）：XRender 无 1bpp visual，kpanel 按钮「文字画进 mask」路径回退核心字体导致中文被掩码裁空——新增临时 24bpp 中转绘制+亮度阈值转回+bitBlt 拷回（不重建目标位图防 XID 失效 BadDrawable），qmbxft 增加 qt_xft_draw_release 防短命 pixmap 的 XftDraw 悬垂。
- 桌面图标标签现代化：kfmrc [KFM Root Icons] Style=0→1，标签从 1999 黑底白字块改为透明背景纯文字（视觉确认无黑框、无黑晕）。
- XDG 解析收敛为公共头 xdgdirs.h（kfm/krootwm 共用），修复 krootwm 右键菜单仍指旧 ~/Desktop 的脱节；清空指向 /root 的 1999 桌面布局遗物 config/desktop。
- startkde-kde1 音效预载修正：LD_PRELOAD 由错误的命令名 padsp 改为真实库路径 libpulsedsp.so。
- 字体渲染微调对齐 XFCE（QT_XFT_ANTIALIAS/HINTING/HINTSTYLE/RGBA/DPI 五环境变量，默认 抗锯齿+轻度微调+RGB 次像素+96DPI）：DPI=120 实测字高精确放大 25%、关抗锯齿实测中间灰像素 401→0、三组参数中文均正常。
- 渲染调试探针（QT_XFT_DEBUG/[qtxft]/[xdgdbg]）全部清理；全量重编+重打包重装 deb，最终会话五项验收（kfm 中文/图标标签/面板/无乱码/可交付）经视觉模型全部通过。遗留：kfm "Go" 菜单等 po 存量缺口归入「界面全面中文化」项。

## 2026-08-28

- XDG 桌面图标问题根治（三层叠加因素）：①系统级 kfmrc 的 [Paths] 组在 KConfig 全局合并时覆盖代码默认值——源头移除该四行硬编码（用户级 kfmrc 仍可显式覆盖）；②解析函数两处 1999 年工具链陷阱（多字符常量 '="' 与 QString::length 含终止 0）修复；③补齐 initPaths 尾部的默认桌面图标逻辑（Home/Trash 从 applnk 拷入、生成指向 XDG 模板目录的 Templates 图标，幂等）。终验：全新会话桌面自动生成三个系统图标（房子/垃圾桶/文件夹）+用户文件图标完整、与 XFCE 共用 ~/桌面、~/Desktop 不再创建。

## 2026-08-28

- XDG 用户目录兼容落地并实机验证：KFMPaths 四项默认值改造——桌面/模板经 ~/.config/user-dirs.dirs 解析（中文系统即 ~/桌面、~/模板，kfm 配置显式设置仍优先）、Autostart 挪至 ~/.kde/share/autostart（不再污染桌面目录）、回收站对齐 freedesktop ~/.local/share/Trash/files（现代文件管理器可见 kfm 删除物）；实测 KDE1 桌面与 XFCE 完全共用 ~/桌面（原有文件+测试文件同屏显示）、不再创建 ~/Desktop。验收标准第 6 条扩充 XGD 表述，路线图记已完成项。

## 2026-08-28

- 全语言 po 转 UTF-8：非中文的 31 种语言约 1900 个 po（Latin-1/2/8、KOI8-R、EUC-JP 等）全部按各自 charset 声明转码为 UTF-8——宿主固定 UTF-8 前提下，任何 XX.UTF-8 locale 的用户经 KLocale 的语言回退命中 XX 目录后拿到的均为合法 UTF-8 内容（此前 Latin-1 系语言会出现重音字符乱码）；1999 年遗留的格式符错误条目以 #~ 废弃、损坏的 ja kstart 两文件重写为合法头，全项目 2064 个 po msgfmt 终检通过；法语 mo 重音字符（é/è/ç）抽查验证为合法 UTF-8；deb 已重打包重装。英文环境无需转换（不经 mo，源码原文即 ASCII）。

## 2026-08-28

- 打印接入 CUPS 并闭环实测通过：Qt1 QPrinter 的 lpr 命令路径经 cups-bsd 兼容层（/usr/bin/lpr）零代码接入现代 CUPS；kde1 元包 Recommends 声明 cups-bsd/cups（package.sh 与 debian/control 同步）；实测 lpr -P PDF 提交中文文档成功产出 PDF 且内容正确。验收标准增至八条（打印为第 7 条，原 UTF-8 融合顺延为第 8 条），AGENTS/README/路线图同步。

## 2026-08-28

- 依赖清单补齐：构建过程中实补的 byacc/flex（Qt1 老工具链）、libglu1-mesa-dev（qt1 OpenGL 扩展）、libssl-dev（kdebase）、pkg-config（CMake 探测）全部写入 AGENTS.md §4 与 README.md 构建必需组，并同步 debian/control 与 package.sh 生成 .dsc 的 Build-Depends；新增「运行与测试推荐」组（fonts-noto-cjk、fcitx5/fcitx5-chinese-addons/fcitx、pulseaudio-utils、xvfb、gettext、x11-utils、x11-xserver-utils、imagemagick、xdotool、xterm、dbus-x11）。

## 2026-08-28

- Debian 打包完成并经装/删/重装全流程验证：kde1-core（qt1+kdelibs+kdebase，9.1MB）/ kde1-apps（四应用模块，3.6MB）/ kde1 元包（xsessions 会话入口 + startkde-kde1 环境包装：KDEDIR/PATH/LD 自动设置、fcitx5/fcitx 自动拉起、padsp 音效转发、/usr/bin/moc-qt1 入口）分存 dist/deb，sdeb 源码包（orig/debian/dsc）存 dist/src；apt remove 零残留验证通过，重装为最终交付态。deb 安装后的系统级会话经 lightdm 等价路径实机验证：桌面图标全中文（个人文件/回收站/模板/自动启动/打印机）、fcitx5 托盘自动拉起、Xft 抗锯齿渲染正常。kfm 双内核集成完成（View 菜单/Ctrl+Shift+W/KFM_WEBENGINE 三入口 + kde1-webview XEmbed 嵌入，最小原型已验证 WebKit 渲染现代 HTTPS 站点）。kvt 中文显示、剪贴板 UTF8_STRING 协议、qutf8 编辑精度（17 项单测）此前均已落地。剩余差距如实记录：界面英文与中文的完全对齐仍有源码未标记 i18n 的存量串与 krn/kppp 等 po 缺口；kfm 双内核与 lightdm 真机菜单级交互待用户重启会话后最终确认。

## 2026-08-27

- XIM 输入通道打通：QKeyEvent 新增 text() 承载输入法整段 UTF-8 提交（XmbLookupString 缓冲 16→64 字节），QLineEdit/QMultiLineEdit 整串插入；fcitx5（拼音 nihao→「你好」）与 fcitx 4.2.9.9（zhongwen→「中文」）两代框架经 XIM 向 Qt1 程序提交中文均实测通过。

## 2026-08-27

- 路线乙两大里程碑落地：①Qt1 Xft 多字节渲染（fontconfig 字体管理 + XRender 抗锯齿，中英混排/标点/度量实机验证通过）；②po 全量转 UTF-8（94 个文件，含 1999 年遗留坏转义与格式符修复）并以 zh_CN.UTF-8 目录统一装载，中文桌面实机验证通过——K 菜单「程序/桌面/窗口/帮助/退出」等全部中文上屏。附带：Qt1 剪贴板 UTF8_STRING/CLIPBOARD 补丁与全面 UTF-8 融合补丁（qutf8 基础设施 17 项单元测试全过，QLineEdit/QMultiLineEdit 编辑按字符边界）同批完成。

## 2026-08-27

- 仓库初始化为 git 并完成三次分层提交（历史源码基线 → 项目文档与构建脚本 → 路线乙补丁：Xft 渲染/UTF8_STRING 剪贴板/全面 UTF-8 融合），构建产物（*/build、staging、dist）经 .gitignore 排除；同日完成依赖安装与 7 模块全量编译（byacc/flex/libglu/libssl 补装），Xvfb 英文桌面冒烟测试通过，Xft 中文渲染经实机截图验证（中英混排/标点/度量同源正常）。

## 2026-08-27

- 细化 deb 交付内容与安装/卸载要求（AGENTS.md 目标 5、路线图、README 打包交付节）：.deb 开箱即用零手工配置——含 /usr/kde1 全树、xsessions 会话入口、startkde 环境包装脚本（自动设置 PATH/LD_LIBRARY_PATH/KDEDIR，用户无需 .xinitrc 与 export）、moc-qt1 入口、运行时依赖声明；安装卸载走 dpkg 标准生命周期（apt install / apt remove 干净移除）；按模块拆分核心包与可选包；并修正 README 打包节残留的「与 build.sh 直装等价」旧表述。

## 2026-08-27

- 交付模式变革：正式安装只经 deb 包，取消脚本 sudo 直装——build.sh 改为「构建 + DESTDIR ./staging 暂存」模式，整体删除提权体系（rootcmd / doas-sudo-su 探测 / /usr/bin moc-qt1 软链），改以 PATH / LD_LIBRARY_PATH / CMAKE_PREFIX_PATH 指向暂存区供模块间依赖查找；clean.sh 同步清理 staging/；AGENTS.md §1 目标 5（唯一正式安装方式）/§3 目录表/§4 构建运行说明与 README.md 目标、构建、运行节全部同步更新。

## 2026-08-27

- kfm 新内核技术路线定案：主选 WebKit2GTK（Debian 12 官方包，kfm 侧手写 XEmbed 容器挂载 WebKit 视图，与 1999 原始渲染器构成双内核可切换，先做最小嵌入原型再动 kfm 本体），CEF 备选，Firefox/Gecko 排除；AGENTS.md §1 目标 3/§4 依赖/§7 路线图与 README.md 同步，依赖列表新增 libwebkit2gtk-4.1-dev。

## 2026-08-27

- 验收标准第 7 条从「多字节编辑精度」升级为「全面 UTF-8 融合」：多字节感知覆盖 Qt 内核所有字节级文本处理与全部 KDE 模块的自绘/字符串路径，KDE 1 整体完美运行于 UTF-8 系统；路线图对应条目同步改写；README.md 第 7 条同步。

## 2026-08-27

- 验收标准扩为七条并新增路线图三项：图形登录由 lightdm 等显示管理器管理（xsessions 会话入口，不依赖 startx）、事件音效接入现代音频栈（PipeWire/PulseAudio，解决 /dev/dsp 失效）、Qt1 编辑部件多字节感知（光标/退格/选区按 UTF-8 字符边界，不再作为已知限制）；Xwayland 兼容验证明确列为暂缓项；README.md 目标列表、路线乙说明与运行方式同步更新。

## 2026-08-27

- 验收标准第 4 条扩充中文完善范围（kvt 终端中文显示、与现代应用双向中文剪贴板），路线图新增两个功能项：Qt1 剪贴板 UTF8_STRING 补丁、kvt 终端 UTF-8 渲染（kfm/kdehelp 自绘路径一并确认）；README.md 总体目标同步。

## 2026-08-27

- 新增翻译质量规范并入验收标准第 4 条：翻译禁止闭门自造，每条译法须上网检索核实，且术语对齐当今 KDE 6（Plasma 6 / KDE Gear）的 zh_CN 官方翻译，1999 年自带 GB2312 旧翻译仅作参考底稿、与现代术语冲突时以现代为准；AGENTS.md §1/§7 与 README.md 总体目标同步更新。

## 2026-08-27

- 新增验收标准第 5 条「Debian 软件包交付」：最终产出源码包（sdeb）与二进制 .deb 包，分目录存放（dist/src/ 与 dist/deb/），安装效果与 build.sh 直装等价；AGENTS.md §1/§3/§7 与 README.md 总体目标、打包交付说明同步更新。

## 2026-08-27

- 路线乙字体方案调整：放弃 ISO10646 点阵字体（XmbDrawString + XFontSet 老路线），改为与当今 KDE/XFCE 相同的字体管理与显示（fontconfig 管理匹配 + Xft/XRender 抗锯齿渲染 UTF-8，直接使用现代 TTF/OTF 中文字体）；AGENTS.md §1/§4/§5 注释示例/§7 路线图与 README.md 路线乙描述、依赖列表（新增 libxft-dev / libfontconfig1-dev / libfreetype-dev）全部同步更新。

## 2026-08-27

- AGENTS.md §1 项目使命新增四条总体目标（验收标准）：UTF-8 系统上流畅稳定运行 zh_CN 桌面、fcitx5 与 fcitx 两代输入法框架均须稳定运行、kfm 浏览器内核升级或新旧双内核可切换、界面全面中文化与英文对齐；§7 路线图相应新增三个待办项；README.md 首节与「中文支持」一节同步该目标口径。

## 2026-08-27

- 落实「内容同步更新」要求并新增为 AGENTS.md 工作约定第 7 条：build.sh 补中文 5W1H/伪代码注释、输出信息中文化、失败分支补含位置与原因的错误输出（构建逻辑经 diff 验证零变化）；clean.sh 模块清单由 3 个补齐至与 build.sh 一致的 7 个并补注释头；文档引用统一为实际文件名 AGENTS.md，其 §3 目录表补 clean.sh 条目，README.md 构建一节补 clean.sh 用法。

## 2026-08-27

- agent.md 新增 §5「编码与文档规范」：统一中文 UTF-8 与历史文件禁转码、5W1H + 伪代码强制注释规范（含 C++ 合规/反例）、注释密度与同步原则、各层日志设施用法（Qt1 debug/warning、KDE1 kdebug、脚本 stderr）；全文改为编号章节结构。
- 项目初始化：建立 `agent.md`（工作章程）、重写 `README.md`（代码来历、版权与维护者、GLM-5.3 作者声明、中文支持考证结论与路线乙方案、构建指南）、建立本文件为唯一修改日志。
- 移除全部 git 历史（根目录 `.git`、7 个子仓库各自的 `.git`、根目录 `.gitmodules`），仓库转为普通目录树，准备接入维护者自有 git 仓库。
- 前置工作备档：源码取自 GitHub `NishiOwO/kde1` 元仓库及其 `qt1` / `kde1-*` 子仓库（即 KDE 1.1.2 + Qt Free Edition 1.44 历史源码的现代构建适配版），取回后完成版本考证（1.1.2 确认为 KDE 1 系列终版）与中文支持源码分析（结论固化于 README.md「中文支持」一节）。
- 2026-08-31 四大用户报障根治（菜单启动/任务栏幽灵窗/字体列表/实机 fcitx5 托盘）+ 全项目审查修复 + kdegraphics 全面中文化：11 个 kdelnk 的 Exec 对齐改名后二进制（kdvi1 等，K 菜单启动失败根因）并补 Name[zh_CN]；kwm 会话保存/恢复双侧过滤桌面核心组件（1999 年 proxyignore 从未填充导致每次登录重放 kpanel——顶部任务栏幽灵无名字窗根因）；KFontDialog 字族枚举弃 XListFonts 改 TQFontDatabase/fontconfig（Noto Sans CJK SC 与文泉驿全系列入列，kdefonts 空文件不再误判）；startkde/sandbox 的 fcitx5 启动改 -r 替换模式（孤儿实例吞掉重启后的托盘停靠——实机无图标根因）。审查根治：KLocale 对改名二进制自动回退原目录名（28 个应用翻译整体丢失）；snitray SNI reply 按 serial 路由到对应 item（原 send 前取 serial 恒 0、图标获取为死代码）+ 按规范发 StatusNotifierHostRegistered + 析构清理；kfmpaths/ksnapshot/kfax 六处 QString::sprintf 中文路径乱码改 QString 拼接；kdvi dvi_name 悬空指针改 QCString 深拷贝；kcmsamba 目标名从 kcmbell 复制粘贴错误修复并接入构建；kdvi/kfract 菜单图标三尺寸安装补齐。补译 kdegraphics 五应用 po 约 350 条（kview 76/kiconedit 187/kfract 40/kfax 51/ksnapshot，术语对齐 KDE6 zh_CN），kview/kfract/kdvi 菜单实测全中文。重打包 7 deb + sdeb（dist/deb、dist/src）。
