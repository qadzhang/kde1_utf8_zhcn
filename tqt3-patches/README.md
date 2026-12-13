# tqt3-patches — TQt3 底座补丁目录

- 本目录存放对 `tqt3/` 快照的全部修改，`.patch` 后缀、**按文件名序**在构建时
  由 `build.sh` 打入 `tqt3-build/`（拷贝出的构建树）；`tqt3/` 本体保持 pristine。
- 当前状态：**11 个**。
- `002-qstring-eq-codec-for-cstrings.patch`：TQt3 原生
  `operator==(const TQString&, const char*)` 逐字节比较（UTF-16 码位 vs 单字节），
  中文等非 ASCII 内容经 codec 解码进 TQString 后与原始字节流永不相等且不受
  setCodecForCStrings 影响；补丁使其在设置了 C 字符串 codec 时先经 codec 解码
  再比较（未设置 codec 的原生程序行为不变）。KDE1 代码大量该形态比较（kfm
  目录条目按 URL 匹配路由是首个实锤受害点）。
- `003-enable-builtin-gif.patch`：打开 TQt3 内置 GIF 解码器（Qt 历史上因
  LZW 专利默认禁用；专利早已过期，KDE1 大量资源依赖 GIF 解码）。
- `004-no-saveunder-for-popups.patch`：弹出菜单（QPopupMenu 等覆盖重定向窗）与
  WStyle_Tool 工具窗不再请求 X11 save-under。X.Org 官方声明 save-under 与
  backing-store 从非保证且有实现缺陷，现代工具链（GTK4 等）已弃用；暴露区一律
  交客户端 Expose 重绘（TQt3 完整处理），与 XFCE 行为一致。
- `005-compat-insert-follows-codec.patch`：TQComboBox/TQListBox 的 Qt1 兼容
  字符串插入重载（`insertItem(const char*)`/`insertStrList`）六处
  `TQString::fromLatin1` 改为 `TQString::fromAscii`——后者遵循
  codecForCStrings（本项目全局 UTF-8），未设置 codec 时行为不变。修复控制
  中心字体页、kcmkfm 字体页等处非 ASCII 字族名（Noto CJK 本地化名）入表
  即成 Latin-1 乱码的问题，与 002 同思路：Qt1 兼容语义须遵循 codec 语义。
- `006-popup-hide-force-expose.patch`：WType_Popup 顶层窗隐藏（hideWindow）
  时向根窗全部可见 InputOutput 子窗与根窗自身在弹窗矩形内发送
  XClearArea(exposures=True)——X 协议保证必发 Expose，不再依赖服务器
  save-under/backing-store 的恢复路径。与 004 同源问题的第二道防线：
  004 去掉恢复路径的依赖请求，006 在关闭时主动补发暴露损伤兜底。
- `007-backing-store-notuseful.patch`：TQWidget::create() 对全部自建窗口显式
  设 backing_store=NotUseful——阻断对服务器级 backing-store 的静默继承，
  强制服务器对一切窗口暴露发送 Expose（外来客户窗由 kwm manage() 同款处理）。
- 004/006/007 的定位（2026-11-25 更正）：三者是**无合成器的经典重绘模式**下的
  确定性保障。此前记载的「真机 Xorg backing-store=WhenMapped、残影源于此」
  经只读探针复核不成立（真机根窗 backing_store=NotUseful、save-under 未启用）；
  用户真机（VirtualBox VMSVGA）残影的真正根因是 KDE1 会话没有合成管理器，
  画面恢复依赖服务器的经典暴露重填路径——该根因由会话合成器
  `kdebase/kcompmgr` 从架构上解决（合成器在场时这三道防线不再被触发）。
- 008（已否决，未保留）：曾尝试让 TQString::ascii() 对 NULL 串返回空串而非 NULL
  （恢复 Qt1 语义，2026-11-25）。实测否决：KDE1 代码大量以
  `while ( (k = it.currentKey()) )` 遍历 QDict——TQt3 的 currentKey() 按值返回
  TQString，转成 const char* 后"到末尾为 NULL"正是这些循环的终止条件；改成永不为
  NULL 后循环不终止（KConfig 启动即崩）。结论：NULL 串的 C 串为 NULL 是移植代码
  **依赖**的语义，不得全局更改；个别"空串喂给 strcmp"的崩溃在调用点就地判空
  （例：kdelibs/khtmlw/htmlfont.h 的 HTMLFont::family）。
- `009-qmenu-qt1-positional-id.patch`：菜单项缺省标识恢复 Qt1 语义。Qt 1.42 文档规定
  `insertItem` 未指定 id（-1）时标识 = 条目在菜单中的实际序号（含分隔符）；Qt2/Qt3
  改成了全局递减的负数。KDE 1.1.2 按 Qt1 书写——大量 `activated(int)` 槽以 0 起的
  条目序号分发，换到 TQt3 后全部失灵（实锤：kvt「选项」菜单「终端…/字体…」点不开、
  「热键」一点弹字体对话框）。补丁在 `TQMenuData::insertAny()` 恢复 `id == -1 → id =
  index`；显式传入的其他负数仍生成全局唯一负标识。TQt3 自身代码不依赖缺省标识取值。
  此前只在 krootwm/kfm 两处用 `indexOf(id)` 就地修过同一问题，那两处修复继续成立。
