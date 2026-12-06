/* kcompmgr.c — KDE1 Revival 会话合成器（X11 compositing manager）
 * Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
 *
 * ┌─ What : KDE1 会话自带的合成管理器——取得 EWMH 选择权 _NET_WM_CM_S<n>，把根窗
 * │        的全部子窗重定向到离屏像素图，屏幕画面统一由本进程合成到 Composite
 * │        覆盖窗（COW）：根背景（壁纸）自底向上叠各窗口。
 * │ Why  : 用户真机（VirtualBox VMSVGA + Xorg vmware 驱动）上 KDE1 会话「桌面不
 * │        刷新」：弹出菜单关闭后背景不重绘、拖动窗口沿路留影。取证结论——
 * │        ① 同一台机器的 XFCE 无此问题，区别仅在 xfwm4 开着合成器；
 * │        ② 真机根窗 backing-store/save-under 均未启用（只读探针实测），此前
 * │           「backing-store 补丁」的前提不成立；
 * │        ③ KDE1 的壁纸=根窗背景像素图，由服务器在「暴露」时重铺——菜单关闭、
 * │           窗口移走后的画面恢复完全依赖服务器的经典暴露重绘路径，而该路径在
 * │           上述虚拟显示栈上不可靠；Xvfb 上该路径正常，故沙箱从不复现。
 * │        现代桌面（XFCE/GNOME/KDE）的解法都是合成器：窗口画面由服务器保存在
 * │        离屏像素图里永不过期，屏幕只由合成器一个客户绘制，彻底不再依赖服务器
 * │        的暴露重填。KDE 3.5 的 kdebase 亦有同位组件 kcompmgr（xcompmgr 衍生），
 * │        本文件沿用该名。无合成器时 KDE1 仍按经典模式工作（本进程退出即由服务
 * │        器自动撤销重定向，零残留）。
 * │ Who  : startkde 在 kwm 就绪后拉起；全部 KDE1 进程与被启动的现代程序均为其
 * │        「被合成方」，无需任何改动。
 * │ When : 会话期间常驻；仅在收到结构/形状/损伤/属性事件时重绘受损区域。
 * │ Where: kdebase/kcompmgr；仅依赖 Xlib + Composite/DAMAGE/XFIXES/RENDER。
 * │ How  : 伪代码——
 * │   启动：
 * │     1. 探测扩展版本；缺 Composite(≥0.3)/DAMAGE/XFIXES/RENDER → 打印原因退出 0
 * │     2. 已有 _NET_WM_CM_S<n> 属主（别的合成器）→ 退出 0；否则先行占位
 * │     3. 读壁纸 _XROOTPMAP_ID（kbgndwm 写）；无则启动期对根窗快照
 * │     4. 等 kwm 的在位标记 KWM_RUNNING 出现（至多 30 秒）
 * │     5. 订阅根窗结构事件 → RedirectSubwindows(root, Automatic) → 取覆盖窗 COW
 * │        → 建 COW 的 Render 图片与核心协议画笔 → 纳入现存已映射窗口 → 全屏重绘
 * │     6. 对自建的一个 1×1 从不映射的窗口做手动重定向——从此本进程是服务器的
 * │        「关键客户」（见下文「延迟设计」③）
 * │   事件循环：收齐一批事件 →（必要时短暂再等一会合并）→ 一次性重绘
 * │     · Map/Configure/Circulate/Reparent → 受影响窗「旧范围 ∪ 新范围」记入待绘区
 * │     · Unmap/Destroy/被 reparent 走 → 该窗最后上屏范围记入待绘区
 * │     · DamageNotify → 把事件自带的受损包围盒换算到屏幕坐标并入待绘区
 * │     · ShapeNotify → 失效形状缓存
 * │     · 根窗 _XROOTPMAP_ID / _KDE1_WALLPAPER_SERIAL 变化 → 换壁纸、全屏重绘
 * │     · RandR 屏幕尺寸变化 → 更新尺寸、全屏重绘
 * │     · KWM_RUNNING 被删除（kwm 退出/注销）→ 宽限 3 秒内未重现则正常退出（退出码 0）
 * │     · ClientMessage(_KDE1_COMPOSITOR_REPAIR) → 把指定根窗矩形记入待绘区
 * │   重绘（待绘区 region）：
 * │     1. 层序有变才 XQueryTree 重排
 * │     2. 自底向上扫一遍：求每窗「窗口范围 ∩ region」，同时累计其中「不透明窗」
 * │        盖住的范围 covered
 * │     3. region − covered = 仍露着壁纸的部分 → 从「预铺满全屏的背景图」一次拷过去
 * │     4. 自底向上逐窗：不透明整窗 → 核心协议 XCopyArea 直拷；异形/带 alpha 窗
 * │        → XRender（32 位带 alpha 用 Over 混合，其余 Src 直拷）
 * │
 * │ 延迟设计（真机反馈「菜单点了要过一会才出来」后的针对性改造；逐条给出依据）：
 * │   ① 尽量零往返。旧实现每帧要 1 次 XQueryTree + 每个受损窗 1 次 XDamageSubtract
 * │      取回区域（XFixesFetchRegion）——往返会把服务器「当前排队的全部请求」
 * │      全部做完才回话，服务器越忙重绘越晚。现改为：层序全靠事件维护（见⑥）；
 * │      受损范围直接用 DamageNotify 事件自带的包围盒；损伤对象的清零用不带回包
 * │      的 XDamageSubtract(dmg, None, None)。稳态下一帧不产生任何往返；仍会往返的
 * │      只剩窗口映射时取一次属性、兜底对账与抽样帧的 XSync——它们之后必排空队列。
 * │   ② 请求更省更少。壁纸预先按屏幕尺寸铺成一张全屏背景图，每帧只做一次
 * │      XCopyArea；不透明窗口也走 XCopyArea（核心协议拷贝，fb 层是整块 memcpy），
 * │      不再逐帧用「重复源平铺」的 XRender 合成。被上层不透明窗完全盖住的地方
 * │      不再白铺壁纸。
 * │   ③ 关键客户优先权。X 服务器一次只派发一个客户的请求片（约 5ms），客户间
 * │      按「智能优先级」排序；只有做了「手动重定向」的合成器才会被 DAMAGE 扩展
 * │      标成关键客户——其 DamageNotify 事件即时冲刷（不等本轮派发结束），且每次
 * │      收到损伤事件都把本进程的调度优先级抬到最高。KWin 的做法是：受管窗口
 * │      手动重定向、弹出窗（override-redirect）自动重定向。本文件照此办理。
 * │   ④ 合帧靠「收齐再画」，不设人为节流。每圈把连接上已到的事件全部处理完再画
 * │      一帧，服务器分批送达的中间帧自然并成一帧。曾试过「连续重绘期两帧最小
 *      间隔 6ms」的帧率封顶，实测反而伤延迟：点一下菜单是「按钮按下→弹出窗映射
 *      →弹出窗内容」三帧紧邻的正常突发，封顶恰好把决定菜单何时可见的第三帧拖后
 *      数毫秒。合帧的上限因此只由应用自身的重绘节奏决定。
 * │   ⑤ 自带统计。每隔一段时间向会话日志打一行重绘次数/耗时（含抽样的服务器执行
 * │      耗时），真机上的实际表现可直接从日志取证，不必再靠体感描述。
 * │      间隔由 KDE1_COMPOSITOR_STATS=<秒> 调整，0 关闭。
 * └────────────────────────────────────────────────────────────────────────────
 * │   ⑥ 层序事件驱动 + 堵塞前排空队列（2026-11，延迟门禁实测后补）。层序不再「可能有变
 * │      就 XQueryTree 对账」——映射按置顶推断、ConfigureNotify 的 above 字段精确归位、
 * │      Circulate 置顶/置底，全是指针操作；重新映射的窗口原地不动（XMapWindow 不改层序，
 * │      切桌面时 kwm 自底向上逐个映射，若每次都挪到顶部层序会整个颠倒）；XQueryTree 只在
 * │      事件引用了不认识的兄弟时立即对账，以及有新窗口映射后等事件队列空下来 80 毫秒
 * │      再核对一次（select 的超时也取这个时刻，到了必醒；往返不落在交互突发中间）。
 * │      更重要的是：任何往返（XQueryTree、抽样帧的 XSync、取属性）
 * │      都会把途中到达的事件顺带读进 Xlib 的内部队列，而连接上已没有新数据，随后
 * │      的 select() 不会醒——这些事件会一直睡到下一次鼠标移动。实测 150 次弹菜单有
 * │      1 次「菜单窗口已映射，画面上却要等鼠标动一下才出现」，真机上「点了要过一会
 * │      才出来」「关菜单后背景不刷新」同源于此。现在帧后与堵塞前都先确认 Xlib 队列
 * │      已空（XEventsQueued），有就立刻处理。
 * 关于根窗 XOR 画法（kwm 窗口动画、krootwm 桌面橡皮筋框选、KToolBoxManager 工具条
 * 拖拽轮廓）：这三处 1999 年原生的「根窗异或画线、再画一次擦除」依赖根窗像素即屏幕。
 * COW 与根窗共用屏幕像素存储，故这些线条仍然即时可见、XOR 擦除也照常成立；唯一
 * 差别是合成器重绘某区域时会把其中的 XOR 线条按壁纸重铺掉，此后再 XOR「擦除」
 * 反而留下反色条。为此 kdelibs 提供 kcompositeRepairRoot()：XOR 交互收笔后通知
 * 本进程重绘对应区域，残余反色条即刻清除。
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/extensions/Xcomposite.h>
#include <X11/extensions/Xdamage.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/Xrender.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/shape.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/select.h>
#include <unistd.h>

/* ── 可调常量 ───────────────────────────────────────────────────────────────
 * SYNC_EVERY: 每隔多少帧抽样一次「服务器执行耗时」（那一次帧尾用 XSync 等回执）
 */
