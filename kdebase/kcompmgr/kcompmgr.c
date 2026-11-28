/* kcompmgr.c — KDE1 Revival 会话合成器（X11 compositing manager）
 * Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
 *
 * ┌─ What : KDE1 会话自带的合成管理器——取得 EWMH 选择权 _NET_WM_CM_S<n>，把根窗
 * │        的全部子窗重定向到离屏像素图，屏幕画面统一由本进程经 XRender 合成到
 * │        Composite 覆盖窗（COW）：根背景（壁纸）自底向上叠各窗口。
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
 * │     3. 取根背景像素图：读 _XROOTPMAP_ID（kbgndwm 写）；无则启动期对根窗快照
 * │     3b. 等 kwm 的在位标记 KWM_RUNNING 出现（至多 30 秒）
 * │     4. 订阅根窗结构事件 → RedirectSubwindows(root, Automatic) → 取覆盖窗 COW
 * │        → 建 COW 的 Render 图片 → 纳入现存已映射的 InputOutput 子窗 → 全屏重绘
 * │   事件循环：收齐一批事件后一次性重绘
 * │     · Map/Configure/Circulate/Reparent → 受影响窗「旧范围 ∪ 新范围」记入待绘区
 * │     · Unmap/Destroy/被 reparent 走 → 该窗最后上屏范围记入待绘区
 * │     · DamageNotify → 标记；重绘时 XDamageSubtract 取出精确受损区并平移到屏幕
 * │     · ShapeNotify → 失效形状缓存
 * │     · 根窗 _XROOTPMAP_ID / _KDE1_WALLPAPER_SERIAL 变化 → 换壁纸、全屏重绘
 * │     · RandR 屏幕尺寸变化 → 更新尺寸、全屏重绘
 * │     · KWM_RUNNING 被删除（kwm 退出/注销）→ 宽限 3 秒内未重现则正常退出（退出码 0）
 * │     · ClientMessage(_KDE1_COMPOSITOR_REPAIR) → 把指定根窗矩形记入待绘区
 * │   重绘（待绘区 region）：
 * │     1. 各窗 damage 并入 region
 * │     2. 裁剪 COW 到 region；以平铺方式画壁纸（图元锚定屏幕原点）
 * │     3. 按 Z 序自底向上：窗口边界形状区 ∩ region 非空 → 裁剪后合成
 * │        （32 位带 alpha 的窗口用 Over 混合，其余 Src 直拷）
 * └────────────────────────────────────────────────────────────────────────────
 * 关于根窗 XOR 画法（kwm 窗口动画、krootwm 桌面橡皮筋框选、KToolBoxManager 工具条
 * 拖拽轮廓）：这三处 1999 年原生的「根窗异或画线、再画一次擦除」依赖根窗像素即屏幕。
 * COW 与根窗共用屏幕像素存储，故这些线条仍然即时可见、XOR 擦除也照常成立；唯一
 * 差别是合成器重绘某区域时会把其中的 XOR 线条按壁纸重铺掉，此后再 XOR「擦除」
 * 反而留下反色条。为此 kdelibs 提供 kcompositeRepairRoot()：XOR 交互收笔后通知
 * 本进程重绘对应区域，残余反色条即刻清除。
 */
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

/* ── 被跟踪的顶层窗口 ───────────────────────────────────────────────────────
 * 只跟踪「曾经映射过」的根窗 InputOutput 子窗。kpanel 等进程持有的大量从未映射的
 * 工作窗不纳入（省去为几十个隐形窗建图片/损伤对象）。 */
