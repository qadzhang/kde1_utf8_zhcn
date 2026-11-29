/*
 * snitray.cpp -- StatusNotifierItem 托盘 host + watcher 实现（总体设计见 snitray.h 头注释）
 *
 *   Written with GLM-5.3 (Z.ai) for the KDE1 Revival Project
 *
 * 规范依据（2026-11 核对）：
 *   - StatusNotifierWatcher：https://www.freedesktop.org/wiki/Specifications/StatusNotifierItem/StatusNotifierWatcher/
 *     RegisterStatusNotifierItem(s) / RegisterStatusNotifierHost(s)；
 *     属性 IsStatusNotifierHostRegistered(b) / ProtocolVersion(i) / RegisteredStatusNotifierItems(as)；
 *     信号 StatusNotifierItemRegistered(s) / StatusNotifierItemUnregistered(s) / StatusNotifierHostRegistered()
 *   - StatusNotifierItem（org.kde.StatusNotifierItem 与 org.freedesktop.StatusNotifierItem 同名接口）：
 *     属性 Category Id Title Status WindowId IconName IconThemePath IconPixmap(a(iiay)) OverlayIconName
 *     OverlayIconPixmap AttentionIconName AttentionIconThemePath AttentionIconPixmap ToolTip((sa(iiay)ss))
 *     ItemIsMenu(b) Menu(o)；方法 Activate(ii) SecondaryActivate(ii) Scroll(is) ContextMenu(ii)；
 *     信号 NewTitle NewIcon NewAttentionIcon NewOverlayIcon NewToolTip NewStatus(s) NewIconThemePath(s)
 *   - dbusmenu（com.canonical.dbusmenu；KDE 变体 org.kde.dbusmenu 同名方法）：
 *     GetLayout(i parent, i depth, as props) → (u revision, (ia{sv}av) layout)；AboutToShow(i) → (b)；
 *     Event(i id, s eventId, v data, u timestamp)；信号 ItemsPropertiesUpdated(a(ia{sv})a(ia{sv}))
 *     LayoutUpdated(u revision, i parent) ItemActivationRequested(i id, u timestamp)
 *
 * 伪代码（DBus 事件循环——不再有 100ms 轮询）：
 *   QSocketNotifier(dbus fd) 触发 → slotDispatch：
 *     1. 先把上次读进来的队列排空（dbus_connection_dispatch 直到 COMPLETE）
 *     2. dbus_connection_read_write(conn, 0)：非阻塞地读一段、顺便写出排队消息
 *     3. 再把新读进来的队列排空
 *     4. 若派发期间又排了 outgoing 消息（过滤器内不能 flush），此时 flush
 *   libdbus 一次 read 可能吞进多条消息，fd 不再可读而队列里还有——步骤 3 就是为此。
 *   低频兜底定时器（slotSweep，2 秒）不参与派发，只清扫超时的待处理调用：libdbus 的
 *   dbus_connection_send 不自带超时，一个无应答的指示器若不清扫会永远卡在 inflight 状态。
 */
/* [KDE1 Revival 2026] TQt3 头必须先于 X11/Xlib.h 解析——X11 的宏（Bool/Status/None/Unsorted
   等 X.h 宏）会击穿 TQt3 枚举（项目既有约定，见 CHANGELOG 2026-08-30「X11 宏污染连锁根治」） */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)

#include <ntqfile.h>
#include <ntqdir.h>
#include <ntqstringlist.h>
#include <ntqvaluelist.h>
#include <ntqmap.h>
#include <ntqsocketnotifier.h>
#include <ntqwidget.h>
#include <ntqpixmap.h>
#include <ntqimage.h>
#include <ntqpainter.h>
#include <ntqpopupmenu.h>
#include <ntqpoint.h>
#include <ntqrect.h>
#include <ntqsize.h>
#include <ntqtooltip.h>
#include <ntqframe.h>
#include <ntqdatetime.h>
#include <ntqtimer.h>
#include <ntqevent.h>
#include <ntqfontmetrics.h>
#include <ntqdesktopwidget.h>
#include <ntqwindowdefs.h>
#include <ntqtl.h>
#include <kapp.h>

#include "snitray.h"

#include <X11/Xlib.h>
#include <X11/Xatom.h>

#include <dbus/dbus.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/time.h>

/* ───────────────────────── 常量与小工具 ───────────────────────── */

/* 排障用：KDE1_SNI_TRACE=1 时把注册 / 属性请求 / 应答路由打到 stderr（session.log），缺省静默 */
static bool sni_trace_enabled()
{
    static int cached = -1;
    if (cached < 0) {
        const char *e = getenv("KDE1_SNI_TRACE");
        cached = (e && *e && strcmp(e, "0")) ? 1 : 0;
    }
    return cached == 1;
}
#define SNI_TRACE(...) do { if (sni_trace_enabled()) { tqWarning(__VA_ARGS__); } } while (0)


#define SNI_PENDING_TIMEOUT_MS 5000   /* 异步调用无应答即视为失败 */
#define SNI_MAX_ATTEMPTS       3      /* 同一属性组连续失败这么多次就不再自动重试 */
#define SNI_MENU_MAX_DEPTH     5      /* dbusmenu 树递归深度上限（防环） */
#define SNI_ICON_PRESCALE      64     /* 像素图预缩上限：远大于格子尺寸即可 */

static const char *const sni_watcher_ifaces[2] = {
    "org.kde.StatusNotifierWatcher", "org.freedesktop.StatusNotifierWatcher"
};

/* 属性表：名字 → 所属分组。逐项 Get 的回退路径与 PropertiesChanged 的失效处理都按它分派 */
static const struct SNIPropDef { const char *name; int group; } sni_props[] = {
    { "Category", SNI_GRP_BASIC }, { "Id", SNI_GRP_BASIC }, { "Title", SNI_GRP_BASIC },
    { "Status", SNI_GRP_BASIC }, { "WindowId", SNI_GRP_BASIC }, { "ItemIsMenu", SNI_GRP_BASIC },
    { "IconName", SNI_GRP_ICON }, { "IconThemePath", SNI_GRP_ICON }, { "IconPixmap", SNI_GRP_ICON },
    { "OverlayIconName", SNI_GRP_OVERLAY }, { "OverlayIconPixmap", SNI_GRP_OVERLAY },
    { "AttentionIconName", SNI_GRP_ATTENTION }, { "AttentionIconThemePath", SNI_GRP_ATTENTION },
    { "AttentionIconPixmap", SNI_GRP_ATTENTION },
    { "ToolTip", SNI_GRP_TOOLTIP }, { "Menu", SNI_GRP_MENU }, { "XAyatanaLabel", SNI_GRP_LABEL },
    { 0, 0 }
};
#define SNI_NPROPS ((int)(sizeof(sni_props) / sizeof(sni_props[0])) - 1)

static int sni_group_index(int group)
{
    if (group & SNI_GRP_BASIC) return 0;
    if (group & SNI_GRP_ICON) return 1;
    if (group & SNI_GRP_OVERLAY) return 2;
    if (group & SNI_GRP_ATTENTION) return 3;
    if (group & SNI_GRP_TOOLTIP) return 4;
    if (group & SNI_GRP_MENU) return 5;
    return 6;
}