#define SYNC_EVERY 32
#define STATS_DEFAULT_SEC 600

/* ── 被跟踪的顶层窗口 ─────────────────────────────────────────────────────── */
typedef struct win win;
struct win {
    win *next;            /* Z 序单链表：表头=最底，表尾=最顶 */
    Window id;
    Picture pic;          /* 窗口内容的 Render 图片（IncludeInferiors：含 kwm 框架内的客户子窗） */
    Damage dmg;           /* 内容损伤跟踪 */
    Window above;         /* X11 ConfigureNotify 的 above：操作完成后「紧邻其下（被它压着）」的兄弟窗口号，
                           * None = 已在最底。链表里表头=最底，所以它就是链表上 w 的前一个节点；
                           * 下一次 ConfigureNotify 里它没变就不必再动链表 */
    int depth;
    int mapped;
    int damaged;          /* 收到过 DamageNotify，重绘时清一次损伤对象 */
    int seen;             /* restack 的一轮标记 */
    int rank;             /* 对账前在旧链里的次序号（判断对账是否改变了已映射窗口的先后） */
    int shaped;           /* 是否设置了 bounding shape（kfm 桌面图标等异形窗） */
    int or;               /* override-redirect（弹出菜单等）；这种窗口保持自动重定向 */
    int has_alpha;        /* 视觉带 alpha（32 位 ARGB 窗）→ Over 混合 */
    int opaque;           /* 整窗不透明且无异形 → 可走 XCopyArea 直拷 */
    int manual;           /* 已做手动重定向（受管窗口；本进程因此成为关键客户） */
    int x, y, w, h;       /* 可绘制区的屏幕坐标与尺寸（x,y 已含边框偏移） */
    int lx, ly, lw, lh;   /* 最近一次已知/上屏的屏幕矩形（让位重绘用；lw=0 表示尚无） */
    Region breg;          /* 异形窗的边界形状缓存（窗口局部坐标）；NULL=需向服务器重取 */
    int shape_pending;    /* 形状尚未查询（弹出窗映射时为省一次往返先按矩形合成）；空闲时补查 */
    int above_known;      /* 是否已从 ConfigureNotify 得到过「紧邻其下的兄弟」 */
};

/* ┌─ What : 事件追踪开关（环境变量 KDE1_COMPOSITOR_TRACE=1）：把处理的每个事件、每一帧合成的
// │        内容连同毫秒时间戳写到会话日志。
// │  Why  : 「点了菜单要过一会才出来」这类问题只在真机的时序下间歇出现，事后无法复现；
// │        画面上看到的是「窗口已映射却没画出来」还是「根本没映射」，只有合成器自己的
// │        事件流能回答。延迟门禁（tests/gui/latency.py）正是靠它定位到一处间歇性漏画。
// │  Who  : 维护者排查时经 startkde/sim.sh 的环境打开；平时关闭，零开销。
// │  How  : TRACE(格式, ...) 宏：开关关闭时编译成空语句；打开时先打时间戳前缀再打内容。 */
static int trace;
static long trace_t0;
#define TRACE(...) do { if (trace) { fprintf(stderr, "kcompmgr: [trace %ldms] ", now_ms() - trace_t0); \
                           fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static Display *dpy;
static int scr;
static Window root;
static Window cow = None;          /* Composite 覆盖窗 */
static Picture cow_pic;
static GC cow_gc;                  /* 覆盖窗上的核心协议画笔（XCopyArea 路径） */
static int gc_clipped;             /* cow_gc 当前是否挂着区域裁剪 */
static XRenderPictFormat *root_fmt;
static int root_depth;
static int root_w, root_h;

static win *list;                  /* Z 序链表 */
static Region pending;             /* 待重绘区域（屏幕坐标，Xlib 客户端区域） */
static Region cur;                 /* 本帧正在画的区域（与 pending 轮换，免去每帧拷贝） */
static Region empty_reg;           /* 常驻空区域（用来把别的区域清空） */
static Region covered;             /* 本帧被不透明窗盖住的范围 */
static Region bgpart;              /* 本帧仍需铺壁纸的范围 */
static win **fwins;                /* 本帧参与合成的窗口（与 fregs 一一对应，Z 序） */
static Region *fregs;
static int fn, falloc;

static Pixmap tile_pm = None;      /* 壁纸像素图（非本进程所有，不可释放） */
static Picture tile_pic = None;    /* 壁纸的 Render 图片（RepeatNormal 平铺） */
static int tile_w = 1, tile_h = 1;
static int tile_dirty = 1;         /* 需要重新读壁纸 */
static Pixmap bg_pm = None;        /* 预铺满全屏的背景图（自建自管） */
static Pixmap snapshot_pm = None;  /* 启动期根窗快照（_XROOTPMAP_ID 缺失时的壁纸来源） */
static Window anchor_win = None;   /* 自建的 1×1 从不映射窗口：对它手动重定向 = 关键客户身份 */

static int damage_event = -1, shape_event = -1, randr_event = -1;
static int damage_error, fixes_error, render_error;   /* 各扩展的错误码基址（用于静默过滤扩展错误） */
static Atom pmap_atom, serial_atom, repair_atom, cm_atom, kwm_running_atom;
static int kwm_gone;            /* kwm 的在位标记 KWM_RUNNING 已被删除（宽限期内可能重新出现） */
static time_t kwm_gone_at;      /* 删除时刻，用于宽限计时 */
static Window cm_win;              /* 持有 _NET_WM_CM_S<n> 选择权的 InputOnly 窗 */
static int got_signal;
static int verbose;

static int stack_dirty;         /* 层序与事件对不上（引用了不认识的兄弟）：下一次重绘前 XQueryTree 对账 */
static long stack_check_at;     /* 事件驱动的层序只是按协议推断（映射=置顶）；等到这个时刻（毫秒）
                                 * 事件队列已空时再用 XQueryTree 核对一次——往返只发生在空闲时，
                                 * 不落在「点菜单 → 弹出 → 画内容」这样的交互突发中间 */
#define STACK_CHECK_DELAY 80

/* 运行统计（见延迟设计⑤）。单位统一为微秒，免得亚毫秒的帧四舍五入成 0。 */
static struct {
    long paints, events;             /* 自启动累计：重绘帧数、处理事件数 */
    int sync_countdown;              /* 再过几帧做一次服务器执行耗时抽样 */
    long win_start;                  /* 当前统计窗口起点 */
    long win_paints, win_reqs;       /* 窗口内：帧数、发出的请求数 */
    long win_cpu_sum, win_cpu_max;   /* 窗口内：本进程每帧耗时（取区域→请求发完）累计/峰值 */
    long win_sync_n, win_sync_sum, win_sync_max;   /* 窗口内：抽样帧的服务器执行耗时 */
    long sec_start, sec_paints;      /* 当前这一秒的帧数 */
    long win_peak;                   /* 窗口内最高的「每秒帧数」 */
} st;
static long stats_interval_ms = STATS_DEFAULT_SEC * 1000L;

/* ┌─ What : 单调时钟微秒数
 * │ Why  : 合帧间隔、首帧宽限、统计都只关心「过了多久」，须不受系统时间调整影响 */
static long now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000000L + ts.tv_nsec / 1000L;
}

static long now_ms(void)
{
    return now_us() / 1000L;
}

/* ┌─ What : 截断到屏幕范围内的矩形并入待绘区
 * │ Why  : 区域运算全部用 Xlib 客户端 Region——求交/判空零往返。
 * │ How  : 先求与屏幕的交集，空则丢弃；否则并入 pending。 */
static void add_rect(int x, int y, int w, int h)
{
    XRectangle r;
    int x2 = x + w, y2 = y + h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x2 > root_w) x2 = root_w;
    if (y2 > root_h) y2 = root_h;
    if (x2 <= x || y2 <= y) return;
    r.x = (short) x; r.y = (short) y;
    r.width = (unsigned short) (x2 - x); r.height = (unsigned short) (y2 - y);
    XUnionRectWithRegion(&r, pending, pending);
}

/* 窗口「最近一次上屏的范围」并入待绘区：它即将移走/消失/变形，原区域须重铺 */
static void expose_last(win *w)
{
    if (w->lw > 0 && w->lh > 0)
        add_rect(w->lx, w->ly, w->lw, w->lh);
}

static void full_repaint(void)
{
    add_rect(0, 0, root_w, root_h);
}

/* Z 序链表的就地调整（定义见 restack 之前；add_win 映射新窗口时就要用） */
static void list_unlink(win *w);
static void list_link_top(win *w);
static int list_move_above(win *w, Window id);
static Window list_prev_id(win *w);

static win *find_win(Window id)
{
    win *w;
    for (w = list; w; w = w->next)
        if (w->id == id) return w;
    return NULL;
}

/* ┌─ What : 重新读取窗口当前的几何与 override-redirect 属性
 * │ Why  : XGetWindowAttributes 的 x,y 是含边框的外角坐标；合成与
 * │        XFixesCreateRegionFromWindow 都以可绘制区（边框以内）为原点。
 * │        已跟踪的窗口在两次映射之间可以改几何，重新映射时要重读。
 * │        这是一次往返：只在窗口重新映射时做，不落在每帧路径上。 */
static void refresh_win(win *w)
{
    XWindowAttributes a;
    if (!XGetWindowAttributes(dpy, w->id, &a)) return;
    w->x = a.x + a.border_width;
    w->y = a.y + a.border_width;
    w->w = a.width;
    w->h = a.height;
    w->or = a.override_redirect ? 1 : 0;
}

/* ┌─ What : 向服务器查询窗口当前的边界形状（一次往返）
 * │ Why  : 形状的首次来源只能问服务器；此后全靠 ShapeNotify 事件保持同步。
 * │ How  : 返回是否设了边界形状；调用方据此更新 shaped / opaque（缓存区留空，首次重绘再取） */