typedef struct win win;
struct win {
    win *next;            /* Z 序单链表：表头=最底，表尾=最顶 */
    Window id;
    Picture pic;          /* 窗口内容的 Render 图片（IncludeInferiors：含 kwm 框架内的客户子窗） */
    Damage dmg;           /* 内容损伤跟踪 */
    int mapped;
    int damaged;          /* 收到过 DamageNotify，重绘时取损伤区 */
    int seen;             /* restack 的一轮标记 */
    int shaped;           /* 是否设置了 bounding shape（kfm 桌面图标等异形窗） */
    int has_alpha;        /* 视觉带 alpha（32 位 ARGB 窗）→ Over 混合 */
    int x, y, w, h;       /* 可绘制区的屏幕坐标与尺寸（x,y 已含边框偏移） */
    int lx, ly, lw, lh;   /* 最近一次已知/上屏的屏幕矩形（让位重绘用；lw=0 表示尚无） */
    Region breg;          /* 异形窗的边界形状缓存（窗口局部坐标）；NULL=需向服务器重取 */
};

static Display *dpy;
static int scr;
static Window root;
static Window cow = None;          /* Composite 覆盖窗 */
static Picture cow_pic;
static XRenderPictFormat *root_fmt;
static int root_depth;
static int root_w, root_h;

static win *list;                  /* Z 序链表 */
static Region pending;             /* 待重绘区域（屏幕坐标，Xlib 客户端区域） */
static Pixmap tile_pm = None;      /* 壁纸像素图（非本进程所有，不可释放） */
static Picture tile_pic = None;    /* 壁纸的 Render 图片（RepeatNormal 平铺） */
static int tile_w = 1, tile_h = 1;
static int tile_dirty = 1;         /* 需要重新读壁纸 */
static Pixmap snapshot_pm = None;  /* 启动期根窗快照（_XROOTPMAP_ID 缺失时的壁纸来源） */

static int damage_event = -1, shape_event = -1, randr_event = -1;
static int damage_error, fixes_error, render_error;   /* 各扩展的错误码基址（用于静默过滤扩展错误） */
static Atom pmap_atom, serial_atom, repair_atom, cm_atom, kwm_running_atom;
static int kwm_gone;            /* kwm 的在位标记 KWM_RUNNING 已被删除（宽限期内可能重新出现） */
static time_t kwm_gone_at;      /* 删除时刻，用于宽限计时 */
static Window cm_win;              /* 持有 _NET_WM_CM_S<n> 选择权的 InputOnly 窗 */
static int got_signal;
static int verbose;

/* ┌─ What : 截断到屏幕范围内的矩形并入待绘区
 * │ Why  : 区域运算全部用 Xlib 客户端 Region——求交/判空零往返；只有「取窗口
 * │        损伤区」和「取异形窗形状」必须问服务器。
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

static win *find_win(Window id)
{
    win *w;
    for (w = list; w; w = w->next)
        if (w->id == id) return w;
    return NULL;
}

/* ┌─ What : 读取窗口当前几何与形状状态
 * │ Why  : XGetWindowAttributes 的 x,y 是含边框的外角坐标；Render 合成与
 * │        XFixesCreateRegionFromWindow 都以可绘制区（边框以内）为原点。映射
 * │        之前窗口可以任意改几何/形状而不产生本进程关心的事件，故映射时重读。 */
static void refresh_win(win *w)
{
    XWindowAttributes a;
    if (!XGetWindowAttributes(dpy, w->id, &a)) return;
    w->x = a.x + a.border_width;
    w->y = a.y + a.border_width;
    w->w = a.width;
    w->h = a.height;
    if (shape_event >= 0) {
        int bs, cs, sx, sy;
        unsigned int sw, sh, cw, ch;
        if (XShapeQueryExtents(dpy, w->id, &bs, &sx, &sy, &sw, &sh, &cs, &sx, &sy, &cw, &ch)
            && w->shaped != (bs ? 1 : 0)) {
            w->shaped = bs ? 1 : 0;
            if (w->breg) { XDestroyRegion(w->breg); w->breg = NULL; }
        }
    }
}

