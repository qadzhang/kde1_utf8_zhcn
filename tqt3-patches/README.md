# tqt3-patches — TQt3 底座补丁目录

- 本目录存放对 `tqt3/` 快照的全部修改，`.patch` 后缀、**按文件名序**在构建时
  由 `build.sh` 打入 `tqt3-build/`（拷贝出的构建树）；`tqt3/` 本体保持 pristine。
- 当前状态：**6 个**。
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
- 快照更新流程（见 README.md「底座」节）：从官方 Gitea 重拉新 tag →
  替换 `tqt3/` → 重跑 `port/gen_q1compat.sh` 与 `port/gen_fwheaders.sh` →
  删除 `tqt3-build/` 重建 → 若上游改动导致编译失败，在此目录新增补丁修复。
  TQt3 r14.1.6（commit 3a07835，2026-04-11）在 Debian 12 上除上述补丁外
  零补丁编译通过——Trinity 本身就是补丁维护完备的 Qt3 fork，发行版层面
  无需再叠其他补丁。