static int query_shape_is_shaped(win *w)
{
    int bs = 0, cs, sx, sy;
    unsigned int sw, sh, cw, ch;
    if (shape_event >= 0)
        XShapeQueryExtents(dpy, w->id, &bs, &sx, &sy, &sw, &sh, &cs, &sx, &sy, &cw, &ch);
    return bs;
}

/* ┌─ What : 纳入跟踪时读一次窗口形状并更新合成方式标记
 * │ How  : 伪代码：有边界形状 → shaped=1；opaque = 无形状、无 alpha、深度同根窗 */
static void query_shape(win *w)
{
    w->shaped = query_shape_is_shaped(w) ? 1 : 0;
    w->opaque = !w->shaped && !w->has_alpha && w->depth == root_depth;
}

/* 释放窗口的图片/损伤对象与结构体本体（不动链表）
 * ┌─ [KDE1 Revival 2026] 曾做手动重定向的窗口须在此撤销
 * │  Why  : free_win 的两个调用点（forget_win、restack 对账）处理的都是「已离开根层」
 * │        的窗口——被 reparent 进面板/框架（托盘嵌入、kwm 把客户收进框架、kwm 重启
 * │        时把客户先退回根层再收回框架）或已销毁而事件未到。不撤销则它在新父窗内仍处
 * │        Manual 重定向：像素画进无人合成的高屏像素图，父窗像素图里该区域空白
 * │        （托盘图标区空白、kwm 重启后客户区空白），合成器也不再跟踪它。
 * │  When : 窗口离开根层树时。已销毁的窗口报 BadWindow，由 run_xerror 忽略 */
static void free_win(win *w)
{
    if (w->manual) XCompositeUnredirectWindow(dpy, w->id, CompositeRedirectManual);
    if (w->breg) XDestroyRegion(w->breg);
    if (w->pic) XRenderFreePicture(dpy, w->pic);
    if (w->dmg) XDamageDestroy(dpy, w->dmg);
    free(w);
}

/* ┌─ What : 把一个窗口纳入跟踪
 * │ How  : 伪代码：
 *   1. 取属性；InputOnly 窗无像素 → 不跟踪
 *   2. 视觉无 Render 格式 → 仍不跟踪（无法合成，也不占位）
 *   3. 建窗口图片（subwindow_mode=IncludeInferiors：kwm 框架窗里的客户子窗
 *      没有被单独重定向，其像素画在框架像素图里，取源时必须连子窗一起取）
 *   4. 建损伤对象；订阅形状变化；记初始几何 */
static win *add_win(Window id)
{
    win *w;
    XWindowAttributes a;
    XRenderPictFormat *fmt;
    XRenderPictureAttributes pa;

    if (id == cow) return NULL;
    if (!XGetWindowAttributes(dpy, id, &a)) return NULL;
    if (a.class != InputOutput || a.depth == 1) return NULL;
    fmt = XRenderFindVisualFormat(dpy, a.visual);
    if (!fmt) return NULL;

    w = calloc(1, sizeof(win));
    if (!w) return NULL;
    w->id = id;
    w->depth = a.depth;
    w->has_alpha = fmt->direct.alphaMask != 0;
    pa.subwindow_mode = IncludeInferiors;
    w->pic = XRenderCreatePicture(dpy, id, fmt, CPSubwindowMode, &pa);
    w->dmg = XDamageCreate(dpy, id, XDamageReportBoundingBox);
    if (shape_event >= 0) XShapeSelectInput(dpy, id, ShapeNotifyMask);
    /* 几何与 override-redirect 属性直接取自上面那次查询（XGetWindowAttributes 的 x,y 是
     * 含边框的外角坐标；合成以可绘制区为原点，故加上 border_width）——原先这里再查一次
     * 属性是重复往返 */
    w->x = a.x + a.border_width;
    w->y = a.y + a.border_width;
    w->w = a.width;
    w->h = a.height;
    w->or = a.override_redirect ? 1 : 0;
    if (w->or) {
        /* 弹出窗（菜单等）在交互突发中间映射：形状查询（一次往返）不在这里做——先按矩形
         * 合成，主循环空闲时再补查（shape_pending），届时若确有形状会触发一次重绘 */
        w->shaped = 0;
        w->shape_pending = 1;
    } else {
        query_shape(w);
    }
    w->opaque = !w->shaped && !w->has_alpha && w->depth == root_depth;
    w->lx = w->x; w->ly = w->y; w->lw = w->w; w->lh = w->h;
    w->above = None;
    list_link_top(w);          /* 新映射：按「映射=置顶」推断接到表尾（表尾=最顶） */
    return w;
}

/* ┌─ What : 受管窗口（非 override-redirect）改为手动重定向
 * │ Why  : X 服务器一次只派发一个客户的请求片；DAMAGE 扩展只给「做过手动重定向」
 * │        的客户关键身份——其损伤事件即时冲刷、调度优先级抬到最高（见延迟设计③）。
 * │        弹出菜单等 override-redirect 窗口维持根窗的自动重定向即可（KWin 同款）。
 * │ When : 窗口被映射时调用一次（manual 标记保证幂等；重复手动重定向会报 BadAccess） */
static void ensure_manual(win *w)
{
    if (w->manual || w->or) return;
    XCompositeRedirectWindow(dpy, w->id, CompositeRedirectManual);
    w->manual = 1;
}

/* ┌─ What : 停止跟踪窗口（让它原区域重绘）并释放
 * │ When : DestroyNotify、被 reparent 进 kwm 框架等非根窗父窗 */
static void forget_win(Window id)
{
    win **pw;
    for (pw = &list; *pw; pw = &(*pw)->next) {
        win *w = *pw;
        if (w->id != id) continue;
        expose_last(w);
        *pw = w->next;
        free_win(w);
        return;
    }
}

/* ┌─ What : Z 序链表（表头=最底，表尾=最顶）的就地调整；全部只动指针，不访问服务器
// │  Why  : 层序变化的每个来源都有对应的事件，而事件里带着定位所需的信息：
// │            ConfigureNotify 的 above = 操作完成后紧邻其下的兄弟号（None = 已在最底）
// │            CirculateNotify 的 place = 置顶 / 置底
// │            映射 = 多数情况下紧随一次抬升（XRaiseWindow / XMapRaised），按「置顶」推断
// │        原来的做法是「层序可能有变就 XQueryTree 对账」：那是一次往返，服务器要先做完
// │        排队中的全部请求（可能正是 kpanel 画菜单的几百条）才回话，帧被拖后；更糟的是
// │        往返途中顺带读进来的事件会留在 Xlib 的队列里，而连接上已没有新数据，随后的
// │        select() 不会醒——那些事件要等到下一次鼠标移动才被处理。实测 150 次弹菜单有
// │        1 次「菜单窗口已映射，画面上却要等鼠标动一下才出现」，就是这条路径。
// │  Who  : handle_event 的 Map / Configure / Circulate / Reparent 分支。
// │  How  : 伪代码：
// │            list_unlink(w)        把 w 从链上摘下（不释放）
// │            list_link_top(w)      接到表尾
// │            list_move_above(w,id) 摘下；id 为 None → 接表头；否则接在「id 那个节点」之后；
// │                                  链上找不到 id → 返回 0（调用方置 stack_dirty 请求对账）
// │            list_move_bottom(w)   摘下后接表头 */
static void list_unlink(win *w)
{
    win **pw;
    for (pw = &list; *pw; pw = &(*pw)->next) {
        if (*pw == w) {
            *pw = w->next;
            w->next = NULL;
            return;
        }
    }
}

static win **list_tail_ptr(void)
{
    win **pw;
    for (pw = &list; *pw; pw = &(*pw)->next);
    return pw;
}

static void list_link_top(win *w)
{
    w->next = NULL;
    *list_tail_ptr() = w;
}

/* 链表上 w 的前一个节点（X11 语义里「紧邻其下」的兄弟）的窗口号；w 已是最底则 None */
static Window list_prev_id(win *w)
{
    win *p;
    for (p = list; p && p->next != w; p = p->next);
    return p ? p->id : None;
}

static int list_move_above(win *w, Window id)
{
    win **pw;
    list_unlink(w);
    if (id == None) {                    /* 最底 */
        w->next = list;
        list = w;
        return 1;
    }
    for (pw = &list; *pw; pw = &(*pw)->next) {
        if ((*pw)->id == id) {           /* 接在 id 之后 = 位于 id 之上 */
            w->next = (*pw)->next;
            (*pw)->next = w;
            return 1;
        }
    }
    list_link_top(w);                    /* 找不到：先放顶部，再由调用方请求对账 */
    return 0;
}

/* ┌─ What : 用 XQueryTree 核对 Z 序链表（兜底对账）
 * │ Why  : 事件驱动的层序有两处是推断——「映射=置顶」、引用了不认识的兄弟窗口时先放顶部。
 * │        对账把推断纠正为服务器的真实层序。它是一次往返，所以只在两种时机做：
 * │        ① 事件引用了不认识的兄弟（stack_dirty，帧前立即做，因为这时层序已不可信）；
 * │        ② 每次映射之后延迟 STACK_CHECK_DELAY 毫秒、且事件队列已空（主循环里做）。
 * │ How  : 伪代码：
 *   1. 全部成员清 seen
 *   2. 按树序（首=最底）扫描：已跟踪者摘链后依次接成新链；顺手记下「紧邻其下的兄弟窗口号」
 *   3. 旧链上剩下的（已不在根窗子窗树中：被 reparent 走或已销毁而事件未到）
 *      → 让位重绘并释放；list 指向新链
 *   4. 返回：已映射窗口之间的相对顺序是否与对账前不同（是则调用方全屏重绘） */
