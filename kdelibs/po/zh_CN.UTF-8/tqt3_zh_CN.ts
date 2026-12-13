<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<!--
  TQt3 库自带界面文字的简体中文译文。TQt 的部件与对话框（打印对话框、输入框的右键菜单、颜色/字体对话框、
  消息框的标准按钮、快捷键的按键名……）不经过 gettext，而是走 TQTranslator：本文件在构建时由 tqlrelease
  编成 <语言目录>/LC_MESSAGES/qt.qm，KApplication 启动时装载（见 kdelibs/kdecore/kapp.cpp）。

  来历：以 TQt3 r14.1.6 自带的 translations/qt_zh-cn.ts 为底稿，上下文名改成 TQt3 的类名（TQ 前缀）；
  再对照 tqt3/src 源码逐条核对：补上源码里送交翻译而底稿没有的条目，改正错译与旧译名，
  原有条目全部保留。译法对齐当今 Qt / KDE 的 zh_CN 官方术语；按键名（Ctrl、Alt、Esc、PgUp、方向键……）保持英文。

  写法约定：
    · source 元素写的是 C 字面量解码后的真实文字，运行时按字节精确匹配：源码改了字面量，这里必须跟着改；
    · 源串里的 & < > " ' 在这里写成 &amp; &lt; &gt; &quot; &apos;（HTML 实体要多转一层，如 &amp;amp;）；
    · 换行直接换行；带快捷键的写成「文字(&X)」，& 后的字母与原文一致；
    · 标有“保留条目”的上下文里，所列条目在 TQt3 r14.1.6 源码中已没有送交翻译的调用，运行时匹配不到。
-->
<TS language="zh_CN" encoding="UTF-8">
<context>
    <name>TQAccel</name>
    <message>
        <source>%1, %2 not defined</source>
        <translation>%1、%2 未定义</translation>
    </message>
    <message>
        <source>Ambiguous &quot;%1&quot; not handled</source>
        <translation>“%1”有歧义，未处理</translation>
    </message>
    <message>
        <source>+</source>
        <translation>+</translation>
    </message>
    <message>
        <source>Alt</source>
        <translation>Alt</translation>
    </message>
    <message>
        <source>Back</source>
        <translation>后退</translation>
    </message>
    <message>
        <source>Backspace</source>
        <translation>Backspace</translation>
    </message>
    <message>
        <source>Backtab</source>
        <translation>Backtab</translation>
    </message>
    <message>
        <source>Bass Boost</source>
        <translation>低音增强</translation>
    </message>
    <message>
        <source>Bass Down</source>
        <translation>降低低音</translation>
    </message>
    <message>
        <source>Bass Up</source>
        <translation>提高低音</translation>
    </message>
    <message>
        <source>Caps Lock</source>
        <translation>Caps Lock</translation>
    </message>
    <message>
        <source>CapsLock</source>
        <translation>CapsLock</translation>
    </message>
    <message>
        <source>Ctrl</source>
        <translation>Ctrl</translation>
    </message>
    <message>
        <source>Del</source>
        <translation>Del</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation>Delete</translation>
    </message>
    <message>
        <source>Down</source>
        <translation>Down</translation>
    </message>
    <message>
        <source>End</source>
        <translation>End</translation>
    </message>
    <message>
        <source>Enter</source>
        <translation>Enter</translation>
    </message>
    <message>
        <source>Esc</source>
        <translation>Esc</translation>
    </message>
    <message>
        <source>Escape</source>
        <translation>Escape</translation>
    </message>
    <message>
        <source>F%1</source>
        <translation>F%1</translation>
    </message>
    <message>
        <source>Favorites</source>
        <translation>收藏夹</translation>
    </message>
    <message>
        <source>Forward</source>
        <translation>前进</translation>
    </message>
    <message>
        <source>Help</source>
        <translation>帮助</translation>
    </message>
    <message>
        <source>Home</source>
        <translation>Home</translation>
    </message>
    <message>
        <source>Ins</source>
        <translation>Ins</translation>
    </message>
    <message>
        <source>Insert</source>
        <translation>Insert</translation>
    </message>
    <message>
        <source>Keyboard Brightness Down</source>
        <translation>降低键盘背光</translation>
    </message>
    <message>
        <source>Keyboard Brightness Up</source>
        <translation>提高键盘背光</translation>
    </message>
    <message>
        <source>Keyboard Light On Off</source>
        <translation>键盘背光开关</translation>
    </message>
    <message>
        <source>Launch (0)</source>
        <translation>启动 (0)</translation>
    </message>
    <message>
        <source>Launch (1)</source>
        <translation>启动 (1)</translation>
    </message>
    <message>
        <source>Launch (2)</source>
        <translation>启动 (2)</translation>
    </message>
    <message>
        <source>Launch (3)</source>
        <translation>启动 (3)</translation>
    </message>
    <message>
        <source>Launch (4)</source>
        <translation>启动 (4)</translation>
    </message>
    <message>
        <source>Launch (5)</source>
        <translation>启动 (5)</translation>
    </message>
    <message>
        <source>Launch (6)</source>
        <translation>启动 (6)</translation>
    </message>
    <message>
        <source>Launch (7)</source>
        <translation>启动 (7)</translation>
    </message>
    <message>
        <source>Launch (8)</source>
        <translation>启动 (8)</translation>
    </message>
    <message>
        <source>Launch (9)</source>
        <translation>启动 (9)</translation>
    </message>
    <message>
        <source>Launch (A)</source>
        <translation>启动 (A)</translation>
    </message>
    <message>
        <source>Launch (B)</source>
        <translation>启动 (B)</translation>
    </message>
    <message>
        <source>Launch (C)</source>
        <translation>启动 (C)</translation>
    </message>
    <message>
        <source>Launch (D)</source>
        <translation>启动 (D)</translation>
    </message>
    <message>
        <source>Launch (E)</source>
        <translation>启动 (E)</translation>
    </message>
    <message>
        <source>Launch (F)</source>
        <translation>启动 (F)</translation>
    </message>
    <message>
        <source>Launch Mail</source>
        <translation>启动邮件</translation>
    </message>
    <message>
        <source>Launch Media</source>
        <translation>启动媒体</translation>
    </message>
    <message>
        <source>Left</source>
        <translation>Left</translation>
    </message>
    <message>
        <source>Media Next</source>
        <translation>媒体下一项</translation>
    </message>
    <message>
        <source>Media Play</source>
        <translation>媒体播放</translation>
    </message>
    <message>
        <source>Media Previous</source>
        <translation>媒体上一项</translation>
    </message>
    <message>
        <source>Media Record</source>
        <translation>媒体录制</translation>
    </message>
    <message>
        <source>Media Stop</source>
        <translation>媒体停止</translation>
    </message>
    <message>
        <source>Menu</source>
        <translation>菜单</translation>
    </message>
    <message>
        <source>Meta</source>
        <translation>Meta</translation>
    </message>
    <message>
        <source>Monitor Brightness Down</source>
        <translation>降低显示器亮度</translation>
    </message>
    <message>
        <source>Monitor Brightness Up</source>
        <translation>提高显示器亮度</translation>
    </message>
    <message>
        <source>Num Lock</source>
        <translation>Num Lock</translation>
    </message>
    <message>
        <source>NumLock</source>
        <translation>NumLock</translation>
    </message>
    <message>
        <source>Number Lock</source>
        <translation>Number Lock</translation>
    </message>
    <message>
        <source>Open URL</source>
        <translation>打开 URL</translation>
    </message>
    <message>
        <source>Page Down</source>
        <translation>Page Down</translation>
    </message>
    <message>
        <source>Page Up</source>
        <translation>Page Up</translation>
    </message>
    <message>
        <source>Pause</source>
        <translation>Pause</translation>
    </message>
    <message>
        <source>PgDown</source>
        <translation>PgDown</translation>
    </message>
    <message>
        <source>PgUp</source>
        <translation>PgUp</translation>
    </message>
    <message>
        <source>Print</source>
        <translation>Print</translation>
    </message>
    <message>
        <source>Print Screen</source>
        <translation>Print Screen</translation>
    </message>
    <message>
        <source>Refresh</source>
        <translation>刷新</translation>
    </message>
    <message>
        <source>Return</source>
        <translation>Return</translation>
    </message>
    <message>
        <source>Right</source>
        <translation>Right</translation>
    </message>
    <message>
        <source>Scroll Lock</source>
        <translation>Scroll Lock</translation>
    </message>
    <message>
        <source>ScrollLock</source>
        <translation>ScrollLock</translation>
    </message>
    <message>
        <source>Search</source>
        <translation>搜索</translation>
    </message>
    <message>
        <source>Shift</source>
        <translation>Shift</translation>
    </message>
    <message>
        <source>Space</source>
        <translation>空格</translation>
    </message>
    <message>
        <source>Standby</source>
        <translation>待机</translation>
    </message>
    <message>
        <source>Stop</source>
        <translation>停止</translation>
    </message>
    <message>
        <source>SysReq</source>
        <translation>SysReq</translation>
    </message>
    <message>
        <source>System Request</source>
        <translation>System Request</translation>
    </message>
    <message>
        <source>Tab</source>
        <translation>Tab</translation>
    </message>
    <message>
        <source>Treble Down</source>
        <translation>降低高音</translation>
    </message>
    <message>
        <source>Treble Up</source>
        <translation>提高高音</translation>
    </message>
    <message>
        <source>Up</source>
        <translation>Up</translation>
    </message>
    <message>
        <source>Volume Down</source>
        <translation>降低音量</translation>
    </message>
    <message>
        <source>Volume Mute</source>
        <translation>静音</translation>
    </message>
    <message>
        <source>Volume Up</source>
        <translation>提高音量</translation>
    </message>