/* 单调毫秒（实为墙钟；只需相对值） */
static long sni_now_ms()
{
    struct timeval tv;
    gettimeofday(&tv, 0);
    return (long)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

/* 工具提示富文本转义 */
static TQString sni_escape(const TQString &s)
{
    TQString r = s;
    r.replace(TQString("&"), TQString("&amp;"));
    r.replace(TQString("<"), TQString("&lt;"));
    r.replace(TQString(">"), TQString("&gt;"));
    return r;
}

/* 错误应答是否为「接口/方法/对象不存在」——用于 com.canonical → org.kde 的接口名切换 */
static bool sni_is_unknown_member_error(DBusMessage *m)
{
    const char *n = dbus_message_get_error_name(m);
    return n && (!strcmp(n, "org.freedesktop.DBus.Error.UnknownMethod") ||
                 !strcmp(n, "org.freedesktop.DBus.Error.UnknownInterface") ||
                 !strcmp(n, "org.freedesktop.DBus.Error.UnknownObject"));
}

/* ─────────────── DBus 迭代器取值：一律先校验类型 ─────────────── */
static bool sni_iter_string(DBusMessageIter *v, TQString &out)
{
    if (dbus_message_iter_get_arg_type(v) != DBUS_TYPE_STRING)
        return false;
    const char *s = 0;
    dbus_message_iter_get_basic(v, &s);
    out = TQString::fromUtf8(s ? s : "");
    return true;
}
static bool sni_iter_path(DBusMessageIter *v, TQString &out)
{
    if (dbus_message_iter_get_arg_type(v) != DBUS_TYPE_OBJECT_PATH)
        return false;
    const char *s = 0;
    dbus_message_iter_get_basic(v, &s);
    out = TQString::fromUtf8(s ? s : "");
    return true;
}
static bool sni_iter_int32(DBusMessageIter *v, int &out)
{
    if (dbus_message_iter_get_arg_type(v) != DBUS_TYPE_INT32)
        return false;
    dbus_int32_t x = 0;
    dbus_message_iter_get_basic(v, &x);
    out = (int)x;
    return true;
}
static bool sni_iter_uint32(DBusMessageIter *v, dbus_uint32_t &out)
{
    if (dbus_message_iter_get_arg_type(v) != DBUS_TYPE_UINT32)
        return false;
    dbus_uint32_t x = 0;
    dbus_message_iter_get_basic(v, &x);
    out = x;
    return true;
}
static bool sni_iter_bool(DBusMessageIter *v, bool &out)
{
    if (dbus_message_iter_get_arg_type(v) != DBUS_TYPE_BOOLEAN)
        return false;
    dbus_bool_t x = FALSE;
    dbus_message_iter_get_basic(v, &x);
    out = (x != FALSE);
    return true;
}

/* ┌─ What : 大端 ARGB32 字节流 → 32 位带 alpha 的 TQImage，并按整数倍盒式预缩到不超过 maxDim
// │  Why  : Electron 应用只给一张 1024x1024 的像素图；直接 smoothScale 一百万像素要几十毫秒，
// │        先按整数倍做盒式平均把数据量降两个数量级，再交给 smoothScale 收尾——1024→24 全程
// │        远低于 50ms。按「预乘 alpha」求平均是为了不让全透明像素的 RGB 残值在边缘染出黑边
// │  Who  : sni_read_pixmap_array（IconPixmap/Overlay/Attention/ToolTip 像素图解析）
// │  When : 属性应答到达时（每张图一次）
// │  Where: 本文件
// │  How  : 伪代码——
// │          f = min(w,h) / maxDim（整数，≥1）
// │          对输出每个像素 (x,y)：f==1 → 直接拷贝 (A,R,G,B)；否则对其对应的 f×f 块
// │          累加 A 与 R*A、G*A、B*A → 平均 → 除以平均 alpha 还原直通 alpha */
static TQImage sni_argb_to_image(const unsigned char *argb, int w, int h, int maxDim)
{
    int m = w < h ? w : h;
    int f = (m > maxDim) ? (m / maxDim) : 1;
    if (f < 1) f = 1;
    int ow = w / f, oh = h / f;
    if (ow < 1 || oh < 1)
        return TQImage();
    TQImage img(ow, oh, 32);
    img.setAlphaBuffer(true);
    long n = (long)f * f;
    for (int y = 0; y < oh; y++) {
        unsigned int *dst = (unsigned int *)img.scanLine(y);
        for (int x = 0; x < ow; x++) {
            if (f == 1) {
                const unsigned char *s = argb + ((long)y * w + x) * 4;
                dst[x] = ((unsigned)s[0] << 24) | ((unsigned)s[1] << 16) |
                         ((unsigned)s[2] << 8) | (unsigned)s[3];
            } else {
                unsigned long sa = 0, sr = 0, sg = 0, sb = 0;
                for (int yy = 0; yy < f; yy++) {
                    const unsigned char *s = argb + (((long)(y * f + yy)) * w + (long)x * f) * 4;
                    for (int xx = 0; xx < f; xx++, s += 4) {
                        unsigned a = s[0];
                        sa += a;
                        sr += (unsigned long)s[1] * a;
                        sg += (unsigned long)s[2] * a;
                        sb += (unsigned long)s[3] * a;
                    }
                }
                unsigned a = (unsigned)(sa / n);
                unsigned r = a ? (unsigned)((sr / n) / a) : 0;
                unsigned g = a ? (unsigned)((sg / n) / a) : 0;
                unsigned b = a ? (unsigned)((sb / n) / a) : 0;
                dst[x] = (a << 24) | (r << 16) | (g << 8) | b;
            }
        }
    }
    return img;
}

/* ┌─ What : 解析 a(iiay)，挑一张最合适的转成 TQImage
// │  Why  : 规范允许给多张尺寸备选；面板格子固定，取高度最接近格子（优先不小于）的一张
// │        失真最小；全都比格子小则取最大的一张
// │  Who  : applyProperty（IconPixmap / OverlayIconPixmap / AttentionIconPixmap）、ToolTip 解析
// │  When : 属性应答到达
// │  Where: 本文件
// │  How  : 伪代码——
// │          对数组每个结构 (w, h, bytes)：
// │            w,h 必须在 1..4096；字节数必须恰为 w*h*4；不合法的跳过
// │            字节经 dbus_message_iter_get_fixed_array 成块取出（不逐字节迭代）
// │            评分：h ≥ target → 100000-(h-target)；否则 -(target-h)；取最高分（同分取面积大）
// │          胜出者预缩后返回；一张都没有 → 返回空图 */
static bool sni_read_pixmap_array(DBusMessageIter *arr, int target, TQImage &out)
{
    if (dbus_message_iter_get_arg_type(arr) != DBUS_TYPE_ARRAY ||
        dbus_message_iter_get_element_type(arr) != DBUS_TYPE_STRUCT)
        return false;
    DBusMessageIter st;
    dbus_message_iter_recurse(arr, &st);
    bool have = false;
    long bestScore = 0;
    int bestArea = 0;
    TQImage best;
    int count = 0;
    while (dbus_message_iter_get_arg_type(&st) == DBUS_TYPE_STRUCT && count < 64) {
        DBusMessageIter f;
        dbus_message_iter_recurse(&st, &f);
        int w = 0, h = 0;
        bool ok = sni_iter_int32(&f, w);
        if (ok && dbus_message_iter_next(&f))
            ok = sni_iter_int32(&f, h);
        if (ok && dbus_message_iter_next(&f) &&
            dbus_message_iter_get_arg_type(&f) == DBUS_TYPE_ARRAY &&
            dbus_message_iter_get_element_type(&f) == DBUS_TYPE_BYTE &&
            w >= 1 && h >= 1 && w <= 4096 && h <= 4096) {
            DBusMessageIter bytes;
            dbus_message_iter_recurse(&f, &bytes);
            const unsigned char *data = 0;
            int n = 0;
            dbus_message_iter_get_fixed_array(&bytes, (void *)&data, &n);
            long need = (long)w * h * 4;
            if (data && (long)n == need) {
                long score = (h >= target) ? (100000L - (h - target)) : -(long)(target - h);
                int area = w * h;
                if (!have || score > bestScore || (score == bestScore && area > bestArea)) {
                    TQImage img = sni_argb_to_image(data, w, h, SNI_ICON_PRESCALE);
                    if (!img.isNull()) {
                        best = img;
                        bestScore = score;
                        bestArea = area;
                        have = true;
                    }
                }
            }
        }
        dbus_message_iter_next(&st);
        count++;
    }
    if (have)
        out = best;
    return have;
}

/* ─────────────── 按名取图：IconThemePath 优先，再走 XDG 图标主题 ─────────────── */

static bool sniNameIsSymbolic(const char *name);
static void sniRecolorSymbolic(TQImage &img, const TQColor &fg);

/* 规范的 IconThemePath：条目自带一个目录，图标就是 <dir>/<IconName>（可带扩展名） */
static TQString sniFindIconInPath(const TQString &dir, const TQString &name)
{
    if (dir.isEmpty() || name.isEmpty())
        return TQString::null;
    static const char *const exts[] = { "", ".png", ".xpm", ".symbolic.png", 0 };
    for (int e = 0; exts[e]; e++) {
        TQString cand = dir + "/" + name + exts[e];
        if (TQFile::exists(cand) && !TQFileInfo(cand).isDir())
            return cand;
    }
    /* 目录下再探一层子目录（Electron/libappindicator 常把图标放在 <dir>/<size>/ 里） */
    TQDir d(dir);
    if (!d.exists())
        return TQString::null;
    const TQFileInfoList *fl = d.entryInfoList(TQDir::Dirs | TQDir::NoSymLinks);
    if (!fl)
        return TQString::null;
    for (TQFileInfoListIterator it(*fl); it.current(); ++it) {
        TQString sub = it.current()->fileName();
        if (sub == "." || sub == "..")
            continue;
        for (int e = 0; exts[e]; e++) {
            TQString cand = dir + "/" + sub + "/" + name + exts[e];
            if (TQFile::exists(cand)) {
                delete fl;
                return cand;
            }
        }
    }
    delete fl;
    return TQString::null;
}

/* ┌─ What : XDG 图标主题目录中按图标名查找图标文件（png/xpm）
// │  Why  : SNI item 的 IconPixmap 可能为空（fcitx5 以主题图标名工作），必须按 icon theme
// │        spec 在标准目录树中解析 IconName
// │  Who  : resolveIcons（按名取图）与 dbusmenu 菜单项图标
// │  When : 属性解析出非空 IconName 时；菜单项带 icon-name 时
// │  Where: 本文件；只读文件系统标准路径
// │  How  : 伪代码——
// │        1. 图标根：$HOME/.icons、/usr/share/icons、/usr/local/share/icons
// │        2. 主题顺序：hicolor（规范 fallback 主题）优先，其余主题按名字序
// │        3. 每主题遍历尺寸目录（NNxNN 命名，取最大），分类 apps→status→places→
// │           devices→actions，找 <name>.png / .xpm / .symbolic.png（svg 无法被
// │           TQt3 加载故跳过）
// │        4. "-symbolic" 后缀剥离重试一遍（symbolic 单色变体缺失时用普通版）
// │        5. /usr/share/pixmaps 兜底；全落空返回空串 */
static TQString sniFindIconInTheme(const TQString &themedir, const char *name)
{
    static const char *groups[] = { "apps", "status", "places", "devices", "actions", 0 };
    static const char *exts[] = { ".png", ".xpm", ".symbolic.png", 0 };
    TQDir td(themedir);
    if (!td.exists())
        return TQString::null;
    /* 尺寸目录取最大：收集 NNxNN 数字命名目录按尺寸排序 */
    TQValueList<int> sizes;
    for (unsigned int i = 0; i < td.count(); i++) {
        TQString sub = td[i];
        int w = sub.section('x', 0, 0).toInt();
        if (w > 0 && sub.section('x', 1, 1).toInt() == w)
            sizes.append(w);
    }
    qHeapSort(sizes);
    for (int s = sizes.size() - 1; s >= 0; s--) {
        TQString sizedir = themedir + "/" + TQString::number(sizes[s]) + "x" + TQString::number(sizes[s]);
        for (int g = 0; groups[g]; g++) {
            for (int e = 0; exts[e]; e++) {
                TQString cand = sizedir + "/" + groups[g] + "/" + name + exts[e];
                if (TQFile::exists(cand))
                    return cand;
            }
        }
    }
    return TQString::null;
}

static TQString sniFindIconFile(const char *name)
{
    if (!name || !*name)
        return TQString::null;
    TQStringList roots;
    const char *home = getenv("HOME");
    if (home && *home)
        roots.append(TQString(home) + "/.icons");
    roots.append("/usr/share/icons");
    roots.append("/usr/local/share/icons");

    /* 原名与剥 -symbolic 后缀两轮尝试 */
    TQStringList candidates;
    candidates.append(name);
    int sl = strlen(name);
    if (sl > 9 && !strcmp(name + sl - 9, "-symbolic"))
        candidates.append(TQString(name).left(sl - 9));

    for (TQStringList::Iterator ci = candidates.begin(); ci != candidates.end(); ++ci) {
        TQCString nb = (*ci).utf8();
        const char *n = nb.data();
        /* hicolor 优先，随后遍历其他主题（Tango/Numix 等发行版主题常带
           input-keyboard 等通用图标而 hicolor 反而没有） */
        for (TQStringList::Iterator ri = roots.begin(); ri != roots.end(); ++ri) {
            TQString r = sniFindIconInTheme(*ri + "/hicolor", n);
            if (!r.isNull())
                return r;
            TQDir iconroot(*ri);
            TQStringList themes = iconroot.entryList(TQDir::Dirs);
            themes.sort();
            for (TQStringList::Iterator ti = themes.begin(); ti != themes.end(); ++ti) {
                if (*ti == "." || *ti == ".." || *ti == "hicolor")
                    continue;
                r = sniFindIconInTheme(*ri + "/" + *ti, n);
                if (!r.isNull())
                    return r;
            }
        }
    }
    /* /usr/share/pixmaps 兜底 */
    static const char *const pmexts[] = { ".png", ".xpm", 0 };
    for (int e = 0; pmexts[e]; e++) {
        TQString cand = TQString("/usr/share/pixmaps/") + name + pmexts[e];
        if (TQFile::exists(cand))
            return cand;
    }
    return TQString::null;
}

/* ┌─ What : 按名取图：先查条目给的 IconThemePath，再走 XDG 图标主题；symbolic 单色图标按前景色重着色
// │  Why  : 现代 SNI 实现几乎都以主题图标名工作（fcitx5 的 IconName 即 input-keyboard-symbolic），
// │        其设计前提是宿主把它染成面板前景色；Electron/libappindicator 把图标文件放在
// │        IconThemePath 指向的目录里。原实现只认 <name>.png/.xpm，Adwaita 等主题的
// │        <name>.symbolic.png 永远找不到
// │  Who  : resolveIcons、menuAddNode（菜单项 icon-name）
// │  When : 属性里出现非空图标名
// │  Where: 本文件
// │  How  : 伪代码——
// │          file = IconThemePath 目录命中 ? 该文件 : sniFindIconFile(name)
// │          没命中 → 返回空图
// │          加载 → 非 32 位转 32 位 → 名字以 -symbolic 结尾（或文件名含 .symbolic.）→
// │            alpha 作蒙版整体染成 fg；否则原样（alpha 字节按真值保留） */
static TQImage sniLoadNamedIcon(const TQString &name, const TQString &themePath,
                                const TQColor &fg)
{
    TQString file = sniFindIconInPath(themePath, name);
    if (file.isNull())
        file = sniFindIconFile(name.utf8().data());
    if (file.isNull())
        return TQImage();
    TQImage img(file);
    if (img.isNull())
        return TQImage();
    if (img.depth() != 32)
        img = img.convertDepth(32);
    if (sniNameIsSymbolic(name.utf8().data())) {
        img.setAlphaBuffer(true);
        sniRecolorSymbolic(img, fg);
        return img;
    }
    /* 不看加载器给的 alpha 标志，直接看 alpha 字节的真值：有半透明/透明像素才算带 alpha，
       否则统一置满，免得合成时被当成透明 */
    bool hasAlpha = false;
    for (int y = 0; y < img.height() && !hasAlpha; y++) {
        const unsigned int *px = (const unsigned int *)img.scanLine(y);
        for (int x = 0; x < img.width(); x++) {
            if ((px[x] >> 24) != 0xff) {
                hasAlpha = true;
                break;
            }
        }
    }
    if (hasAlpha) {
        img.setAlphaBuffer(true);
    } else {
        img.setAlphaBuffer(false);
        for (int y = 0; y < img.height(); y++) {
            unsigned int *px = (unsigned int *)img.scanLine(y);
            for (int x = 0; x < img.width(); x++)
                px[x] |= 0xff000000u;
        }
    }
    return img;
}

/* ┌─ What : symbolic（单色）图标判定与按前景色重着色
// │  Why  : 现代应用的状态项大量使用 *-symbolic 单色图标（fcitx5 的 IconName 即
// │        input-keyboard-symbolic），其设计前提是"宿主把它染成与面板前景同色"——只带 alpha
// │        形状、本身没有配色。按规范补全：<name>.symbolic.png 纳入查找，命中后用 alpha 作
// │        蒙版、全部染成面板前景色，得到与现代托盘一致的清晰单色图标
// │  Who  : sniLoadNamedIcon（托盘项图标）与 dbusmenu 菜单项图标
// │  When : 按图标名加载出 TQImage 之后、交给缩放之前
// │  Where: kdebase/kpanel/snitray.cpp
// │  How  : 伪代码：名字以 -symbolic 结尾（或文件名含 .symbolic.）→ 是 symbolic；
// │          重着色：非 32 位先转 32 位 → 逐像素保留 alpha、RGB 换成前景色 */
static bool sniNameIsSymbolic(const char *name)
{
    if (!name)
        return false;
    TQString n = TQString::fromUtf8(name);
    return n.endsWith("-symbolic") || n.find(".symbolic.") >= 0;
}

static void sniRecolorSymbolic(TQImage &img, const TQColor &fg)
{
    if (img.depth() != 32)
        img = img.convertDepth(32);
    unsigned int fr = fg.red(), fgc = fg.green(), fb = fg.blue();
    for (int y = 0; y < img.height(); y++) {
        unsigned int *px = (unsigned int *)img.scanLine(y);
        for (int x = 0; x < img.width(); x++) {
            unsigned int a = (px[x] >> 24) & 0xff;
            if (!a)
                continue;
            px[x] = (a << 24) | (fr << 16) | (fgc << 8) | fb;
        }
    }
}

/* 把 src（带 alpha）按像素合成到不透明的 dst 上（左上角 x0,y0），透明处露出 dst（面板底色） */
static void sniComposite(const TQImage &src, TQImage &dst, int x0, int y0)
{
    for (int y = 0; y < src.height(); y++) {
        int dy = y0 + y;
        if (dy < 0 || dy >= dst.height())
            continue;
        const unsigned int *s = (const unsigned int *)src.scanLine(y);
        unsigned int *d = (unsigned int *)dst.scanLine(dy);
        for (int x = 0; x < src.width(); x++) {
            int dx = x0 + x;
            if (dx < 0 || dx >= dst.width())
                continue;
            unsigned int v = s[x];
            unsigned a = (v >> 24) & 0xff;
            if (!a)
                continue;
            if (a == 255) {
                d[dx] = 0xff000000u | (v & 0x00ffffffu);
            } else {
                unsigned dr = (d[dx] >> 16) & 0xff, dg = (d[dx] >> 8) & 0xff, db = d[dx] & 0xff;
                unsigned r = ((v >> 16) & 0xff), g = ((v >> 8) & 0xff), b = v & 0xff;
                r = (r * a + dr * (255 - a)) / 255;
                g = (g * a + dg * (255 - a)) / 255;
                b = (b * a + db * (255 - a)) / 255;
                d[dx] = 0xff000000u | (r << 16) | (g << 8) | b;
            }
        }
    }
}


/* ───────────────────────── 条目控件 / 溢出按钮 / 溢出面板 ─────────────────────────
 * 都是普通 TQt 子控件：鼠标、滚轮、工具提示走 TQt 自己的事件路径，不再有裸 X 窗口经
 * x11EventFilter 转发的那一套。 */

class SNIItemWidget : public TQWidget
{
public:
    SNIItemWidget(SNITray *t, SNIClient *c, TQWidget *parent, bool popup)
        : TQWidget(parent, "sni_item"), tray(t), item(c), inPopup(popup)
    {
        setBackgroundMode(NoBackground);   /* 整块由缓存位图覆盖，不需要 TQt 擦背景 */
        setFocusPolicy(NoFocus);
        /* 工具提示靠无按键的 MouseMove 唤醒（TQTipManager::eventFilter），子控件缺省没有
           mouse tracking 就永远收不到——必须开 */
        setMouseTracking(true);
    }
    bool isInPopup() const { return inPopup; }
protected:
    TQSize sizeHint() const
    {
        return TQSize(tray->itemExtent(item, tray->cellSize()), tray->cellSize());
    }
    void paintEvent(TQPaintEvent *)
    {
        TQPainter p(this);
        if (item->cache.isNull())
            p.fillRect(rect(), tray->dockArea->palette().active().background());
        else
            p.drawPixmap(0, 0, item->cache);
    }
    void mousePressEvent(TQMouseEvent *e)
    {
        int button = (e->button() == TQt::LeftButton) ? 1 : (e->button() == TQt::RightButton) ? 3 : 2;
        tray->itemClicked(item, button, mapToGlobal(e->pos()), inPopup);
    }
    void mouseReleaseEvent(TQMouseEvent *) {}
    void wheelEvent(TQWheelEvent *e)
    {
        tray->itemScrolled(item, e->delta(), e->orientation() == TQt::Vertical);
    }
private:
    SNITray *tray;
    SNIClient *item;
    bool inPopup;
};

class SNIOverflowButton : public TQWidget
{
public:
    SNIOverflowButton(SNITray *t, TQWidget *parent)
        : TQWidget(parent, "sni_overflow"), tray(t)
    {
        setBackgroundMode(NoBackground);
        setFocusPolicy(NoFocus);
        setMouseTracking(true);   /* 工具提示需要（见 SNIItemWidget） */
        /* 译法依据：KDE plasma-desktop zh_CN 同一串（系统托盘展开箭头的工具提示，
         * 上下文 @info:tooltip for expander arrow）——l10n.kde.org 术语词典 */
        TQToolTip::add(this, i18n("Show hidden icons"));
    }
protected:
    void paintEvent(TQPaintEvent *)
    {
        TQPainter p(this);
        TQColor bg = tray->dockArea->palette().active().background();
        p.fillRect(rect(), bg);
        TQColor fg = tray->dockArea->palette().active().text();
        p.setPen(fg);
        int cx = width() / 2, cy = height() / 2, r = width() / 4;
        if (r < 2) r = 2;
        if (tray->panelHorizontal) {
            /* 水平面板：向上的山形箭头（图标从面板里"翻出来"） */
            p.drawLine(cx - r, cy + r / 2, cx, cy - r / 2);
            p.drawLine(cx, cy - r / 2, cx + r, cy + r / 2);
        } else if (tray->panelAtBottomOrRight) {
            /* 右侧竖面板：箭头指向面板外（左） */
            p.drawLine(cx + r / 2, cy - r, cx - r / 2, cy);
            p.drawLine(cx - r / 2, cy, cx + r / 2, cy + r);
        } else {
            p.drawLine(cx - r / 2, cy - r, cx + r / 2, cy);
            p.drawLine(cx + r / 2, cy, cx - r / 2, cy + r);
        }
    }
    void mousePressEvent(TQMouseEvent *e)
    {
        if (e->button() == TQt::LeftButton)
            tray->showOverflow();
    }
private:
    SNITray *tray;
};

/* ┌─ What : 溢出弹出面板——WType_Popup 顶层窗，内含被挤出去的图标的代理控件
// │  Why  : 面板宽度有限，放不下的图标不能静默丢失（任务要求）；TQt3 对 WType_Popup
// │        窗口自动做 override-redirect + 指针/键盘抓取，与 TQPopupMenu 同一套机制，
// │        外点关闭则要自己做（抓取期间落在面板外的按下事件会送到本窗、坐标在 rect 之外）
// │  Who  : SNITray::showOverflow 创建；SNITray::closeOverflow 销毁
// │  When : 点击溢出按钮
// │  Where: 顶层窗（kpanel 进程内）
// │  How  : 伪代码：mousePressEvent 且 pos 不在 rect 内 → hide()；Esc → hide()；
// │          hide 后由 SNITray 延迟删除（deleteLater） */
class SNITrayOverflowPopup : public TQFrame
{
public:
    SNITrayOverflowPopup(SNITray *t)
        : TQFrame(0, "sni_overflow_popup", TQt::WType_Popup | TQt::WNoAutoErase), tray(t)
    {
        setFrameStyle(TQFrame::Panel | TQFrame::Raised);
        setLineWidth(1);
        setBackgroundColor(t->dockArea->palette().active().background());
    }
    void mousePressEvent(TQMouseEvent *e)
    {
        if (!rect().contains(e->pos()))
            hide();
    }
    void keyPressEvent(TQKeyEvent *e)
    {
        if (e->key() == TQt::Key_Escape)
            hide();
        else
            TQFrame::keyPressEvent(e);
    }
private:
    SNITray *tray;
};

/* ───────────────────────── SNIClient ───────────────────────── */

SNIClient::SNIClient()
    : windowId(0), itemIsMenu(false), propsLoaded(false), inflight(0), dirty(0),
      overflowed(false), cacheCell(0), lastExtent(-1), lastShown(false),
      menuIfaceKde(false), widget(0)
{
    status = "Active";   /* 规范缺省：未声明状态即按常规显示 */
    memset(attempts, 0, sizeof(attempts));
}

SNIClient::~SNIClient()
{
    if (widget) {
        TQToolTip::remove(widget);
        delete widget;
        widget = 0;
    }
}

/* ───────────────────────── dbusmenu 会话 ───────────────────────── */

/* 会话代号发生器：进程内单调递增、永不复用（0 保留给「不属于任何会话」）。
   Why  : 会话是堆对象，delete 后地址会被 malloc 复用——紧挨着 new 出来的新会话常常就落在旧地址上。
          待处理调用若只记指针，旧会话的应答就会按地址命中新会话（连点两次右键 → 菜单条目翻倍）。
          改记代号：旧代号的调用在会话销毁时一律作废，应答永远配不到别的会话头上 */
static long sni_menu_session_gen = 0;

struct SNIMenuSession {
    struct Node {
        TQPopupMenu *pop;       /* 本节点对应的弹出菜单 */
        int dbusId;             /* 对应 dbusmenu 条目 id */
        bool lazy;              /* children-display=submenu 但拉取时没有子项 */
        bool fetched;           /* 惰性节点：子项是否已拉取到 */
        bool fetching;          /* 惰性节点：是否正在拉取 */
        QMap<int, int> qtToDbus;   /* 本弹出菜单里：TQt 条目 id → dbusmenu id */
        QMap<int, int> dbusToQt;
    };
    SNIClient *item;
    TQString path;
    TQPoint pos;                /* 打开位置（根坐标） */
    TQPopupMenu *root;
    TQValueList<Node> nodes;
    QPtrList<TQPopupMenu> pops; /* 本会话创建的全部弹出菜单，会话销毁时一并删除 */
    bool shown;
    long createdMs;             /* 会话创建时刻：从未显示成功的会话由清扫定时器回收 */
    long gen;                   /* 会话代号（sni_menu_session_gen）：待处理调用的归属标识，不复用 */
    SNIMenuSession()
        : item(0), root(0), shown(false), createdMs(0), gen(++sni_menu_session_gen)
    {
        pops.setAutoDelete(true);
    }
    Node *nodeFor(TQPopupMenu *p)
    {
        for (TQValueList<Node>::Iterator it = nodes.begin(); it != nodes.end(); ++it)
            if ((*it).pop == p)
                return &*it;
        return 0;
    }
    Node *nodeByDbusId(int id)
    {
        for (TQValueList<Node>::Iterator it = nodes.begin(); it != nodes.end(); ++it)
            if ((*it).pop && (*it).dbusId == id)
                return &*it;
        return 0;
    }
    Node *nodeByItem(TQPopupMenu *parent, int qtId)
    {
        Node *pn = nodeFor(parent);
        if (!pn)
            return 0;
        if (!pn->qtToDbus.contains(qtId))
            return 0;
        return nodeByDbusId(pn->qtToDbus[qtId]);
    }
};

/* ───────────────────────── SNITray：构造 / 析构 / init ───────────────────────── */

SNITray::SNITray(TQWidget *da, QObject *parent)
  : QObject(parent), dockArea(da), conn(0), notifier(0), cell(24),
    panelHorizontal(true), panelAtBottomOrRight(true), inDispatch(false), flushPending(false),
    overBtn(0), overPopup(0)
{
    clients.setAutoDelete(true);
    menuSessions.setAutoDelete(true);
    if (dockArea) {
        overBtn = new SNIOverflowButton(this, dockArea);
        overBtn->hide();
        /* 测试定位用：溢出按钮窗口挂 _KDE1_SNI_OVERFLOW 属性 */
        Atom a = XInternAtom(tqt_xdisplay(), "_KDE1_SNI_OVERFLOW", False);
        XChangeProperty(tqt_xdisplay(), overBtn->winId(), a, XA_STRING, 8, PropModeReplace,
                        (const unsigned char *)"1", 1);
    }
}

SNITray::~SNITray()
{
    /* 析构顺序：先摘事件源（notifier/过滤器/派发状态回调）再放连接，避免总线末梢消息
       回调进入半析构对象；然后是顶层弹出物、条目控件、溢出按钮 */
    delete notifier;
    notifier = 0;
    if (conn) {
        dbus_connection_set_dispatch_status_function(conn, 0, 0, 0);
        dbus_connection_remove_filter(conn, messageFilter, this);
        dbus_connection_unref(conn);
        conn = 0;
    }
    closeOverflow();
    menuSessions.clear();
    clients.clear();
    delete overBtn;
    overBtn = 0;
}

/* 伪代码：
   1. dbus_bus_get(SESSION) → conn（失败：日志、返回假——面板照常运行，只是没有 SNI 托盘）
   2. 两个 watcher 总线名各请求一次（ALLOW_REPLACEMENT | REPLACE_EXISTING）；
      已被他人持有且不允许替换 → 记警告、照常服务本进程的对象
   3. 订阅：NameOwnerChanged、指示器接口全部信号、指示器的 PropertiesChanged、
      两个 dbusmenu 接口的信号
   4. add_filter、set_dispatch_status_function、QSocketNotifier(dbus fd)、2 秒清扫定时器
   5. 广播 StatusNotifierHostRegistered（两个接口各一次）并登记自己为 host */
bool SNITray::init()
{
    if (!conn && dockArea) {
        DBusError err;
        dbus_error_init(&err);
        conn = dbus_bus_get(DBUS_BUS_SESSION, &err);
        if (!conn) {
            tqWarning("kpanel SNI: cannot connect to session bus: %s", err.message);
            dbus_error_free(&err);
            return false;
        }
    }
    dbus_connection_set_exit_on_disconnect(conn, FALSE);

    for (int i = 0; i < 2; i++) {
        DBusError err;
        dbus_error_init(&err);
        /* 允许被替换：别的实现（如同时运行的另一个面板）可以接管 watcher 名 */
        int rc = dbus_bus_request_name(conn, sni_watcher_ifaces[i],
                                       DBUS_NAME_FLAG_ALLOW_REPLACEMENT | DBUS_NAME_FLAG_REPLACE_EXISTING,
                                       &err);
        if (rc == -1) {
            tqWarning("kpanel SNI: request %s failed: %s", sni_watcher_ifaces[i], err.message);
            dbus_error_free(&err);
            return false;
        }
        if (rc != DBUS_REQUEST_NAME_REPLY_PRIMARY_OWNER)
            tqWarning("kpanel SNI: %s already owned elsewhere (rc=%d); serving items registered directly",
                     sni_watcher_ifaces[i], rc);
        dbus_error_free(&err);
    }

    /* 订阅规则：每条都失败即记日志，不中断 */
    static const char *const rules[] = {
        "type='signal',sender='org.freedesktop.DBus',interface='org.freedesktop.DBus',member='NameOwnerChanged'",
        "type='signal',interface='org.kde.StatusNotifierItem'",
        "type='signal',interface='org.freedesktop.StatusNotifierItem'",
        "type='signal',interface='org.freedesktop.DBus.Properties',member='PropertiesChanged',"
        "arg0='org.kde.StatusNotifierItem'",
        "type='signal',interface='org.freedesktop.DBus.Properties',member='PropertiesChanged',"
        "arg0='org.freedesktop.StatusNotifierItem'",
        "type='signal',interface='com.canonical.dbusmenu'",
        "type='signal',interface='org.kde.dbusmenu'"
    };
    for (unsigned r = 0; r < sizeof(rules) / sizeof(rules[0]); r++) {
        DBusError err;
        dbus_error_init(&err);
        dbus_bus_add_match(conn, rules[r], &err);
        if (dbus_error_is_set(&err)) {
            tqWarning("kpanel SNI: add_match failed for %s: %s", rules[r], err.message);
            dbus_error_free(&err);
        }
    }

    dbus_connection_add_filter(conn, messageFilter, this, 0);
    dbus_connection_set_dispatch_status_function(conn, dispatchStatus, this, 0);

    /* DBus fd 挂进 TQt3 事件循环（QSocketNotifier 单独驱动；见文件头伪代码） */
    int fd = -1;
    if (dbus_connection_get_unix_fd(conn, &fd) && fd >= 0) {
        notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
        connect(notifier, SIGNAL(activated(int)), this, SLOT(slotDispatch()));
    } else {
        tqWarning("kpanel SNI: cannot obtain DBus fd; tray will not receive messages");
    }
    {
        /* 低频兜底（2 秒）：只清扫超时的待处理调用，不参与派发（见文件头说明） */
        TQTimer *sweep = new TQTimer(this);
        connect(sweep, SIGNAL(timeout()), this, SLOT(slotSweep()));
        sweep->start(2000);
    }

    /* 对象 /StatusNotifierWatcher 的方法由 messageFilter 的 method_call 分支处理 */

    /* 按 SNI 规范主动宣告 host 上线：先于 kpanel 启动、正在等待 host 出现的 item（如
       fcitx5）据此触发注册重试；同时 dbus_bus_request_name 引发的 NameOwnerChanged 也
       会被监听 watcher 总线名的 item 捕获——双通道保证晚启动的 host 不漏单 */
    hosts.append(TQString::fromUtf8(dbus_bus_get_unique_name(conn)));
    emitHostChange("StatusNotifierHostRegistered");
    scheduleFlush();
    tqWarning("kpanel SNI: watcher online (org.kde + org.freedesktop StatusNotifierWatcher)");
    return true;
}

/* 派发状态回调：libdbus 队列里还有消息而我们不在 slotDispatch 里时（理论上只在 read 之后、
   且 notifier 没能再次触发的情形），安排一次事件循环安全点的排空 */
void SNITray::dispatchStatus(DBusConnection *, DBusDispatchStatus status, void *ud)
{
    SNITray *self = (SNITray *)ud;
    if (status == DBUS_DISPATCH_DATA_REMAINS && !self->inDispatch)
        TQTimer::singleShot(0, self, SLOT(slotDispatch()));
}

void SNITray::slotDispatch()
{
    if (!conn)
        return;
    inDispatch = true;
    /* 1. 先排空上一次读进来的队列 */
    while (dbus_connection_get_dispatch_status(conn) == DBUS_DISPATCH_DATA_REMAINS)
        dbus_connection_dispatch(conn);
    /* 2. 非阻塞读（顺便写出排队消息）；返回 FALSE 即连接已断：停掉 notifier，
       以免 fd 恒可读把事件循环转成忙等 */
    if (!dbus_connection_read_write(conn, 0)) {
        inDispatch = false;
        if (notifier) {
            notifier->setEnabled(false);
            notifier = 0;
        }
        tqWarning("kpanel SNI: session bus disconnected; tray event source disabled");
        return;
    }
    /* 3. 再把新读进来的排空 */
    while (dbus_connection_get_dispatch_status(conn) == DBUS_DISPATCH_DATA_REMAINS)
        dbus_connection_dispatch(conn);
    inDispatch = false;
    /* 4. 过滤器栈里排进 outgoing 的消息此刻才能冲刷 */
    if (flushPending) {
        flushPending = false;
        dbus_connection_flush(conn);
    }
}

/* 过滤器栈内 flush 会与 dispatch 循环死锁，统一经 zero-timer 转移到事件循环 */
void SNITray::slotFlush()
{
    if (!conn)
        return;
    dbus_connection_flush(conn);
}

void SNITray::scheduleFlush()
{
    if (inDispatch) {
        flushPending = true;
        return;
    }
    TQTimer::singleShot(0, this, SLOT(slotFlush()));
}

/* 低频兜底：清扫超时的待处理调用。
 * Why  : dbus_connection_send 自带超时（libdbus 的 pending-call 超时）只在用 send_with_reply
 *        时才有；本实现自己按序号路由应答，就必须自己管超时——否则一个挂死的指示器会让
 *        该属性组永远处于 inflight，NewIcon 信号全部被并进 dirty 而不再重取。
 * How  : 伪代码：对每个待处理项：超时 → 摘除；若条目仍在：失败计数 +1；
 *        计数未达上限 → 该组标脏（propsArrived 会据此补取）；达上限 → 保持缺省值。
 *        菜单类调用超时 → 什么都不做（菜单保持未填充，用户下次再点）。 */
void SNITray::slotSweep()
{
    long now = sni_now_ms();
    TQValueList<SNIPending> expired;
    {
        QMap<dbus_uint32_t, SNIPending>::Iterator it = pendings.begin();
        while (it != pendings.end()) {
            SNIPending p = it.data();
            if (now - p.startedMs > SNI_PENDING_TIMEOUT_MS) {
                dbus_uint32_t key = it.key();
                ++it;
                pendings.remove(key);
                expired.append(p);
            } else {
                ++it;
            }
        }
    }
    for (TQValueList<SNIPending>::Iterator e = expired.begin(); e != expired.end(); ++e) {
        SNIPending &p = *e;
        if (p.item && clients.findRef(p.item) >= 0 && (p.what == SNI_PENDING_GETALL || p.what == SNI_PENDING_GET)) {
            tqWarning("kpanel SNI: property fetch timed out for %s (group %d)",
                      p.item->service.utf8().data(), p.group);
            p.item->attempts[sni_group_index(p.group)]++;
            if (p.item->attempts[sni_group_index(p.group)] < SNI_MAX_ATTEMPTS)
                p.item->dirty |= p.group;
            propsArrived(p.item, p.group, false);
        }
    }
    /* 从未显示成功（GetLayout 无应答）的菜单会话：10 秒后回收（经 destroyMenuSession：连同其待处理调用一起作废） */
    QPtrList<SNIMenuSession> dead;
    dead.setAutoDelete(false);
    for (SNIMenuSession *s = menuSessions.first(); s; s = menuSessions.next())
        if (!s->shown && s->createdMs && now - s->createdMs > 2 * SNI_PENDING_TIMEOUT_MS)
            dead.append(s);
    for (SNIMenuSession *s = dead.first(); s; s = dead.next())
        destroyMenuSession(s);
}

/* ───────────────────────── 消息过滤器：总入口 ───────────────────────── */

DBusHandlerResult SNITray::messageFilter(DBusConnection *, DBusMessage *m, void *user_data)
{
    return ((SNITray *)user_data)->handleMessage(m);
}

/* 伪代码：
   - method_call 到 /StatusNotifierWatcher（watcher 两接口 / Properties / Introspect）→ handleWatcherCall
   - method_return / error → handleReply（按 reply_serial 路由；找不到即丢弃）
   - signal → 按接口名分派：NameOwnerChanged / 指示器信号 / PropertiesChanged / dbusmenu 信号 */
DBusHandlerResult SNITray::handleMessage(DBusMessage *m)
{
    int type = dbus_message_get_type(m);
    const char *iface = dbus_message_get_interface(m);
    const char *member = dbus_message_get_member(m);
    if (type == DBUS_MESSAGE_TYPE_METHOD_CALL) {
        if (iface && (!strcmp(iface, sni_watcher_ifaces[0]) || !strcmp(iface, sni_watcher_ifaces[1]) ||
                      !strcmp(iface, "org.freedesktop.DBus.Properties") ||
                      !strcmp(iface, "org.freedesktop.DBus.Introspectable"))) {
            const char *path = dbus_message_get_path(m);
            if (path && !strcmp(path, "/StatusNotifierWatcher")) {
                handleWatcherCall(m);
                return DBUS_HANDLER_RESULT_HANDLED;
            }
        }
        return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
    }
    if (type == DBUS_MESSAGE_TYPE_METHOD_RETURN || type == DBUS_MESSAGE_TYPE_ERROR) {
        handleReply(m);
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (type == DBUS_MESSAGE_TYPE_SIGNAL && iface && member) {
        if (!strcmp(iface, "org.freedesktop.DBus") && !strcmp(member, "NameOwnerChanged"))
            handleNameOwnerChanged(m);
        else if (!strcmp(iface, "org.kde.StatusNotifierItem") || !strcmp(iface, "org.freedesktop.StatusNotifierItem"))
            handleItemSignal(m);
        else if (!strcmp(iface, "org.freedesktop.DBus.Properties") && !strcmp(member, "PropertiesChanged"))
            handlePropertiesChanged(m);
        else if (!strcmp(iface, "com.canonical.dbusmenu") || !strcmp(iface, "org.kde.dbusmenu"))
            handleMenuSignal(m);
        return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
    }
    return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
}

/* ───────────────────────── watcher：方法调用 ───────────────────────── */

static void sni_reply_empty(DBusConnection *c, DBusMessage *m)
{
    DBusMessage *r = dbus_message_new_method_return(m);
    if (r) {
        dbus_connection_send(c, r, 0);
        dbus_message_unref(r);
    }
}

static void sni_reply_error(DBusConnection *c, DBusMessage *m, const char *name, const char *text)
{
    DBusMessage *r = dbus_message_new_error(m, name, text);
    if (r) {
        dbus_connection_send(c, r, 0);
        dbus_message_unref(r);
    }
}

/* ┌─ What : 把 watcher 的一个属性的「值」作为 VARIANT 追加到 parent 迭代器
// │  Why  : Properties.Get 直接返回 VARIANT；GetAll / PropertiesChanged 要包进 {sv} 字典项——
// │        两者共用这一步，值只在一处组装
// │  Who  : sni_append_dict_prop、handleWatcherCall 的 Get 分支
// │  When : 应答属性读取 / 清单变化广播时
// │  How  : 伪代码：RegisteredStatusNotifierItems → as（每项 "服务名/对象路径"）；
// │          ProtocolVersion → i 0；IsStatusNotifierHostRegistered → b TRUE（本进程即 host） */
static void sni_append_prop_variant(DBusMessageIter *parent, const char *prop,
                                    QPtrList<SNIClient> &clients)
{
    DBusMessageIter val, sub;
    if (!strcmp(prop, "RegisteredStatusNotifierItems")) {
        if (!dbus_message_iter_open_container(parent, DBUS_TYPE_VARIANT,
                                              DBUS_TYPE_ARRAY_AS_STRING DBUS_TYPE_STRING_AS_STRING, &val))
            return;
        dbus_message_iter_open_container(&val, DBUS_TYPE_ARRAY, DBUS_TYPE_STRING_AS_STRING, &sub);
        for (SNIClient *cl = clients.first(); cl; cl = clients.next()) {
            TQCString key = (cl->service + cl->objectPath).utf8();
            const char *s = key.data();
            if (s && *s)
                dbus_message_iter_append_basic(&sub, DBUS_TYPE_STRING, &s);
        }
        dbus_message_iter_close_container(&val, &sub);
    } else if (!strcmp(prop, "ProtocolVersion")) {
        dbus_int32_t v = 0;
        dbus_message_iter_open_container(parent, DBUS_TYPE_VARIANT, DBUS_TYPE_INT32_AS_STRING, &val);
        dbus_message_iter_append_basic(&val, DBUS_TYPE_INT32, &v);
    } else {
        dbus_bool_t v = TRUE;
        dbus_message_iter_open_container(parent, DBUS_TYPE_VARIANT, DBUS_TYPE_BOOLEAN_AS_STRING, &val);
        dbus_message_iter_append_basic(&val, DBUS_TYPE_BOOLEAN, &v);
    }
    dbus_message_iter_close_container(parent, &val);
}

/* 把 watcher 的一个属性作为 {sv} 字典项追加到 a{sv} 数组迭代器 */
static void sni_append_dict_prop(DBusMessageIter *arr, const char *prop,
                                 QPtrList<SNIClient> &clients)
{
    DBusMessageIter ent;
    if (!dbus_message_iter_open_container(arr, DBUS_TYPE_DICT_ENTRY, 0, &ent))
        return;
    dbus_message_iter_append_basic(&ent, DBUS_TYPE_STRING, &prop);
    sni_append_prop_variant(&ent, prop, clients);
    dbus_message_iter_close_container(arr, &ent);
}

static bool sni_is_watcher_iface(const TQString &s)
{
    return s == sni_watcher_ifaces[0] || s == sni_watcher_ifaces[1];
}

/* 伪代码：
   - RegisterStatusNotifierItem(s)：参数三种形态——对象路径（服务名取发送者）、服务名
     （well-known 或唯一名，路径默认 /StatusNotifierItem）、「服务名/对象路径」
   - RegisterStatusNotifierHost(s)：登记 host，广播 StatusNotifierHostRegistered
   - UnregisterStatusNotifierItem(s)（非标准，保留兼容）：按名/按路径摘除
   - Properties.Get(ss)/GetAll(s)：IsStatusNotifierHostRegistered / ProtocolVersion /
     RegisteredStatusNotifierItems（两个 watcher 接口名都认）
   - Introspectable.Introspect：最小 XML（dbus-send / dbus-monitor 排查用） */
void SNITray::handleWatcherCall(DBusMessage *m)
{
    const char *iface = dbus_message_get_interface(m);
    const char *member = dbus_message_get_member(m);
    const char *sender = dbus_message_get_sender(m);
    if (!iface || !member)
        return;
    if (sni_is_watcher_iface(TQString::fromUtf8(iface))) {
        DBusMessageIter it;
        TQString arg;
        bool hasArg = dbus_message_iter_init(m, &it) && sni_iter_string(&it, arg);
        if (!strcmp(member, "RegisterStatusNotifierItem")) {
            if (hasArg)
                handleItemRegister(arg.utf8().data(), sender ? sender : "");
            sni_reply_empty(conn, m);
        } else if (!strcmp(member, "RegisterStatusNotifierHost")) {
            if (!hasArg || arg.isEmpty())
                arg = TQString::fromUtf8(sender);
            if (!arg.isEmpty() && !hosts.contains(arg)) {
                hosts.append(arg);
                emitHostChange("StatusNotifierHostRegistered");
            }
            sni_reply_empty(conn, m);
        } else if (!strcmp(member, "UnregisterStatusNotifierItem")) {
            if (hasArg)
                handleItemUnregister(arg);
            sni_reply_empty(conn, m);
        } else {
            sni_reply_error(conn, m, DBUS_ERROR_UNKNOWN_METHOD, member);
        }
        scheduleFlush();
        return;
    }
    if (!strcmp(iface, "org.freedesktop.DBus.Properties")) {
        DBusMessageIter it;
        TQString propIface, prop;
        bool ok = dbus_message_iter_init(m, &it) && sni_iter_string(&it, propIface);
        if (ok && !strcmp(member, "Get"))
            ok = dbus_message_iter_next(&it) && sni_iter_string(&it, prop);
        if (!ok || !sni_is_watcher_iface(propIface)) {
            sni_reply_error(conn, m, DBUS_ERROR_UNKNOWN_INTERFACE, "no such interface on this object");
        } else if (!strcmp(member, "GetAll")) {
            DBusMessage *r = dbus_message_new_method_return(m);
            DBusMessageIter rit, arr;
            dbus_message_iter_init_append(r, &rit);
            dbus_message_iter_open_container(&rit, DBUS_TYPE_ARRAY, "{sv}", &arr);
            sni_append_dict_prop(&arr, "IsStatusNotifierHostRegistered", clients);
            sni_append_dict_prop(&arr, "ProtocolVersion", clients);
            sni_append_dict_prop(&arr, "RegisteredStatusNotifierItems", clients);
            dbus_message_iter_close_container(&rit, &arr);
            dbus_connection_send(conn, r, 0);
            dbus_message_unref(r);
        } else if (!strcmp(member, "Get")) {
            if (prop != "IsStatusNotifierHostRegistered" && prop != "ProtocolVersion" &&
                prop != "RegisteredStatusNotifierItems") {
                sni_reply_error(conn, m, DBUS_ERROR_UNKNOWN_PROPERTY, prop.utf8().data());
            } else {
                DBusMessage *r = dbus_message_new_method_return(m);
                DBusMessageIter rit;
                dbus_message_iter_init_append(r, &rit);
                sni_append_prop_variant(&rit, prop.utf8().data(), clients);
                dbus_connection_send(conn, r, 0);
                dbus_message_unref(r);
            }
        } else {
            sni_reply_error(conn, m, DBUS_ERROR_UNKNOWN_METHOD, member);
        }
        scheduleFlush();
        return;
    }
    if (!strcmp(iface, "org.freedesktop.DBus.Introspectable") && !strcmp(member, "Introspect")) {
        /* 最小 XML（dbus-send / Gio 代理 / dbus-monitor 排查用）：两个 watcher 接口 + Properties */
        TQString xs =
            "<!DOCTYPE node PUBLIC \"-//freedesktop//DTD D-BUS Object Introspection 1.0//EN\" "
            "\"http://www.freedesktop.org/standards/dbus/1.0/introspect.dtd\"><node>"
            "<interface name=\"org.freedesktop.DBus.Properties\">"
            "<method name=\"Get\"><arg name=\"interface\" type=\"s\" direction=\"in\"/>"
            "<arg name=\"prop\" type=\"s\" direction=\"in\"/><arg type=\"v\" direction=\"out\"/></method>"
            "<method name=\"GetAll\"><arg name=\"interface\" type=\"s\" direction=\"in\"/>"
            "<arg type=\"a{sv}\" direction=\"out\"/></method>"
            "<signal name=\"PropertiesChanged\"><arg type=\"s\"/><arg type=\"a{sv}\"/><arg type=\"as\"/></signal>"
            "</interface>";
        for (int i = 0; i < 2; i++) {
            xs += TQString("<interface name=\"") + sni_watcher_ifaces[i] + "\">"
                  "<method name=\"RegisterStatusNotifierItem\"><arg name=\"service\" type=\"s\" direction=\"in\"/></method>"
                  "<method name=\"RegisterStatusNotifierHost\"><arg name=\"service\" type=\"s\" direction=\"in\"/></method>"
                  "<method name=\"UnregisterStatusNotifierItem\"><arg name=\"service\" type=\"s\" direction=\"in\"/></method>"
                  "<property name=\"IsStatusNotifierHostRegistered\" type=\"b\" access=\"read\"/>"
                  "<property name=\"ProtocolVersion\" type=\"i\" access=\"read\"/>"
                  "<property name=\"RegisteredStatusNotifierItems\" type=\"as\" access=\"read\"/>"
                  "<signal name=\"StatusNotifierItemRegistered\"><arg type=\"s\"/></signal>"
                  "<signal name=\"StatusNotifierItemUnregistered\"><arg type=\"s\"/></signal>"
                  "<signal name=\"StatusNotifierHostRegistered\"/></interface>";
        }
        xs += "</node>";
        TQCString x = xs.utf8();
        const char *sx = x.data();
        DBusMessage *r = dbus_message_new_method_return(m);
        if (r) {
            dbus_message_append_args(r, DBUS_TYPE_STRING, &sx, DBUS_TYPE_INVALID);
            dbus_connection_send(conn, r, 0);
            dbus_message_unref(r);
        }
        scheduleFlush();
        return;
    }
    sni_reply_error(conn, m, DBUS_ERROR_UNKNOWN_INTERFACE, iface);
    scheduleFlush();
}

/* ───────────────────────── watcher：注册 / 注销 / 广播 ───────────────────────── */

TQString SNITray::clientKey(const SNIClient *c)
{
    return c->service + c->objectPath;
}

SNIClient *SNITray::findClient(const TQString &service, const TQString &path)
{
    for (SNIClient *c = clients.first(); c; c = clients.next())
        if (c->service == service && c->objectPath == path)
            return c;
    return 0;
}

/* ┌─ What : 处理 RegisterStatusNotifierItem：解析参数、建条目、广播、发起属性读取
// │  Why  : 注册参数三种形态都得认——libappindicator/Electron 给 well-known 名，部分实现给
// │        唯一名，规范的旧写法给对象路径；登记值按现代 watcher 的通行格式「服务名/对象路径」
// │  Who  : handleWatcherCall
// │  When : 指示器调 RegisterStatusNotifierItem 时
// │  Where: 本文件
// │  How  : 伪代码——
// │          1. 参数以 '/' 开头 → 路径=参数、服务名=发送者；含 '/' → 在第一个 '/' 处切成服务名+路径；
// │             否则服务名=参数、路径=/StatusNotifierItem
// │          2. （服务名, 路径）已存在 → 重复注册忽略（只补记属主）
// │          3. 建条目：属主 = 唯一名形式的服务名本身，否则暂取发送者；控件建好先隐藏，
// │             在窗口上挂 _KDE1_SNI_ITEM 属性（值 "服务名/路径"，供测试经 xprop 定位）
// │          4. 通知面板重排；广播 ItemRegistered 与 PropertiesChanged
// │          5. Properties.GetAll 取属性；well-known 名再异步 GetNameOwner 核实属主
// │             （第三方代注册时发送者≠属主） */
void SNITray::handleItemRegister(const char *arg, const char *sender)
{
    TQString service, path;
    if (!arg || !*arg) {
        service = TQString::fromUtf8(sender);
        path = "/StatusNotifierItem";
    } else if (arg[0] == '/') {
        service = TQString::fromUtf8(sender);
        path = TQString::fromUtf8(arg);
    } else {
        const char *slash = strchr(arg, '/');
        if (slash) {
            service = TQString::fromUtf8(arg, (int)(slash - arg));
            path = TQString::fromUtf8(slash);
        } else {
            service = TQString::fromUtf8(arg);
            path = "/StatusNotifierItem";
        }
    }
    if (service.isEmpty() || path.isEmpty())
        return;
    SNIClient *c = findClient(service, path);
    if (c) {
        if (c->owner.isEmpty())
            c->owner = TQString::fromUtf8(sender);
        return;
    }
    c = new SNIClient();
    c->service = service;
    c->objectPath = path;
    c->owner = (service[0] == ':') ? service : TQString::fromUtf8(sender ? sender : "");
    c->widget = new SNIItemWidget(this, c, dockArea, false);
    c->lastExtent = itemExtent(c, cell);
    c->lastShown = itemShown(c);
    c->widget->hide();
    {
        /* 测试定位用的 X 属性：值同 RegisteredStatusNotifierItems 的元素 */
        TQCString key = clientKey(c).utf8();
        Atom a = XInternAtom(tqt_xdisplay(), "_KDE1_SNI_ITEM", False);
        XChangeProperty(tqt_xdisplay(), c->widget->winId(), a, XA_STRING, 8, PropModeReplace,
                        (const unsigned char *)key.data(), key.length());
    }
    clients.append(c);
    emit clientsChanged();
    emitItemChange("StatusNotifierItemRegistered", clientKey(c));
    emitItemsPropertyChanged(0);
    requestAllProps(c);
    if (service[0] != ':' && conn) {
        DBusMessage *m = dbus_message_new_method_call("org.freedesktop.DBus", "/org/freedesktop/DBus",
                                                     "org.freedesktop.DBus", "GetNameOwner");
        TQCString sb = service.utf8();      /* 先落局部量：utf8() 返回临时对象，不能只留它的 data() 指针 */
        const char *s = sb.data();
        dbus_message_append_args(m, DBUS_TYPE_STRING, &s, DBUS_TYPE_INVALID);
        sendTracked(m, c, SNI_PENDING_OWNER, 0);
    }
    tqWarning("kpanel SNI: item registered: %s", c->service.utf8().data());
}

/* 显式注销：参数可为服务名、属主唯一名、「服务名/路径」或对象路径 */
void SNITray::handleItemUnregister(const TQString &arg)
{
    if (arg.isEmpty())
        return;
    TQPtrList<SNIClient> doomed;
    doomed.setAutoDelete(false);
    if (arg[0] == '/') {
        for (SNIClient *c = clients.first(); c; c = clients.next())
            if (c->objectPath == arg)
                doomed.append(c);
    } else {
        int slash = arg.find('/');
        TQString svc = (slash >= 0) ? arg.left(slash) : arg;
        TQString path = (slash >= 0) ? arg.mid(slash) : TQString::null;
        for (SNIClient *c = clients.first(); c; c = clients.next()) {
            if (c->service == svc || c->owner == svc) {
                if (path.isNull() || c->objectPath == path)
                    doomed.append(c);
            }
        }
    }
    for (SNIClient *c = doomed.first(); c; c = doomed.next())
        removeClient(c);
}

/* ┌─ What : 摘除条目：丢弃其待处理调用、关掉相关菜单与溢出面板、删控件、广播
// │  Why  : 应答若晚于条目到达，序号表里已无记录即丢弃——指针不悬垂
// │  Who  : handleItemUnregister、handleNameOwnerChanged
// │  When : 指示器注销 / 总线名消失 / 显式注销
// │  Where: 本文件
// │  How  : 伪代码：dropPendingsFor → closeOverflow → 删本条目的菜单会话（走 destroyMenuSession：
// │          先作废会话的待处理调用，可见的先 hide）→ clients.remove（自动删控件）→ 面板重排
// │          → 广播 ItemUnregistered + PropertiesChanged */
void SNITray::removeClient(SNIClient *c)
{
    if (!c)
        return;
    dropPendingsFor(c);
    closeOverflow();
    QPtrList<SNIMenuSession> dead;
    dead.setAutoDelete(false);
    for (SNIMenuSession *s = menuSessions.first(); s; s = menuSessions.next())
        if (s->item == c)
            dead.append(s);
    for (SNIMenuSession *s = dead.first(); s; s = dead.next())
        destroyMenuSession(s);
    TQString key = clientKey(c);
    tqWarning("kpanel SNI: item removed: %s", key.utf8().data());
    clients.remove(c);
    emit clientsChanged();
    emitItemChange("StatusNotifierItemUnregistered", key);
    emitItemsPropertyChanged(0);
}

/* 按规范向总线广播 item 注册/注销（两个 watcher 接口各一次），元素为「服务名/对象路径」 */
void SNITray::emitItemChange(const char *member, const TQString &service)
{
    if (!conn || service.isEmpty())
        return;
    for (int i = 0; i < 2; i++) {
        DBusMessage *sig = dbus_message_new_signal("/StatusNotifierWatcher", sni_watcher_ifaces[i], member);
        if (!sig)
            continue;
        TQCString sb = service.utf8();      /* 先落局部量：utf8() 返回临时对象，不能只留它的 data() 指针 */
        const char *s = sb.data();
        dbus_message_append_args(sig, DBUS_TYPE_STRING, &s, DBUS_TYPE_INVALID);
        dbus_connection_send(conn, sig, 0);
        dbus_message_unref(sig);
    }
    scheduleFlush();
}

void SNITray::emitHostChange(const char *member)
{
    if (!conn)
        return;
    for (int i = 0; i < 2; i++) {
        DBusMessage *sig = dbus_message_new_signal("/StatusNotifierWatcher", sni_watcher_ifaces[i], member);
        if (!sig)
            continue;
        dbus_connection_send(conn, sig, 0);
        dbus_message_unref(sig);
    }
    scheduleFlush();
}

/* RegisteredStatusNotifierItems 变化 → org.freedesktop.DBus.Properties.PropertiesChanged */
void SNITray::emitItemsPropertyChanged(const char *iface)
{
    if (!conn)
        return;
    for (int i = 0; i < 2; i++) {
        if (iface && strcmp(iface, sni_watcher_ifaces[i]))
            continue;
        DBusMessage *sig = dbus_message_new_signal("/StatusNotifierWatcher",
                                                   "org.freedesktop.DBus.Properties", "PropertiesChanged");
        if (!sig)
            return;
        DBusMessageIter it, arr, inv;
        dbus_message_iter_init_append(sig, &it);
        const char *in = sni_watcher_ifaces[i];
        dbus_message_iter_append_basic(&it, DBUS_TYPE_STRING, &in);
        dbus_message_iter_open_container(&it, DBUS_TYPE_ARRAY, "{sv}", &arr);
        sni_append_dict_prop(&arr, "RegisteredStatusNotifierItems", clients);
        dbus_message_iter_close_container(&it, &arr);
        dbus_message_iter_open_container(&it, DBUS_TYPE_ARRAY, DBUS_TYPE_STRING_AS_STRING, &inv);
        dbus_message_iter_close_container(&it, &inv);
        dbus_connection_send(conn, sig, 0);
        dbus_message_unref(sig);
    }
    scheduleFlush();
}

/* ───────────────────────── 属性读取：请求 / 路由 / 应用 ───────────────────────── */

bool SNITray::sendTracked(DBusMessage *m, SNIClient *c, int what, int group, int prop)
{
    if (!m)
        return false;
    dbus_uint32_t serial = 0;
    if (!dbus_connection_send(conn, m, &serial)) {
        dbus_message_unref(m);
        return false;
    }
    dbus_message_unref(m);
    if (serial) {
        SNIPending p;
        memset(&p, 0, sizeof(p));
        p.serial = serial;
        p.startedMs = sni_now_ms();
        p.item = c;
        p.what = what;
        p.group = group;
        p.prop = prop;
        pendings.insert(serial, p);
    }
    scheduleFlush();
    return true;
}

void SNITray::sendMenuTracked(DBusMessage *m, SNIClient *c, SNIMenuSession *s,
                              TQPopupMenu *pop, int parentId, int depth, int step)
{
    if (!m)
        return;
    dbus_uint32_t serial = 0;
    if (!dbus_connection_send(conn, m, &serial)) {
        dbus_message_unref(m);
        return;
    }
    dbus_message_unref(m);
    if (serial) {
        SNIPending p;
        memset(&p, 0, sizeof(p));
        p.serial = serial;
        p.startedMs = sni_now_ms();
        p.item = c;
        p.what = step;
        p.group = 0;
        p.tag = (void *)s;
        p.menuGen = s ? s->gen : 0;     /* 归属标识：会话代号（会话销毁即作废，见 destroyMenuSession） */
        p.menuPop = pop;
        p.menuParentId = parentId;
        p.menuDepth = depth;
        p.menuStep = step;
        pendings.insert(serial, p);
    }
    scheduleFlush();
}

void SNITray::dropPendingsFor(SNIClient *c)
{
    QMap<dbus_uint32_t, SNIPending>::Iterator it = pendings.begin();
    while (it != pendings.end()) {
        if (it.data().item == c) {
            QMap<dbus_uint32_t, SNIPending>::Iterator del = it;
            ++it;
            pendings.remove(del);
        } else {
            ++it;
        }
    }
}

/* ┌─ What : 作废归属到某个菜单会话的全部待处理调用（AboutToShow / GetLayout 的在途调用）
// │  Why  : 会话销毁后这些应答就没有去处了；若留在表里，应答到达时会按 tag 指针找会话——而堆地址
// │        会被复用，旧应答就命中了恰好落在同一地址的新会话，把布局填第二遍（菜单条目翻倍）。
// │        按「代号」作废而不按指针：代号单调递增永不复用，不可能误伤别的会话
// │  Who  : destroyMenuSession（所有销毁路径的唯一入口）
// │  When : 会话销毁之前
// │  Where: 本文件；只动 pendings 表，不碰 DBus（应答晚到时 handleReply 查不到序号即丢弃）
// │  How  : 伪代码：遍历 pendings，menuGen == s->gen 的项摘除（QMap 边遍历边删：先挪后删，仿 dropPendingsFor）。
// │        非菜单调用的 menuGen 恒为 0，而会话代号从 1 起，所以不会误删属性读取类调用 */
void SNITray::dropMenuPendings(SNIMenuSession *s)
{
    if (!s)
        return;
    QMap<dbus_uint32_t, SNIPending>::Iterator it = pendings.begin();
    while (it != pendings.end()) {
        if (it.data().menuGen == s->gen) {
            QMap<dbus_uint32_t, SNIPending>::Iterator del = it;
            ++it;
            pendings.remove(del);
        } else {
            ++it;
        }
    }
}

/* ┌─ What : 销毁一个菜单会话的唯一出口：作废其待处理调用 → 根菜单可见则先 hide → 从清单摘除（autoDelete）
// │  Why  : 凡是让会话消失的地方都必须同时作废它的待处理调用，否则就是上面 dropMenuPendings 所述的
// │        地址复用误配。此前六处销毁点各自 menuSessions.remove()，只有 removeClient 顺手靠
// │        dropPendingsFor 间接清掉了，其余（同条目重开 / 超时清扫 / 关闭后清理 / 回退 ContextMenu）
// │        都不清——连点两次右键即可复现菜单翻倍。收敛到一个函数，以后再加销毁点也不会漏
// │  Who  : itemMenuRequested（同条目已有会话 → 关掉重开）、removeClient、slotSweep、slotMenuCleanup、
// │        menuReply（GetLayout 失败 / 空菜单 → 回退 ContextMenu 后销毁）
// │  When : 任何需要让一个菜单会话消失的时刻；不在 TQPopupMenu 的事件栈内调用 delete——hide() 只触发
// │        aboutToHide → slotMenuHidden → 单发定时器 → slotMenuCleanup，销毁仍在事件循环安全点完成
// │  Where: 本文件
// │  How  : 伪代码：
// │          s 为空或已不在清单里 → 返回（重复销毁无害）
// │          dropMenuPendings(s)
// │          根菜单存在且可见 → hide()（正常关闭路径：aboutToHide 会让已连接的槽安排清理）
// │          menuSessions.remove(s) → autoDelete 删会话（连同 pops 里的全部弹出菜单） */
void SNITray::destroyMenuSession(SNIMenuSession *s)
{
    if (!s || menuSessions.findRef(s) < 0)
        return;
    dropMenuPendings(s);
    if (s->root && s->root->isVisible())
        s->root->hide();
    menuSessions.remove(s);
}

bool SNITray::hasPendingFor(SNIClient *c, int group)
{
    for (QMap<dbus_uint32_t, SNIPending>::Iterator it = pendings.begin(); it != pendings.end(); ++it) {
        const SNIPending &p = it.data();
        if (p.item == c && (p.group & group) && (p.what == SNI_PENDING_GETALL || p.what == SNI_PENDING_GET))
            return true;
    }
    return false;
}

/* 伪代码：先 Properties.GetAll("org.kde.StatusNotifierItem") 一次拿全 */
bool SNITray::requestAllProps(SNIClient *c)
{
    if (!conn || !c)
        return false;
    DBusMessage *m = dbus_message_new_method_call(c->service.utf8().data(), c->objectPath.utf8().data(),
                                                  "org.freedesktop.DBus.Properties", "GetAll");
    if (!m)
        return false;
    const char *iface = "org.kde.StatusNotifierItem";
    dbus_message_append_args(m, DBUS_TYPE_STRING, &iface, DBUS_TYPE_INVALID);
    c->inflight = SNI_GRP_ALL;
    c->dirty = 0;
    return sendTracked(m, c, SNI_PENDING_GETALL, SNI_GRP_ALL);
}

/* 伪代码：该组正在取 → 只记脏位（应答到达后补取一次）；否则对组内每个属性发一个 Get */
void SNITray::requestGroup(SNIClient *c, int group)
{
    if (!conn || !c)
        return;
    if (c->inflight & group) {
        SNI_TRACE("kpanel SNI:   requestGroup(%s, %#x) in flight -> dirty", c->service.utf8().data(), group);
        c->dirty |= group;
        return;
    }
    SNI_TRACE("kpanel SNI:   requestGroup(%s, %#x)", c->service.utf8().data(), group);
    for (int i = 0; i < SNI_NPROPS; i++) {
        if (!(sni_props[i].group & group))
            continue;
        DBusMessage *m = dbus_message_new_method_call(c->service.utf8().data(), c->objectPath.utf8().data(),
                                                      "org.freedesktop.DBus.Properties", "Get");
        if (!m)
            return;
        const char *iface = "org.kde.StatusNotifierItem";
        const char *name = sni_props[i].name;
        dbus_message_append_args(m, DBUS_TYPE_STRING, &iface, DBUS_TYPE_STRING, &name, DBUS_TYPE_INVALID);
        sendTracked(m, c, SNI_PENDING_GET, sni_props[i].group, i);
    }
    c->inflight |= group;
}

/* ┌─ What : 把一项属性值写入条目（任何类型不符都静默忽略，保持默认值）
// │  Why  : 规范属性种类多，Electron/Qt/GTK 实现各有取舍，不能假定某项一定存在或类型正确
// │  Who  : handleReply（GetAll / Get 应答）、handlePropertiesChanged
// │  When : 属性应答到达
// │  Where: 本文件
// │  How  : 伪代码：按键名分派；字符串/整数/布尔/对象路径各走类型校验的取值；像素图数组交给
// │          sni_read_pixmap_array 挑图；ToolTip 结构 (sa(iiay)ss) 逐字段校验（图标不显示在提示里） */
void SNITray::applyProperty(SNIClient *c, const char *key, DBusMessageIter *v)
{
    TQString s;
    int i;
    bool b;
    if (!strcmp(key, "Category")) {
        if (sni_iter_string(v, s)) c->category = s;
    } else if (!strcmp(key, "Id")) {
        if (sni_iter_string(v, s)) c->id = s;
    } else if (!strcmp(key, "Title")) {
        if (sni_iter_string(v, s)) c->title = s;
    } else if (!strcmp(key, "Status")) {
        if (sni_iter_string(v, s)) c->status = s;
    } else if (!strcmp(key, "WindowId")) {
        if (sni_iter_int32(v, i)) c->windowId = i;
    } else if (!strcmp(key, "ItemIsMenu")) {
        if (sni_iter_bool(v, b)) c->itemIsMenu = b;
    } else if (!strcmp(key, "IconName")) {
        if (sni_iter_string(v, s)) c->iconName = s;
    } else if (!strcmp(key, "IconThemePath")) {
        if (sni_iter_string(v, s)) c->iconThemePath = s;
    } else if (!strcmp(key, "IconPixmap")) {
        c->imgIconPix = TQImage();
        sni_read_pixmap_array(v, cell, c->imgIconPix);
    } else if (!strcmp(key, "OverlayIconName")) {
        if (sni_iter_string(v, s)) c->overlayIconName = s;
    } else if (!strcmp(key, "OverlayIconPixmap")) {
        c->imgOverlayPix = TQImage();
        sni_read_pixmap_array(v, cell, c->imgOverlayPix);
    } else if (!strcmp(key, "AttentionIconName")) {
        if (sni_iter_string(v, s)) c->attentionIconName = s;
    } else if (!strcmp(key, "AttentionIconThemePath")) {
        if (sni_iter_string(v, s)) c->attentionIconThemePath = s;
    } else if (!strcmp(key, "AttentionIconPixmap")) {
        c->imgAttentionPix = TQImage();
        sni_read_pixmap_array(v, cell, c->imgAttentionPix);
    } else if (!strcmp(key, "ToolTip")) {
        c->tipIconName = TQString::null;
        c->tipTitle = TQString::null;
        c->tipDesc = TQString::null;
        if (dbus_message_iter_get_arg_type(v) == DBUS_TYPE_STRUCT) {
            DBusMessageIter f;
            dbus_message_iter_recurse(v, &f);
            TQImage junk;
            if (sni_iter_string(&f, s)) c->tipIconName = s;
            if (dbus_message_iter_next(&f) && dbus_message_iter_get_arg_type(&f) == DBUS_TYPE_ARRAY) {
                sni_read_pixmap_array(&f, 16, junk);       /* 提示里的图标不显示，只走一遍校验 */
                if (dbus_message_iter_next(&f)) {
                    if (sni_iter_string(&f, s)) c->tipTitle = s;
                    if (dbus_message_iter_next(&f) && sni_iter_string(&f, s)) c->tipDesc = s;
                }
            }
        }
    } else if (!strcmp(key, "Menu")) {
        if (sni_iter_path(v, s)) c->menuPath = s;
    } else if (!strcmp(key, "XAyatanaLabel")) {
        if (sni_iter_string(v, s)) c->xAyatanaLabel = s;
    }
}

/* 单项缺失/报错 → 规范缺省值 */
void SNITray::applyDefault(SNIClient *c, int propIdx)
{
    const char *key = sni_props[propIdx].name;
    if (!strcmp(key, "Status")) c->status = "Active";
    else if (!strcmp(key, "WindowId")) c->windowId = 0;
    else if (!strcmp(key, "ItemIsMenu")) c->itemIsMenu = false;
    else if (!strcmp(key, "IconPixmap")) c->imgIconPix = TQImage();
    else if (!strcmp(key, "OverlayIconPixmap")) c->imgOverlayPix = TQImage();
    else if (!strcmp(key, "AttentionIconPixmap")) c->imgAttentionPix = TQImage();
    else if (!strcmp(key, "ToolTip")) { c->tipIconName = c->tipTitle = c->tipDesc = TQString::null; }
    else if (!strcmp(key, "Category")) c->category = TQString::null;
    else if (!strcmp(key, "Id")) c->id = TQString::null;
    else if (!strcmp(key, "Title")) c->title = TQString::null;
    else if (!strcmp(key, "IconName")) c->iconName = TQString::null;
    else if (!strcmp(key, "IconThemePath")) c->iconThemePath = TQString::null;
    else if (!strcmp(key, "OverlayIconName")) c->overlayIconName = TQString::null;
    else if (!strcmp(key, "AttentionIconName")) c->attentionIconName = TQString::null;
    else if (!strcmp(key, "AttentionIconThemePath")) c->attentionIconThemePath = TQString::null;
    else if (!strcmp(key, "Menu")) c->menuPath = TQString::null;
    else if (!strcmp(key, "XAyatanaLabel")) c->xAyatanaLabel = TQString::null;
}

/* 按名取图优先于像素图：IconName 在 IconThemePath / XDG 主题里找得到就用它，否则退回像素图 */
void SNITray::resolveIcons(SNIClient *c)
{
    TQColor fg = dockArea->palette().active().background();
    TQColor textFg = dockArea->palette().active().text();
    c->imgIcon = TQImage();
    if (!c->iconName.isEmpty())
        c->imgIcon = sniLoadNamedIcon(c->iconName, c->iconThemePath, textFg);
    if (c->imgIcon.isNull())
        c->imgIcon = c->imgIconPix;
    c->imgAttention = TQImage();
    if (!c->attentionIconName.isEmpty())
        c->imgAttention = sniLoadNamedIcon(c->attentionIconName, c->attentionIconThemePath, textFg);
    if (c->imgAttention.isNull())
        c->imgAttention = c->imgAttentionPix;
    c->imgOverlay = TQImage();
    if (!c->overlayIconName.isEmpty())
        c->imgOverlay = sniLoadNamedIcon(c->overlayIconName, TQString::null, textFg);
    if (c->imgOverlay.isNull())
        c->imgOverlay = c->imgOverlayPix;
    (void)fg;
}

/* ┌─ What : 应答总路由：按 reply_serial 找待处理项；找不到（条目已消失 / 已清扫）即丢弃
// │  Who  : handleMessage
// │  When : 任何 method_return / error 到达
// │  How  : 伪代码——
// │          GETALL：成功 → 解析 a{sv} 逐项 applyProperty，一次 afterProps(ALL)；
// │                  失败 → 逐组 requestGroup 走逐项 Get 回退
// │          GET：成功 → variant 内值 applyProperty；失败 → applyDefault；然后 propsArrived
// │          OWNER：GetNameOwner 应答 → 记录属主唯一名
// │          MENU_*：交给 menuReply */
void SNITray::handleReply(DBusMessage *m)
{
    dbus_uint32_t serial = dbus_message_get_reply_serial(m);
    QMap<dbus_uint32_t, SNIPending>::Iterator it = pendings.find(serial);
    if (it == pendings.end())
        return;
    SNIPending p = it.data();
    pendings.remove(it);
    bool isMenu = (p.what == SNI_PENDING_MENU_ABOUTTOSHOW || p.what == SNI_PENDING_MENU_GETLAYOUT);
    if (p.item && !isMenu && clients.findRef(p.item) < 0)
        return;
    bool isError = dbus_message_get_type(m) == DBUS_MESSAGE_TYPE_ERROR;
    switch (p.what) {
    case SNI_PENDING_GETALL: {
        SNIClient *c = p.item;
        bool ok = false;
        if (!isError) {
            DBusMessageIter root, arr;
            dbus_message_iter_init(m, &root);
            if (dbus_message_iter_get_arg_type(&root) == DBUS_TYPE_ARRAY &&
                dbus_message_iter_get_element_type(&root) == DBUS_TYPE_DICT_ENTRY) {
                dbus_message_iter_recurse(&root, &arr);
                while (dbus_message_iter_get_arg_type(&arr) == DBUS_TYPE_DICT_ENTRY) {
                    DBusMessageIter ent, val;
                    TQString key;
                    dbus_message_iter_recurse(&arr, &ent);
                    if (sni_iter_string(&ent, key) && dbus_message_iter_next(&ent) &&
                        dbus_message_iter_get_arg_type(&ent) == DBUS_TYPE_VARIANT) {
                        dbus_message_iter_recurse(&ent, &val);
                        applyProperty(c, key.utf8().data(), &val);
                    }
                    dbus_message_iter_next(&arr);
                }
                ok = true;
            }
        }
        c->inflight = 0;
        c->propsLoaded = true;
        if (!ok) {
            const char *ename = dbus_message_get_type(m) == DBUS_MESSAGE_TYPE_ERROR ? dbus_message_get_error_name(m) : 0;
            if (ename && (!strcmp(ename, "org.freedesktop.DBus.Error.ServiceUnknown") ||
                          !strcmp(ename, "org.freedesktop.DBus.Error.NameHasNoOwner"))) {
                /* 指示器先注册、后拿到总线名（Gio/Electron 都这样）：此刻什么都取不到，
                   等 NameOwnerChanged 报告名字出现再重取（见 handleNameOwnerChanged） */
                SNI_TRACE("kpanel SNI:   %s has no owner yet; waiting for NameOwnerChanged", c->service.utf8().data());
            } else {
                /* GetAll 不可用（ZCode/WorkBuddy 这类 Electron 形态属性读取常报错）→ 逐项 Get。
                   按组各调一次 requestGroup（同组再次调用会被并进 dirty、多发一轮） */
                static const int groups[] = { SNI_GRP_BASIC, SNI_GRP_ICON, SNI_GRP_OVERLAY,
                                              SNI_GRP_ATTENTION, SNI_GRP_TOOLTIP, SNI_GRP_MENU, SNI_GRP_LABEL };
                for (unsigned g = 0; g < sizeof(groups) / sizeof(groups[0]); g++)
                    requestGroup(c, groups[g]);
            }
        } else {
            afterProps(c, SNI_GRP_ALL);
        }
        break;
    }
    case SNI_PENDING_GET: {
        SNIClient *c = p.item;
        c->attempts[sni_group_index(p.group)] = 0;
        if (isError)
            applyDefault(c, p.prop);
        else {
            DBusMessageIter root, val;
            dbus_message_iter_init(m, &root);
            if (dbus_message_iter_get_arg_type(&root) == DBUS_TYPE_VARIANT) {
                dbus_message_iter_recurse(&root, &val);
                applyProperty(c, sni_props[p.prop].name, &val);
            } else {
                applyDefault(c, p.prop);
            }
        }
        propsArrived(c, p.group, true);
        break;
    }
    case SNI_PENDING_OWNER: {
        if (!isError) {
            DBusMessageIter root;
            TQString owner;
            dbus_message_iter_init(m, &root);
            if (sni_iter_string(&root, owner) && !owner.isEmpty() && !p.item->service.isEmpty() &&
                p.item->service[0] != ':')
                p.item->owner = owner;
        }
        return;
    }
    case SNI_PENDING_MENU_ABOUTTOSHOW:
    case SNI_PENDING_MENU_GETLAYOUT:
        menuReply(m, p);
        break;
    default:
        break;
    }
}

/* 一组属性的应答齐了（或整体失败）：该组落到画面一次；清 inflight；期间若有新信号记脏则补取一次 */
void SNITray::propsArrived(SNIClient *c, int group, bool ok)
{
    if (!c || clients.findRef(c) < 0)
        return;
    if (!ok) {
        for (int i = 0; i < SNI_NPROPS; i++)
            if (sni_props[i].group & group)
                applyDefault(c, i);
    }
    SNI_TRACE("kpanel SNI:   propsArrived(%s, %#x, ok=%d) pending=%d inflight=%#x dirty=%#x",
              c->service.utf8().data(), group, (int)ok, (int)hasPendingFor(c, group), c->inflight, c->dirty);
    if (!hasPendingFor(c, group)) {
        c->inflight &= ~group;
        afterProps(c, group);
        if (c->dirty & group) {
            int re = c->dirty & group;
            c->dirty &= ~re;
            requestGroup(c, re);
        }
    }
}

/* 属性变化落到画面：重解图标、更新提示、重绘、必要时通知面板重排 */
void SNITray::afterProps(SNIClient *c, int group)
{
    if (group & (SNI_GRP_ICON | SNI_GRP_OVERLAY | SNI_GRP_ATTENTION | SNI_GRP_BASIC | SNI_GRP_LABEL))
        resolveIcons(c);
    if (group & (SNI_GRP_BASIC | SNI_GRP_TOOLTIP))
        updateToolTip(c);
    renderItem(c);
    itemChanged(c);
}

/* ───────────────────────── 总线事件：NameOwnerChanged / 指示器信号 / PropertiesChanged ───────────────────────── */

/* ┌─ What : 总线名属主变化：指示器退出摘格子，well-known 名换主则重取属性
// │  Why  : 规范要求 watcher 自动察觉指示器从总线上消失；条目记录了注册时的属主唯一名，
// │        「服务名」与「属主唯一名」两条 NameOwnerChanged 任一命中都要摘除——按唯一名注册的
// │        指示器只会收到后一种
// │  Who  : handleMessage
// │  When : org.freedesktop.DBus.NameOwnerChanged
// │  How  : 伪代码：新属主为空 → 摘除 service==name 或 owner==name 的条目、摘除同名 host；
// │          新属主非空且 name 是某条目的 well-known 服务名 → 更新属主、重取全部属性 */
void SNITray::handleNameOwnerChanged(DBusMessage *m)
{
    DBusMessageIter it;
    TQString name, oldo, newo;
    if (!dbus_message_iter_init(m, &it) || !sni_iter_string(&it, name))
        return;
    if (!dbus_message_iter_next(&it) || !sni_iter_string(&it, oldo))
        return;
    if (!dbus_message_iter_next(&it) || !sni_iter_string(&it, newo))
        return;
    if (newo.isEmpty()) {
        TQPtrList<SNIClient> doomed;
        doomed.setAutoDelete(false);
        for (SNIClient *c = clients.first(); c; c = clients.next())
            if (c->service == name || (!c->owner.isEmpty() && c->owner == name))
                doomed.append(c);
        for (SNIClient *c = doomed.first(); c; c = doomed.next())
            removeClient(c);
        if (hosts.contains(name)) {
            hosts.remove(name);
            emitHostChange("StatusNotifierHostUnregistered");
        }
    } else {
        for (SNIClient *c = clients.first(); c; c = clients.next()) {
            if (c->service == name) {
                SNI_TRACE("kpanel SNI:   owner of %s -> %s (inflight=%#x)", c->service.utf8().data(), newo.utf8().data(), c->inflight);
                c->owner = newo;
                /* 名字刚出现：此前对该名的调用全部失败（ServiceUnknown），现在重取全部属性 */
                dropPendingsFor(c);
                c->inflight = 0;
                c->dirty = 0;
                c->propsLoaded = false;
                requestAllProps(c);
            }
        }
    }
}

/* ┌─ What : 把一条指示器 / dbusmenu 信号归属到唯一条目：按（发送者, 对象路径）路由
// │  Why  : 条目按（服务名, 对象路径）登记，但原先三处信号处理只按发送者取第一个命中、完全不看
// │        dbus_message_get_path()——同一进程导出多个 SNI 对象时（第二个起的对象以「服务名/路径」
// │        形式登记），第二个及以后对象的 NewIcon / NewStatus / PropertiesChanged / dbusmenu 信号
// │        全部被记到第一个条目头上，host 去重取的是第一个对象的属性，后者永远不更新
// │        （沙箱实证：一个总线名下 /StatusNotifierItem=A 红、/ItemB=B 蓝，对 B 换色后 B 纹丝不动）
// │  Who  : handleItemSignal、handlePropertiesChanged、handleMenuSignal
// │  When : 每条指示器接口信号 / PropertiesChanged / dbusmenu 信号到达时
// │  Where: 本文件。sender 是总线上实发的唯一名（信号的 sender 恒为唯一名），与条目的 owner
// │        （属主唯一名）或 service（本身即唯一名的登记）比对
// │  How  : 伪代码——
// │          1. sender 为空 → 0
// │          2. 第一遍：owner/service 命中 sender 且 路径命中 → 返回。路径命中的两种形态：
// │             == objectPath（指示器自身的信号与 PropertiesChanged）；
// │             == menuPath（dbusmenu 信号从条目的菜单对象发出，规范规定菜单与指示器同总线名）
// │          3. 第二遍（退化）：路径一个都没对上时，sender 命中的候选恰好一个才返回它——单对象
// │             进程即使路径对不上（如 Menu 属性尚未取到）也照常工作；候选 0 个或多个（无法区分
// │             归属）→ 0：宁可不更新，也不张冠李戴 */
SNIClient *SNITray::clientForMessage(DBusMessage *m)
{
    const char *sender = dbus_message_get_sender(m);
    if (!sender)
        return 0;
    TQString snd = TQString::fromUtf8(sender);
    const char *path = dbus_message_get_path(m);
    TQString p = path ? TQString::fromUtf8(path) : TQString::null;
    SNIClient *only = 0;
    int candidates = 0;
    for (SNIClient *c = clients.first(); c; c = clients.next()) {
        if (!(c->owner == snd || c->service == snd))
            continue;
        if (!p.isNull() && (c->objectPath == p ||
                            (!c->menuPath.isEmpty() && c->menuPath != "/" && c->menuPath == p))) {
            SNI_TRACE("kpanel SNI:   signal %s from %s %s -> item %s", dbus_message_get_member(m),
                      snd.utf8().data(), p.utf8().data(), clientKey(c).utf8().data());
            return c;
        }
        only = c;
        candidates++;
    }
    if (candidates == 1)
        return only;
    SNI_TRACE("kpanel SNI:   signal %s from %s %s dropped (path matches no item of this sender, %d candidates)",
              dbus_message_get_member(m), snd.utf8().data(), p.utf8().data(), candidates);
    return 0;
}

/* 指示器自己的信号：按（发送者, 对象路径）归属到条目（clientForMessage），异步重取相关属性 */
void SNITray::handleItemSignal(DBusMessage *m)
{
    const char *member = dbus_message_get_member(m);
    if (!member)
        return;
    SNIClient *c = clientForMessage(m);
    if (!c)
        return;
    if (!strcmp(member, "NewTitle"))
        requestGroup(c, SNI_GRP_BASIC);
    else if (!strcmp(member, "NewIcon") || !strcmp(member, "NewIconThemePath")) {
        requestGroup(c, SNI_GRP_ICON);
        requestGroup(c, SNI_GRP_OVERLAY);
    } else if (!strcmp(member, "NewAttentionIcon"))
        requestGroup(c, SNI_GRP_ATTENTION);
    else if (!strcmp(member, "NewOverlayIcon"))
        requestGroup(c, SNI_GRP_OVERLAY);
    else if (!strcmp(member, "NewToolTip")) {
        requestGroup(c, SNI_GRP_TOOLTIP);
        requestGroup(c, SNI_GRP_BASIC);
    } else if (!strcmp(member, "NewStatus")) {
        DBusMessageIter it;
        TQString s;
        if (dbus_message_iter_init(m, &it) && sni_iter_string(&it, s)) {
            c->status = s;
            afterProps(c, SNI_GRP_BASIC);
        } else {
            requestGroup(c, SNI_GRP_BASIC);
        }
    } else if (!strcmp(member, "NewMenu"))
        requestGroup(c, SNI_GRP_MENU);
}

/* org.freedesktop.DBus.Properties.PropertiesChanged("org.kde.StatusNotifierItem", a{sv}, as)：
   变化项直接应用；失效项按组重取 */
void SNITray::handlePropertiesChanged(DBusMessage *m)
{
    DBusMessageIter it;
    TQString iface;
    if (!dbus_message_iter_init(m, &it) || !sni_iter_string(&it, iface))
        return;
    if (iface != "org.kde.StatusNotifierItem" && iface != "org.freedesktop.StatusNotifierItem")
        return;
    /* 信号路径即发出它的指示器对象：按（发送者, 对象路径）归属，同一进程的多个对象互不串扰 */
    SNIClient *c = clientForMessage(m);
    if (!c)
        return;
    int touched = 0, needFetch = 0;
    if (dbus_message_iter_next(&it) && dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_ARRAY &&
        dbus_message_iter_get_element_type(&it) == DBUS_TYPE_DICT_ENTRY) {
        DBusMessageIter arr;
        dbus_message_iter_recurse(&it, &arr);
        while (dbus_message_iter_get_arg_type(&arr) == DBUS_TYPE_DICT_ENTRY) {
            DBusMessageIter ent, val;
            TQString key;
            dbus_message_iter_recurse(&arr, &ent);
            if (sni_iter_string(&ent, key) && dbus_message_iter_next(&ent) &&
                dbus_message_iter_get_arg_type(&ent) == DBUS_TYPE_VARIANT) {
                dbus_message_iter_recurse(&ent, &val);
                for (int i = 0; i < SNI_NPROPS; i++) {
                    if (key == sni_props[i].name) {
                        applyProperty(c, sni_props[i].name, &val);
                        touched |= sni_props[i].group;
                        break;
                    }
                }
            }
            dbus_message_iter_next(&arr);
        }
    }
    if (dbus_message_iter_next(&it) && dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_ARRAY &&
        dbus_message_iter_get_element_type(&it) == DBUS_TYPE_STRING) {
        DBusMessageIter arr;
        dbus_message_iter_recurse(&it, &arr);
        TQString key;
        while (sni_iter_string(&arr, key)) {
            for (int i = 0; i < SNI_NPROPS; i++) {
                if (key == sni_props[i].name) {
                    needFetch |= sni_props[i].group;
                    break;
                }
            }
            if (!dbus_message_iter_next(&arr))
                break;
        }
    }
    if (touched)
        afterProps(c, touched);
    if (needFetch) {
        int g = needFetch;
        for (int bit = 1; bit <= SNI_GRP_LABEL && g; bit <<= 1) {
            if (g & bit) {
                requestGroup(c, bit);
                g &= ~bit;
            }
        }
    }
}

/* dbusmenu 服务端信号：菜单打开期间收到布局/属性更新不得崩溃——结构变化只标记下次重取，
   属性变化就地更新条目文本/可用态/勾选态 */
void SNITray::handleMenuSignal(DBusMessage *m)
{
    const char *member = dbus_message_get_member(m);
    if (!member)
        return;
    /* 菜单信号的发送者是指示器本身、路径是它的 dbusmenu 对象：按（发送者, 菜单路径）找到条目
       （clientForMessage 认 menuPath），再找它开着的菜单会话——同一进程多个条目各带菜单对象时不串扰 */
    SNIClient *c = clientForMessage(m);
    if (!c)
        return;
    SNIMenuSession *s = menuSessionFor(c);
    if (!strcmp(member, "ItemActivationRequested")) {
        /* 服务端要求 host 弹出菜单（如应用在别处触发了"点击托盘"）；没开着的才开 */
        if (!s && c->widget && c->widget->isVisible() && !c->menuPath.isEmpty() && c->menuPath != "/")
            itemMenuRequested(c, c->widget->mapToGlobal(TQPoint(c->widget->width() / 2, c->widget->height() / 2)));
        return;
    }
    if (!s)
        return;
    /* 会话记录的 dbusmenu 对象路径必须就是本信号的路径：条目归属若退化到仅按发送者匹配
       （clientForMessage 第二遍），只有路径相符的会话才是本信号要更新的那一个 */
    const char *path = dbus_message_get_path(m);
    if (!path || s->path != TQString::fromUtf8(path))
        return;
    DBusMessageIter it;
    if (!strcmp(member, "LayoutUpdated")) {
        for (TQValueList<SNIMenuSession::Node>::Iterator n = s->nodes.begin(); n != s->nodes.end(); ++n)
            if ((*n).lazy)
                (*n).fetched = false;
        return;
    }
    if (!strcmp(member, "ItemsPropertiesUpdated")) {
        if (dbus_message_iter_init(m, &it))
            menuPropertiesUpdated(&it, s);
        return;
    }
}

/* ───────────────────────── 渲染 / 提示 / 重排通知 ───────────────────────── */

int SNITray::labelWidth(SNIClient *c)
{
    if (!c || !panelHorizontal || c->xAyatanaLabel.isEmpty())
        return 0;
    TQFontMetrics fm = dockArea->fontMetrics();
    return fm.width(c->xAyatanaLabel) + 2;
}

int SNITray::itemExtent(SNIClient *c, int cellPx)
{
    return cellPx + labelWidth(c);
}

bool SNITray::itemShown(SNIClient *c)
{
    return c && c->status != "Passive";
}

/* ┌─ What : 画出条目当前状态的格子图（含面板底色，不透明）并缓存
// │  Why  : TQt3 的像素图只有 1 位掩膜、没有 alpha 混合——半透明像素必须先与面板底色合成；
// │        结果缓存在条目上，重绘只是 bitBlt
// │  Who  : afterProps、setCellSize、clearIconCache
// │  When : 属性变化 / 格子尺寸变化 / 调色板变化
// │  Where: 本文件
// │  How  : 伪代码：
// │          底图 = 格子宽 × 格子高，填面板底色（调色板 background）
// │          源图 = NeedsAttention 且有 Attention 图 ? Attention : Icon
// │          源图非空 → smoothScale 到格子尺寸（保留 alpha）合成到 (0,0)；
// │                     Active 且有 Overlay 图 → 缩到半个格子叠在右下角
// │          源图为空 → 画占位框（前景色 1 像素内框）
// │          转像素图缓存；有 XAyatanaLabel → 右侧画文字（前景色） */
void SNITray::renderItem(SNIClient *c)
{
    if (!c)
        return;
    int cs = cell;
    int lw = labelWidth(c);
    TQColor bg = dockArea->palette().active().background();
    TQColor fg = dockArea->palette().active().text();
    TQImage out(cs + lw, cs, 32);
    out.setAlphaBuffer(false);
    unsigned int bgv = 0xff000000u | ((unsigned)bg.red() << 16) | ((unsigned)bg.green() << 8) | (unsigned)bg.blue();
    for (int y = 0; y < out.height(); y++) {
        unsigned int *row = (unsigned int *)out.scanLine(y);
        for (int x = 0; x < out.width(); x++)
            row[x] = bgv;
    }
    const TQImage *src = 0;
    if (c->status == "NeedsAttention" && !c->imgAttention.isNull())
        src = &c->imgAttention;
    else if (!c->imgIcon.isNull())
        src = &c->imgIcon;
    if (src) {
        TQImage sc = src->smoothScale(cs, cs);
        sc.setAlphaBuffer(true);
        sniComposite(sc, out, 0, 0);
        if (c->status == "Active" && !c->imgOverlay.isNull()) {
            int os = cs / 2 + 2;
            TQImage ov = c->imgOverlay.smoothScale(os, os);
            ov.setAlphaBuffer(true);
            os = ov.width();
            sniComposite(ov, out, cs - os, cs - os);
        }
    } else {
        unsigned int fgv = 0xff000000u | ((unsigned)fg.red() << 16) | ((unsigned)fg.green() << 8) | (unsigned)fg.blue();
        for (int x = 2; x < cs - 2; x++) {
            ((unsigned int *)out.scanLine(2))[x] = fgv;
            ((unsigned int *)out.scanLine(cs - 3))[x] = fgv;
        }
        for (int y = 2; y < cs - 3; y++) {
            ((unsigned int *)out.scanLine(y))[2] = fgv;
            ((unsigned int *)out.scanLine(y))[cs - 3] = fgv;
        }
    }
    c->cache.convertFromImage(out);
    c->cacheCell = cs;
    if (lw > 0) {
        TQPainter p(&c->cache);
        TQFont f = c->widget ? c->widget->font() : dockArea->font();
        p.setFont(f);
        p.setPen(fg);
        TQFontMetrics fm = p.fontMetrics();
        p.drawText(cs + 1, (cs + fm.ascent() - fm.descent()) / 2, c->xAyatanaLabel);
    }
    if (c->widget)
        c->widget->update();
}

void SNITray::updateToolTip(SNIClient *c)
{
    TQString title = !c->tipTitle.isEmpty() ? c->tipTitle : (!c->title.isEmpty() ? c->title : c->id);
    TQString desc = c->tipDesc;
    if (title.isEmpty() && desc.isEmpty()) {
        c->tipText = TQString::null;
        if (c->widget)
            TQToolTip::remove(c->widget);
        return;
    }
    TQString text = "<qt><b>" + sni_escape(title) + "</b>";
    if (!desc.isEmpty())
        text += "<br>" + sni_escape(desc);
    text += "</qt>";
    c->tipText = text;
    if (c->widget)
        TQToolTip::add(c->widget, text);
}

/* 可见性或占宽变了才通知面板重排（图标像素变化不重排） */
void SNITray::itemChanged(SNIClient *c)
{
    bool shown = itemShown(c);
    int ext = itemExtent(c, cell);
    if (shown != c->lastShown || ext != c->lastExtent) {
        c->lastShown = shown;
        c->lastExtent = ext;
        emit clientsChanged();
    }
}

/* ───────────────────────── 面板布局接口 ───────────────────────── */

void SNITray::setPanelLayout(bool horizontal, bool atBottomOrRight)
{
    panelHorizontal = horizontal;
    panelAtBottomOrRight = atBottomOrRight;
}

void SNITray::setCellSize(int px)
{
    if (px == cell)
        return;
    cell = px;
    closeOverflow();
    for (SNIClient *c = clients.first(); c; c = clients.next()) {
        renderItem(c);
        /* 调用方就是布局函数本身，只同步缓存值，不再回头触发重排 */
        c->lastExtent = itemExtent(c, cell);
        c->lastShown = itemShown(c);
    }
}

void SNITray::clearIconCache()
{
    for (SNIClient *c = clients.first(); c; c = clients.next()) {
        resolveIcons(c);
        renderItem(c);
    }
}

/* ───────────────────────── 交互 ───────────────────────── */

/* ┌─ What : 条目上的鼠标按下 → SNI 交互方法 / 菜单
// │  Why  : 规范要求 host 把按钮事件转为方法调用，坐标为屏幕坐标
// │  Who  : SNIItemWidget::mousePressEvent
// │  When : 用户点击托盘图标
// │  How  : 伪代码：来自溢出面板的左/中键 → 先关面板；
// │          右键、或左键且 ItemIsMenu → Menu 非空走 dbusmenu 代理，右键无菜单则 ContextMenu(x,y)；
// │          左键 Activate(x,y)；中键 SecondaryActivate(x,y)；发完即忘 */
void SNITray::itemClicked(SNIClient *c, int button, const TQPoint &rootPos, bool fromPopup)
{
    if (!c || !conn || clients.findRef(c) < 0)
        return;
    bool hasMenu = !c->menuPath.isEmpty() && c->menuPath != "/";
    if (fromPopup && button != 3)
        closeOverflow();
    if (button == 3 || (button == 1 && c->itemIsMenu)) {
        if (hasMenu)
            itemMenuRequested(c, rootPos);
        else if (button == 3)
            menuFallbackContextMenu(c, rootPos);
        return;
    }
    const char *method = (button == 1) ? "Activate" : "SecondaryActivate";
    DBusMessage *m = dbus_message_new_method_call(c->service.utf8().data(), c->objectPath.utf8().data(),
                                                  "org.kde.StatusNotifierItem", method);
    if (!m)
        return;
    dbus_int32_t xi = rootPos.x(), yi = rootPos.y();
    dbus_message_append_args(m, DBUS_TYPE_INT32, &xi, DBUS_TYPE_INT32, &yi, DBUS_TYPE_INVALID);
    dbus_connection_send(conn, m, 0);
    dbus_message_unref(m);
    scheduleFlush();
}

void SNITray::itemScrolled(SNIClient *c, int delta, bool vertical)
{
    if (!c || !conn || clients.findRef(c) < 0)
        return;
    DBusMessage *m = dbus_message_new_method_call(c->service.utf8().data(), c->objectPath.utf8().data(),
                                                  "org.kde.StatusNotifierItem", "Scroll");
    if (!m)
        return;
    dbus_int32_t d = delta;
    const char *orient = vertical ? "vertical" : "horizontal";
    dbus_message_append_args(m, DBUS_TYPE_INT32, &d, DBUS_TYPE_STRING, &orient, DBUS_TYPE_INVALID);
    dbus_connection_send(conn, m, 0);
    dbus_message_unref(m);
    scheduleFlush();
}

/* ───────────────────────── dbusmenu 代理（全异步） ───────────────────────── */
SNIMenuSession *SNITray::menuSessionFor(SNIClient *c)
{
    for (SNIMenuSession *s = menuSessions.first(); s; s = menuSessions.next())
        if (s->item == c)
            return s;
    return 0;
}

/* ┌─ What : 开一次菜单：建会话（根 TQPopupMenu + 节点表），启动异步流水线
// │  Why  : 右键不能在界面线程阻塞等 DBus（原实现 send_with_reply_and_block 三次）；非阻塞
// │        popup() 让主事件循环照常派发 DBus，应答到达再填充
// │  Who  : itemClicked、ItemActivationRequested
// │  When : 用户右键点托盘图标（或左键且 ItemIsMenu）
// │  Where: 本文件
// │  How  : 伪代码：同一条目已有会话 → destroyMenuSession（作废其在途的 AboutToShow/GetLayout——否则慢应答
// │          会按复用的堆地址命中下面的新会话，布局被填两遍——再关掉重开）；建根菜单、连接 activated/aboutToHide；
// │          menuStart(AboutToShow 0) → 应答后 GetLayout(0,-1) → menuFill → popup(pos) */
void SNITray::itemMenuRequested(SNIClient *c, const TQPoint &pos)
{
    if (!conn || !c)
        return;
    destroyMenuSession(menuSessionFor(c));   /* 空指针无害：函数内直接返回 */
    SNIMenuSession *s = new SNIMenuSession();
    s->item = c;
    s->path = c->menuPath;
    s->pos = pos;
    s->createdMs = sni_now_ms();
    s->root = new TQPopupMenu(0, "sni_dbusmenu");
    s->pops.append(s->root);
    SNIMenuSession::Node n;
    n.pop = s->root;
    n.dbusId = 0;
    n.lazy = false;
    n.fetched = true;
    n.fetching = false;
    s->nodes.append(n);
    connect(s->root, SIGNAL(activated(int)), this, SLOT(slotMenuActivated(int)));
    connect(s->root, SIGNAL(highlighted(int)), this, SLOT(slotMenuHighlighted(int)));
    connect(s->root, SIGNAL(aboutToHide()), this, SLOT(slotMenuHidden()));
    menuSessions.append(s);
    menuStart(c, SNI_PENDING_MENU_ABOUTTOSHOW, s, s->root, 0, -1);
}

/* 发出菜单流水线的某一步：AboutToShow(parentId) 或 GetLayout(parentId, depth, as[])。
 * 接口名先试 com.canonical.dbusmenu，条目记着是否已切到 org.kde.dbusmenu（见 menuReply） */
void SNITray::menuStart(SNIClient *c, int step, SNIMenuSession *s, TQPopupMenu *pop,
                        int parentId, int depth)
{
    if (!conn || !c || !s)
        return;
    const char *iface = c->menuIfaceKde ? "org.kde.dbusmenu" : "com.canonical.dbusmenu";
    DBusMessage *m = 0;
    if (step == SNI_PENDING_MENU_ABOUTTOSHOW) {
        m = dbus_message_new_method_call(c->service.utf8().data(), s->path.utf8().data(), iface, "AboutToShow");
        if (m) {
            dbus_int32_t id = parentId;
            dbus_message_append_args(m, DBUS_TYPE_INT32, &id, DBUS_TYPE_INVALID);
        }
    } else {
        m = dbus_message_new_method_call(c->service.utf8().data(), s->path.utf8().data(), iface, "GetLayout");
        if (m) {
            dbus_int32_t pid = parentId, d = depth;
            DBusMessageIter it, sub;
            dbus_message_iter_init_append(m, &it);
            dbus_message_iter_append_basic(&it, DBUS_TYPE_INT32, &pid);
            dbus_message_iter_append_basic(&it, DBUS_TYPE_INT32, &d);
            dbus_message_iter_open_container(&it, DBUS_TYPE_ARRAY, DBUS_TYPE_STRING_AS_STRING, &sub);
            dbus_message_iter_close_container(&it, &sub);
        }
    }
    sendMenuTracked(m, c, s, pop, parentId, depth, step);
}

/* ┌─ What : 菜单流水线的应答处理
// │  Who  : handleReply（SNI_PENDING_MENU_*）
// │  When : AboutToShow / GetLayout 的应答到达
// │  Where: 本文件
// │  How  : 伪代码——
// │          会话已销毁或目标菜单不在会话里 → 丢弃；指针 + 代号双校验：指针命中的会话必须就是发出
// │            该调用时的那一个（gen 相同）——先 findRef（只比指针、不解引用）再读 s->gen
// │          报错 UnknownMethod/Interface/Object 且尚未换过接口名 → 条目切到 org.kde.dbusmenu，
// │            重发同一步；其他错误：AboutToShow 失败不影响继续 GetLayout；GetLayout 失败且
// │            是根菜单 → 回退 ContextMenu(x,y) 并销毁会话（destroyMenuSession）；惰性子菜单失败 → 什么都不做
// │          GetLayout 成功：解析 (u revision, (ia{sv}av)) → 根：填满后 popup(pos)；
// │            惰性子菜单：填充、标记已取、重绘（TQt3 在 paintEvent 里按新内容重算尺寸） */
void SNITray::menuReply(DBusMessage *m, SNIPending &p)
{
    SNIClient *c = p.item;
    SNIMenuSession *s = (SNIMenuSession *)p.tag;
    /* 双校验：会话销毁时其待处理调用已在 destroyMenuSession 里作废，正常到不了这里；这里兜底——
       即便表里漏了，代号不同的会话（哪怕地址相同）也不认 */
    if (!c || !s || menuSessions.findRef(s) < 0 || s->gen != p.menuGen)
        return;
    TQPopupMenu *pop = p.menuPop;
    SNIMenuSession::Node *node = s->nodeFor(pop);
    if (!node)
        return;
    bool isError = dbus_message_get_type(m) == DBUS_MESSAGE_TYPE_ERROR;
    if (isError && !c->menuIfaceKde && sni_is_unknown_member_error(m)) {
        c->menuIfaceKde = true;
        if (node->fetching)
            node->fetching = false;
        menuStart(c, p.what, s, pop, p.menuParentId, p.menuDepth);
        return;
    }
    if (p.what == SNI_PENDING_MENU_ABOUTTOSHOW) {
        /* AboutToShow 只是让服务端现建菜单；它失败（任何错）都不影响继续拉布局 */
        menuStart(c, SNI_PENDING_MENU_GETLAYOUT, s, pop, p.menuParentId, p.menuDepth);
        return;
    }
    if (node->fetching)
        node->fetching = false;
    bool isRoot = (pop == s->root && p.menuParentId == 0);
    DBusMessageIter it, nodeIt;
    dbus_uint32_t rev = 0;
    bool parsed = false;
    if (!isError) {
        dbus_message_iter_init(m, &it);
        if (sni_iter_uint32(&it, rev) && dbus_message_iter_next(&it) &&
            dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_STRUCT) {
            dbus_message_iter_recurse(&it, &nodeIt);
            parsed = true;
        }
    }
    if (!parsed) {
        if (isRoot && !s->shown) {
            menuFallbackContextMenu(c, s->pos);
            destroyMenuSession(s);
        }
        return;
    }
    menuFill(s, pop, &nodeIt, 0);
    if (isRoot) {
        if (pop->count() == 0) {
            menuFallbackContextMenu(c, s->pos);
            destroyMenuSession(s);
            return;
        }
        s->shown = true;
        pop->popup(s->pos);
    } else {
        node->fetched = true;
        pop->update();
    }
}

/* 没有 dbusmenu 可用的条目：按 SNI 原始语义发 ContextMenu(x,y) */
void SNITray::menuFallbackContextMenu(SNIClient *c, const TQPoint &pos)
{
    if (!conn || !c || clients.findRef(c) < 0)
        return;
    DBusMessage *m = dbus_message_new_method_call(c->service.utf8().data(), c->objectPath.utf8().data(),
                                                  "org.kde.StatusNotifierItem", "ContextMenu");
    if (!m)
        return;
    dbus_int32_t xi = pos.x(), yi = pos.y();
    dbus_message_append_args(m, DBUS_TYPE_INT32, &xi, DBUS_TYPE_INT32, &yi, DBUS_TYPE_INVALID);
    dbus_connection_send(conn, m, 0);
    dbus_message_unref(m);
    scheduleFlush();
}

/* ┌─ What : 把一个布局节点 (ia{sv}av) 的子项填进弹出菜单
// │  Who  : menuReply（根与惰性子菜单）、menuAddNode（递归）
// │  When : GetLayout 应答到达
// │  Where: 本文件
// │  How  : 伪代码：node 已指向 (ia{sv}av) 的第一个字段 id（见下），跳过 id、属性字典，走到
// │          children 数组（元素为 VARIANT 包 STRUCT(ia{sv}av)）：recurse 变体得到结构、再 recurse
//          得到结构首字段，交给 menuAddNode；深度超过 SNI_MENU_MAX_DEPTH 即停（防环）
// │ 注意  : libdbus 的 dbus_message_iter_recurse 进入容器后，返回的迭代器停在容器的第一个
// │          子值上（对 STRUCT 即首字段 id，类型 'i'），不是停在容器本身——对它再 recurse
// │          等于对基本类型递归，libdbus 直接段错误（gdb 实证）。所以 node 直接当字段迭代器用 */
void SNITray::menuFill(SNIMenuSession *s, TQPopupMenu *pop, DBusMessageIter *node, int depth)
{
    if (depth > SNI_MENU_MAX_DEPTH)
        return;
    DBusMessageIter f, kids;
    f = *node;                         /* node 已是首字段迭代器 */
    if (dbus_message_iter_get_arg_type(&f) != DBUS_TYPE_INT32)
        return;
    if (!dbus_message_iter_next(&f) || dbus_message_iter_get_arg_type(&f) != DBUS_TYPE_ARRAY)
        return;
    if (!dbus_message_iter_next(&f) || dbus_message_iter_get_arg_type(&f) != DBUS_TYPE_ARRAY)
        return;
    dbus_message_iter_recurse(&f, &kids);
    while (dbus_message_iter_get_arg_type(&kids) == DBUS_TYPE_VARIANT) {
        DBusMessageIter v, one;
        dbus_message_iter_recurse(&kids, &v);
        if (dbus_message_iter_get_arg_type(&v) == DBUS_TYPE_STRUCT) {
            dbus_message_iter_recurse(&v, &one);
            menuAddNode(s, pop, &one, depth + 1);
        }
        dbus_message_iter_next(&kids);
    }
}

/* DBusMenu 的助记符约定："_" 标记下一个字符为助记键，"__" 转义为字面下划线 → TQt 的 "&" */
static TQString sniMenuMnemonic(const TQString &label)
{
    TQString text = label;
    text.replace(TQString("__"), TQString(TQChar(1)));
    text.replace(TQString("_"), TQString("&"));
    text.replace(TQString(TQChar(1)), TQString("_"));
    return text;
}

/* 菜单项小图标（16x16）：icon-name 按名取图（symbolic 按菜单前景色重着色），否则 icon-data 解码 */
static TQPixmap sniMenuIcon(const TQString &iconName, const TQImage &iconData, const TQColor &fg)
{
    TQImage img;
    if (!iconName.isEmpty())
        img = sniLoadNamedIcon(iconName, TQString::null, fg);
    if (img.isNull() && !iconData.isNull())
        img = iconData;
    if (img.isNull())
        return TQPixmap();
    if (img.depth() != 32)
        img = img.convertDepth(32);
    TQImage sc = img.smoothScale(16, 16);
    sc.setAlphaBuffer(true);
    TQPixmap pm;
    pm.convertFromImage(sc);
    return pm;
}

/* ┌─ What : 把一个布局节点加进弹出菜单：分隔线 / 普通条目 / 子菜单
// │  Why  : DBusMenu 条目属性 label/type/enabled/visible/toggle-state 与 icon-name、icon-data 同 TQPopupMenu 的
// │        文本/分隔线/图标/可用态/勾选态一一对应；children-display=submenu 而无子项的是惰性
// │        子菜单——留一个空 TQPopupMenu，打开时再 AboutToShow(id)+GetLayout(id,1) 填充
// │  Who  : menuFill
// │  When : GetLayout 应答解析
// │  Where: 本文件
// │  How  : 伪代码：
// │          解析 id、属性字典（label/type/enabled/visible/toggle-type/toggle-state/icon-name/
// │            icon-data/children-display）、children 数组是否非空
// │          visible=false → 不显示；type=separator → insertSeparator
// │          children-display=submenu → 建子 TQPopupMenu（本会话拥有，挂 activated/aboutToShow），
// │            登记节点（lazy = 无子项；有子项则立即递归填充），父节点记 TQt id ↔ dbus id
// │          否则 insertItem（带小图标）；enabled=false → 不可用；checkmark/radio + toggle-state → 勾选
// │          全程 TQt 条目 id 与 dbusmenu id 的映射按弹出菜单分别记录（TQt3 的 id 只在单个菜单内唯一） */
void SNITray::menuAddNode(SNIMenuSession *s, TQPopupMenu *pop, DBusMessageIter *node, int depth)
{
    if (depth > SNI_MENU_MAX_DEPTH)
        return;
    /* node 已是 (ia{sv}av) 的首字段迭代器（libdbus 语义见 menuFill 注释），直接拷贝使用 */
    DBusMessageIter f;
    f = *node;
    int id = -1;
    if (!sni_iter_int32(&f, id))
        return;
    TQString label, type, iconName, toggleType, childrenDisplay;
    bool enabled = true, visible = true;
    int toggleState = -1;
    TQImage iconImg;
    if (dbus_message_iter_next(&f) && dbus_message_iter_get_arg_type(&f) == DBUS_TYPE_ARRAY &&
        dbus_message_iter_get_element_type(&f) == DBUS_TYPE_DICT_ENTRY) {
        DBusMessageIter dict;
        dbus_message_iter_recurse(&f, &dict);
        while (dbus_message_iter_get_arg_type(&dict) == DBUS_TYPE_DICT_ENTRY) {
            DBusMessageIter ent, val;
            TQString key;
            dbus_message_iter_recurse(&dict, &ent);
            if (sni_iter_string(&ent, key) && dbus_message_iter_next(&ent) &&
                dbus_message_iter_get_arg_type(&ent) == DBUS_TYPE_VARIANT) {
                dbus_message_iter_recurse(&ent, &val);
                if (key == "label")
                    sni_iter_string(&val, label);
                else if (key == "type")
                    sni_iter_string(&val, type);
                else if (key == "enabled")
                    sni_iter_bool(&val, enabled);
                else if (key == "visible")
                    sni_iter_bool(&val, visible);
                else if (key == "icon-name")
                    sni_iter_string(&val, iconName);
                else if (key == "toggle-type")
                    sni_iter_string(&val, toggleType);
                else if (key == "toggle-state")
                    sni_iter_int32(&val, toggleState);
                else if (key == "children-display")
                    sni_iter_string(&val, childrenDisplay);
                else if (key == "icon-data" && iconImg.isNull() &&
                         dbus_message_iter_get_arg_type(&val) == DBUS_TYPE_ARRAY &&
                         dbus_message_iter_get_element_type(&val) == DBUS_TYPE_BYTE) {
                    DBusMessageIter bytes;
                    dbus_message_iter_recurse(&val, &bytes);
                    const unsigned char *data = 0;
                    int n = 0;
                    dbus_message_iter_get_fixed_array(&bytes, (void *)&data, &n);
                    if (data && n > 0 && n < 4 * 1024 * 1024) {
                        TQImage raw;
                        if (raw.loadFromData((const uchar *)data, (uint)n)) {
                            if (raw.depth() != 32)
                                raw = raw.convertDepth(32);
                            if (raw.hasAlphaBuffer()) {
                                raw.setAlphaBuffer(true);
                            } else {
                                for (int y = 0; y < raw.height(); y++) {
                                    unsigned int *px = (unsigned int *)raw.scanLine(y);
                                    for (int x = 0; x < raw.width(); x++)
                                        px[x] |= 0xff000000u;
                                }
                            }
                            iconImg = raw;
                        }
                    }
                }
            }
            dbus_message_iter_next(&dict);
        }
    }
    bool hasKids = false;
    if (dbus_message_iter_next(&f) && dbus_message_iter_get_arg_type(&f) == DBUS_TYPE_ARRAY) {
        DBusMessageIter kids;
        dbus_message_iter_recurse(&f, &kids);
        hasKids = (dbus_message_iter_get_arg_type(&kids) == DBUS_TYPE_VARIANT);
    }
    if (!visible)
        return;
    if (type == "separator") {
        pop->insertSeparator();
        return;
    }
    SNIMenuSession::Node *pn = s->nodeFor(pop);
    TQColor fg = pop->palette().active().text();
    TQString text = sniMenuMnemonic(label);
    if (childrenDisplay == "submenu") {
        TQPopupMenu *sub = new TQPopupMenu(0, "sni_dbusmenu_sub");
        s->pops.append(sub);
        TQPixmap pm = sniMenuIcon(iconName, iconImg, fg);
        int qt = pm.isNull() ? pop->insertItem(text, sub) : pop->insertItem(pm, text, sub);
        if (!enabled)
            pop->setItemEnabled(qt, false);
        SNIMenuSession::Node n;
        n.pop = sub;
        n.dbusId = id;
        n.lazy = !hasKids;
        n.fetched = hasKids;
        n.fetching = false;
        s->nodes.append(n);
        connect(sub, SIGNAL(activated(int)), this, SLOT(slotMenuActivated(int)));
        connect(sub, SIGNAL(highlighted(int)), this, SLOT(slotMenuHighlighted(int)));
        connect(sub, SIGNAL(aboutToShow()), this, SLOT(slotMenuAboutToShow()));
        if (hasKids)
            menuFill(s, sub, node, depth);
        if (pn) {
            pn->qtToDbus.insert(qt, id);
            pn->dbusToQt.insert(id, qt);
        }
        return;
    }
    TQPixmap pm = sniMenuIcon(iconName, iconImg, fg);
    int qt = pm.isNull() ? pop->insertItem(text) : pop->insertItem(pm, text);
    if (pn) {
        pn->qtToDbus.insert(qt, id);
        pn->dbusToQt.insert(id, qt);
    }
    if (!enabled)
        pop->setItemEnabled(qt, false);
    if ((toggleType == "checkmark" || toggleType == "radio") && toggleState >= 0) {
        pop->setCheckable(true);
        pop->setItemChecked(qt, toggleState == 1);
    }
}

/* 菜单条目被选中 → Event(id,"clicked",<i32 0>,时间戳)。TQt3 先发 aboutToHide 再发 activated，
 * 会话的销毁经 slotMenuHidden 延迟到事件循环安全点，这里的会话一定还活着 */
void SNITray::slotMenuActivated(int qtId)
{
    TQPopupMenu *pop = (TQPopupMenu *)sender();
    if (!pop)
        return;
    for (SNIMenuSession *s = menuSessions.first(); s; s = menuSessions.next()) {
        SNIMenuSession::Node *n = s->nodeFor(pop);
        if (n && n->qtToDbus.contains(qtId)) {
            const char *iface = s->item->menuIfaceKde ? "org.kde.dbusmenu" : "com.canonical.dbusmenu";
            menuEvent(s->item, s->path.utf8().data(), iface, n->qtToDbus[qtId], "clicked");
            return;
        }
    }
}

/* 惰性子菜单被打开：AboutToShow(id) → GetLayout(id,1)，应答到达后填充 */
void SNITray::slotMenuAboutToShow()
{
    TQPopupMenu *pop = (TQPopupMenu *)sender();
    if (!pop)
        return;
    for (SNIMenuSession *s = menuSessions.first(); s; s = menuSessions.next()) {
        SNIMenuSession::Node *n = s->nodeFor(pop);
        if (n && n->lazy && !n->fetched && !n->fetching) {
            n->fetching = true;
            menuStart(s->item, SNI_PENDING_MENU_ABOUTTOSHOW, s, pop, n->dbusId, 1);
            return;
        }
    }
}

/* 高亮到惰性子菜单项：提前预取（用户移进去时通常已经填好） */
void SNITray::slotMenuHighlighted(int qtId)
{
    TQPopupMenu *pop = (TQPopupMenu *)sender();
    if (!pop)
        return;
    for (SNIMenuSession *s = menuSessions.first(); s; s = menuSessions.next()) {
        SNIMenuSession::Node *n = s->nodeFor(pop);
        if (!n)
            continue;
        SNIMenuSession::Node *child = s->nodeByItem(pop, qtId);
        if (child && child->lazy && !child->fetched && !child->fetching) {
            child->fetching = true;
            menuStart(s->item, SNI_PENDING_MENU_ABOUTTOSHOW, s, child->pop, child->dbusId, 1);
        }
        return;
    }
}

/* 顶层代理菜单关闭：此刻还在 TQPopupMenu::hide() 栈内，销毁推到事件循环安全点 */
void SNITray::slotMenuHidden()
{
    TQTimer::singleShot(0, this, SLOT(slotMenuCleanup()));
}

/* ┌─ What : 事件循环安全点：销毁根菜单已不可见的会话（经 destroyMenuSession，连同其待处理调用一起作废）
// │  Why  : 关闭时只安排不销毁（见 slotMenuHidden）；这里若还像以前那样直接 menuSessions.remove，会话的在途
// │        AboutToShow/GetLayout 就成了无主调用——地址复用后被新会话认领，菜单翻倍
// │  Who  : slotMenuHidden 的单发定时器
// │  When : 菜单关闭后的下一轮事件循环
// │  Where: 本文件
// │  How  : 伪代码：先收集「根菜单不存在或不可见」的会话，再逐个 destroyMenuSession（遍历中不删，避免迭代器失效） */
void SNITray::slotMenuCleanup()
{
    QPtrList<SNIMenuSession> dead;
    dead.setAutoDelete(false);
    for (SNIMenuSession *s = menuSessions.first(); s; s = menuSessions.next())
        if (!s->root || !s->root->isVisible())
            dead.append(s);
    for (SNIMenuSession *s = dead.first(); s; s = dead.next())
        destroyMenuSession(s);
}

/* Event(id, eventId, variant int32 0, timestamp)：规范要求 clicked 的 data 是 int32 0 */
void SNITray::menuEvent(SNIClient *c, const char *path, const char *iface, int itemId,
                        const char *eventId)
{
    if (!conn || !c || clients.findRef(c) < 0)
        return;
    DBusMessage *m = dbus_message_new_method_call(c->service.utf8().data(), path, iface, "Event");
    if (!m)
        return;
    dbus_int32_t id = itemId, data = 0;
    dbus_uint32_t ts = (dbus_uint32_t)(TQDateTime::currentDateTime().toTime_t() * 1000);
    DBusMessageIter it, vit;
    dbus_message_iter_init_append(m, &it);
    dbus_message_iter_append_basic(&it, DBUS_TYPE_INT32, &id);
    dbus_message_iter_append_basic(&it, DBUS_TYPE_STRING, &eventId);
    dbus_message_iter_open_container(&it, DBUS_TYPE_VARIANT, DBUS_TYPE_INT32_AS_STRING, &vit);
    dbus_message_iter_append_basic(&vit, DBUS_TYPE_INT32, &data);
    dbus_message_iter_close_container(&it, &vit);
    dbus_message_iter_append_basic(&it, DBUS_TYPE_UINT32, &ts);
    dbus_connection_send(conn, m, 0);
    dbus_message_unref(m);
    scheduleFlush();
}

/* ItemsPropertiesUpdated(a(ia{sv}) updated, a(ia{sv}) removed)：就地更新已显示菜单里的条目
 * （文本/可用态/勾选态）；结构变化不做，等下次打开重取——至少不能崩。
 * s 是 handleMenuSignal 已按（发送者, 菜单路径）归属并核对过路径的会话，这里不再按发送者找 */
void SNITray::menuPropertiesUpdated(DBusMessageIter *it, SNIMenuSession *s)
{
    if (!s)
        return;
    if (dbus_message_iter_get_arg_type(it) != DBUS_TYPE_ARRAY ||
        dbus_message_iter_get_element_type(it) != DBUS_TYPE_STRUCT)
        return;
    DBusMessageIter arr;
    dbus_message_iter_recurse(it, &arr);
    while (dbus_message_iter_get_arg_type(&arr) == DBUS_TYPE_STRUCT) {
        DBusMessageIter st, dict;
        int id = -1;
        dbus_message_iter_recurse(&arr, &st);
        if (sni_iter_int32(&st, id) && dbus_message_iter_next(&st) &&
            dbus_message_iter_get_arg_type(&st) == DBUS_TYPE_ARRAY &&
            dbus_message_iter_get_element_type(&st) == DBUS_TYPE_DICT_ENTRY) {
            TQPopupMenu *pop = 0;
            int qt = -1;
            for (TQValueList<SNIMenuSession::Node>::Iterator n = s->nodes.begin(); n != s->nodes.end(); ++n) {
                if ((*n).pop && (*n).dbusToQt.contains(id)) {
                    pop = (*n).pop;
                    qt = (*n).dbusToQt[id];
                    break;
                }
            }
            if (pop && qt >= 0) {
                TQString label;
                int toggleState = -1;
                bool enabled = true, haveLabel = false, haveEnabled = false, haveToggle = false;
                dbus_message_iter_recurse(&st, &dict);
                while (dbus_message_iter_get_arg_type(&dict) == DBUS_TYPE_DICT_ENTRY) {
                    DBusMessageIter ent, val;
                    TQString key;
                    dbus_message_iter_recurse(&dict, &ent);
                    if (sni_iter_string(&ent, key) && dbus_message_iter_next(&ent) &&
                        dbus_message_iter_get_arg_type(&ent) == DBUS_TYPE_VARIANT) {
                        dbus_message_iter_recurse(&ent, &val);
                        if (key == "label")
                            haveLabel = sni_iter_string(&val, label);
                        else if (key == "enabled")
                            haveEnabled = sni_iter_bool(&val, enabled);
                        else if (key == "toggle-state")
                            haveToggle = sni_iter_int32(&val, toggleState);
                    }
                    dbus_message_iter_next(&dict);
                }
                if (haveLabel)
                    pop->changeItem(qt, sniMenuMnemonic(label));
                if (haveEnabled)
                    pop->setItemEnabled(qt, enabled);
                if (haveToggle && toggleState >= 0) {
                    pop->setCheckable(true);
                    pop->setItemChecked(qt, toggleState == 1);
                }
                pop->update();
            }
        }
        dbus_message_iter_next(&arr);
    }
}

/* ───────────────────────── 溢出面板 ───────────────────────── */

/* ┌─ What : 在溢出按钮旁弹出含其余图标的面板
// │  Who  : SNIOverflowButton::mousePressEvent
// │  When : 用户点击溢出按钮
// │  Where: 本文件
// │  How  : 伪代码：收集 overflowed 且可见的条目 → WType_Popup 面板里按面板朝向排成一行/一列，
// │          每格是绑定同一指示器的代理控件（带同样工具提示）；贴底面板弹在按钮上方、贴右
// │          竖面板弹在左侧；按屏幕矩形钳位；show() */
void SNITray::showOverflow()
{
    if (overPopup || !overBtn || !dockArea)
        return;
    TQPtrList<SNIClient> list;
    list.setAutoDelete(false);
    for (SNIClient *c = clients.first(); c; c = clients.next())
        if (c->overflowed && itemShown(c))
            list.append(c);
    if (list.isEmpty())
        return;
    int cs = cell, pad = 2, pitch = cs + 2, fw = 2;
    int n = (int)list.count();
    overPopup = new SNITrayOverflowPopup(this);
    if (panelHorizontal)
        overPopup->setFixedSize(2 * fw + 2 * pad + n * pitch - 2, 2 * fw + 2 * pad + cs);
    else
        overPopup->setFixedSize(2 * fw + 2 * pad + cs, 2 * fw + 2 * pad + n * pitch - 2);
    int i = 0;
    for (SNIClient *c = list.first(); c; c = list.next(), i++) {
        SNIItemWidget *w = new SNIItemWidget(this, c, overPopup, true);
        if (!c->tipText.isEmpty())
            TQToolTip::add(w, c->tipText);
        if (panelHorizontal)
            w->setGeometry(fw + pad + i * pitch, fw + pad, cs, cs);
        else
            w->setGeometry(fw + pad, fw + pad + i * pitch, cs, cs);
        w->show();
    }
    TQPoint bg = overBtn->mapToGlobal(TQPoint(0, 0));
    int bw = overBtn->width(), bh = overBtn->height();
    int x, y;
    if (panelHorizontal) {
        x = bg.x() + bw - overPopup->width();
        y = panelAtBottomOrRight ? bg.y() - overPopup->height() - 1 : bg.y() + bh + 1;
    } else {
        y = bg.y() + bh - overPopup->height();
        x = panelAtBottomOrRight ? bg.x() - overPopup->width() - 1 : bg.x() + bw + 1;
    }
    TQRect screen = tqApp->desktop()->screenGeometry(bg);
    if (x < screen.left())
        x = screen.left();
    if (x + overPopup->width() - 1 > screen.right())
        x = screen.right() - overPopup->width() + 1;
    if (y < screen.top())
        y = screen.top();
    if (y + overPopup->height() - 1 > screen.bottom())
        y = screen.bottom() - overPopup->height() + 1;
    overPopup->move(x, y);
    overPopup->show();
}

/* 关闭并延迟销毁溢出面板（hide() 同步释放 TQt 的弹出抓取；控件随面板一起销毁） */
void SNITray::closeOverflow()
{
    if (!overPopup)
        return;
    TQFrame *p = overPopup;
    overPopup = 0;
    p->hide();
    p->deleteLater();
}

#include "snitray.moc"