static int restack(void)
{
    Window rret, pret, *kids = NULL;
    unsigned int n = 0, i;
    win *head = NULL, *tail = NULL, *w, *next;
    int changed = 0;

    {
        int rank = 0;
        for (w = list; w; w = w->next) { w->seen = 0; w->rank = rank++; }   /* 记下对账前的次序 */
    }
    /* 查询失败（连接出错等）就原样返回：此时对层序一无所知，绝不能把「没查到」当成「窗口都不在了」
     * 而释放它们——那会让后续每一帧都漏画全部窗口 */
    if (!XQueryTree(dpy, root, &rret, &pret, &kids, &n))
        return 0;
    for (i = 0; kids && i < n; i++) {
        win **pw;
        w = find_win(kids[i]);
        if (!w) continue;
        w->seen = 1;
        w->above = (i > 0) ? kids[i - 1] : None;
        for (pw = &list; *pw && *pw != w; pw = &(*pw)->next);
        *pw = w->next;                     /* 摘链 */
        w->next = NULL;
        if (tail) tail->next = w; else head = w;
        tail = w;
    }
    if (kids)
        XFree(kids);
    /* 新链里已映射窗口的先后若与旧链不同（旧次序号不再递增），画面上各窗口的遮挡关系就会变 */
    {
        int last = -1;
        for (w = head; w; w = w->next) {
            if (!w->mapped) continue;
            if (w->rank < last) changed = 1;
            last = w->rank;
        }
    }
    w = list;
    list = head;
    while (w) {
        next = w->next;
        expose_last(w);
        free_win(w);
        w = next;
    }
    return changed;
}

/* ┌─ What : 窗口的屏幕坐标边界区域（含形状），写入调用方给的区域 r（先清空）
 * │ How  : 伪代码：
 *   非异形窗 → 单矩形区域
 *   异形窗  → 缓存 breg 为空则向服务器取一次边界形状（一次往返），转成客户端
 *             区域缓存；拷贝一份并平移到当前屏幕位置
 * │ Why  : 区域对象由调用方复用，避免每帧为每个窗口分配/释放。 */
static void win_region_into(win *w, Region r)
{
    XRectangle rect;
    XIntersectRegion(empty_reg, empty_reg, r);      /* 清空 */
    if (!w->shaped) {
        rect.x = (short) w->x; rect.y = (short) w->y;
        rect.width = (unsigned short) w->w; rect.height = (unsigned short) w->h;
        XUnionRectWithRegion(&rect, r, r);
        return;
    }
    if (!w->breg) {
        XserverRegion sr = XFixesCreateRegionFromWindow(dpy, w->id, WindowRegionBounding);
        XRectangle *rects;
        int n = 0, i;
        w->breg = XCreateRegion();
        rects = XFixesFetchRegion(dpy, sr, &n);
        if (rects) {
            for (i = 0; i < n; i++)
                XUnionRectWithRegion(&rects[i], w->breg, w->breg);
            XFree(rects);
        }
        XFixesDestroyRegion(dpy, sr);
    }
    XUnionRegion(w->breg, empty_reg, r);
    XOffsetRegion(r, w->x, w->y);
}

/* ┌─ What : 用像素图 pm 建立壁纸 Render 图片（替换旧图）
 * │ How  : 图片带 RepeatNormal：源图小于绘制区时按瓦片平铺，瓦片格与屏幕原点
 * │        对齐（与 X11 根背景平铺语义一致）。像素图本身归属 kbgndwm 等设置者；
 * │        Render 图片对像素图持引用，设置者随后释放旧图也不会让本图片悬垂。 */
static void make_tile(Pixmap pm, XRenderPictFormat *fmt, int w, int h)
{
    XRenderPictureAttributes pa;
    Picture np;
    pa.repeat = RepeatNormal;
    np = XRenderCreatePicture(dpy, pm, fmt, CPRepeat, &pa);
    if (!np) return;
    if (tile_pic) XRenderFreePicture(dpy, tile_pic);
    tile_pic = np;
    tile_pm = pm;
    tile_w = w > 0 ? w : 1;
    tile_h = h > 0 ? h : 1;
}

/* ┌─ What : 重新取得根窗背景像素图
 * │ How  : 伪代码：
 *   1. 读 _XROOTPMAP_ID（任意类型，32 位首值即像素图号）
 *   2. 有且几何有效 → 深度同根窗用根视觉格式，否则取标准格式；建图
 *   3. 否则回退启动期快照（无快照则维持旧图） */
static void reload_tile(void)
{
    Atom type;
    int fmt = 0;
    unsigned long n = 0, left = 0;
    unsigned char *data = NULL;
    Pixmap pm = None;

    if (XGetWindowProperty(dpy, root, pmap_atom, 0, 1, False, AnyPropertyType,
                           &type, &fmt, &n, &left, &data) == Success && data) {
        if (n >= 1 && fmt == 32)
            pm = (Pixmap) (long) *(long *) data;
        XFree(data);
    }
    if (pm != None) {
        Window r;
        int x, y;
        unsigned int width = 0, height = 0, bw, depth = 0;
        if (XGetGeometry(dpy, pm, &r, &x, &y, &width, &height, &bw, &depth)
            && width > 0 && height > 0) {
            XRenderPictFormat *f = NULL;
            if (depth == (unsigned int) root_depth)
                f = root_fmt;
            else if (depth == 24)
                f = XRenderFindStandardFormat(dpy, PictStandardRGB24);
            else if (depth == 32)
                f = XRenderFindStandardFormat(dpy, PictStandardARGB32);
            if (f) {
                make_tile(pm, f, (int) width, (int) height);
                return;
            }
        }
    }
    if (snapshot_pm != None)
        make_tile(snapshot_pm, root_fmt, root_w, root_h);
}

/* ┌─ What : 按当前壁纸重铺一张与屏幕同尺寸的背景图 bg_pm
 * │ Why  : 延迟设计②——重绘时壁纸只需一次 XCopyArea。壁纸换掉或屏幕尺寸变化时重建，
 * │        是一次性的全屏工作，不落在交互路径上。 */
static void rebuild_bg(void)
{
    Picture bp;
    if (bg_pm != None) {
        XFreePixmap(dpy, bg_pm);
        bg_pm = None;
    }
    if (!tile_pic || root_w <= 0 || root_h <= 0) return;
    bg_pm = XCreatePixmap(dpy, root, (unsigned int) root_w, (unsigned int) root_h,
                          (unsigned int) root_depth);
    if (bg_pm == None) return;
    bp = XRenderCreatePicture(dpy, bg_pm, root_fmt, 0, NULL);
    if (!bp) return;
    XRenderComposite(dpy, PictOpSrc, tile_pic, None, bp, 0, 0, 0, 0, 0, 0, root_w, root_h);
    XRenderFreePicture(dpy, bp);
}

/* ┌─ What : 启动期对根窗像素做一次快照
 * │ Why  : _XROOTPMAP_ID 缺失时（kbgndwm 不在、或第三方工具只设了背景色）没有
 * │        可引用的像素图，只能把当前根窗像素拷成自有的全屏像素图。必须在重定向
 * │        与取覆盖窗之前做——之后根窗像素存储即合成输出，再抓就不是壁纸了。 */
static void take_snapshot(void)
{
    XImage *img = XGetImage(dpy, root, 0, 0, (unsigned int) root_w, (unsigned int) root_h,
                            AllPlanes, ZPixmap);
    GC gc;
    if (!img) return;
    snapshot_pm = XCreatePixmap(dpy, root, (unsigned int) root_w, (unsigned int) root_h,
                                (unsigned int) root_depth);
    gc = XCreateGC(dpy, snapshot_pm, 0, NULL);
    XPutImage(dpy, snapshot_pm, gc, img, 0, 0, 0, 0,
              (unsigned int) root_w, (unsigned int) root_h);
    XFreeGC(dpy, gc);
    XDestroyImage(img);
}

/* ┌─ What : 屏幕尺寸变化（RandR 热改分辨率）后的簿记
 * │ How  : 重新取根窗几何；快照若是按旧尺寸抓的已不适用 → 丢弃；全屏重绘。 */
static void screen_changed(void)
{
    XWindowAttributes a;
    if (XGetWindowAttributes(dpy, root, &a)) {
        root_w = a.width;
        root_h = a.height;
    }
    if (snapshot_pm != None) {
        XFreePixmap(dpy, snapshot_pm);
        snapshot_pm = None;
    }
    if (verbose) fprintf(stderr, "kcompmgr: 屏幕尺寸变为 %dx%d\n", root_w, root_h);
    tile_dirty = 1;
    full_repaint();
}

/* ┌─ What : 把画笔裁剪到区域 r（r 的包围盒为 b）
 * │ Why  : 延迟设计②——XSetRegion 每次要建一张 1 位裁剪像素图并发好几条请求；
 * │        而重绘里绝大多数区域就是单个矩形。Xlib Region 不暴露矩形表，但
 * │        「包围盒整块落在区域内」与「区域恰等于包围盒」互为充要（区域恒为其
 * │        包围盒的子集），用 XRectInRegion 一次即可判定。
 * │ How  : 伪代码：区域恰为单矩形 → 去掉裁剪，由调用方直接以包围盒为操作范围；
 *                          否则 XSetRegion 挂精确裁剪 */
static void clip_to(Region r, const XRectangle *b)
{
    if (XRectInRegion(r, b->x, b->y, b->width, b->height) == RectangleIn) {
        if (gc_clipped) {
            XSetClipMask(dpy, cow_gc, None);
            gc_clipped = 0;
        }
        return;
    }
    XSetRegion(dpy, cow_gc, r);
    gc_clipped = 1;
}

/* ┌─ What : 扩容本帧的窗口/区域暂存数组
 * │ Why  : 画面里的窗口数随会话变化；一次分配一大片浪费常驻内存，故按需翻倍。
 * │ How  : 伪代码：
 *            新容量 = 当前容量 × 2（首次 64）
 *            两个数组各自 realloc 到临时指针——任一失败都不覆盖原指针
 *              （直接写回会在失败时丢掉原内存，且留下空指针给后面解引用）
 *            为新增的槽位各建一个空区域；全部成功才更新容量，返回 1；否则返回 0 */