</context>
<context>
    <!-- 保留条目（“Executable '%1' requires TQt %2, found TQt %3.”“Incompatible TQt Library Error”）：只出现在 ntqmessagebox.h 的文档注释示例里，运行时不会查找，运行时匹配不到 -->
    <name>TQApplication</name>
    <message>
        <source>QT_LAYOUT_DIRECTION</source>
        <comment>Translate this string to the string &apos;LTR&apos; in left-to-right languages or to &apos;RTL&apos; in right-to-left languages (such as Hebrew and Arabic) to get proper widget layout.</comment>
        <translation>LTR</translation>
    </message>
    <message>
        <source>Executable &apos;%1&apos; requires TQt %2, found TQt %3.</source>
        <translation>可执行文件“%1”需要 TQt %2，而找到的是 TQt %3。</translation>
    </message>
    <message>
        <source>Incompatible TQt Library Error</source>
        <translation>TQt 库不兼容错误</translation>
    </message>
    <message>
        <source>Help</source>
        <translation>帮助</translation>
    </message>
</context>
<context>
    <!-- 保留条目（“OK”“Cancel”）：TQt3 源码快照里没有 Aqua 风格（Macintosh）的送交翻译调用，运行时匹配不到 -->
    <name>TQAquaStyle</name>
    <message>
        <source>OK</source>
        <translation>确定</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
</context>
<context>
    <name>TQColorDialog</name>
    <message>
        <source>Hu&amp;e:</source>
        <translation>色相(&amp;E)：</translation>
    </message>
    <message>
        <source>&amp;Sat:</source>
        <translation>饱和度(&amp;S)：</translation>
    </message>
    <message>
        <source>&amp;Val:</source>
        <translation>亮度(&amp;V)：</translation>
    </message>
    <message>
        <source>&amp;Red:</source>
        <translation>红(&amp;R)：</translation>
    </message>
    <message>
        <source>&amp;Green:</source>
        <translation>绿(&amp;G)：</translation>
    </message>
    <message>
        <source>Bl&amp;ue:</source>
        <translation>蓝(&amp;U)：</translation>
    </message>
    <message>
        <source>A&amp;lpha channel:</source>
        <translation>Alpha 通道(&amp;L)：</translation>
    </message>
    <message>
        <source>&amp;Basic colors</source>
        <translation>基本颜色(&amp;B)</translation>
    </message>
    <message>
        <source>&amp;Custom colors</source>
        <translation>自定义颜色(&amp;C)</translation>
    </message>
    <message>
        <source>&amp;Define Custom Colors &gt;&gt;</source>
        <translation>定义自定义颜色(&amp;D) &gt;&gt;</translation>
    </message>
    <message>
        <source>OK</source>
        <translation>确定</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>&amp;Add to Custom Colors</source>
        <translation>添加到自定义颜色(&amp;A)</translation>
    </message>
    <message>
        <source>Select color</source>
        <translation>选择颜色</translation>
    </message>
</context>
<context>
    <name>TQDataTable</name>
    <message>
        <source>True</source>
        <translation>真</translation>
    </message>
    <message>
        <source>False</source>
        <translation>假</translation>
    </message>
    <message>
        <source>Insert</source>
        <translation>插入</translation>
    </message>
    <message>
        <source>Update</source>
        <translation>更新</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
</context>
<context>
    <name>TQDialog</name>
    <message>
        <source>What&apos;s This?</source>
        <translation>这是什么？</translation>
    </message>
</context>
<context>
    <name>TQDialogButtons</name>
    <message>
        <source>Yes to All</source>
        <translation>全是</translation>
    </message>
    <message>
        <source>OK to All</source>
        <translation>全部确定</translation>
    </message>
    <message>
        <source>No to All</source>
        <translation>全否</translation>
    </message>
    <message>
        <source>Cancel All</source>
        <translation>全部取消</translation>
    </message>
    <message>
        <source> to All</source>
        <translation>（全部）</translation>
    </message>
    <message>
        <source>Yes</source>
        <translation>是</translation>
    </message>
    <message>
        <source>OK</source>
        <translation>确定</translation>
    </message>
    <message>
        <source>No</source>
        <translation>否</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Apply</source>
        <translation>应用</translation>
    </message>
    <message>
        <source>Ignore</source>
        <translation>忽略</translation>
    </message>
    <message>
        <source>Retry</source>
        <translation>重试</translation>
    </message>
    <message>
        <source>Abort</source>
        <translation>中止</translation>
    </message>
    <message>
        <source>Help</source>
        <translation>帮助</translation>
    </message>
</context>
<context>
    <name>TQErrorMessage</name>
    <message>
        <source>&amp;Show this message again</source>
        <translation>再次显示此消息(&amp;S)</translation>
    </message>
    <message>
        <source>&amp;OK</source>
        <translation>确定(&amp;O)</translation>
    </message>
    <message>
        <source>Debug Message:</source>
        <translation>调试消息：</translation>
    </message>
    <message>
        <source>Warning:</source>
        <translation>警告：</translation>
    </message>
    <message>
        <source>Fatal Error:</source>
        <translation>致命错误：</translation>
    </message>