/* 释放窗口的图片/损伤对象与结构体本体（不动链表） */
static void free_win(win *w)
{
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
    w->has_alpha = fmt->direct.alphaMask != 0;
    pa.subwindow_mode = IncludeInferiors;
    w->pic = XRenderCreatePicture(dpy, id, fmt, CPSubwindowMode, &pa);
    w->dmg = XDamageCreate(dpy, id, XDamageReportBoundingBox);
    if (shape_event >= 0) XShapeSelectInput(dpy, id, ShapeNotifyMask);
    refresh_win(w);
    w->lx = w->x; w->ly = w->y; w->lw = w->w; w->lh = w->h;
    w->next = list;            /* 先挂上，Z 序由 restack 统一排 */
    list = w;
    return w;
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

/* ┌─ What : 按 XQueryTree 的真实层序重排 Z 序链表
 * │ Why  : 升/降/映射都会改变层序；链表顺序就是合成顺序，必须与服务器一致。
 * │ How  : 伪代码：
 *   1. 全部成员清 seen
 *   2. 按树序（首=最底）扫描：已跟踪者摘链后依次接成新链
 *   3. 旧链上剩下的（已不在根窗子窗树中：被 reparent 走或已销毁而事件未到）
 *      → 让位重绘并释放；list 指向新链 */
static void restack(void)
{
    Window rret, pret, *kids = NULL;
    unsigned int n = 0, i;
    win *head = NULL, *tail = NULL, *w, *next;

    for (w = list; w; w = w->next) w->seen = 0;
    if (XQueryTree(dpy, root, &rret, &pret, &kids, &n) && kids) {
        for (i = 0; i < n; i++) {
            win **pw;
            w = find_win(kids[i]);
            if (!w) continue;
            w->seen = 1;
            for (pw = &list; *pw && *pw != w; pw = &(*pw)->next);
            *pw = w->next;                     /* 摘链 */
            w->next = NULL;
            if (tail) tail->next = w; else head = w;
            tail = w;
        }
        XFree(kids);
    }
    w = list;
    list = head;
    while (w) {
        next = w->next;
        expose_last(w);
        free_win(w);
        w = next;
    }
}

/* ┌─ What : 窗口的屏幕坐标边界区域（含形状）
 * │ How  : 伪代码：
 *   非异形窗 → 单矩形区域
 *   异形窗  → 缓存 breg 为空则向服务器取一次边界形状（一次往返），转成客户端
 *             区域缓存；每次调用拷贝一份并平移到当前屏幕位置
 * │ 返回新建 Region，调用方负责 XDestroyRegion */
static Region win_region(win *w)
{
    Region r;
    XRectangle rect;
    if (!w->shaped) {
        rect.x = (short) w->x; rect.y = (short) w->y;
        rect.width = (unsigned short) w->w; rect.height = (unsigned short) w->h;
        r = XCreateRegion();
        XUnionRectWithRegion(&rect, r, r);
        return r;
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
    r = XCreateRegion();
    XUnionRegion(w->breg, w->breg, r);
    XOffsetRegion(r, w->x, w->y);
    return r;
}

/* ┌─ What : 用像素图 pm 建立壁纸 Render 图片（替换旧图）
 * │ How  : 图片带 RepeatNormal：源图小于绘制区时按瓦片平铺。瓦片锚点在 paint()
 * │        里按屏幕原点对齐（取模偏移），与 X11 根背景平铺语义一致。像素图本身
 * │        归属 kbgndwm 等设置者；Render 图片对像素图持引用，设置者随后释放旧图
 * │        也不会让本图片悬垂。 */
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

/* ┌─ What : 合成一帧——把 pending 区域按「壁纸 + Z 序窗口」画到覆盖窗
 * │ When : 事件批次处理完且 pending 非空
 * │ How  : 伪代码：
 *   1. pending 为空 → 直接返回；否则取走 pending（清空）为本次 region
 *   2. 各窗损伤区取出（XDamageSubtract：parts=当前损伤，同时清空损伤）并平移并入
 *   3. region 的包围盒为 Render 合成的目标矩形；精确裁剪交给图片 clip
 *   4. 画壁纸：源起点取屏幕坐标对瓦片尺寸的模，保证瓦片格与屏幕原点对齐
 *   5. 自底向上逐窗：边界形状区 ∩ region；空则跳过；裁剪后合成；记下上屏范围
 *   6. 无壁纸图（启动期连快照也没有）→ 仅画窗口，根背景保持像素存储原样 */
static void paint(void)
{
    Region region;
    win *w;
    XRectangle box;

    if (tile_dirty) {
        tile_dirty = 0;
        reload_tile();
    }
    /* 各窗损伤并入 pending（顺序先于取走，保证本帧不丢） */
    for (w = list; w; w = w->next) {
        XserverRegion parts;
        XRectangle *rects;
        int n = 0, i;
        if (!w->mapped || !w->damaged) continue;
        parts = XFixesCreateRegion(dpy, NULL, 0);
        XDamageSubtract(dpy, w->dmg, None, parts);
        w->damaged = 0;
        rects = XFixesFetchRegion(dpy, parts, &n);
        if (rects) {
            for (i = 0; i < n; i++) {
                XRectangle r = rects[i];
                r.x = (short) (r.x + w->x);
                r.y = (short) (r.y + w->y);
                XUnionRectWithRegion(&r, pending, pending);
            }
            XFree(rects);
        }
        XFixesDestroyRegion(dpy, parts);
    }
    if (XEmptyRegion(pending)) {
        XFlush(dpy);
        return;
    }
    region = XCreateRegion();
    XUnionRegion(pending, pending, region);
    XSubtractRegion(pending, pending, pending);      /* 清空 pending */
    XClipBox(region, &box);

    XRenderSetPictureClipRegion(dpy, cow_pic, region);
    if (tile_pic) {
        int sx = box.x % tile_w, sy = box.y % tile_h;
        if (sx < 0) sx += tile_w;
        if (sy < 0) sy += tile_h;
        XRenderComposite(dpy, PictOpSrc, tile_pic, None, cow_pic,
                         sx, sy, 0, 0, box.x, box.y, box.width, box.height);
    }
    for (w = list; w; w = w->next) {
        Region wr;
        if (!w->mapped || !w->pic || w->w <= 0 || w->h <= 0) continue;
        wr = win_region(w);
        XIntersectRegion(wr, region, wr);
        if (XEmptyRegion(wr)) {
            XDestroyRegion(wr);
            continue;
        }
        XRenderSetPictureClipRegion(dpy, cow_pic, wr);
        XDestroyRegion(wr);
        XRenderComposite(dpy, w->has_alpha ? PictOpOver : PictOpSrc,
                         w->pic, None, cow_pic, 0, 0, 0, 0, w->x, w->y, w->w, w->h);
        w->lx = w->x; w->ly = w->y; w->lw = w->w; w->lh = w->h;
    }
    XDestroyRegion(region);
    XFlush(dpy);
}

static void handle_event(XEvent *ev)
{
    int type = ev->type;
    win *w;

    if (damage_event >= 0 && type == damage_event + XDamageNotify) {
        w = find_win(((XDamageNotifyEvent *) ev)->drawable);
        if (w) w->damaged = 1;
        return;
    }
    if (shape_event >= 0 && type == shape_event + ShapeNotify) {
        XShapeEvent *se = (XShapeEvent *) ev;
        w = find_win(se->window);
        if (w) {
            if (w->mapped) expose_last(w);
            w->shaped = se->shaped ? 1 : 0;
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
        if (ev->xmap.window == cow) break;
        w = find_win(ev->xmap.window);
        if (!w) w = add_win(ev->xmap.window);
        if (w) {
            refresh_win(w);
            w->mapped = 1;
            add_rect(w->x, w->y, w->w, w->h);
            w->lx = w->x; w->ly = w->y; w->lw = w->w; w->lh = w->h;
            restack();
        }
        break;
    case UnmapNotify:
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
        if (ev->xconfigure.window == root) {
            if (ev->xconfigure.width != root_w || ev->xconfigure.height != root_h)
                screen_changed();
            break;
        }
        w = find_win(ev->xconfigure.window);
        if (w) {
            int size_changed;
            if (w->mapped) expose_last(w);
            w->x = ev->xconfigure.x + ev->xconfigure.border_width;
            w->y = ev->xconfigure.y + ev->xconfigure.border_width;
            w->w = ev->xconfigure.width;
            w->h = ev->xconfigure.height;
            size_changed = (w->lx != w->x || w->ly != w->y || w->lw != w->w || w->lh != w->h);
            if (w->mapped && size_changed) add_rect(w->x, w->y, w->w, w->h);
            w->lx = w->x; w->ly = w->y; w->lw = w->w; w->lh = w->h;
            restack();
        }
        break;
    case CirculateNotify:
        restack();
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
                    add_rect(w->x, w->y, w->w, w->h);
                    w->lx = w->x; w->ly = w->y; w->lw = w->w; w->lh = w->h;
                }
                restack();
            }
        } else if (w) {
            forget_win(w->id);
        }
        break;
    case DestroyNotify:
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

int main(int argc, char **argv)
{
    int ev, er, maj, min;
    XWindowAttributes a;
    XRenderPictureAttributes pa;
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
        for (waited = 0; waited < 150 && !kwm_is_running(); waited++)
            usleep(200 * 1000);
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
    pending = XCreateRegion();
    reload_tile();

    /* 纳入现存窗口 */
    if (XQueryTree(dpy, root, &rret, &pret, &kids, &nkids) && kids) {
        for (i = 0; i < nkids; i++) {
            win *w;
            if (kids[i] == cow) continue;
            w = add_win(kids[i]);
            if (w) {
                XWindowAttributes wa;
                if (XGetWindowAttributes(dpy, kids[i], &wa) && wa.map_state == IsViewable) {
                    w->mapped = 1;
                    w->lx = w->x; w->ly = w->y; w->lw = w->w; w->lh = w->h;
                }
            }
        }
        XFree(kids);
    }
    restack();

    XSelectInput(dpy, cow, ExposureMask);
    if (randr_event >= 0) XRRSelectInput(dpy, root, RRScreenChangeNotifyMask);

    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);

    full_repaint();
    paint();
    if (verbose) fprintf(stderr, "kcompmgr: 合成已启动（屏幕 %dx%d，壁纸瓦片 %dx%d）\n",
                         root_w, root_h, tile_w, tile_h);

    while (!got_signal) {
        fd_set fds;
        int fd = ConnectionNumber(dpy);
        struct timeval tv, *ptv = NULL;
        while (XPending(dpy) > 0) {
            XEvent ev2;
            XNextEvent(dpy, &ev2);
            handle_event(&ev2);
        }
        paint();
        if (got_signal) break;
        /* kwm 退出后给 3 秒宽限（kwm 自重启会在这之内重新挂出标记）再收场退出：
         * 退出码 0 → startkde 的守护循环不再拉起；合成器一走，服务器自动撤销
         * 重定向，画面回到经典模式（登录管理器/下一个会话不受残留合成器影响） */
        if (kwm_gone && time(NULL) - kwm_gone_at >= 3) {
            if (verbose) fprintf(stderr, "kcompmgr: kwm 已退出，合成器随之退出\n");
            break;
        }
        XFlush(dpy);
        FD_ZERO(&fds);
        FD_SET(fd, &fds);
        if (kwm_gone) {
            tv.tv_sec = 1;
            tv.tv_usec = 0;
            ptv = &tv;
        }
        if (select(fd + 1, &fds, NULL, NULL, ptv) < 0 && errno != EINTR) {
            fprintf(stderr, "kcompmgr: select 失败（%s），退出\n", strerror(errno));
            break;
        }
    }

    /* 收尾：释放选择权并撤销重定向。服务器随即把窗口画回屏幕（经典模式）。 */
    XSetSelectionOwner(dpy, cm_atom, None, CurrentTime);
    XRenderFreePicture(dpy, cow_pic);
    XCompositeReleaseOverlayWindow(dpy, root);
    XCompositeUnredirectSubwindows(dpy, root, CompositeRedirectAutomatic);
    XSync(dpy, False);
    if (verbose) fprintf(stderr, "kcompmgr: 已退出\n");
    return 0;
}