static int grow_frames(void)
{
    int na = falloc ? falloc * 2 : 64, i, ok;
    win **nw = realloc(fwins, (size_t) na * sizeof *nw);
    Region *nr;
    if (!nw)
        return 0;
    fwins = nw;
    nr = realloc(fregs, (size_t) na * sizeof *nr);
    if (!nr)
        return 0;
    fregs = nr;
    ok = 1;
    for (i = falloc; i < na; i++) {
        fregs[i] = XCreateRegion();
        if (!fregs[i]) { ok = 0; break; }
    }
    falloc = ok ? na : i;
    return ok;
}

/* ┌─ What : 合成一帧——把 cur 区域按「壁纸 + Z 序窗口」画到覆盖窗
 * │ When : 事件批次处理完且待绘区非空（合帧窗口已过，见主循环）
 * │ How  : 伪代码：
 *   1. 层序有变 → restack（本帧唯一可能出现的往返之一）
 *   2. 壁纸有变 → 重读壁纸、重铺全屏背景图
 *   3. 各受损窗口的损伤对象清零：XDamageSubtract(dmg, None, None) 只发请求不等回包
 *      （受损范围早已随 DamageNotify 事件的包围盒并入待绘区，这里取回区域属多余）
 *   4. 待绘区为空 → 直接返回；否则 pending 与 cur 轮换，本帧画 cur
 *   5. 自底向上扫一遍：wr = 窗口范围 ∩ cur，空则跳过；记下 (窗, wr)；
 *      不透明窗的 wr 并入 covered
 *   6. bgpart = cur − covered（仍露壁纸之处）非空且背景图就绪 → 一次 XCopyArea 铺过去
 *   7. 逐窗按 Z 序上屏：不透明窗 → XCopyArea 从窗口像素图拷 wr；其余 → XRender
 *   8. XFlush；统计（抽样帧再 XSync 量服务器执行耗时） */
static void paint(void)
{
    long t_start = now_us(), req0 = XNextRequest(dpy), spent;

    win *w;
    XRectangle b;

    int stack_dirty_was = stack_dirty;
    if (stack_dirty) {
        if (trace) TRACE("restack    层序对账");
        if (restack())
            full_repaint();               /* 对账纠正了层序：各窗遮挡关系变了，只重画脏矩形不够 */
        stack_dirty = 0;
    }
    if (tile_dirty) {
        tile_dirty = 0;
        reload_tile();
        rebuild_bg();
    }
    for (w = list; w; w = w->next) {
        if (!w->damaged) continue;
        XDamageSubtract(dpy, w->dmg, None, None);
        w->damaged = 0;
    }
    {
        Region tmp = cur;
        cur = pending;
        pending = tmp;
    }
    if (XEmptyRegion(cur))
        goto done;

    /* 5. 第一遍：求每窗可见范围与被盖范围 */
    XIntersectRegion(empty_reg, empty_reg, covered);
    fn = 0;
    for (w = list; w; w = w->next) {
        if (!w->mapped || !w->pic || w->w <= 0 || w->h <= 0) continue;
        if (fn >= falloc && !grow_frames())
            break;                       /* 内存不足：本帧其余窗口先不上屏，下一帧再试 */
        win_region_into(w, fregs[fn]);
        XIntersectRegion(fregs[fn], cur, fregs[fn]);
        if (XEmptyRegion(fregs[fn])) continue;
        fwins[fn] = w;
        if (w->opaque) XUnionRegion(covered, fregs[fn], covered);
        fn++;
    }

    if (trace) {
        XRectangle cb;
        XClipBox(cur, &cb);
        TRACE("paint      cur=(%d,%d %dx%d) 窗口数=%d%s", cb.x, cb.y, cb.width, cb.height, fn,
              stack_dirty_was ? " [本帧前重排层序]" : "");
        for (int ti = 0; ti < fn; ti++)
            TRACE("           + 0x%lx (%d,%d %dx%d) %s%s", (unsigned long) fwins[ti]->id, fwins[ti]->x, fwins[ti]->y,
                  fwins[ti]->w, fwins[ti]->h, fwins[ti]->or ? "弹出窗 " : "", fwins[ti]->opaque ? "不透明" : "异形/透明");
    }
    /* 6. 壁纸：只铺仍露出来的部分 */
    XSubtractRegion(cur, covered, bgpart);
    if (bg_pm != None && !XEmptyRegion(bgpart)) {
        XClipBox(bgpart, &b);
        clip_to(bgpart, &b);
        XCopyArea(dpy, bg_pm, cow, cow_gc, b.x, b.y, b.width, b.height, b.x, b.y);
    }

    /* 7. 窗口自底向上 */
    {
        int i;
        for (i = 0; i < fn; i++) {
            w = fwins[i];
            XClipBox(fregs[i], &b);
            if (w->opaque) {
                clip_to(fregs[i], &b);
                XCopyArea(dpy, w->id, cow, cow_gc, b.x - w->x, b.y - w->y,
                          b.width, b.height, b.x, b.y);
            } else {
                XRenderSetPictureClipRegion(dpy, cow_pic, fregs[i]);
                XRenderComposite(dpy, w->has_alpha ? PictOpOver : PictOpSrc,
                                 w->pic, None, cow_pic, 0, 0, 0, 0, w->x, w->y, w->w, w->h);
            }
            w->lx = w->x; w->ly = w->y; w->lw = w->w; w->lh = w->h;
        }
    }
    /* 腾空本帧区域，供下一帧轮换 */
    XIntersectRegion(cur, empty_reg, cur);

done:
    if (gc_clipped) {                    /* 画笔不跨帧保留裁剪 */
        XSetClipMask(dpy, cow_gc, None);
        gc_clipped = 0;
    }
    XFlush(dpy);

    /* 8. 统计（延迟设计⑤） */
    st.paints++;
    st.win_paints++;
    st.sec_paints++;
    st.win_reqs += XNextRequest(dpy) - req0;
    spent = now_us() - t_start;
    st.win_cpu_sum += spent;
    if (spent > st.win_cpu_max) st.win_cpu_max = spent;
    if (--st.sync_countdown <= 0) {         /* 抽样帧：等服务器把这一帧做完，量端到端执行耗时 */
        long s0 = now_us();
        st.sync_countdown = SYNC_EVERY;
        XSync(dpy, False);
        spent = now_us() - s0;
        st.win_sync_n++;
        st.win_sync_sum += spent;
        if (spent > st.win_sync_max) st.win_sync_max = spent;
    }
}

/* ┌─ What : 定期向会话日志输出一行运行统计（延迟设计⑤）
 * │ When : 主循环空闲时检查；距上一个统计窗口满 stats_interval_ms 才输出。
 * │ How  : 伪代码：未满一个窗口 → 返回；本窗口一帧未画 → 不出声；
 *          否则打印：帧数、峰值帧率、平均每帧请求数、本进程每帧耗时均值/峰值、
 *          抽样帧的服务器执行耗时均值/峰值；窗口计数清零。
 * │        「本进程每帧耗时」大 → 是合成算法本身慢；
 *          「服务器执行耗时」大 → 是服务器忙/驱动慢；两者都小而体感仍慢 → 慢在
 *          服务器之后（虚拟设备→宿主上屏）或应用自身，据此可定位真机瓶颈。 */
static void maybe_stats(long now)
{
    long span = now - st.win_start;
    if (span < stats_interval_ms) return;
    if (st.win_paints > 0) {
        long cpu_avg = st.win_cpu_sum / st.win_paints;
        long sync_avg = st.win_sync_n ? st.win_sync_sum / st.win_sync_n : 0;
        fprintf(stderr,
                "kcompmgr: 统计(近 %ld 秒) 重绘 %ld 次，峰值 %ld 帧/秒；每帧请求 %ld；"
                "本进程耗时 均 %ld.%03ld/峰 %ld.%03ld 毫秒；服务器执行耗时(抽样 %ld 帧) 均 %ld.%03ld/峰 %ld.%03ld 毫秒\n",
                span / 1000, st.win_paints, st.win_peak, st.win_reqs / st.win_paints,
                cpu_avg / 1000, cpu_avg % 1000, st.win_cpu_max / 1000, st.win_cpu_max % 1000,
                st.win_sync_n, sync_avg / 1000, sync_avg % 1000,
                st.win_sync_max / 1000, st.win_sync_max % 1000);
        fflush(stderr);
    }
    st.win_start = now;
    st.win_paints = st.win_reqs = 0;
    st.win_cpu_sum = st.win_cpu_max = 0;
    st.win_sync_n = st.win_sync_sum = st.win_sync_max = 0;
    st.win_peak = 0;
}

/* ┌─ What : 按秒推进帧计数并求峰值帧率（统计窗口内）
 * │ How  : 伪代码：进入新的一秒 → 上一秒帧数若超过峰值则记为峰值，秒计数清零
 * │ 注意 : 只在有重绘的节拍里调用，秒计数因此表示「相邻两次重绘之间那一秒」的帧数 */
static void tick_second(long now)
{
    if (now - st.sec_start >= 1000) {
        if (st.sec_paints > st.win_peak) st.win_peak = st.sec_paints;
        st.sec_paints = 0;
        st.sec_start = now;
    }
}