</context>
<context>
    <name>TQFile</name>
    <message>
        <source>Unknown error</source>
        <translation>未知错误</translation>
    </message>
    <message>
        <source>Could not read from the file</source>
        <translation>无法读取文件</translation>
    </message>
    <message>
        <source>Could not write to the file</source>
        <translation>无法写入文件</translation>
    </message>
    <message>
        <source>Permission denied</source>
        <translation>权限不够</translation>
    </message>
    <message>
        <source>Too many open files</source>
        <translation>打开的文件过多</translation>
    </message>
    <message>
        <source>No such file or directory</source>
        <translation>没有那个文件或目录</translation>
    </message>
    <message>
        <source>No space left on device</source>
        <translation>设备上没有空间</translation>
    </message>
</context>
<context>
    <!-- 保留条目（“All Files (*.*)”“OK”“Save”“Select a Directory”）：TQt3 的 TQFileDialog 已不再送交这几条文字，运行时匹配不到 -->
    <name>TQFileDialog</name>
    <message>
        <source>Copy or Move a File</source>
        <translation>复制或移动文件</translation>
    </message>
    <message>
        <source>Read: %1</source>
        <translation>读取：%1</translation>
    </message>
    <message>
        <source>Write: %1</source>
        <translation>写入：%1</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>All Files (*)</source>
        <translation>所有文件 (*)</translation>
    </message>
    <message>
        <source>All Files (*.*)</source>
        <translation>所有文件 (*.*)</translation>
    </message>
    <message>
        <source>Name</source>
        <translation>名称</translation>
    </message>
    <message>
        <source>Size</source>
        <translation>大小</translation>
    </message>
    <message>
        <source>Type</source>
        <translation>类型</translation>
    </message>
    <message>
        <source>Date</source>
        <translation>日期</translation>
    </message>
    <message>
        <source>Attributes</source>
        <translation>属性</translation>
    </message>
    <message>
        <source>OK</source>
        <translation>确定</translation>
    </message>
    <message>
        <source>&amp;OK</source>
        <translation>确定(&amp;O)</translation>
    </message>
    <message>
        <source>Look &amp;in:</source>
        <translation>查找范围(&amp;I)：</translation>
    </message>
    <message>
        <source>File &amp;name:</source>
        <translation>文件名(&amp;N)：</translation>
    </message>
    <message>
        <source>File &amp;type:</source>
        <translation>文件类型(&amp;T)：</translation>
    </message>
    <message>
        <source>Back</source>
        <translation>后退</translation>
    </message>
    <message>
        <source>One directory up</source>
        <translation>上一级目录</translation>
    </message>
    <message>
        <source>Create New Folder</source>
        <translation>新建文件夹</translation>
    </message>
    <message>
        <source>List View</source>
        <translation>列表视图</translation>
    </message>
    <message>
        <source>Detail View</source>
        <translation>详细信息视图</translation>
    </message>
    <message>
        <source>Preview File Info</source>
        <translation>预览文件信息</translation>
    </message>
    <message>
        <source>Preview File Contents</source>
        <translation>预览文件内容</translation>
    </message>
    <message>
        <source>Read-write</source>
        <translation>读写</translation>
    </message>
    <message>
        <source>Read-only</source>
        <translation>只读</translation>
    </message>
    <message>
        <source>Write-only</source>
        <translation>只写</translation>
    </message>
    <message>
        <source>Inaccessible</source>
        <translation>不可访问</translation>
    </message>
    <message>
        <source>Symlink to File</source>
        <translation>文件的符号链接</translation>
    </message>
    <message>
        <source>Symlink to Directory</source>
        <translation>目录的符号链接</translation>
    </message>
    <message>
        <source>Symlink to Special</source>
        <translation>特殊文件的符号链接</translation>
    </message>
    <message>
        <source>File</source>
        <translation>文件</translation>
    </message>
    <message>
        <source>Dir</source>
        <translation>目录</translation>
    </message>
    <message>
        <source>Special</source>
        <translation>特殊文件</translation>
    </message>
    <message>
        <source>Open</source>
        <translation>打开</translation>
    </message>
    <message>
        <source>Save As</source>
        <translation>另存为</translation>
    </message>
    <message>
        <source>Save</source>
        <translation>保存</translation>
    </message>
    <message>
        <source>&amp;Open</source>
        <translation>打开(&amp;O)</translation>
    </message>
    <message>
        <source>&amp;Save</source>
        <translation>保存(&amp;S)</translation>
    </message>
    <message>
        <source>&amp;Rename</source>
        <translation>重命名(&amp;R)</translation>
    </message>
    <message>
        <source>&amp;Delete</source>
        <translation>删除(&amp;D)</translation>
    </message>
    <message>
        <source>R&amp;eload</source>
        <translation>重新加载(&amp;E)</translation>
    </message>
    <message>
        <source>Sort by &amp;Name</source>
        <translation>按名称排序(&amp;N)</translation>
    </message>
    <message>
        <source>Sort by &amp;Size</source>
        <translation>按大小排序(&amp;S)</translation>
    </message>
    <message>
        <source>Sort by &amp;Date</source>
        <translation>按日期排序(&amp;D)</translation>
    </message>
    <message>
        <source>&amp;Unsorted</source>
        <translation>不排序(&amp;U)</translation>
    </message>
    <message>
        <source>Sort</source>
        <translation>排序</translation>
    </message>
    <message>
        <source>Show &amp;hidden files</source>
        <translation>显示隐藏文件(&amp;H)</translation>
    </message>
    <message>
        <source>the file</source>
        <translation>文件</translation>
    </message>
    <message>
        <source>the directory</source>
        <translation>目录</translation>
    </message>
    <message>
        <source>the symlink</source>
        <translation>符号链接</translation>
    </message>
    <message>
        <source>Delete %1</source>
        <translation>删除%1</translation>
    </message>
    <message>
        <source>&lt;qt&gt;Are you sure you wish to delete %1 &quot;%2&quot;?&lt;/qt&gt;</source>
        <translation>&lt;qt&gt;您确实要删除%1“%2”吗？&lt;/qt&gt;</translation>
    </message>
    <message>
        <source>&amp;Yes</source>
        <translation>是(&amp;Y)</translation>
    </message>
    <message>
        <source>&amp;No</source>
        <translation>否(&amp;N)</translation>
    </message>
    <message>
        <source>New Folder 1</source>
        <translation>新建文件夹 1</translation>
    </message>
    <message>
        <source>New Folder</source>
        <translation>新建文件夹</translation>
    </message>
    <message>
        <source>New Folder %1</source>
        <translation>新建文件夹 %1</translation>
    </message>
    <message>
        <source>Find Directory</source>
        <translation>查找目录</translation>
    </message>
    <message>
        <source>Directories</source>
        <translation>目录</translation>
    </message>
    <message>
        <source>Select a Directory</source>
        <translation>选择目录</translation>
    </message>
    <message>
        <source>Error</source>
        <translation>错误</translation>
    </message>
    <message>
        <source>%1
File not found.
Check path and filename.</source>
        <translation>%1
未找到文件。
请检查路径和文件名。</translation>
    </message>
    <message>
        <source>Directory:</source>
        <translation>目录：</translation>
    </message>