- `010-qmetaobject-qt1-name-alias.patch`：信号/槽连接的 Qt1 兼容。KDE1 源码靠 `port/` 的宏把
  标识符 `QFoo` 映射成 `TQFoo`，但 `SIGNAL()`/`SLOT()` 是字符串字面量、不经宏展开，仍写着
  `"QListViewItem *"`；TQt 自身类的元对象存的是 `"TQListViewItem*"`。于是「信号或槽属于
  TQt 类、参数带 Qt 类类型」的连接运行期全部失败（只报一行 `No such signal` /
  `Incompatible sender/receiver`，功能静默失效；冒烟巡检实锤 kbiff、kghostview、ktop）。
  补丁让 `TQObject::connect()/disconnect()` 查找信号、查找槽、校验参数三处对参数表里的
  类名做规范化（QFoo ≡ TQFoo）；并放宽 connect 末尾的编组校验：某一侧参数是「通用指针」
  类型（tqmoc 解析 KDE1 类时把 `const QString &` 这类值类型记成了通用指针）即视为兼容
  （实锤：图标选择对话框的名称提示、kmenuedit、kdmconfig）。真类型不同处（`const char*`
  ↔ `const TQString&`、TQt3 已改签名的成员）仍须改源码，静态扫描器规则 R4/R10 负责拦截。
- `011-clipboard-server-timestamp.patch`：剪贴板所有权的真实时间戳。`TQClipboard::setData()`
  用 `tqt_x_time`（本进程最近处理过的带时间戳 X 事件的时间）给所有权盖章，
  `SelectionRequest` 处理里又把「所有权时间 == CurrentTime」当作「已不拥有选区」而回绝
  一切请求。`tqt_x_time` 初值就是 CurrentTime：一个还没处理过任何输入事件的进程（后台
  运行、被脚本/全局快捷键/别的进程拉起、定时器或进程间调用触发复制）set 完看似取得了
  所有权，实际任何程序都粘贴不出来（实测 TQt3 原样复现；本项目首先撞在 kspectacle 的
  `-b -c` 上：xclip 报 `target TARGETS not available`）。补丁在该状态下向自己的属主
  窗口追加零长度属性、读回服务器生成的 `PropertyNotify` 的时间戳再用它盖章；只在
  `tqt_x_time == CurrentTime` 时多一次往返，至多等 1 秒，超时回退原行为。
  回归：`tests/gui/regression.py` 的 `t_kspectacle_cli`（剪贴板能被第三方工具读出）。
- `012-groupbox-title-fallback-font.patch`：分组框的标题含 ASCII 之外的字符（中文……）时，标题矩形与
  边框线整体下移 `(上升部 + 3) / 4` 像素。中文字形由回退字体（fontconfig 找到的 Noto Sans CJK 一类）
  画出，回退字体的上升部比当前字体的度量高，而标题矩形从纵坐标 0 画起、高度只按当前字体的
  `fontMetrics().height()` 算——字形顶部超出窗口部件上缘被裁掉（控制中心「面板」设置的「位置」「任务栏」
  「风格」三个标题都缺了头，沙箱截图实测）。在绘制处统一留出余量，所有程序里的分组框一次修好。
  纯 ASCII 标题原样不动。验证：沙箱里打开控制中心「面板」设置，三个分组框标题完整（截图目视；
  回归电池的 `t_kcm_*` 用例保证改动之后控制中心各模块照常打开）。
- `013-xft-max-char-width.patch`：最大字符宽度（`TQFontMetrics::maxWidth()`）按实际会用到的字符实测。
  Xft 引擎的 `maxCharWidth()` 原来直接返回 `XftFont` 的 `max_advance_width`——整个字体文件里最宽的一个字形
  的步进。1999 年的 XLFD 核心字体按字符集加载，这个值就是拉丁字符的宽度，与「最宽的字符」等价；可缩放的
  现代字体是整副字形一起交出来的，Noto Sans CJK 里有步进 3 em 的字形：16 像素的字体量出 48 像素。凡按
  「一个字符多宽」排版的调用方全部错位（沙箱截图实测）：KNotes 设置闹钟对话框的数字框宽到互相压住、
  扫雷自定义局对话框被撑开、kdehelp 的 man 页表格宽出数倍、TQLineEdit 的最小宽度成了三个字符。补丁让引擎
  在拉丁区（U+0020..U+00FF）里取本字体真有的字符里最宽的步进，`maxWidth()` 在此之上再把全角字符
  （表意空格、假名、汉字、谚文、全角字母）的步进算进来——主字体是不含汉字的拉丁字体时，汉字靠回退字体画出，
  格子得放得下一个汉字。各处调用点都改一遍既零碎又容易漏，也不解决 TQt 自己那一处，不如把度量本身改对。
  每次查询现算（字符映射与宽度走引擎自己的缓存表，第二次起约 2 微秒）。验证：回归电池的 `t_font_max_width`
  （中文与英文两种会话各量几种字体；对没打补丁的库跑是红的）。
- 补丁集同步：`build.sh` 把已打入补丁集的指纹（全部补丁内容的 sha256）与触及文件
  清单记在 `tqt3-build/.patches-applied` / `.patches-files`；每次构建先比对，不一致
  即把被触及的文件从 pristine 快照拷回、重新打入全部补丁、删 built/installed 标记
  增量重编重装。**新增或修改补丁后不必再删 `tqt3-build/`**（整树重建只在更换
  `tqt3/` 快照时需要）。
- 快照更新流程（见 README.md「底座」节）：从官方 Gitea 重拉新 tag →
  替换 `tqt3/` → 重跑 `port/gen_q1compat.sh` 与 `port/gen_fwheaders.sh` →
  删除 `tqt3-build/` 重建 → 若上游改动导致编译失败，在此目录新增补丁修复。
  TQt3 r14.1.6（commit 3a07835，2026-04-11）在 Debian 12 上除上述补丁外
  零补丁编译通过——Trinity 本身就是补丁维护完备的 Qt3 fork，发行版层面
  无需再叠其他补丁。