static void handle_event(XEvent *ev)
{
    int type = ev->type;
    win *w;

    st.events++;
    if (damage_event >= 0 && type == damage_event + XDamageNotify) {
        XDamageNotifyEvent *de = (XDamageNotifyEvent *) ev;
        w = find_win(de->drawable);
        TRACE("Damage     win=0x%lx%s area=(%d,%d %ux%u)", (unsigned long) de->drawable, w ? "" : "(未跟踪)",
              de->area.x + de->geometry.x, de->area.y + de->geometry.y, de->area.width, de->area.height);
        if (w) {
            /* area 是「可绘制区自身坐标」下的受损包围盒（边框处为负坐标）；
             * geometry.x/y 是可绘制区原点的屏幕坐标。两者相加即屏幕坐标。 */
            w->damaged = 1;
            if (w->mapped)
                add_rect(de->area.x + de->geometry.x, de->area.y + de->geometry.y,
                         de->area.width, de->area.height);
        }
        return;
    }
    if (shape_event >= 0 && type == shape_event + ShapeNotify) {
        XShapeEvent *se = (XShapeEvent *) ev;
        w = find_win(se->window);
        TRACE("Shape      win=0x%lx%s kind=%d shaped=%d", (unsigned long) se->window, w ? "" : "(未跟踪)", se->kind, se->shaped);
        if (w && se->kind == ShapeBounding) {    /* 只认边界形状；输入形状（ShapeInput）不影响画面 */
            if (w->mapped) expose_last(w);
            w->shaped = se->shaped ? 1 : 0;
            w->opaque = !w->shaped && !w->has_alpha && w->depth == root_depth;
            if (w->breg) { XDestroyRegion(w->breg); w->breg = NULL; }
            if (w->mapped) add_rect(w->x, w->y, w->w, w->h);
        }
        return;
    }
    if (randr_event >= 0 && type == randr_event + RRScreenChangeNotify) {
        screen_changed();
        return;
    }
    switch (type) {
    case MapNotify:
        TRACE("Map        win=0x%lx%s", (unsigned long) ev->xmap.window, ev->xmap.window == cow ? "(COW)" : "");
        if (ev->xmap.window == cow) break;
        w = find_win(ev->xmap.window);
        if (!w) {
            /* 新面孔：add_win 内部取一次属性（一次往返），按「新建的窗口在最顶」接到链表顶部。
             * 层序是推断的，等事件队列空下来后再核对一次（见主循环） */
            w = add_win(ev->xmap.window);
            if (w && !stack_check_at) stack_check_at = now_ms() + STACK_CHECK_DELAY;
        }
        /* 老面孔重新映射：XMapWindow 不改变层序（抬升用的是 XRaiseWindow / XMapRaised，那会以
         * ConfigureNotify 的 above 字段先一步告知），所以原地不动；几何一直由 ConfigureNotify
         * 维护着，也不必再向服务器查——切虚拟桌面时 kwm 自底向上逐个 XMapWindow，若在这里
         * 把每个都挪到顶部，层序恰好整个颠倒。 */
        if (w) {
            w->mapped = 1;
            ensure_manual(w);
            add_rect(w->x, w->y, w->w, w->h);
            w->lx = w->x; w->ly = w->y; w->lw = w->w; w->lh = w->h;
        }
        break;
    case UnmapNotify:
        TRACE("Unmap      win=0x%lx from_configure=%d", (unsigned long) ev->xunmap.window, ev->xunmap.from_configure);
        /* reparent 引起的合成 UnmapNotify（from_configure）不改变映射态 */
        if (ev->xunmap.send_event && ev->xunmap.from_configure) break;
        w = find_win(ev->xunmap.window);
        if (w && w->mapped) {
            expose_last(w);
            add_rect(w->x, w->y, w->w, w->h);
            w->mapped = 0;
        }
        break;
    case ConfigureNotify:
        if (ev->xconfigure.window != root)
            TRACE("Configure  win=0x%lx (%d,%d %dx%d) above=0x%lx%s", (unsigned long) ev->xconfigure.window,
                  ev->xconfigure.x, ev->xconfigure.y, ev->xconfigure.width, ev->xconfigure.height,
                  (unsigned long) ev->xconfigure.above, ev->xconfigure.send_event ? " (send_event)" : "");
        if (ev->xconfigure.window == root) {
            if (ev->xconfigure.width != root_w || ev->xconfigure.height != root_h)
                screen_changed();
            break;
        }
        w = find_win(ev->xconfigure.window);
        if (w) {
            int moved;
            if (w->mapped) expose_last(w);
            w->x = ev->xconfigure.x + ev->xconfigure.border_width;
            w->y = ev->xconfigure.y + ev->xconfigure.border_width;
            w->w = ev->xconfigure.width;
            w->h = ev->xconfigure.height;
            moved = (w->lx != w->x || w->ly != w->y || w->lw != w->w || w->lh != w->h);
            if (w->mapped && moved) add_rect(w->x, w->y, w->w, w->h);
            w->lx = w->x; w->ly = w->y; w->lw = w->w; w->lh = w->h;
            /* 只有「紧邻其下的兄弟」变了才是层序变化；单纯移动/缩放不是。
             * above 字段足以精确归位，不必向服务器查询 */
            if (ev->xconfigure.above != w->above || w->above_known == 0) {
                w->above = ev->xconfigure.above;
                w->above_known = 1;
                if (!list_move_above(w, w->above))
                    stack_dirty = 1;           /* 引用了不认识的兄弟：帧前对账 */
            }
        }
        break;
    case CirculateNotify:
        TRACE("Circulate  win=0x%lx place=%s", (unsigned long) ev->xcirculate.window,
              ev->xcirculate.place == PlaceOnTop ? "置顶" : "置底");
        w = find_win(ev->xcirculate.window);
        if (w) {
            list_unlink(w);
            if (ev->xcirculate.place == PlaceOnTop) {
                list_link_top(w);
            }
            else {
                w->next = list;              /* 置底：接表头 */
                list = w;
            }
            w->above = list_prev_id(w);         /* X11 的 above = 紧邻其下的兄弟 = 链表上的前一个 */
            w->above_known = 1;
        } else {
            stack_dirty = 1;
        }
        full_repaint();
        break;
    case ReparentNotify:
        w = find_win(ev->xreparent.window);
        if (ev->xreparent.parent == root) {
            if (!w) w = add_win(ev->xreparent.window);
            if (w) {
                XWindowAttributes a;
                refresh_win(w);
                if (XGetWindowAttributes(dpy, w->id, &a) && a.map_state == IsViewable) {
                    w->mapped = 1;
                    ensure_manual(w);
                    add_rect(w->x, w->y, w->w, w->h);
                    w->lx = w->x; w->ly = w->y; w->lw = w->w; w->lh = w->h;
                    list_unlink(w);
                    list_link_top(w);
                    if (!stack_check_at) stack_check_at = now_ms() + STACK_CHECK_DELAY;
                } else {
                    stack_dirty = 1;
                }
            }
        } else if (w) {
            forget_win(w->id);
        }
        break;
    case DestroyNotify:
        TRACE("Destroy    win=0x%lx", (unsigned long) ev->xdestroywindow.window);
        forget_win(ev->xdestroywindow.window);
        break;
    case Expose:
        if (ev->xexpose.window == cow)
            add_rect(ev->xexpose.x, ev->xexpose.y, ev->xexpose.width, ev->xexpose.height);
        break;
    case PropertyNotify:
        if (ev->xproperty.window == root
            && (ev->xproperty.atom == pmap_atom || ev->xproperty.atom == serial_atom)) {
            tile_dirty = 1;
            full_repaint();
        }
        else if (ev->xproperty.atom == kwm_running_atom) {
            /* kwm 退出（注销）→ 标记消失；kwm 自重启则数秒内重新出现 */
            if (ev->xproperty.state == PropertyDelete) {
                kwm_gone = 1;
                kwm_gone_at = time(NULL);
            } else {
                kwm_gone = 0;
            }
        }
        break;
    case ClientMessage:
        if (ev->xclient.message_type == repair_atom && ev->xclient.format == 32)
            TRACE("Repair     (%d,%d %ldx%ld)", (int) ev->xclient.data.l[0], (int) ev->xclient.data.l[1],
                  ev->xclient.data.l[2], ev->xclient.data.l[3]);
        if (ev->xclient.message_type == repair_atom && ev->xclient.format == 32) {
            long *l = ev->xclient.data.l;
            if (l[2] <= 0 || l[3] <= 0) full_repaint();
            else add_rect((int) l[0], (int) l[1], (int) l[2], (int) l[3]);
        }
        break;
    default:
        break;
    }
}

static void on_signal(int sig)
{
    (void) sig;
    got_signal = 1;
}

static int init_error;
static int init_xerror(Display *d, XErrorEvent *e)
{
    init_error = e->error_code;
    (void) d;
    return 0;
}

static int run_xerror(Display *d, XErrorEvent *e)
{
    char buf[128];
    int c = e->error_code;
    /* 与外部窗口的生命周期竞态属正常，静默忽略：窗口在本进程"处理完一批事件"
     * 与"发出本帧合成请求"之间被销毁/重定向状态变更时，针对它的 Damage /
     * Picture / Region 请求会报扩展错误（BadDamage、RenderBadPicture 等——它们
     * 的错误码是"扩展基址+偏移"，必须用基址比较，不能与核心错误常量比较）。 */
    if (c == BadWindow || c == BadDrawable || c == BadPixmap || c == BadGC
        || c == BadValue || c == BadMatch
        || (c >= damage_error && c < damage_error + 2)
        || (c >= fixes_error && c < fixes_error + 2)
        || (c >= render_error && c < render_error + 6))
        return 0;
    XGetErrorText(d, e->error_code, buf, sizeof buf);
    fprintf(stderr, "kcompmgr: X 错误（已忽略）：%s，请求 %d.%d\n",
            buf, e->request_code, e->minor_code);
    return 0;
}

/* ┌─ What : 判断根窗上是否挂着 kwm 的在位标记 KWM_RUNNING
 * │ Why  : kwm 运行期间在根窗维持 KWM_RUNNING 属性，退出时删除（KWM::isRunning
 * │        即据此判断，kpanel 等 KWM 模块程序同样以它消失为会话结束信号）。
 * │ How  : 读一次属性，长度非 0 即在位。 */