</context>
<context>
    <name>TQFont</name>
    <message>
        <source>Latin</source>
        <translation>拉丁文</translation>
    </message>
    <message>
        <source>Greek</source>
        <translation>希腊文</translation>
    </message>
    <message>
        <source>Cyrillic</source>
        <translation>西里尔字母</translation>
    </message>
    <message>
        <source>Armenian</source>
        <translation>亚美尼亚字母</translation>
    </message>
    <message>
        <source>Georgian</source>
        <translation>格鲁吉亚文</translation>
    </message>
    <message>
        <source>Runic</source>
        <translation>卢恩字母</translation>
    </message>
    <message>
        <source>Ogham</source>
        <translation>欧甘字母</translation>
    </message>
    <message>
        <source>SpacingModifiers</source>
        <translation>间隔修饰符</translation>
    </message>
    <message>
        <source>CombiningMarks</source>
        <translation>组合用附加符号</translation>
    </message>
    <message>
        <source>Hebrew</source>
        <translation>希伯来文字母</translation>
    </message>
    <message>
        <source>Arabic</source>
        <translation>阿拉伯文字母</translation>
    </message>
    <message>
        <source>Syriac</source>
        <translation>叙利亚字母</translation>
    </message>
    <message>
        <source>Thaana</source>
        <translation>它拿字母</translation>
    </message>
    <message>
        <source>Devanagari</source>
        <translation>天城文</translation>
    </message>
    <message>
        <source>Bengali</source>
        <translation>孟加拉文</translation>
    </message>
    <message>
        <source>Gurmukhi</source>
        <translation>古木基文</translation>
    </message>
    <message>
        <source>Gujarati</source>
        <translation>古吉拉特文</translation>
    </message>
    <message>
        <source>Oriya</source>
        <translation>奥里亚文</translation>
    </message>
    <message>
        <source>Tamil</source>
        <translation>泰米尔文</translation>
    </message>
    <message>
        <source>Telugu</source>
        <translation>泰卢固文</translation>
    </message>
    <message>
        <source>Kannada</source>
        <translation>卡纳达文</translation>
    </message>
    <message>
        <source>Malayalam</source>
        <translation>马拉雅拉姆文</translation>
    </message>
    <message>
        <source>Sinhala</source>
        <translation>僧伽罗文</translation>
    </message>
    <message>
        <source>Thai</source>
        <translation>泰文</translation>
    </message>
    <message>
        <source>Lao</source>
        <translation>老挝文</translation>
    </message>
    <message>
        <source>Tibetan</source>
        <translation>藏文</translation>
    </message>
    <message>
        <source>Myanmar</source>
        <translation>缅甸文</translation>
    </message>
    <message>
        <source>Khmer</source>
        <translation>高棉文</translation>
    </message>
    <message>
        <source>Han</source>
        <translation>汉文</translation>
    </message>
    <message>
        <source>Hiragana</source>
        <translation>平假名</translation>
    </message>
    <message>
        <source>Katakana</source>
        <translation>片假名</translation>
    </message>
    <message>
        <source>Hangul</source>
        <translation>谚文</translation>
    </message>
    <message>
        <source>Bopomofo</source>
        <translation>注音符号</translation>
    </message>
    <message>
        <source>Yi</source>
        <translation>彝文</translation>
    </message>
    <message>
        <source>Ethiopic</source>
        <translation>埃塞俄比亚文</translation>
    </message>
    <message>
        <source>Cherokee</source>
        <translation>切罗基文</translation>
    </message>
    <message>
        <source>Canadian Aboriginal</source>
        <translation>加拿大原住民音节文字</translation>
    </message>
    <message>
        <source>Mongolian</source>
        <translation>蒙古文</translation>
    </message>
    <message>
        <source>Currency Symbols</source>
        <translation>货币符号</translation>
    </message>
    <message>
        <source>Letterlike Symbols</source>
        <translation>字母式符号</translation>
    </message>
    <message>
        <source>Number Forms</source>
        <translation>数字形式</translation>
    </message>
    <message>
        <source>Mathematical Operators</source>
        <translation>数学运算符</translation>
    </message>
    <message>
        <source>Technical Symbols</source>
        <translation>技术符号</translation>
    </message>
    <message>
        <source>Geometric Symbols</source>
        <translation>几何图形符号</translation>
    </message>
    <message>
        <source>Miscellaneous Symbols</source>
        <translation>其他符号</translation>
    </message>
    <message>
        <source>Enclosed and Square</source>
        <translation>带圈字符和方块</translation>
    </message>
    <message>
        <source>Braille</source>
        <translation>盲文</translation>
    </message>
    <message>
        <source>Unicode</source>
        <translation>Unicode</translation>
    </message>
    <message>
        <source>Tagalog</source>
        <translation>他加禄文</translation>
    </message>
    <message>
        <source>Hanunoo</source>
        <translation>哈努诺文</translation>
    </message>
    <message>
        <source>Buhid</source>
        <translation>布希德文</translation>
    </message>
    <message>
        <source>Tagbanwa</source>
        <translation>塔格班瓦文</translation>
    </message>
    <message>
        <source>Katakana Half-Width Forms</source>
        <translation>半角片假名</translation>
    </message>
    <message>
        <source>Han (Japanese)</source>
        <translation>汉文（日文）</translation>
    </message>
    <message>
        <source>Han (Simplified Chinese)</source>
        <translation>汉文（简体中文）</translation>
    </message>
    <message>
        <source>Han (Traditional Chinese)</source>
        <translation>汉文（繁体中文）</translation>
    </message>
    <message>
        <source>Han (Korean)</source>
        <translation>汉文（韩文）</translation>
    </message>
    <message>
        <source>Unknown Script</source>
        <translation>未知文字系统</translation>
    </message>
</context>
<context>
    <!-- 保留条目（“&Color”）：TQt3 的 TQFontDialog 已没有颜色选项，运行时匹配不到 -->
    <name>TQFontDialog</name>
    <message>
        <source>&amp;Font</source>
        <translation>字体(&amp;F)</translation>
    </message>
    <message>
        <source>Font st&amp;yle</source>
        <translation>字体样式(&amp;Y)</translation>
    </message>
    <message>
        <source>&amp;Size</source>
        <translation>大小(&amp;S)</translation>
    </message>
    <message>
        <source>Effects</source>
        <translation>效果</translation>
    </message>
    <message>
        <source>Stri&amp;keout</source>
        <translation>删除线(&amp;K)</translation>
    </message>
    <message>
        <source>&amp;Underline</source>
        <translation>下划线(&amp;U)</translation>
    </message>
    <message>
        <source>&amp;Color</source>
        <translation>颜色(&amp;C)</translation>
    </message>
    <message>
        <source>Sample</source>
        <translation>样例</translation>
    </message>
    <message>
        <source>Scr&amp;ipt</source>
        <translation>文字系统(&amp;I)</translation>
    </message>
    <message>
        <source>OK</source>
        <translation>确定</translation>
    </message>
    <message>
        <source>Apply</source>
        <translation>应用</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Close</source>
        <translation>关闭</translation>
    </message>
    <message>
        <source>Select Font</source>
        <translation>选择字体</translation>
    </message>
</context>
<context>
    <name>TQFtp</name>
    <message>
        <source>Host %1 found</source>
        <translation>找到主机 %1</translation>
    </message>
    <message>
        <source>Host found</source>
        <translation>已找到主机</translation>
    </message>
    <message>
        <source>Connected to host %1</source>
        <translation>已连接到主机 %1</translation>
    </message>
    <message>
        <source>Connected to host</source>
        <translation>已连接到主机</translation>
    </message>
    <message>
        <source>Connection to %1 closed</source>
        <translation>与 %1 的连接已关闭</translation>
    </message>
    <message>
        <source>Connection closed</source>
        <translation>连接已关闭</translation>
    </message>
    <message>
        <source>Host %1 not found</source>
        <translation>找不到主机 %1</translation>
    </message>
    <message>
        <source>Connection refused to host %1</source>
        <translation>主机 %1 拒绝连接</translation>
    </message>
    <message>
        <source>Unknown error</source>
        <translation>未知错误</translation>
    </message>
    <message>
        <source>Connecting to host failed:
%1</source>
        <translation>连接主机失败：
%1</translation>
    </message>
    <message>
        <source>Login failed:
%1</source>
        <translation>登录失败：
%1</translation>
    </message>
    <message>
        <source>Listing directory failed:
%1</source>
        <translation>列出目录失败：
%1</translation>
    </message>
    <message>
        <source>Changing directory failed:
%1</source>
        <translation>更改目录失败：
%1</translation>
    </message>
    <message>
        <source>Downloading file failed:
%1</source>
        <translation>下载文件失败：
%1</translation>
    </message>
    <message>
        <source>Uploading file failed:
%1</source>
        <translation>上传文件失败：
%1</translation>
    </message>
    <message>
        <source>Removing file failed:
%1</source>
        <translation>删除文件失败：
%1</translation>
    </message>
    <message>
        <source>Creating directory failed:
%1</source>
        <translation>创建目录失败：
%1</translation>
    </message>
    <message>
        <source>Removing directory failed:
%1</source>
        <translation>删除目录失败：
%1</translation>
    </message>
    <message>
        <source>Not connected</source>
        <translation>未连接</translation>
    </message>
    <message>
        <source>Connection refused for data connection</source>
        <translation>数据连接被拒绝</translation>
    </message>
</context>
<context>
    <!-- 保留条目（“%1”）：TQHeader 在 TQt3 里已没有送交翻译的文字，运行时匹配不到 -->
    <name>TQHeader</name>
    <message>
        <source>%1</source>
        <translation>%1</translation>
    </message>
</context>
<context>
    <name>TQHttp</name>
    <message>
        <source>Connection refused</source>
        <translation>连接被拒绝</translation>
    </message>
    <message>
        <source>Host %1 not found</source>
        <translation>找不到主机 %1</translation>
    </message>
    <message>
        <source>Wrong content length</source>
        <translation>内容长度错误</translation>
    </message>
    <message>
        <source>HTTP request failed</source>
        <translation>HTTP 请求失败</translation>
    </message>
    <message>
        <source>Host %1 found</source>
        <translation>找到主机 %1</translation>
    </message>
    <message>
        <source>Host found</source>
        <translation>已找到主机</translation>
    </message>
    <message>
        <source>Connected to host %1</source>
        <translation>已连接到主机 %1</translation>
    </message>
    <message>
        <source>Connected to host</source>
        <translation>已连接到主机</translation>
    </message>
    <message>
        <source>Connection to %1 closed</source>
        <translation>与 %1 的连接已关闭</translation>
    </message>
    <message>
        <source>Connection closed</source>
        <translation>连接已关闭</translation>
    </message>
    <message>
        <source>Unknown error</source>
        <translation>未知错误</translation>
    </message>
    <message>
        <source>Request aborted</source>
        <translation>请求已中止</translation>
    </message>
    <message>
        <source>No server set to connect to</source>
        <translation>没有设置要连接的服务器</translation>
    </message>
    <message>
        <source>Server closed connection unexpectedly</source>
        <translation>服务器意外地关闭了连接</translation>
    </message>
    <message>
        <source>Invalid HTTP response header</source>
        <translation>无效的 HTTP 响应头</translation>
    </message>
    <message>
        <source>Invalid HTTP chunked body</source>
        <translation>无效的 HTTP 分块正文</translation>
    </message>
</context>
<context>
    <name>TQInputDialog</name>
    <message>
        <source>OK</source>
        <translation>确定</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
</context>
<context>
    <name>TQLineEdit</name>
    <message>
        <source>&amp;Undo</source>
        <translation>撤销(&amp;U)</translation>
    </message>
    <message>
        <source>&amp;Redo</source>
        <translation>重做(&amp;R)</translation>
    </message>
    <message>
        <source>Cu&amp;t</source>
        <translation>剪切(&amp;T)</translation>
    </message>
    <message>
        <source>&amp;Copy</source>
        <translation>复制(&amp;C)</translation>
    </message>
    <message>
        <source>&amp;Paste</source>
        <translation>粘贴(&amp;P)</translation>
    </message>
    <message>
        <source>Clear</source>
        <translation>清除</translation>
    </message>
    <message>
        <source>Select All</source>
        <translation>全选</translation>
    </message>
</context>
<context>
    <name>TQLocalFs</name>
    <message>
        <source>Could not rename
%1
to
%2</source>
        <translation>无法重命名
%1
为
%2</translation>
    </message>
    <message>
        <source>Could not open
%1</source>
        <translation>无法打开
%1</translation>
    </message>
    <message>
        <source>Could not write
%1</source>
        <translation>无法写入
%1</translation>
    </message>
    <message>
        <source>Could not read directory
%1</source>
        <translation>无法读取目录
%1</translation>
    </message>
    <message>
        <source>Could not create directory
%1</source>
        <translation>无法创建目录
%1</translation>
    </message>
    <message>
        <source>Could not remove file or directory
%1</source>
        <translation>无法删除文件或目录
%1</translation>
    </message>
</context>
<context>
    <name>TQMainWindow</name>
    <message>
        <source>Line up</source>
        <translation>排列整齐</translation>
    </message>
    <message>
        <source>Customize...</source>
        <translation>自定义...</translation>
    </message>
</context>
<context>
    <!-- 保留条目（“About”“Config”“Preference”“Options”“Setting”“Setup”“Quit”“Exit”）：TQMenuBar 在 TQt3 里已不再送交翻译（Qt 3 时代用来识别“关于”“设置”“退出”一类菜单项的匹配词），运行时匹配不到 -->
    <name>TQMenuBar</name>
    <message>
        <source>About</source>
        <translation>关于</translation>
    </message>
    <message>
        <source>Config</source>
        <translation>配置</translation>
    </message>
    <message>
        <source>Preference</source>
        <translation>首选项</translation>
    </message>
    <message>
        <source>Options</source>
        <translation>选项</translation>
    </message>
    <message>
        <source>Setting</source>
        <translation>设置</translation>
    </message>
    <message>
        <source>Setup</source>
        <translation>设置</translation>
    </message>
    <message>
        <source>Quit</source>
        <translation>退出</translation>
    </message>
    <message>
        <source>Exit</source>
        <translation>退出</translation>
    </message>