static int kwm_is_running(void)
{
    Atom type;
    int fmt;
    unsigned long n = 0, left;
    unsigned char *data = NULL;
    int yes = 0;
    if (XGetWindowProperty(dpy, root, kwm_running_atom, 0, 1, False, AnyPropertyType,
                           &type, &fmt, &n, &left, &data) == Success && data) {
        yes = (n > 0);
        XFree(data);
    }
    return yes;
}

static int env_disabled(void)
{
    const char *v = getenv("KDE1_COMPOSITOR");
    if (!v || !*v) return 0;
    return !strcmp(v, "0") || !strcasecmp(v, "off") || !strcasecmp(v, "false")
        || !strcasecmp(v, "no");
}

/* ┌─ What : 读统计间隔环境变量 KDE1_COMPOSITOR_STATS（秒；0 关闭；非法或缺省用默认）
 * │ How  : 伪代码：未设置 → 默认；纯数字且合法 → 换算为毫秒；0 → 关闭（置极大值） */
static void load_stats_interval(void)
{
    const char *v = getenv("KDE1_COMPOSITOR_STATS");
    char *end = NULL;
    long s;
    if (!v || !*v) return;
    s = strtol(v, &end, 10);
    if (end == v || (end && *end != '\0') || s < 0) {
        fprintf(stderr, "kcompmgr: KDE1_COMPOSITOR_STATS 取值无效（应为秒数），已忽略\n");
        return;
    }
    stats_interval_ms = s == 0 ? 0x7fffffffL : s * 1000L;
}

static int any_shape_pending(void)
{
    win *w;
    for (w = list; w; w = w->next)
        if (w->shape_pending) return 1;
    return 0;
}

/* ┌─ What : 空闲期补查——两件需要往返、但不该落在交互突发中间的事
 * │ Why  : 映射一个弹出窗（菜单）时只做了 1 次往返（取属性）；层序按「映射=置顶」推断、
 * │        形状按矩形假设，两者都用事件队列空下来之后的往返来核实。往返意味着要等服务器
 * │        做完排队中的全部请求才回话，放在突发中间会拖后那一帧。
 * │ When : 主循环每圈、且 Xlib 队列里已无事件时调用。
 * │ How  : 伪代码：
 * │          到了对账时刻 → XQueryTree 对账（往返）；已映射窗口的相对顺序若与推断不同 → 全屏重绘
 * │                     → 对账途中又读进来的事件由调用方的 pump() 立刻处理
 * │          有待补查形状的弹出窗 → XShapeQueryExtents（往返）；确有形状 → 标记异形并重绘其范围 */
static void idle_checks(void)
{
    win *w;
    if (stack_check_at && now_ms() >= stack_check_at) {
        stack_check_at = 0;
        if (trace) TRACE("对账       XQueryTree 核对层序");
        if (restack())
            full_repaint();
    }
    for (w = list; w; w = w->next) {
        if (!w->shape_pending) continue;
        w->shape_pending = 0;
        if (query_shape_is_shaped(w)) {
            w->shaped = 1;
            w->opaque = !w->has_alpha && w->depth == root_depth;
            if (w->mapped) add_rect(w->x, w->y, w->w, w->h);
        }
    }
}

/* ┌─ What : 事件循环的一个节拍：把连接上已有的事件收齐 → 立刻画一帧 → 再查一遍队列
 * │ When : 主循环每圈调用一次
 * │ How  : 伪代码：
 *   循环 {
 *     把连接上已有的事件全部处理完（这一批事件记下的待绘区合并成同一帧，延迟设计④）
 *     无待绘事由（待绘区空、壁纸未变、层序未变）→ 返回，由主循环阻塞等待新事件
 *     paint()
 *     再查队列：paint 里可能有往返（兜底对账的 XQueryTree、抽样帧的 XSync），Xlib 会把
 *       回包途中顺带读进来的事件留在自己的队列里——此时连接上没有新数据，select() 不会醒。
 *       不在这里处理掉，它们就要等到下一次鼠标移动才被看见。队列空了才返回
 *   } */
static void pump(void)
{
    for (;;) {
        while (XPending(dpy) > 0) {
            XEvent ev;
            XNextEvent(dpy, &ev);
            handle_event(&ev);
        }
        if (got_signal) return;
        if (XEmptyRegion(pending) && !tile_dirty && !stack_dirty) return;
        tick_second(now_ms());
        paint();
        if (XPending(dpy) == 0) return;
    }
}