</context>
<context>
    <name>TQMessageBox</name>
    <message>
        <source>OK</source>
        <translation>确定</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>&amp;Yes</source>
        <translation>是(&amp;Y)</translation>
    </message>
    <message>
        <source>&amp;No</source>
        <translation>否(&amp;N)</translation>
    </message>
    <message>
        <source>&amp;Abort</source>
        <translation>中止(&amp;A)</translation>
    </message>
    <message>
        <source>&amp;Retry</source>
        <translation>重试(&amp;R)</translation>
    </message>
    <message>
        <source>&amp;Ignore</source>
        <translation>忽略(&amp;I)</translation>
    </message>
    <message>
        <source>Yes to &amp;All</source>
        <translation>全是(&amp;A)</translation>
    </message>
    <message>
        <source>N&amp;o to All</source>
        <translation>全否(&amp;O)</translation>
    </message>
    <message>
        <source>&lt;h3&gt;About TQt&lt;/h3&gt;&lt;p&gt;This program uses TQt version %1.&lt;/p&gt;&lt;p&gt;TQt is a C++ toolkit for multiplatform GUI &amp;amp; application development.&lt;/p&gt;&lt;p&gt;TQt provides single-source portability across MS&amp;nbsp;Windows, Mac&amp;nbsp;OS&amp;nbsp;X, Linux, and all major commercial Unix variants.&lt;br&gt;TQt is also available for embedded devices.&lt;/p&gt;&lt;p&gt;TQt is a Trolltech product. See &lt;tt&gt;https://trinitydesktop.org/docs/qt3/&lt;/tt&gt; for more information.&lt;/p&gt;</source>
        <translation>&lt;h3&gt;关于 TQt&lt;/h3&gt;&lt;p&gt;本程序使用 TQt %1 版。&lt;/p&gt;&lt;p&gt;TQt 是一个用于多平台 GUI 及应用程序开发的 C++ 工具包。&lt;/p&gt;&lt;p&gt;TQt 只需一份源代码，即可移植到 MS&amp;nbsp;Windows、Mac&amp;nbsp;OS&amp;nbsp;X、Linux 和所有主流商用 Unix 变体。&lt;br&gt;TQt 也可用于嵌入式设备。&lt;/p&gt;&lt;p&gt;TQt 是 Trolltech 的产品。更多信息请参阅 &lt;tt&gt;https://trinitydesktop.org/docs/qt3/&lt;/tt&gt;。&lt;/p&gt;</translation>
    </message>
    <message>
        <source>About TQt</source>
        <translation>关于 TQt</translation>
    </message>
</context>
<context>
    <!-- 保留条目（“Undo”“Redo”“Cut”“Copy”“Paste”“Paste special...”“Clear”“Select All”）：TQMultiLineEdit 在 TQt3 里已没有送交翻译的文字（右键菜单属于 TQLineEdit / TQTextEdit），运行时匹配不到 -->
    <name>TQMultiLineEdit</name>
    <message>
        <source>Undo</source>
        <translation>撤销</translation>
    </message>
    <message>
        <source>Redo</source>
        <translation>重做</translation>
    </message>
    <message>
        <source>Cut</source>
        <translation>剪切</translation>
    </message>
    <message>
        <source>Copy</source>
        <translation>复制</translation>
    </message>
    <message>
        <source>Paste</source>
        <translation>粘贴</translation>
    </message>
    <message>
        <source>Paste special...</source>
        <translation>选择性粘贴...</translation>
    </message>
    <message>
        <source>Clear</source>
        <translation>清除</translation>
    </message>
    <message>
        <source>Select All</source>
        <translation>全选</translation>
    </message>
</context>
<context>
    <name>TQNetworkProtocol</name>
    <message>
        <source>Operation stopped by the user</source>
        <translation>操作已被用户停止</translation>
    </message>
</context>
<context>
    <name>TQPrintDialog</name>
    <message>
        <source>locally connected</source>
        <translation>本地连接</translation>
    </message>
    <message>
        <source>Aliases: %1</source>
        <translation>别名：%1</translation>
    </message>
    <message>
        <source>unknown</source>
        <translation>未知</translation>
    </message>
    <message>
        <source>Unknown Location</source>
        <translation>未知位置</translation>
    </message>
    <message>
        <source>OK</source>
        <translation>确定</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Printer settings</source>
        <translation>打印机设置</translation>
    </message>
    <message>
        <source>Print in color if available</source>
        <translation>彩色打印（如果可用）</translation>
    </message>
    <message>
        <source>Print in grayscale</source>
        <translation>灰度打印</translation>
    </message>
    <message>
        <source>Print destination</source>
        <translation>打印目标</translation>
    </message>
    <message>
        <source>Print to printer:</source>
        <translation>打印到打印机：</translation>
    </message>
    <message>
        <source>Printer</source>
        <translation>打印机</translation>
    </message>
    <message>
        <source>Host</source>
        <translation>主机</translation>
    </message>
    <message>
        <source>Comment</source>
        <translation>注释</translation>
    </message>
    <message>
        <source>Print to file:</source>
        <translation>打印到文件：</translation>
    </message>
    <message>
        <source>Browse...</source>
        <translation>浏览...</translation>
    </message>
    <message>
        <source>Options</source>
        <translation>选项</translation>
    </message>
    <message>
        <source>Print all</source>
        <translation>打印全部</translation>
    </message>
    <message>
        <source>Print selection</source>
        <translation>打印选中内容</translation>
    </message>
    <message>
        <source>Print range</source>
        <translation>打印范围</translation>
    </message>
    <message>
        <source>From page:</source>
        <translation>起始页：</translation>
    </message>
    <message>
        <source>To page:</source>
        <translation>结束页：</translation>
    </message>
    <message>
        <source>Print first page first</source>
        <translation>先打印第一页</translation>
    </message>
    <message>
        <source>Print last page first</source>
        <translation>先打印最后一页</translation>
    </message>
    <message>
        <source>Number of copies:</source>
        <translation>打印份数：</translation>
    </message>
    <message>
        <source>Paper format</source>
        <translation>纸张格式</translation>
    </message>
    <message>
        <source>Portrait</source>
        <translation>纵向</translation>
    </message>
    <message>
        <source>Landscape</source>
        <translation>横向</translation>
    </message>
    <message>
        <source>A0 (841 x 1189 mm)</source>
        <translation>A0 (841 x 1189 毫米)</translation>
    </message>
    <message>
        <source>A1 (594 x 841 mm)</source>
        <translation>A1 (594 x 841 毫米)</translation>
    </message>
    <message>
        <source>A2 (420 x 594 mm)</source>
        <translation>A2 (420 x 594 毫米)</translation>
    </message>
    <message>
        <source>A3 (297 x 420 mm)</source>
        <translation>A3 (297 x 420 毫米)</translation>
    </message>
    <message>
        <source>A4 (210x297 mm, 8.26x11.7 inches)</source>
        <translation>A4 (210x297 毫米，8.26x11.7 英寸)</translation>
    </message>
    <message>
        <source>A5 (148 x 210 mm)</source>
        <translation>A5 (148 x 210 毫米)</translation>
    </message>
    <message>
        <source>A6 (105 x 148 mm)</source>
        <translation>A6 (105 x 148 毫米)</translation>
    </message>
    <message>
        <source>A7 (74 x 105 mm)</source>
        <translation>A7 (74 x 105 毫米)</translation>
    </message>
    <message>
        <source>A8 (52 x 74 mm)</source>
        <translation>A8 (52 x 74 毫米)</translation>
    </message>
    <message>
        <source>A9 (37 x 52 mm)</source>
        <translation>A9 (37 x 52 毫米)</translation>
    </message>
    <message>
        <source>B0 (1000 x 1414 mm)</source>
        <translation>B0 (1000 x 1414 毫米)</translation>
    </message>
    <message>
        <source>B1 (707 x 1000 mm)</source>
        <translation>B1 (707 x 1000 毫米)</translation>
    </message>
    <message>
        <source>B2 (500 x 707 mm)</source>
        <translation>B2 (500 x 707 毫米)</translation>
    </message>
    <message>
        <source>B3 (353 x 500 mm)</source>
        <translation>B3 (353 x 500 毫米)</translation>
    </message>
    <message>
        <source>B4 (250 x 353 mm)</source>
        <translation>B4 (250 x 353 毫米)</translation>
    </message>
    <message>
        <source>B5 (176 x 250 mm, 6.93x9.84 inches)</source>
        <translation>B5 (176 x 250 毫米，6.93x9.84 英寸)</translation>
    </message>
    <message>
        <source>B6 (125 x 176 mm)</source>
        <translation>B6 (125 x 176 毫米)</translation>
    </message>
    <message>
        <source>B7 (88 x 125 mm)</source>
        <translation>B7 (88 x 125 毫米)</translation>
    </message>
    <message>
        <source>B8 (62 x 88 mm)</source>
        <translation>B8 (62 x 88 毫米)</translation>
    </message>
    <message>
        <source>B9 (44 x 62 mm)</source>
        <translation>B9 (44 x 62 毫米)</translation>
    </message>
    <message>
        <source>B10 (31 x 44 mm)</source>
        <translation>B10 (31 x 44 毫米)</translation>
    </message>
    <message>
        <source>C5E (163 x 229 mm)</source>
        <translation>C5E (163 x 229 毫米)</translation>
    </message>
    <message>
        <source>DLE (110 x 220 mm)</source>
        <translation>DLE (110 x 220 毫米)</translation>
    </message>
    <message>
        <source>Executive (7.5x10 inches, 191x254 mm)</source>
        <translation>Executive (行政用纸，7.5x10 英寸，191x254 毫米)</translation>
    </message>
    <message>
        <source>Folio (210 x 330 mm)</source>
        <translation>Folio (对开，210 x 330 毫米)</translation>
    </message>
    <message>
        <source>Ledger (432 x 279 mm)</source>
        <translation>Ledger (分类帐，432 x 279 毫米)</translation>
    </message>
    <message>
        <source>Legal (8.5x14 inches, 216x356 mm)</source>
        <translation>Legal (法律用纸，8.5x14 英寸，216x356 毫米)</translation>
    </message>
    <message>
        <source>Letter (8.5x11 inches, 216x279 mm)</source>
        <translation>Letter (信纸，8.5x11 英寸，216x279 毫米)</translation>
    </message>
    <message>
        <source>Tabloid (279 x 432 mm)</source>
        <translation>Tabloid (小报，279 x 432 毫米)</translation>
    </message>
    <message>
        <source>US Common #10 Envelope (105 x 241 mm)</source>
        <translation>美国常用 10 号信封 (105 x 241 毫米)</translation>
    </message>
    <message>
        <source>Setup Printer</source>
        <translation>设置打印机</translation>
    </message>
    <message>
        <source>PostScript Files (*.ps);;All Files (*)</source>
        <translation>PostScript 文件 (*.ps);;所有文件 (*)</translation>
    </message>