int main(int argc, char **argv)
{
    int ev, er, maj, min;
    XWindowAttributes a;
    XRenderPictureAttributes pa;
    XSetWindowAttributes wa;
    XGCValues gcv;
    Window rret, pret, *kids = NULL;
    unsigned int nkids = 0, i;
    char name[64];
    struct sigaction sa;
    int have_pmap = 0;
    Atom type;
    int fmt;
    unsigned long n, left;
    unsigned char *data = NULL;

    if (argc > 1 && !strcmp(argv[1], "-v")) verbose = 1;
    /* 事件追踪：KDE1_COMPOSITOR_TRACE=1 打开（见文件前部 TRACE 说明） */
    {
        const char *tv = getenv("KDE1_COMPOSITOR_TRACE");
        trace = (tv && *tv && strcmp(tv, "0") != 0);
        trace_t0 = now_ms();
    }

    dpy = XOpenDisplay(NULL);
    if (!dpy) {
        fprintf(stderr, "kcompmgr: 无法打开 X 显示，退出（保持经典重绘模式）\n");
        return 0;
    }
    scr = DefaultScreen(dpy);
    root = RootWindow(dpy, scr);
    root_depth = DefaultDepth(dpy, scr);
    root_fmt = XRenderFindVisualFormat(dpy, DefaultVisual(dpy, scr));

    if (env_disabled()) {
        if (verbose) fprintf(stderr, "kcompmgr: KDE1_COMPOSITOR 已关闭，退出\n");
        return 0;
    }
    /* 扩展探测：缺任何一个即视为本服务器不支持合成，静默回退经典模式 */
    if (!XCompositeQueryExtension(dpy, &ev, &er)) {
        fprintf(stderr, "kcompmgr: X 服务器无 COMPOSITE 扩展，保持经典重绘模式\n");
        return 0;
    }
    damage_error = fixes_error = render_error = -1024;   /* 未探测到时取不可能的基址 */
    maj = 0; min = 0;
    XCompositeQueryVersion(dpy, &maj, &min);
    if (maj == 0 && min < 3) {
        fprintf(stderr, "kcompmgr: COMPOSITE 版本 %d.%d 过低（需 0.3 覆盖窗），保持经典重绘模式\n",
                maj, min);
        return 0;
    }
    if (!XDamageQueryExtension(dpy, &damage_event, &damage_error)) {
        fprintf(stderr, "kcompmgr: X 服务器无 DAMAGE 扩展，保持经典重绘模式\n");
        return 0;
    }
    if (!XFixesQueryExtension(dpy, &ev, &fixes_error)) {
        fprintf(stderr, "kcompmgr: X 服务器无 XFIXES 扩展，保持经典重绘模式\n");
        return 0;
    }
    if (!XRenderQueryExtension(dpy, &ev, &render_error) || !root_fmt) {
        fprintf(stderr, "kcompmgr: X 服务器无 RENDER 扩展，保持经典重绘模式\n");
        return 0;
    }
    if (!XShapeQueryExtension(dpy, &shape_event, &er)) shape_event = -1;
    randr_event = -1;
    {
        int rmaj = 0, rmin = 0;
        /* RandR 1.2 起才有 RRScreenChangeNotify；更低版本或无 RandR 即不订阅 */
        if (XRRQueryExtension(dpy, &randr_event, &er)
            && XRRQueryVersion(dpy, &rmaj, &rmin)
            && (rmaj > 1 || (rmaj == 1 && rmin >= 2)))
            ;
        else
            randr_event = -1;
    }
    load_stats_interval();

    pmap_atom = XInternAtom(dpy, "_XROOTPMAP_ID", False);
    serial_atom = XInternAtom(dpy, "_KDE1_WALLPAPER_SERIAL", False);
    repair_atom = XInternAtom(dpy, "_KDE1_COMPOSITOR_REPAIR", False);
    kwm_running_atom = XInternAtom(dpy, "KWM_RUNNING", False);
    snprintf(name, sizeof name, "_NET_WM_CM_S%d", scr);
    cm_atom = XInternAtom(dpy, name, False);

    /* 先占合成管理者之位：别的合成器已在则让位；也防两份 kcompmgr 并发重定向 */
    cm_win = XCreateWindow(dpy, root, 0, 0, 1, 1, 0, 0, InputOnly, CopyFromParent, 0, NULL);
    if (XGetSelectionOwner(dpy, cm_atom) != None) {
        fprintf(stderr, "kcompmgr: 已有其他合成管理器在运行，退出\n");
        return 0;
    }
    XSetSelectionOwner(dpy, cm_atom, cm_win, CurrentTime);
    XSync(dpy, False);
    if (XGetSelectionOwner(dpy, cm_atom) != cm_win) {
        fprintf(stderr, "kcompmgr: 未能取得 _NET_WM_CM_S%d 选择权，退出\n", scr);
        return 1;
    }

    /* 等 kwm 就绪再开始合成：kwm 启动期会短暂抓住服务器、逐个纳管现存窗口并
     * reparent 进框架，这时重定向它们容易与 kwm 的管理动作交错。最多等 30 秒；
     * 超时（kwm 未运行的手工测试场景）照常启动。 */
    {
        int waited;
        for (waited = 0; waited < 150 && !kwm_is_running(); waited++) {
            struct timespec ts = { 0, 200 * 1000 * 1000 };
            nanosleep(&ts, NULL);
        }
    }

    XGetWindowAttributes(dpy, root, &a);
    root_w = a.width;
    root_h = a.height;

    XSetErrorHandler(init_xerror);
    /* 无 _XROOTPMAP_ID 时须在重定向前抓根窗快照 */
    if (XGetWindowProperty(dpy, root, pmap_atom, 0, 1, False, AnyPropertyType,
                           &type, &fmt, &n, &left, &data) == Success) {
        have_pmap = (n >= 1);
        if (data) XFree(data);
    }
    if (!have_pmap) take_snapshot();
    /* [KDE1 Revival 2026] 快照阶段的 X 错误（超大屏幕内存不足致 XCreatePixmap/XPutImage
     * 失败等）不代表重定向失败：此处清零，让下面的判定只反映 XSelectInput /
     * XCompositeRedirectSubwindows 的结果；否则会把「重定向成功」误报成「重定向失败」
     * 并让会话无谓退回经典重绘模式 */
    if (init_error) {
        fprintf(stderr, "kcompmgr: 根窗快照失败（X 错误 %d），背景可能显示异常，继续合成\n", init_error);
        init_error = 0;
    }

    /* 先订阅结构事件再扫描现存窗口：两者之间发生的映射不会漏 */
    XSelectInput(dpy, root, SubstructureNotifyMask | PropertyChangeMask | StructureNotifyMask);
    XCompositeRedirectSubwindows(dpy, root, CompositeRedirectAutomatic);
    XSync(dpy, False);
    if (init_error) {
        fprintf(stderr, "kcompmgr: 重定向失败（X 错误 %d），保持经典重绘模式\n", init_error);
        XSetSelectionOwner(dpy, cm_atom, None, CurrentTime);
        return 0;
    }
    cow = XCompositeGetOverlayWindow(dpy, root);
    XSync(dpy, False);
    if (!cow || init_error) {
        fprintf(stderr, "kcompmgr: 取 Composite 覆盖窗失败，回退经典重绘模式\n");
        XCompositeUnredirectSubwindows(dpy, root, CompositeRedirectAutomatic);
        XSetSelectionOwner(dpy, cm_atom, None, CurrentTime);
        return 1;
    }
    XSetErrorHandler(run_xerror);

    /* 覆盖窗默认会吞掉全部指针/键盘事件（它盖在所有窗口之上）。把它的输入形状
     * 设为空区域：覆盖窗只负责"出画面"，事件照常落到其下各窗口——否则整个桌面
     * 点不动的死桌面（KWin XRender 后端同款处理）。 */
    {
        XserverRegion empty = XFixesCreateRegion(dpy, NULL, 0);
        XFixesSetWindowShapeRegion(dpy, cow, ShapeInput, 0, 0, empty);
        XFixesDestroyRegion(dpy, empty);
    }

    pa.subwindow_mode = ClipByChildren;
    cow_pic = XRenderCreatePicture(dpy, cow, root_fmt, CPSubwindowMode, &pa);
    if (!cow_pic) {
        fprintf(stderr, "kcompmgr: 无法为覆盖窗建立 Render 图片，回退经典重绘模式\n");
        XCompositeReleaseOverlayWindow(dpy, root);
        XCompositeUnredirectSubwindows(dpy, root, CompositeRedirectAutomatic);
        XSetSelectionOwner(dpy, cm_atom, None, CurrentTime);
        return 1;
    }
    /* 核心协议画笔：源窗口含子窗一起取（kwm 框架窗内的客户窗）；不要曝光回执 */
    gcv.subwindow_mode = IncludeInferiors;
    gcv.graphics_exposures = False;
    cow_gc = XCreateGC(dpy, cow, GCSubwindowMode | GCGraphicsExposures, &gcv);

    pending = XCreateRegion();
    cur = XCreateRegion();
    empty_reg = XCreateRegion();
    covered = XCreateRegion();
    bgpart = XCreateRegion();
    reload_tile();
    rebuild_bg();
    tile_dirty = 0;

    /* 纳入现存窗口 */
    if (XQueryTree(dpy, root, &rret, &pret, &kids, &nkids) && kids) {
        for (i = 0; i < nkids; i++) {
            win *w;
            if (kids[i] == cow) continue;
            w = add_win(kids[i]);
            if (w) {
                XWindowAttributes wa2;
                if (XGetWindowAttributes(dpy, kids[i], &wa2) && wa2.map_state == IsViewable) {
                    w->mapped = 1;
                    w->lx = w->x; w->ly = w->y; w->lw = w->w; w->lh = w->h;
                    ensure_manual(w);
                }
            }
        }
        XFree(kids);
    }
    restack();
    stack_dirty = 0;

    /* 关键客户身份的「锚」：对自建的一个从不映射的 1×1 窗口做手动重定向。
     * 这样即使桌面上暂时没有任何受管窗口，本进程也保持关键客户身份。 */
    wa.override_redirect = True;
    anchor_win = XCreateWindow(dpy, root, 0, 0, 1, 1, 0, 0, InputOutput,
                               CopyFromParent, CWOverrideRedirect, &wa);
    if (anchor_win) XCompositeRedirectWindow(dpy, anchor_win, CompositeRedirectManual);

    XSelectInput(dpy, cow, ExposureMask);
    if (randr_event >= 0) XRRSelectInput(dpy, root, RRScreenChangeNotifyMask);

    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);

    st.win_start = st.sec_start = now_ms();
    st.sync_countdown = SYNC_EVERY;

    full_repaint();
    paint();
    if (verbose) fprintf(stderr, "kcompmgr: 合成已启动（屏幕 %dx%d，壁纸瓦片 %dx%d）\n",
                         root_w, root_h, tile_w, tile_h);

    while (!got_signal) {
        fd_set fds;
        int fd = ConnectionNumber(dpy);
        struct timeval tv, *ptv = NULL;

        pump();
        if (got_signal) break;
        /* kwm 退出后给 3 秒宽限（kwm 自重启会在这之内重新挂出标记）再收场退出：
         * 退出码 0 → startkde 的守护循环不再拉起；合成器一走，服务器自动撤销
         * 重定向，画面回到经典模式（登录管理器/下一个会话不受残留合成器影响） */
        if (kwm_gone && time(NULL) - kwm_gone_at >= 3) {
            if (verbose) fprintf(stderr, "kcompmgr: kwm 已退出，合成器随之退出\n");
            break;
        }
        maybe_stats(now_ms());
        /* 还有待绘事由（pump 之后又收到信号的空档不算）就立即回头再画 */
        if (!XEmptyRegion(pending) || tile_dirty || stack_dirty)
            continue;
        /* 堵塞之前务必确认 Xlib 队列是空的：帧里的往返请求会把途中到达的事件顺带读进
         * Xlib 的内部队列，这时连接上没有新数据，select() 不会醒——那些事件会一直睡到
         * 下一次鼠标移动。XEventsQueued(QueuedAfterFlush) 先冲刷输出再返回队列里的事件数，
         * 非零就回头处理（这是 Xlib 事件循环的标准写法，原实现缺了这一步）。 */
        if (XEventsQueued(dpy, QueuedAfterFlush) > 0)
            continue;
        /* 队列已空：做需要往返的补查（层序对账、弹出窗形状）；做完再查一次队列 */
        if ((stack_check_at && now_ms() >= stack_check_at) || any_shape_pending()) {
            idle_checks();
            if (XEventsQueued(dpy, QueuedAfterFlush) > 0)
                continue;
            /* 补查若产生了待绘事由（对账改了层序 → 全屏重绘；弹出窗确有形状 → 重绘其范围），
             * 必须立即回头画掉，不能带着待绘区去阻塞——否则要等下一个 X 事件才上屏 */
            if (!XEmptyRegion(pending) || tile_dirty || stack_dirty)
                continue;
        }
        FD_ZERO(&fds);
        FD_SET(fd, &fds);
        if (kwm_gone) {
            tv.tv_sec = 1;
            tv.tv_usec = 0;
            ptv = &tv;
        } else {
            /* 醒来的最晚时刻 = 统计周期、延迟对账时刻、弹出窗形状补查三者中最早的一个：
             * 统计周期到了要醒（否则没有事件就没有循环迭代，统计行要等到下一次交互才输出）；
             * 对账时刻没到不能无限期阻塞，否则「80 毫秒后核对」实际变成「下一个事件到来时」 */
            long wait = 0x7fffffffL;
            if (stats_interval_ms != 0x7fffffffL) {
                long w1 = st.win_start + stats_interval_ms - now_ms();
                if (w1 < wait) wait = w1;
            }
            if (stack_check_at) {
                long w2 = stack_check_at - now_ms();
                if (w2 < wait) wait = w2;
            }
            if (any_shape_pending())
                wait = 0;
            if (wait <= 0)
                continue;                 /* 已到某个补查时刻：回头处理，不阻塞 */
            tv.tv_sec = wait / 1000;
            tv.tv_usec = (wait % 1000) * 1000;
            ptv = &tv;
        }
        if (select(fd + 1, &fds, NULL, NULL, ptv) < 0 && errno != EINTR) {
            fprintf(stderr, "kcompmgr: select 失败（%s），退出\n", strerror(errno));
            break;
        }
    }

    /* 收尾：释放选择权并撤销重定向。服务器随即把窗口画回屏幕（经典模式）。 */
    XSetSelectionOwner(dpy, cm_atom, None, CurrentTime);
    if (cow_pic) XRenderFreePicture(dpy, cow_pic);
    if (anchor_win) XCompositeUnredirectWindow(dpy, anchor_win, CompositeRedirectManual);
    if (anchor_win) XDestroyWindow(dpy, anchor_win);
    XCompositeReleaseOverlayWindow(dpy, root);
    XCompositeUnredirectSubwindows(dpy, root, CompositeRedirectAutomatic);
    XSync(dpy, False);
    if (verbose) fprintf(stderr, "kcompmgr: 已退出\n");
    return 0;
}