</context>
<context>
    <name>TQProgressDialog</name>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
</context>
<context>
    <!-- 说明：TQt3 的 TQRegExp::errorString() 直接返回原文、不经翻译器查找，这些译文保留自底稿，运行时不生效 -->
    <name>TQRegExp</name>
    <message>
        <source>no error occurred</source>
        <translation>没有错误发生</translation>
    </message>
    <message>
        <source>disabled feature used</source>
        <translation>使用了已禁用的功能</translation>
    </message>
    <message>
        <source>bad char class syntax</source>
        <translation>字符类语法错误</translation>
    </message>
    <message>
        <source>bad lookahead syntax</source>
        <translation>前瞻语法错误</translation>
    </message>
    <message>
        <source>bad repetition syntax</source>
        <translation>重复语法错误</translation>
    </message>
    <message>
        <source>invalid octal value</source>
        <translation>无效的八进制数值</translation>
    </message>
    <message>
        <source>missing left delim</source>
        <translation>缺少左分隔符</translation>
    </message>
    <message>
        <source>unexpected end</source>
        <translation>意外的结尾</translation>
    </message>
    <message>
        <source>met internal limit</source>
        <translation>达到内部限制</translation>
    </message>
</context>
<context>
    <name>TQSql</name>
    <message>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <source>Delete this record?</source>
        <translation>要删除此记录吗？</translation>
    </message>
    <message>
        <source>Yes</source>
        <translation>是</translation>
    </message>
    <message>
        <source>No</source>
        <translation>否</translation>
    </message>
    <message>
        <source>Insert</source>
        <translation>插入</translation>
    </message>
    <message>
        <source>Update</source>
        <translation>更新</translation>
    </message>
    <message>
        <source>Save edits?</source>
        <translation>要保存编辑内容吗？</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Confirm</source>
        <translation>确认</translation>
    </message>
    <message>
        <source>Cancel your edits?</source>
        <translation>要取消编辑吗？</translation>
    </message>
</context>
<context>
    <name>TQTabDialog</name>
    <message>
        <source>OK</source>
        <translation>确定</translation>
    </message>
    <message>
        <source>Apply</source>
        <translation>应用</translation>
    </message>
    <message>
        <source>Help</source>
        <translation>帮助</translation>
    </message>
    <message>
        <source>Defaults</source>
        <translation>默认值</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
</context>
<context>
    <name>TQTextEdit</name>
    <message>
        <source>&amp;Undo</source>
        <translation>撤销(&amp;U)</translation>
    </message>
    <message>
        <source>&amp;Redo</source>
        <translation>重做(&amp;R)</translation>
    </message>
    <message>
        <source>Cu&amp;t</source>
        <translation>剪切(&amp;T)</translation>
    </message>
    <message>
        <source>&amp;Copy</source>
        <translation>复制(&amp;C)</translation>
    </message>
    <message>
        <source>&amp;Paste</source>
        <translation>粘贴(&amp;P)</translation>
    </message>
    <message>
        <source>Clear</source>
        <translation>清除</translation>
    </message>
    <message>
        <source>Select All</source>
        <translation>全选</translation>
    </message>
</context>
<context>
    <name>TQTitleBar</name>
    <message>
        <source>System Menu</source>
        <translation>系统菜单</translation>
    </message>
    <message>
        <source>Shade</source>
        <translation>折叠</translation>
    </message>
    <message>
        <source>Unshade</source>
        <translation>取消折叠</translation>
    </message>
    <message>
        <source>Normalize</source>
        <translation>还原</translation>
    </message>
    <message>
        <source>Minimize</source>
        <translation>最小化</translation>
    </message>
    <message>
        <source>Maximize</source>
        <translation>最大化</translation>
    </message>
    <message>
        <source>Close</source>
        <translation>关闭</translation>
    </message>
</context>
<context>
    <name>TQToolBar</name>
    <message>
        <source>More...</source>
        <translation>更多...</translation>
    </message>
</context>
<context>
    <name>TQUrlOperator</name>
    <message>
        <source>The protocol `%1&apos; is not supported</source>
        <translation>不支持协议“%1”</translation>
    </message>
    <message>
        <source>The protocol `%1&apos; does not support listing directories</source>
        <translation>协议“%1”不支持列出目录</translation>
    </message>
    <message>
        <source>The protocol `%1&apos; does not support creating new directories</source>
        <translation>协议“%1”不支持创建新目录</translation>
    </message>
    <message>
        <source>The protocol `%1&apos; does not support removing files or directories</source>
        <translation>协议“%1”不支持删除文件或目录</translation>
    </message>
    <message>
        <source>The protocol `%1&apos; does not support renaming files or directories</source>
        <translation>协议“%1”不支持重命名文件或目录</translation>
    </message>
    <message>
        <source>The protocol `%1&apos; does not support getting files</source>
        <translation>协议“%1”不支持获取文件</translation>
    </message>
    <message>
        <source>The protocol `%1&apos; does not support putting files</source>
        <translation>协议“%1”不支持存放文件</translation>
    </message>
    <message>
        <source>The protocol `%1&apos; does not support copying or moving files or directories</source>
        <translation>协议“%1”不支持复制或移动文件或目录</translation>
    </message>
    <message>
        <source>(unknown)</source>
        <translation>（未知）</translation>
    </message>
</context>
<context>
    <!-- 保留条目（“&Restore”“&Move”“&Size”“Mi&nimize”“Ma&ximize”“Close”“Windows”“KDE”“KDE2”“BeOS”“Hydro”“Default”）：TQt3 源码快照里没有 QWS 嵌入式窗口装饰的送交翻译调用，运行时匹配不到 -->
    <name>TQWSDecoration</name>
    <message>
        <source>&amp;Restore</source>
        <translation>恢复(&amp;R)</translation>
    </message>
    <message>
        <source>&amp;Move</source>
        <translation>移动(&amp;M)</translation>
    </message>
    <message>
        <source>&amp;Size</source>
        <translation>大小(&amp;S)</translation>
    </message>
    <message>
        <source>Mi&amp;nimize</source>
        <translation>最小化(&amp;N)</translation>
    </message>
    <message>
        <source>Ma&amp;ximize</source>
        <translation>最大化(&amp;X)</translation>
    </message>
    <message>
        <source>Close</source>
        <translation>关闭</translation>
    </message>
    <message>
        <source>Windows</source>
        <translation>Windows</translation>
    </message>
    <message>
        <source>KDE</source>
        <translation>KDE</translation>
    </message>
    <message>
        <source>KDE2</source>
        <translation>KDE2</translation>
    </message>
    <message>
        <source>BeOS</source>
        <translation>BeOS</translation>
    </message>
    <message>
        <source>Hydro</source>
        <translation>Hydro</translation>
    </message>
    <message>
        <source>Default</source>
        <translation>默认</translation>
    </message>
</context>
<context>
    <name>TQWhatsThisButton</name>
    <message>
        <source>What&apos;s this?</source>
        <translation>这是什么？</translation>
    </message>
</context>
<context>
    <name>TQWizard</name>
    <message>
        <source>&amp;Cancel</source>
        <translation>取消(&amp;C)</translation>
    </message>
    <message>
        <source>&lt; &amp;Back</source>
        <translation>&lt; 上一步(&amp;B)</translation>
    </message>
    <message>
        <source>&amp;Next &gt;</source>
        <translation>下一步(&amp;N) &gt;</translation>
    </message>
    <message>
        <source>&amp;Finish</source>
        <translation>完成(&amp;F)</translation>
    </message>
    <message>
        <source>&amp;Help</source>
        <translation>帮助(&amp;H)</translation>
    </message>
</context>
<context>
    <name>TQWorkspace</name>
    <message>
        <source>&amp;Restore</source>
        <translation>恢复(&amp;R)</translation>
    </message>
    <message>
        <source>&amp;Move</source>
        <translation>移动(&amp;M)</translation>
    </message>
    <message>
        <source>&amp;Size</source>
        <translation>大小(&amp;S)</translation>
    </message>
    <message>
        <source>Mi&amp;nimize</source>
        <translation>最小化(&amp;N)</translation>
    </message>
    <message>
        <source>Ma&amp;ximize</source>
        <translation>最大化(&amp;X)</translation>
    </message>
    <message>
        <source>&amp;Close</source>
        <translation>关闭(&amp;C)</translation>
    </message>
    <message>
        <source>Stay on &amp;Top</source>
        <translation>置顶(&amp;T)</translation>
    </message>
    <message>
        <source>Sh&amp;ade</source>
        <translation>折叠(&amp;A)</translation>
    </message>
    <message>
        <source>%1 - [%2]</source>
        <translation>%1 - [%2]</translation>
    </message>
    <message>
        <source>Minimize</source>
        <translation>最小化</translation>
    </message>
    <message>
        <source>Restore Down</source>
        <translation>向下还原</translation>
    </message>
    <message>
        <source>Close</source>
        <translation>关闭</translation>
    </message>
    <message>
        <source>&amp;Unshade</source>
        <translation>取消折叠(&amp;U)</translation>
    </message>
</context>
<context>
    <!-- 说明：TQt3 的 XML 解析器直接返回原文、不经翻译器查找，这些译文保留自底稿，运行时不生效 -->
    <name>TQXml</name>
    <message>
        <source>no error occurred</source>
        <translation>没有错误发生</translation>
    </message>
    <message>
        <source>error triggered by consumer</source>
        <translation>由调用方触发的错误</translation>
    </message>
    <message>
        <source>unexpected end of file</source>
        <translation>意外的文件结尾</translation>
    </message>
    <message>
        <source>more than one document type definition</source>
        <translation>存在多个文档类型定义</translation>
    </message>
    <message>
        <source>error occurred while parsing element</source>
        <translation>解析元素时发生错误</translation>
    </message>
    <message>
        <source>tag mismatch</source>
        <translation>标记不匹配</translation>
    </message>
    <message>
        <source>error occurred while parsing content</source>
        <translation>解析内容时发生错误</translation>
    </message>
    <message>
        <source>unexpected character</source>
        <translation>意外的字符</translation>
    </message>
    <message>
        <source>invalid name for processing instruction</source>
        <translation>无效的处理指令名称</translation>
    </message>
    <message>
        <source>version expected while reading the XML declaration</source>
        <translation>读取 XML 声明时缺少版本号</translation>
    </message>
    <message>
        <source>wrong value for standalone declaration</source>
        <translation>独立声明的值错误</translation>
    </message>
    <message>
        <source>encoding declaration or standalone declaration expected while reading the XML declaration</source>
        <translation>读取 XML 声明时缺少编码声明或独立声明</translation>
    </message>
    <message>
        <source>standalone declaration expected while reading the XML declaration</source>
        <translation>读取 XML 声明时缺少独立声明</translation>
    </message>
    <message>
        <source>error occurred while parsing document type definition</source>
        <translation>解析文档类型定义时发生错误</translation>
    </message>
    <message>
        <source>letter is expected</source>
        <translation>此处应为字母</translation>
    </message>
    <message>
        <source>error occurred while parsing comment</source>
        <translation>解析注释时发生错误</translation>
    </message>
    <message>
        <source>error occurred while parsing reference</source>
        <translation>解析引用时发生错误</translation>
    </message>
    <message>
        <source>internal general entity reference not allowed in DTD</source>
        <translation>DTD 中不允许内部一般实体引用</translation>
    </message>
    <message>
        <source>external parsed general entity reference not allowed in attribute value</source>
        <translation>属性值中不允许外部已解析一般实体引用</translation>
    </message>
    <message>
        <source>external parsed general entity reference not allowed in DTD</source>
        <translation>DTD 中不允许外部已解析一般实体引用</translation>
    </message>
    <message>
        <source>unparsed entity reference in wrong context</source>
        <translation>未解析实体引用的使用上下文错误</translation>
    </message>
    <message>
        <source>recursive entities</source>
        <translation>实体递归</translation>
    </message>
    <message>
        <source>error in the text declaration of an external entity</source>
        <translation>外部实体的文本声明中有错误</translation>
    </message>
</context>
</TS>
