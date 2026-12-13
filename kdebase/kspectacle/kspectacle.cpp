/* kspectacle.cpp — KDE 1 版 Spectacle：程序入口、命令行、截图引擎、主窗口
 * Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
 *
 * ┌─ What : KDE 1 / TQt3 上的 Spectacle 截图工具本体
 * │ Why  : 替换 1999 年的 ksnapshot（交互陈旧、字体硬编码、保存类型失效）。Spectacle 本体
 * │        依赖 Qt6/KF6/QML 搬不进 KDE 1，故按其对外行为重写；界面用 KDE 1 部件实现。
 * │ Who  : 用户从 K 菜单 / 命令行 / DBus / Print 键启动；现代程序经 org.kde.Spectacle 调用。
 * │ When : 进程启动后按命令行进入三种启动模式之一：图形界面（缺省）/ 后台（-b）/ DBus 激活（-s）。
 * │ Where: kdebase/kspectacle。参照版本：KDE Spectacle 6.8.3（invent.kde.org/graphics/spectacle）
 * │ How  : 对外行为逐项对齐 Spectacle：
 * │          截图模式   全屏 / 当前屏幕 / 活动窗口 / 光标所在窗口 / 绘制矩形区域
 * │          命令行     选项同名同义（见 printUsage()）
 * │          DBus       org.kde.Spectacle（见 spectacledbus.h）
 * │          保存       默认存到「图片/屏幕截图」，文件名「屏幕截图_<yyyyMMdd>_<HHmmss>.png」，
 * │                     重名自动加 -1、-2……；格式按扩展名，无扩展名用默认格式 PNG
 * │          界面用语   逐条取自 Spectacle 的 zh_CN 官方翻译（kdebase/po/zh_CN.UTF-8/kspectacle.po）
 * │        不在移植范围（KDE 1 没有对应管线）：录屏、OCR、标注编辑器（「编辑」改为调 kpaint）。
 * └────────────────────────────────────────────────────────────────────────────
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <config.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <poll.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>

#include <qapplication.h>
#include <qpushbutton.h>
#include <qlayout.h>
#include <qbuttongroup.h>
#include <qradiobutton.h>
#include <qcheckbox.h>
#include <qspinbox.h>
#include <qlabel.h>
#include <qpainter.h>
#include <qpixmap.h>
#include <qimage.h>
#include <qclipboard.h>
#include <qtimer.h>
#include <qdatetime.h>
#include <qdir.h>
#include <qfile.h>
#include <qfileinfo.h>
#include <qpopupmenu.h>
#include <qtextstream.h>
#include <qcursor.h>
#include <qregexp.h>
#include <qtooltip.h>

#include <kapp.h>
#include <klocale.h>
#include <kconfig.h>
#include <kfiledialog.h>
#include <kprocess.h>
#include <kmsgbox.h>

#include "kspectacle.h"
#include "regionselect.h"
#include "spectacledbus.h"

/* 头文件顺序（三条约束的交集）：
 *   ① X11 头的 Bool/Status 宏会击穿其后首次拉入的 TQt3 头 → 所有 TQt/KDE 头必须排在 X11 之前
 *   ② X11 扩展头（Xrandr/Xfixes/Xrender）的函数声明以宏形式的 Status 作返回类型 → 必须在
 *      摘宏之前解析
 *   ③ kwm.h 在末尾摘掉 Bool/Status 宏（为的是其后还能再拉 TQt3 头）
 * 故：TQt/KDE 头 → X11 头 → kwm.h。 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/Xatom.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/Xfixes.h>
#include <kwm.h>

/* 程序图标（由 Spectacle 的图标缩小生成，见 kspectacle.xpm 的说明） */
#include "kspectacle.xpm"

#define KSPEC_VERSION "6.8.3"
#define KSPEC_CONFIG_GROUP "General"

/* ══════════════════════ 小工具 ══════════════════════ */

/* 睡 usec 微秒（不处理事件）。用 nanosleep 而不是 usleep：后者在 POSIX.1-2008 已被删除 */
static void sleepUs(long usec)
{
    struct timespec ts;
    ts.tv_sec = usec / 1000000L;
    ts.tv_nsec = (usec % 1000000L) * 1000L;
    while (nanosleep(&ts, &ts) != 0 && errno == EINTR)
        ;
}

static void sleepMs(int msec)
{
    /* 等待期间继续处理事件（DBus、定时器不至于饿死） */
    for (int i = 0; i < msec; i += 20) {
        sleepUs(20 * 1000);
        qApp->processEvents();
    }
}

/* mkdir -p */
static void mkpath(const QString &path)
{
    QString p;
    QStringList parts = QStringList::split('/', path, TRUE);
    for (unsigned i = 0; i < parts.count(); i++) {
        p += parts[i];
        if (!p.isEmpty())
            mkdir((const char *)p.utf8(), 0700);
        p += "/";
    }
}

/* 用 printf 风格把译文里的占位符填上（KDE 1 的译文是 printf 风格） */
static QString tr2(const char *text, const QString &a, const QString &b)
{
    QCString ua = a.utf8(), ub = b.utf8();
    QString out;
    out.sprintf(text, (const char *)ua, (const char *)ub);
    return out;
}

/* Spectacle 的通知文案带 <link url="…">…</link>，Qt 富文本用的是 <a href="…">…</a> */
static QString linkToAnchor(QString s)
{
    s.replace(QRegExp("<link url=\""), "<a href=\"");
    s.replace("</link>", "</a>");
    return s;
}

/* ══════════════════════ X11 截图原语 ══════════════════════ */

static Display *xdpy() { return qt_xdisplay(); }
static Window xroot() { return DefaultRootWindow(xdpy()); }

static int lowbit(unsigned long m)
{
    int i = 0;
    if (!m) return 0;
    while (!(m & (1UL << i))) i++;
    return i;
}

static int scale8(int c, int max)
{
    return max == 255 ? c : (c * 255 + max / 2) / max;
}

/* ┌─ What : XImage（24/32 位真彩）→ TQImage（32 位）
 * │ How  : 伪代码：
 *          掩码是标准的 0xff0000/0xff00/0xff、每像素 32 位、小端 → 整行 memcpy 后补 alpha
 *          否则逐像素：按字节序拼出像素值 → 用各通道掩码取出分量并拉伸到 0-255 */
static bool xImageToQImage(const XImage *xi, QImage &img)
{
    if (!xi || xi->width <= 0 || xi->height <= 0 || xi->bits_per_pixel < 24 || xi->bits_per_pixel > 32)
        return false;
    img = QImage(xi->width, xi->height, 32);
    int rs = lowbit(xi->red_mask), gs = lowbit(xi->green_mask), bs = lowbit(xi->blue_mask);
    int rmax = (int)(xi->red_mask >> rs), gmax = (int)(xi->green_mask >> gs), bmax = (int)(xi->blue_mask >> bs);
    bool simple = (xi->bits_per_pixel == 32 && xi->byte_order == LSBFirst
                   && xi->red_mask == 0xff0000 && xi->green_mask == 0xff00 && xi->blue_mask == 0xff);
    int bpp = xi->bits_per_pixel / 8;
    for (int y = 0; y < xi->height; y++) {
        const unsigned char *src = (const unsigned char *)xi->data + (size_t)y * xi->bytes_per_line;
        QRgb *dst = (QRgb *)img.scanLine(y);
        if (simple) {
            memcpy(dst, src, (size_t)xi->width * 4);
            for (int x = 0; x < xi->width; x++)
                dst[x] |= 0xff000000;
            continue;
        }
        for (int x = 0; x < xi->width; x++, src += bpp) {
            unsigned long v = 0;
            if (xi->byte_order == LSBFirst) {
                for (int b = bpp - 1; b >= 0; b--) v = (v << 8) | src[b];
            } else {
                for (int b = 0; b < bpp; b++) v = (v << 8) | src[b];
            }
            dst[x] = qRgba(scale8((int)((v & xi->red_mask) >> rs), rmax),
                           scale8((int)((v & xi->green_mask) >> gs), gmax),
                           scale8((int)((v & xi->blue_mask) >> bs), bmax), 0xff);
        }
    }
    return true;
}

/* 整个虚拟桌面的范围 */
static QRect screenRect()
{
    return QRect(0, 0, QApplication::desktop()->width(), QApplication::desktop()->height());
}

/* 指针位置（根窗坐标） */
static QPoint pointerPos()
{
    Window r, c;
    int rx, ry, wx, wy;
    unsigned int mask;
    if (!XQueryPointer(xdpy(), xroot(), &r, &c, &rx, &ry, &wx, &wy, &mask))
        return QPoint(0, 0);
    return QPoint(rx, ry);
}

/* 光标所在的那块屏幕（RandR 1.3 的 CRTc 几何）；取不到就是整个根窗 */
static QRect monitorAtPointer()
{
    QRect whole = screenRect();
    int ev, er;
    QPoint p = pointerPos();
    if (XRRQueryExtension(xdpy(), &ev, &er)) {
        XRRScreenResources *res = XRRGetScreenResources(xdpy(), xroot());
        if (res) {
            for (int i = 0; i < res->ncrtc; i++) {
                XRRCrtcInfo *ci = XRRGetCrtcInfo(xdpy(), res, res->crtcs[i]);
                if (!ci)
                    continue;
                QRect r(ci->x, ci->y, (int)ci->width, (int)ci->height);
                bool hit = (ci->mode != None && r.isValid() && r.contains(p));
                XRRFreeCrtcInfo(ci);
                if (hit) {
                    XRRFreeScreenResources(res);
                    return r;
                }
            }
            XRRFreeScreenResources(res);
        }
    }
    return whole;
}

/* 抓一块屏幕区域（根窗坐标，越界部分裁掉）。
 * 总是从根窗抓：会话合成器在场时根窗即合成输出，与用户所见一致 */
static bool grabScreenRect(const QRect &r, QImage &img)
{
    QRect g = r & screenRect();
    if (g.isEmpty())
        return false;
    XImage *xi = XGetImage(xdpy(), xroot(), g.x(), g.y(), (unsigned)g.width(), (unsigned)g.height(),
                           AllPlanes, ZPixmap);
    if (!xi)
        return false;
    bool ok = xImageToQImage(xi, img);
    XDestroyImage(xi);
    return ok;
}

/* 窗口在屏幕上的范围（含边框） */
static QRect windowRect(Window w)
{
    XWindowAttributes a;
    if (!w || !XGetWindowAttributes(xdpy(), w, &a))
        return QRect();
    int x = 0, y = 0;
    Window rr;
    XTranslateCoordinates(xdpy(), w, xroot(), 0, 0, &x, &y, &rr);
    return QRect(x - a.border_width, y - a.border_width,
                 a.width + 2 * a.border_width, a.height + 2 * a.border_width);
}

static bool isOverrideRedirect(Window w)
{
    XWindowAttributes a;
    if (!w || !XGetWindowAttributes(xdpy(), w, &a))
        return false;
    return a.override_redirect != 0;
}

/* 抓窗口自身的画面（含子窗）。窗口自身不是 24/32 位真彩（如伪彩色视觉）时，
 * 退回从根窗抓它所占的那块屏幕 */
static bool grabWindowImage(Window w, QRect &rectOut, QImage &img)
{
    XWindowAttributes a;
    if (!w || !XGetWindowAttributes(xdpy(), w, &a) || a.width <= 0 || a.height <= 0)
        return false;
    rectOut = QRect(windowRect(w).topLeft(), QSize(a.width + 2 * a.border_width, a.height + 2 * a.border_width));
    if (a.depth >= 24) {
        XImage *xi = XGetImage(xdpy(), w, 0, 0, (unsigned)a.width, (unsigned)a.height, AllPlanes, ZPixmap);
        if (xi) {
            bool ok = xImageToQImage(xi, img);
            XDestroyImage(xi);
            if (ok)
                return true;
        }
    }
    QImage screen;
    if (!grabScreenRect(rectOut, screen))
        return false;
    img = screen;
    return true;
}

/* 是否带 WM_STATE（即窗口管理器纳管的客户窗） */
static bool hasWmState(Window w)
{
    Atom type = None;
    int fmt = 0;
    unsigned long n = 0, left = 0;
    unsigned char *data = 0;
    Atom a = XInternAtom(xdpy(), "WM_STATE", False);
    if (XGetWindowProperty(xdpy(), w, a, 0, 0, False, AnyPropertyType, &type, &fmt, &n, &left, &data)
        == Success) {
        if (data) XFree(data);
        return type != None;
    }
    return false;
}

/* 框架窗里的客户窗（最上层那个带 WM_STATE 的子窗）；没有返回 0 */
static Window clientInFrame(Window frame)
{
    Window r, p, *children = 0;
    unsigned int n = 0;
    if (!XQueryTree(xdpy(), frame, &r, &p, &children, &n))
        return 0;
    Window client = 0;
    for (int i = (int)n - 1; i >= 0 && !client; i--)
        if (hasWmState(children[i]))
            client = children[i];
    if (children) XFree(children);
    return client;
}

/* 客户窗的框架窗（窗口管理器把它放进去的那层）；没被包就是它自己 */
static Window frameOf(Window client)
{
    Window r, p, *children = 0;
    unsigned int n = 0;
    if (!XQueryTree(xdpy(), client, &r, &p, &children, &n))
        return client;
    if (children) XFree(children);
    return (p && p != xroot()) ? p : client;
}

/* 根窗下、指针处的那个子窗（客户窗的框架窗，或弹出菜单一类的覆盖重定向窗） */
static Window topLevelAtPointer()
{
    Window r, c;
    int rx, ry, wx, wy;
    unsigned int mask;
    if (!XQueryPointer(xdpy(), xroot(), &r, &c, &rx, &ry, &wx, &wy, &mask))
        return 0;
    return c;
}

static Window transientForOf(Window popup)
{
    Window t = 0;
    if (!XGetTransientForHint(xdpy(), popup, &t) || !t || t == xroot())
        return KWM::activeWindow();
    return t;
}

/* ┌─ What : 把鼠标指针叠到截图上
 * │ Why  : X 抓屏不含指针；Spectacle 的「包含鼠标指针」选项。
 * │ How  : 伪代码：XFixesGetCursorImage 取当前指针图像（ARGB，含热点）→
 *            换算到图像坐标 = (指针原点 − 热点 − 截图区域原点) → 逐像素按 alpha 混合 */
static void compositePointer(QImage &img, const QRect &rect)
{
    int ev, er;
    if (!XFixesQueryExtension(xdpy(), &ev, &er))
        return;
    XFixesCursorImage *ci = XFixesGetCursorImage(xdpy());
    if (!ci)
        return;
    int ox = (int)ci->x - (int)ci->xhot - rect.x();
    int oy = (int)ci->y - (int)ci->yhot - rect.y();
    for (unsigned y = 0; y < ci->height; y++) {
        int sy = oy + (int)y;
        if (sy < 0 || sy >= img.height())
            continue;
        QRgb *line = (QRgb *)img.scanLine(sy);
        for (unsigned x = 0; x < ci->width; x++) {
            int sx = ox + (int)x;
            if (sx < 0 || sx >= img.width())
                continue;
            unsigned long p = ci->pixels[y * ci->width + x];
            int a = (int)((p >> 24) & 0xff);
            if (!a)
                continue;
            QRgb d = line[sx];
            line[sx] = qRgba((int)(((p >> 16) & 0xff) * a + qRed(d) * (255 - a)) / 255,
                             (int)(((p >> 8) & 0xff) * a + qGreen(d) * (255 - a)) / 255,
                             (int)((p & 0xff) * a + qBlue(d) * (255 - a)) / 255, 0xff);
        }
    }
    XFree(ci);
}

/* 解析 ~/.config/user-dirs.dirs 里的一个目录项（freedesktop 用户目录约定）。
 * key 传 "PICTURES_DIR" 这样的后缀。 */
static QString xdgUserDir(const char *key, const QString &fallback)
{
    QFile f(QDir::homeDirPath() + "/.config/user-dirs.dirs");
    if (!f.open(IO_ReadOnly))
        return fallback;
    QTextStream ts(&f);
    QString want = QString("XDG_") + key;
    QString line;
    while (!(line = ts.readLine()).isNull()) {
        if (!line.startsWith(want))
            continue;
        int q1 = line.find('"'), q2 = line.findRev('"');
        if (q1 < 0 || q2 <= q1)
            continue;
        QString v = line.mid(q1 + 1, q2 - q1 - 1);
        if (v.left(5) == "$HOME")
            v = QDir::homeDirPath() + v.mid(5);
        return v;
    }
    return fallback;
}

/* 文件名里的非法字符换成下划线；去掉首尾空白 */
QString KSpectacle::sanitizeName(const QString &s)
{
    QString r;
    for (unsigned i = 0; i < s.length(); i++) {
        QChar c = s.at(i);
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<'
            || c == '>' || c == '|' || (c.unicode() < 0x20))
            r += '_';
        else
            r += c;
    }
    return r.stripWhiteSpace();
}

/* ══════════════════════ 画幅视图 ══════════════════════ */

KSpecView::KSpecView(QWidget *parent, const char *name)
    : QScrollView(parent, name), m_scale(1.0)
{
    setFrameStyle(QFrame::WinPanel | QFrame::Sunken);
    setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding));
    viewport()->setBackgroundMode(PaletteDark);
}

QSize KSpecView::sizeHint() const
{
    return QSize(560, 400);
}

void KSpecView::setImage(const QImage &image)
{
    m_image = image;
    m_pixmap = QPixmap();
    updateScale();
    repaintContents(FALSE);
}

void KSpecView::resizeEvent(QResizeEvent *e)
{
    QScrollView::resizeEvent(e);
    updateScale();
}

/* 按视口大小等比缩放（只缩小不放大） */
void KSpecView::updateScale()
{
    if (m_image.isNull()) {
        m_pixmap = QPixmap();
        resizeContents(0, 0);
        return;
    }
    int vw = viewport()->width() - 8, vh = viewport()->height() - 8;
    double sx = vw > 0 ? (double)vw / m_image.width() : 1.0;
    double sy = vh > 0 ? (double)vh / m_image.height() : 1.0;
    double s = QMIN(sx, sy);
    if (s > 1.0) s = 1.0;
    if (s < 0.02) s = 0.02;
    m_scale = s;
    if (s >= 0.999) {
        m_pixmap.convertFromImage(m_image);
    } else {
        int w = (int)(m_image.width() * s + 0.5), h = (int)(m_image.height() * s + 0.5);
        m_pixmap.convertFromImage(m_image.smoothScale(QMAX(w, 1), QMAX(h, 1)));
    }
    resizeContents(m_pixmap.width(), m_pixmap.height());
}

void KSpecView::drawContents(QPainter *p, int, int, int, int)
{
    if (m_pixmap.isNull()) {
        p->setPen(colorGroup().text());
        p->drawText(0, 0, visibleWidth(), visibleHeight(), AlignCenter,
                    i18n("No screenshot available."));
        return;
    }
    p->drawPixmap(0, 0, m_pixmap);
}

/* ══════════════════════ 通知小窗 ══════════════════════ */

KSpecNote::KSpecNote(const QString &title, const QString &text, int msec)
    : QLabel(0, "kspectacle-note", WType_Popup | WStyle_Customize | WStyle_NoBorder | WStyle_StaysOnTop)
{
    setFrameStyle(QFrame::Box | QFrame::Raised);
    setLineWidth(1);
    setMargin(10);
    setText("<b>" + title + "</b><br>" + text);
    adjustSize();
    QRect desk = QApplication::desktop()->screenGeometry(QApplication::desktop()->screenNumber(QCursor::pos()));
    /* 右下角，面板上方 */
    int x = desk.right() - width() - 16, y = desk.bottom() - height() - 60;
    if (x < desk.left()) x = desk.left();
    if (y < desk.top()) y = desk.top();
    move(x, y);
    show();
    QTimer::singleShot(msec, this, SLOT(goAway()));
}

void KSpecNote::goAway()
{
    hide();
    QTimer::singleShot(500, this, SLOT(deleteLater()));
}

/* ══════════════════════ 主窗口 ══════════════════════ */

KSpectacle::KSpectacle(bool &ok)
    : QWidget(0, "kspectacle"), dbus(0), m_delaySec(0), m_afterAction(KSpecAfterNothing),
      m_quitAfterManual(false), m_remember(1), m_quality(90)
{
    ok = FALSE;
    setCaption("Spectacle");
    setIcon(QPixmap((const char **)kspectacle));
    buildUi();
    loadSettings();
    applyOptionsToUi();
    ok = TRUE;
}

KSpectacle::~KSpectacle()
{
    saveSettings();
}

/* ┌─ What : 搭界面：左侧模式与选项，右侧画幅，底部按钮行
 * │ Why  : 布局对应 Spectacle 的三段——截图模式列、图像显示区、动作按钮；
 * │        KDE 1 部件没有带图标的工具按钮，按钮改为文字式排成一行。 */
void KSpectacle::buildUi()
{
    QVBoxLayout *top = new QVBoxLayout(this, 8, 6);
    QHBoxLayout *body = new QHBoxLayout(top);
    body->setSpacing(8);

    QVBoxLayout *left = new QVBoxLayout(body, 4);
    left->addWidget(new QLabel(i18n("Screenshot Modes"), this));
    m_modeGroup = new QButtonGroup(this);
    m_modeGroup->hide();                   /* 只当互斥控制器用：TQt3 的 QButtonGroup 是带边框的 QGroupBox 部件，
                                             不隐藏就是一个空框架盖在左上角的标签上（1999 年代码用 NoFrame + move 隐藏，
                                             如 kcontrol/kwm/titlebar.cpp、kmenuedit/confmenu.cpp） */
    static const char *modeNames[] = {
        "Full Screen", "Current Screen", "Active Window", "Window Under Cursor", "Rectangular Region"
    };
    for (int i = 0; i < 5; i++) {
        QRadioButton *rb = new QRadioButton(i18n(modeNames[i]), this);
        m_modeGroup->insert(rb, i);
        left->addWidget(rb);
    }
    connect(m_modeGroup, SIGNAL(clicked(int)), this, SLOT(slotModeClicked(int)));
    left->addSpacing(8);

    m_optPointer = new QCheckBox(i18n("Include mouse pointer"), this);
    m_optDecor = new QCheckBox(i18n("Include window titlebar and borders"), this);
    m_optTransient = new QCheckBox(i18n("Only capture the current pop up menu"), this);
    m_optClick = new QCheckBox(i18n("Capture on click"), this);
    left->addWidget(m_optPointer);
    left->addWidget(m_optDecor);
    left->addWidget(m_optTransient);
    left->addWidget(m_optClick);
    connect(m_optPointer, SIGNAL(toggled(bool)), this, SLOT(slotOptionToggled(bool)));
    connect(m_optDecor, SIGNAL(toggled(bool)), this, SLOT(slotOptionToggled(bool)));
    connect(m_optTransient, SIGNAL(toggled(bool)), this, SLOT(slotOptionToggled(bool)));
    connect(m_optClick, SIGNAL(toggled(bool)), this, SLOT(slotOptionToggled(bool)));
    left->addSpacing(8);

    QHBoxLayout *dl = new QHBoxLayout(left, 4);
    dl->addWidget(new QLabel(i18n("Delay:"), this));
    m_delay = new QSpinBox(0, 999, 1, this);
    m_delay->setSuffix(" " + QString(i18n("sec")));
    dl->addWidget(m_delay);
    dl->addStretch();
    connect(m_delay, SIGNAL(valueChanged(int)), this, SLOT(slotDelayChanged(int)));
    left->addStretch();

    m_view = new KSpecView(this);
    body->addWidget(m_view, 1);

    m_sizeLabel = new QLabel(this);
    m_pathLabel = new QLabel(this);
    top->addWidget(m_sizeLabel);
    top->addWidget(m_pathLabel);

    QHBoxLayout *btns = new QHBoxLayout(top, 4);
    m_takeBtn = new QPushButton(i18n("New Screenshot"), this);
    m_takeBtn->setDefault(TRUE);
    m_saveBtn = new QPushButton(i18n("Save"), this);
    m_saveAsBtn = new QPushButton(i18n("Save As…"), this);
    m_copyBtn = new QPushButton(i18n("Copy to Clipboard"), this);
    m_copyPathBtn = new QPushButton(i18n("Copy Location"), this);
    m_editBtn = new QPushButton(i18n("Edit…"), this);
    m_optionsBtn = new QPushButton(i18n("Options"), this);
    m_helpBtn = new QPushButton(i18n("Help"), this);
    m_quitBtn = new QPushButton(i18n("Quit"), this);
    QToolTip::add(m_takeBtn, i18n("Take a new screenshot with the current mode and options"));
    btns->addWidget(m_takeBtn);
    btns->addSpacing(10);
    btns->addWidget(m_saveBtn);
    btns->addWidget(m_saveAsBtn);
    btns->addWidget(m_copyBtn);
    btns->addWidget(m_copyPathBtn);
    btns->addWidget(m_editBtn);
    btns->addStretch();
    btns->addWidget(m_optionsBtn);
    btns->addWidget(m_helpBtn);
    btns->addWidget(m_quitBtn);
    connect(m_takeBtn, SIGNAL(clicked()), this, SLOT(slotTakeNew()));
    connect(m_saveBtn, SIGNAL(clicked()), this, SLOT(slotSave()));
    connect(m_saveAsBtn, SIGNAL(clicked()), this, SLOT(slotSaveAs()));
    connect(m_copyBtn, SIGNAL(clicked()), this, SLOT(slotCopyImage()));
    connect(m_copyPathBtn, SIGNAL(clicked()), this, SLOT(slotCopyPath()));
    connect(m_editBtn, SIGNAL(clicked()), this, SLOT(slotEdit()));
    connect(m_optionsBtn, SIGNAL(clicked()), this, SLOT(slotOptions()));
    connect(m_helpBtn, SIGNAL(clicked()), this, SLOT(slotHelp()));
    connect(m_quitBtn, SIGNAL(clicked()), qApp, SLOT(quit()));

    /* 「选项」菜单：截图之后 / 手动保存或复制后退出 / 记住所选区域 */
    m_optionsMenu = new QPopupMenu(this);
    m_optionsMenu->setCheckable(TRUE);
    int id = m_optionsMenu->insertItem(i18n("After taking a screenshot:"));
    m_optionsMenu->setItemEnabled(id, FALSE);
    m_optionsMenu->insertItem(QString("    ") + i18n("Do not copy anything"), KSpecAfterNothing);
    m_optionsMenu->insertItem(QString("    ") + i18n("Save file to default folder"), KSpecAfterAutosave);
    m_optionsMenu->insertItem(QString("    ") + i18n("Copy image to clipboard"), KSpecAfterCopyImage);
    m_optionsMenu->insertItem(QString("    ") + i18n("Copy file location to clipboard"), KSpecAfterCopyPath);
    m_optionsMenu->insertSeparator();
    m_optionsMenu->insertItem(i18n("Quit after manual Save or Copy"), 100);
    m_optionsMenu->insertSeparator();
    id = m_optionsMenu->insertItem(i18n("Remember selected area:"));
    m_optionsMenu->setItemEnabled(id, FALSE);
    m_optionsMenu->insertItem(QString("    ") + i18n("Never"), 200);
    m_optionsMenu->insertItem(QString("    ") + i18n("Until Spectacle is closed"), 201);
    m_optionsMenu->insertSeparator();
    m_optionsMenu->insertItem(i18n("Open Default Screenshots Folder"), this, SLOT(slotOpenFolder()));
    connect(m_optionsMenu, SIGNAL(activated(int)), this, SLOT(slotOptionsActivated(int)));

    m_helpMenu = new QPopupMenu(this);
    m_helpMenu->insertItem(i18n("About Spectacle…"), this, SLOT(slotAbout()));

    resize(880, 620);
}

/* ┌─ What : 读/写持久化选项（键名沿用 Spectacle 的设置项名）
 * │ Why  : 选项在两次启动之间保持；保存位置首次按「图片/屏幕截图」生成后固定下来
 * │        （目录名只在首次生成时翻译一次，用户临时切换语言不会换来一堆不同目录） */
void KSpectacle::loadSettings()
{
    KConfig *c = kapp->getConfig();
    c->setGroup(KSPEC_CONFIG_GROUP);
    m_opts.mode = c->readNumEntry("captureMode", KSpecAllScreens);
    if (m_opts.mode < KSpecAllScreens || m_opts.mode > KSpecRectangularRegion)
        m_opts.mode = KSpecAllScreens;
    m_opts.includePointer = c->readBoolEntry("includePointer", false);
    m_opts.includeDecorations = c->readBoolEntry("includeDecorations", true);
    m_opts.transientOnly = c->readBoolEntry("transientOnly", false);
    m_opts.waitClick = c->readBoolEntry("captureOnClick", false);
    m_delaySec = c->readNumEntry("captureDelay", 0);
    m_afterAction = c->readNumEntry("clipboardGroup", KSpecAfterNothing);
    if (m_afterAction < KSpecAfterNothing || m_afterAction > KSpecAfterCopyPath)
        m_afterAction = KSpecAfterNothing;
    m_quitAfterManual = c->readBoolEntry("quitAfterSaveCopyExport", false);
    m_remember = c->readNumEntry("rememberSelection", 1);
    m_saveLocation = c->readEntry("imageSaveLocation", QString());
    m_template = c->readEntry("imageFilenameTemplate", QString());
    m_format = c->readEntry("preferredImageFormat", "PNG");
    m_quality = c->readNumEntry("imageCompressionQuality", 90);
    QString lr = c->readEntry("selectionRect", QString());
    if (m_remember && !lr.isEmpty()) {
        QStringList p = QStringList::split(',', lr);
        if (p.count() == 4)
            m_lastRegion.setRect(p[0].toInt(), p[1].toInt(), p[2].toInt(), p[3].toInt());
    }
    defaultSaveLocation();
    if (m_template.isEmpty())
        m_template = QString(i18n("Screenshot")) + "_<yyyy><MM><dd>_<HH><mm><ss>";
}

void KSpectacle::saveSettings()
{
    KConfig *c = kapp->getConfig();
    c->setGroup(KSPEC_CONFIG_GROUP);
    c->writeEntry("captureMode", m_opts.mode);
    c->writeEntry("includePointer", (int)m_opts.includePointer);
    c->writeEntry("includeDecorations", (int)m_opts.includeDecorations);
    c->writeEntry("transientOnly", (int)m_opts.transientOnly);
    c->writeEntry("captureOnClick", (int)m_opts.waitClick);
    c->writeEntry("captureDelay", m_delaySec);
    c->writeEntry("clipboardGroup", m_afterAction);
    c->writeEntry("quitAfterSaveCopyExport", (int)m_quitAfterManual);
    c->writeEntry("rememberSelection", m_remember);
    c->writeEntry("imageSaveLocation", m_saveLocation);
    c->writeEntry("imageFilenameTemplate", m_template);
    c->writeEntry("preferredImageFormat", m_format);
    c->writeEntry("imageCompressionQuality", m_quality);
    c->writeEntry("selectionRect", m_lastRegion.isValid()
                  ? QString("%1,%2,%3,%4").arg(m_lastRegion.x()).arg(m_lastRegion.y())
                        .arg(m_lastRegion.width()).arg(m_lastRegion.height())
                  : QString());
    c->sync();
}

QString KSpectacle::defaultSaveLocation()
{
    if (m_saveLocation.isEmpty()) {
        /* Spectacle 的缺省：图片目录下的「屏幕截图」子目录（子目录名随界面语言翻译一次） */
        QString pictures = xdgUserDir("PICTURES_DIR", QDir::homeDirPath() + "/Pictures");
        m_saveLocation = QDir::cleanDirPath(pictures + "/" + i18n("Screenshots")) + "/";
    }
    mkpath(m_saveLocation);
    return m_saveLocation;
}

/* 文件名模板：支持 Spectacle 的 <yyyy><MM><dd>_<HH><mm><ss> 写法与旧式 %Y%m%d_%H%M%S 写法，
 * 另有 <title>/%T = 被截窗口标题 */
QString KSpectacle::formattedFilename(const QDateTime &t, const QString &windowTitle)
{
    QString s = m_template;
    QString title = sanitizeName(windowTitle);
    s.replace("<yyyy>", t.toString("yyyy"));
    s.replace("%Y", t.toString("yyyy"));
    s.replace("<MM>", t.toString("MM"));
    s.replace("%m", t.toString("MM"));
    s.replace("<dd>", t.toString("dd"));
    s.replace("%d", t.toString("dd"));
    /* 小时用 24 小时制的 "hh"：TQt3 的日期时间格式串里没有 "H"（Qt4 才加），写 "HH" 会原样留下 */
    s.replace("<HH>", t.time().toString("hh"));
    s.replace("%H", t.time().toString("hh"));
    s.replace("<mm>", t.toString("mm"));
    s.replace("%M", t.toString("mm"));
    s.replace("<ss>", t.toString("ss"));
    s.replace("%S", t.toString("ss"));
    s.replace("<title>", title);
    s.replace("%T", title);
    s = sanitizeName(s);
    if (s.isEmpty())
        s = i18n("Screenshot");
    return s;
}

/* 文件后缀 → TQt 图像格式名；不是可写的图像格式返回空 */
static QString formatForSuffix(const QString &suffix)
{
    QString s = suffix.lower();
    if (s == "png") return "PNG";
    if (s == "jpg" || s == "jpeg") return "JPEG";
    if (s == "bmp") return "BMP";
    if (s == "xpm") return "XPM";
    if (s == "ppm") return "PPM";
    if (s == "pgm") return "PGM";
    if (s == "pbm") return "PBM";
    if (s == "tif" || s == "tiff") return "TIFF";
    if (s == "gif") return "GIF";
    return QString();
}

bool KSpectacle::saveImageAs(const QImage &image, const QString &path, QString &errMsg)
{
    if (image.isNull()) {
        errMsg = i18n("Cannot save an empty screenshot image.");
        return false;
    }
    if (path.isEmpty() || path.findRev('/') < 0) {
        errMsg = i18n("Cannot save screenshot. The save filename is invalid.");
        return false;
    }
    QString dir = path.left(path.findRev('/'));
    if (!dir.isEmpty() && dir != "/")
        mkpath(dir);
    QFileInfo fi(path);
    QString fmt = formatForSuffix(fi.extension(false));
    QString target = path;
    if (fmt.isEmpty()) {
        /* 后缀不是图像格式：按默认格式保存，并补上默认后缀（Spectacle 的做法） */
        fmt = m_format;
        target = path + "." + m_format.lower();
    }
    QFile f(target);
    if (!f.open(IO_WriteOnly | IO_Truncate)) {
        errMsg = i18n("Cannot save screenshot. Error while opening file.");
        return false;
    }
    f.close();
    if (!image.save(target, fmt, m_quality)) {
        f.remove();
        errMsg = i18n("Cannot save screenshot. Error while writing file.");
        return false;
    }
    return true;
}

/* 自动保存：默认位置 + 按时间戳生成的名字，重名加 -1、-2…… */
bool KSpectacle::autosave(const QImage &image, const QString &windowTitle, QString &path, QString &errMsg)
{
    QString dir = defaultSaveLocation();
    QString base = formattedFilename(QDateTime::currentDateTime(), windowTitle);
    QString ext = m_format.lower();
    QString candidate = dir + base + "." + ext;
    for (unsigned long i = 1; QFile::exists(candidate); i++)
        candidate = dir + base + "-" + QString::number((unsigned long)i) + "." + ext;
    if (!saveImageAs(image, candidate, errMsg))
        return false;
    path = candidate;
    return true;
}

KSpecCaptureParams KSpectacle::options() const
{
    KSpecCaptureParams p = m_opts;
    p.delayMsec = m_delaySec * 1000;
    return p;
}

void KSpectacle::setOptions(const KSpecCaptureParams &p)
{
    m_opts = p;
    m_delaySec = p.delayMsec / 1000;
    applyOptionsToUi();
    saveSettings();
}

void KSpectacle::applyOptionsToUi()
{
    m_modeGroup->setButton(m_opts.mode);
    m_optPointer->setChecked(m_opts.includePointer);
    m_optDecor->setChecked(m_opts.includeDecorations);
    m_optTransient->setChecked(m_opts.transientOnly);
    m_optClick->setChecked(m_opts.waitClick);
    m_delay->setValue(m_delaySec);
    for (int a = KSpecAfterNothing; a <= KSpecAfterCopyPath; a++)
        m_optionsMenu->setItemChecked(a, a == m_afterAction);
    m_optionsMenu->setItemChecked(100, m_quitAfterManual);
    m_optionsMenu->setItemChecked(200, m_remember == 0);
    m_optionsMenu->setItemChecked(201, m_remember != 0);
}

void KSpectacle::updateUi()
{
    bool has = hasImage();
    m_saveBtn->setEnabled(has);
    m_saveAsBtn->setEnabled(has);
    m_copyBtn->setEnabled(has);
    m_copyPathBtn->setEnabled(has);
    m_editBtn->setEnabled(has);
    if (has) {
        m_sizeLabel->setText(QString("%1 x %2").arg(m_view->image().width()).arg(m_view->image().height()));
        m_pathLabel->setText(m_path.isEmpty() ? QString(i18n("Not saved")) : m_path);
    } else {
        m_sizeLabel->setText(QString());
        m_pathLabel->setText(QString());
    }
}

void KSpectacle::showImage(const QImage &image, const QString &path)
{
    m_path = path;
    m_title = QString();
    m_view->setImage(image);
    updateUi();
}

/* ┌─ What : 按模式截取一幅图
 * │ How  : 伪代码：
 *          全屏       → 整个虚拟桌面
 *          当前屏幕   → 光标所在的那块屏幕
 *          活动窗口   → 活动客户窗（带边框 = 其框架窗）；没有活动窗口 → 失败
 *          光标所在窗口→ 指针处的顶层窗：
 *                        是弹出窗（覆盖重定向）且只截弹出窗 → 抓它自己
 *                        是弹出窗且连父窗口一起 → 找它的隶属窗口（没有则用活动窗口），
 *                                                 从根窗抓「隶属窗口范围 ∪ 弹出窗」
 *                        是普通窗口 → 客户窗（带边框 = 框架窗）
 *          末尾：要包含指针 → 叠加指针图像
 *          title 记下被截窗口的标题，供文件名模板使用 */
bool KSpectacle::grabNow(const KSpecCaptureParams &p, QImage &image, QString &title)
{
    bool ok = false;
    QRect rect;
    switch (p.mode) {
    case KSpecAllScreens:
        rect = screenRect();
        ok = grabScreenRect(rect, image);
        break;
    case KSpecCurrentScreen:
        rect = monitorAtPointer();
        ok = grabScreenRect(rect, image);
        break;
    case KSpecActiveWindow: {
        Window client = KWM::activeWindow();
        if (!client) {
            /* 没有活动窗口时退回整屏（桌面本身也可被截取） */
            rect = screenRect();
            ok = grabScreenRect(rect, image);
            break;
        }
        Window target = p.includeDecorations ? frameOf(client) : client;
        title = KWM::title(client);
        ok = grabWindowImage(target, rect, image);
        break;
    }
    case KSpecWindowUnderCursor: {
        Window top = topLevelAtPointer();
        if (!top) {
            rect = screenRect();
            ok = grabScreenRect(rect, image);
            break;
        }
        if (isOverrideRedirect(top)) {
            if (p.transientOnly) {
                ok = grabWindowImage(top, rect, image);
            } else {
                Window parent = transientForOf(top);
                QRect r = windowRect(top);
                if (parent) {
                    Window target = p.includeDecorations ? frameOf(parent) : parent;
                    title = KWM::title(parent);
                    r = r.unite(windowRect(target));
                }
                rect = r;
                ok = grabScreenRect(rect, image);
            }
        } else {
            Window client = hasWmState(top) ? top : clientInFrame(top);
            Window target = client ? (p.includeDecorations ? frameOf(client) : client) : top;
            if (client)
                title = KWM::title(client);
            ok = grabWindowImage(target, rect, image);
        }
        break;
    }
    default:
        return false;
    }
    if (ok && p.includePointer) {
        if (rect.isEmpty())
            rect = QRect(0, 0, image.width(), image.height());
        compositePointer(image, rect);
    }
    return ok;
}

/* ┌─ What : 矩形区域交互截图：抓整屏作底图 → 弹出选区覆盖层 → 裁出选区
 * │  Why  : 区分「用户按 Esc / 空选区取消」与「抓屏失败」，避免取消时误弹错误框
 * │  Who  : KSpectacle::captureInteractive / KSpectacle::captureBackground
 * │  When : 矩形区域模式下截取前调用
 * │  Where: kdebase/kspectacle/kspectacle.cpp
 * │  How  : 伪代码：
 * │         1. 若 cancelled 非空，先置为 false
 * │         2. 抓整屏作底图；失败返回 false（cancelled 仍为 false）
 * │         3. 弹出 KSpecRegionSelect 模态选区；未接受或选区为空则置 *cancelled = true 并返回 false
 * │         4. 记录本次选区并裁出结果图，返回 true */
bool KSpectacle::regionCapture(const KSpecCaptureParams &p, QImage &image, bool *cancelled)
{
    if (cancelled)
        *cancelled = false;
    QImage shot;
    QRect whole = screenRect();
    if (!grabScreenRect(whole, shot))
        return false;
    if (p.includePointer)
        compositePointer(shot, whole);
    QPixmap pm;
    pm.convertFromImage(shot);
    KSpecRegionSelect sel(pm);
    sel.setReleaseToCapture(p.releaseToCapture);
    if (m_remember && m_lastRegion.isValid() && whole.contains(m_lastRegion))
        sel.setInitialRect(m_lastRegion);
    if (sel.exec() != KSpecRegionSelect::Accepted || sel.selection().isEmpty()) {
        if (cancelled)
            *cancelled = true;
        return false;
    }
    m_lastRegion = sel.selection();
    image = shot.copy(m_lastRegion);
    return true;
}

/* 等待截图时机：点击（-w）或延迟 */
bool KSpectacle::waitForTrigger(const KSpecCaptureParams &p)
{
    if (p.waitClick) {
        /* 抓指针等一次按键：期间不处理 Qt 的鼠标事件，直接读 X 事件队列 */
        /* 同时抓键盘：Esc 取消等待（否则用户没有任何退出的办法） */
        int i;
        for (i = 0; i < 100; i++) {
            if (XGrabPointer(xdpy(), xroot(), False, ButtonPressMask, GrabModeAsync, GrabModeAsync,
                             None, None, CurrentTime) == GrabSuccess)
                break;
            sleepUs(10000);
        }
        if (i == 100) {
            /* 抓不到指针（别的程序正抓着）：不能进入无限等待——那会等一个永远收不到的按键 */
            XUngrabKeyboard(xdpy(), CurrentTime);
            return false;
        }
        XGrabKeyboard(xdpy(), xroot(), False, GrabModeAsync, GrabModeAsync, CurrentTime);
        XEvent ev;
        bool clicked = false;
        for (;;) {
            if (XCheckTypedEvent(xdpy(), ButtonPress, &ev)) {
                clicked = true;
                break;
            }
            if (XCheckTypedEvent(xdpy(), KeyPress, &ev) && (ev.xkey.state & ControlMask) == 0
                && XLookupKeysym(&ev.xkey, 0) == XK_Escape)
                break;
            /* 其余事件原样留在队列里（原先用一个全掩码读取把它们全部丢弃，会吃掉本程序
             * 自己的重绘、退出等事件）；空转时小睡 */
            /* [KDE1 Revival 2026] 空转等待改为阻塞在 X 连接的可读事件上（原 20ms 轮询：
               等待期间每秒 50 次唤醒 + 查队列；Xvfb 下 chkt 实测 XCheckTypedEvent 自带
               从连接读入，队列空时立刻返回，故只需在它返回后 poll 一次）。伪代码：
                 poll(X 连接 fd, 可读, 无超时) → 出错/EINTR 则重来；有事件到达再回循环查队列 */
            {
                struct pollfd pfd;
                pfd.fd = ConnectionNumber(xdpy());
                pfd.events = POLLIN;
                pfd.revents = 0;
                while (poll(&pfd, 1, -1) < 0 && errno == EINTR)
                    ;
                /* 连接上已有数据：显式读入 Xlib 事件队列，保证下一轮 XCheckTypedEvent 能看到 */
                XEventsQueued(xdpy(), QueuedAfterReading);
            }
        }
        XUngrabKeyboard(xdpy(), CurrentTime);
        XUngrabPointer(xdpy(), CurrentTime);
        XSync(xdpy(), False);
        if (!clicked)
            return false;                     /* Esc：按取消处理 */
        sleepMs(120);                         /* 让按键的视觉反馈过去 */
        return true;
    }
    if (p.delayMsec > 0)
        sleepMs(p.delayMsec);
    return true;
}

/* 界面流程的截图 */
bool KSpectacle::captureInteractive(const KSpecCaptureParams &p0)
{
    KSpecCaptureParams p = p0;
    bool wasVisible = isVisible();
    if (wasVisible) {
        hide();
        sleepMs(300);                         /* 等自己的窗口从屏幕上消失 */
    }
    if (!waitForTrigger(p)) {
        if (wasVisible) show();
        return false;
    }
    QImage image;
    QString title;
    bool cancelled = false;
    bool ok = (p.mode == KSpecRectangularRegion) ? regionCapture(p, image, &cancelled) : grabNow(p, image, title);
    if (!ok) {
        if (wasVisible) show();
        if (!cancelled)
            KMsgBox::message(this, "Spectacle", i18n("An error occurred while taking a screenshot."), KMsgBox::EXCLAMATION);
        return false;
    }
    m_view->setImage(image);
    m_title = title;
    m_path = QString();
    show();
    raise();
    updateUi();
    applyAfterAction();
    return true;
}

/* 截图之后：按设置自动保存 / 复制（Spectacle 的「截图之后」） */
void KSpectacle::applyAfterAction()
{
    switch (m_afterAction) {
    case KSpecAfterAutosave:
        slotSave();
        break;
    case KSpecAfterCopyImage:
        slotCopyImage();
        break;
    case KSpecAfterCopyPath:
        slotCopyPath();
        break;
    default:
        break;
    }
}

/* 后台流程的截图（规则见头文件） */
bool KSpectacle::captureBackground(const KSpecCaptureParams &p, const QString &outFile,
                                   bool copyImage, bool copyPath, bool notify, bool backgroundCli,
                                   QString &savedPath, QString &errMsg)
{
    if (!waitForTrigger(p)) {
        errMsg = i18n("An error occurred while taking a screenshot.");
        return false;
    }
    QImage image;
    QString title;
    bool ok = (p.mode == KSpecRectangularRegion) ? regionCapture(p, image) : grabNow(p, image, title);
    if (!ok) {
        errMsg = i18n("An error occurred while taking a screenshot.");
        return false;
    }
    bool save = !outFile.isEmpty();
    bool doCopyImage = copyImage;
    bool doCopyPath = copyPath;
    if (!backgroundCli) {
        save = save || m_afterAction == KSpecAfterAutosave;
        doCopyImage = doCopyImage || m_afterAction == KSpecAfterCopyImage;
        doCopyPath = doCopyPath || m_afterAction == KSpecAfterCopyPath;
    }
    save = save || !doCopyImage;
    doCopyPath = save && doCopyPath;

    QString file = outFile;
    if (save) {
        if (file.isEmpty()) {
            if (!autosave(image, title, savedPath, errMsg))
                return false;
        } else {
            if (!saveImageAs(image, file, errMsg))
                return false;
            savedPath = file;
            /* 没写后缀或后缀不是图像格式时实际文件名会被补上后缀 */
            if (!QFile::exists(file)) {
                QFileInfo fi(file);
                if (formatForSuffix(fi.extension(false)).isEmpty())
                    savedPath = file + "." + m_format.lower();
            }
        }
        KConfig *c = kapp->getConfig();
        c->setGroup(KSPEC_CONFIG_GROUP);
        c->writeEntry("lastImageSaveLocation", savedPath.left(savedPath.findRev('/') + 1));
        c->sync();
    }
    if (doCopyImage)
        QApplication::clipboard()->setImage(image);
    if (doCopyPath)
        QApplication::clipboard()->setText(savedPath);
    /* 给剪贴板一点被读取的时间（X11 剪贴板要有属主才能被粘贴） */
    if (doCopyImage || doCopyPath)
        sleepMs(300);
    if (notify) {
        QString name = savedPath.isEmpty() ? QString() : savedPath.mid(savedPath.findRev('/') + 1);
        QString dir = savedPath.isEmpty() ? QString() : savedPath.left(savedPath.findRev('/') + 1);
        if (save && doCopyPath)
            notifySaved(i18n("New Screenshot Saved"),
                        tr2(i18n("A screenshot was saved as '%s' to '%s' and the file path of the screenshot has been saved to your clipboard."), name, dir));
        else if (save && doCopyImage)
            notifySaved(i18n("New Screenshot Saved"),
                        linkToAnchor(tr2(i18n("The screenshot was copied to the clipboard and saved as <link url=\"%s\">%s</link>"), savedPath, name)));
        else if (save)
            notifySaved(i18n("New Screenshot Saved"),
                        linkToAnchor(tr2(i18n("The screenshot was saved as <link url=\"%s\">%s</link>"), savedPath, name)));
        else if (doCopyImage)
            notifySaved(i18n("New Screenshot Saved"), i18n("A screenshot was saved to your clipboard."));
    }
    return true;
}

void KSpectacle::notifySaved(const QString &title, const QString &text)
{
    if (isVisible())
        return;                               // 界面可见时结果直接显示在界面上 */
    new KSpecNote(title, text);
}

/* ──────────────────────────── 槽 ──────────────────────────── */

void KSpectacle::slotModeClicked(int id)
{
    m_opts.mode = id;
    saveSettings();
}

void KSpectacle::slotOptionToggled(bool)
{
    m_opts.includePointer = m_optPointer->isChecked();
    m_opts.includeDecorations = m_optDecor->isChecked();
    m_opts.transientOnly = m_optTransient->isChecked();
    m_opts.waitClick = m_optClick->isChecked();
    saveSettings();
}

void KSpectacle::slotDelayChanged(int v)
{
    m_delaySec = v;
    saveSettings();
}

void KSpectacle::slotOptionsActivated(int id)
{
    if (id >= KSpecAfterNothing && id <= KSpecAfterCopyPath) {
        m_afterAction = id;
    } else if (id == 100) {
        m_quitAfterManual = !m_quitAfterManual;
    } else if (id == 200) {
        m_remember = 0;
    } else if (id == 201) {
        m_remember = 1;
    }
    applyOptionsToUi();
    saveSettings();
}

void KSpectacle::slotTakeNew()
{
    KSpecCaptureParams p = options();
    p.releaseToCapture = false;               // 界面里发起的选区：双击/回车接受（Spectacle 缺省） */
    captureInteractive(p);
}

void KSpectacle::slotSave()
{
    if (!hasImage())
        return;
    QString err;
    if (m_path.isEmpty()) {
        if (!autosave(m_view->image(), m_title, m_path, err)) {
            KMsgBox::message(this, "Spectacle", err, KMsgBox::STOP);
            return;
        }
    } else {
        /* 已有文件：原样写回（编辑后回存） */
        QImage img = m_view->image();
        if (!saveImageAs(img, m_path, err)) {
            KMsgBox::message(this, "Spectacle", err, KMsgBox::STOP);
            return;
        }
    }
    updateUi();
    maybeQuitAfterManualAction();
}

void KSpectacle::slotSaveAs()
{
    if (!hasImage())
        return;
    KConfig *c = kapp->getConfig();
    c->setGroup(KSPEC_CONFIG_GROUP);
    QString dir = c->readEntry("lastImageSaveAsLocation", defaultSaveLocation());
    QString name = formattedFilename(QDateTime::currentDateTime(), m_title);
    QString filter = "*.png|PNG\n*.jpeg *.jpg|JPEG\n*.bmp|BMP\n*.xpm|XPM\n*.ppm|PPM";
    QString path = KFileDialog::getSaveFileName(dir + name + "." + m_format.lower(), filter, this);
    if (path.isEmpty())
        return;
    QString err;
    QImage img = m_view->image();
    /* 文件对话框只对「用户输入的那个名字」做过覆盖确认；下面若要补全后缀（输入 abc → 落盘 abc.png），
     * 补全后的目标文件可能已经存在——存在就再问一次，不能静默覆盖 */
    {
        QFileInfo fi(path);
        if (formatForSuffix(fi.extension(false)).isEmpty()) {
            QString target = path + "." + m_format.lower();
            if (QFile::exists(target)
                && KMsgBox::yesNo(this, "Spectacle",
                                  i18n("A file with this name already exists\nDo you want to overwrite it?")) != 1)
                return;
        }
    }
    if (!saveImageAs(img, path, err)) {
        KMsgBox::message(this, "Spectacle", err, KMsgBox::STOP);
        return;
    }
    /* 记下实际落盘的路径（后缀被补全时与用户输入不同） */
    if (!QFile::exists(path)) {
        QFileInfo fi(path);
        if (formatForSuffix(fi.extension(false)).isEmpty())
            path += "." + m_format.lower();
    }
    m_path = path;
    c->writeEntry("lastImageSaveAsLocation", path.left(path.findRev('/') + 1));
    c->sync();
    updateUi();
    maybeQuitAfterManualAction();
}

void KSpectacle::slotCopyImage()
{
    if (!hasImage())
        return;
    QApplication::clipboard()->setImage(m_view->image());
    maybeQuitAfterManualAction();
}

void KSpectacle::slotCopyPath()
{
    if (!hasImage())
        return;
    if (m_path.isEmpty())
        slotSave();
    if (!m_path.isEmpty())
        QApplication::clipboard()->setText(m_path);
    maybeQuitAfterManualAction();
}

/* 「编辑」：KDE 1 没有标注编辑器，交给 kpaint（未安装则提示） */
void KSpectacle::slotEdit()
{
    if (!hasImage())
        return;
    if (m_path.isEmpty())
        slotSave();
    if (m_path.isEmpty())
        return;
    if (system("which kpaint >/dev/null 2>&1") != 0) {
        KMsgBox::message(this, "Spectacle",
                         i18n("The image editor (kpaint) is not installed. Install the kde1-graphics package."),
                         KMsgBox::INFORMATION);
        return;
    }
    KShellProcess proc;
    proc << "kpaint" << m_path;
    proc.start(KShellProcess::DontCare);
}

void KSpectacle::slotHelp()
{
    m_helpMenu->exec(QCursor::pos());
}

void KSpectacle::slotOptions()
{
    m_optionsMenu->exec(QCursor::pos() - QPoint(0, m_optionsMenu->sizeHint().height()));
}

void KSpectacle::slotAbout()
{
    KMsgBox::message(this, i18n("About Spectacle…"),
                     QString("Spectacle ") + KSPEC_VERSION + i18n("\nKDE Screenshot Utility\n\n"
                               "KDE 1 port written with GLM-5.4 (Z.ai) for the KDE1 Revival Project."),
                     KMsgBox::INFORMATION);
}

void KSpectacle::slotOpenFolder()
{
    QString dir = defaultSaveLocation();
    QString url = "file:" + dir.left(dir.length() - 1);
    KShellProcess proc;
    proc << "kfmclient1" << "openURL" << url;
    proc.start(KShellProcess::DontCare);
}

void KSpectacle::maybeQuitAfterManualAction()
{
    if (m_quitAfterManual)
        QTimer::singleShot(150, qApp, SLOT(quit()));
}

void KSpectacle::slotDbusCapture(int mode, int includePointer, int includeDecorations, int transientOnly)
{
    KSpecCaptureParams p = options();
    p.mode = mode;
    if (includePointer >= 0) p.includePointer = includePointer != 0;
    if (includeDecorations >= 0) p.includeDecorations = includeDecorations != 0;
    if (transientOnly >= 0) p.transientOnly = transientOnly != 0;
    p.waitClick = false;
    p.delayMsec = 0;
    /* 普通图形界面实例收到调用：走界面流程（与 Spectacle 的适配器直接调 takeNewScreenshot 一致） */
    captureInteractive(p);
}

/* DBus 激活实例（-s）收到截图调用：后台流程截取（保存/复制按「截图之后」设置），
 * 发 ScreenshotTaken / ScreenshotFailed 信号后退出（Spectacle 的 DBus 激活语义） */
void KSpectacle::slotDbusBackground(int mode, int includePointer, int includeDecorations, int transientOnly)
{
    KSpecCaptureParams p = options();
    p.mode = mode;
    if (includePointer >= 0) p.includePointer = includePointer != 0;
    if (includeDecorations >= 0) p.includeDecorations = includeDecorations != 0;
    if (transientOnly >= 0) p.transientOnly = transientOnly != 0;
    p.waitClick = false;
    p.delayMsec = 0;
    QString saved, err;
    bool ok = captureBackground(p, QString(), false, false, true, false, saved, err);
    if (ok) {
        emit screenshotTaken(saved);
        /* 总线上的信号才是调用方（脚本、快捷键、别的程序）能看到的那一个：Qt 信号只在本进程内
         * 有效，必须再经 DBus 接口对象发出去 */
        if (dbus) dbus->emitScreenshotTaken(saved);
    } else {
        emit screenshotFailed(err);
        if (dbus) dbus->emitScreenshotFailed(err);
    }
    QTimer::singleShot(700, qApp, SLOT(quit()));   // 通知小窗先显示一会儿再走 */
}

void KSpectacle::slotDbusStartAgent()
{
    if (!isVisible()) {
        show();
        updateUi();
    } else {
        raise();
    }
}

void KSpectacle::slotDbusOpenWithoutScreenshot()
{
    slotDbusStartAgent();
}

void KSpectacle::closeEvent(QCloseEvent *e)
{
    saveSettings();
    e->accept();
}

/* ══════════════════════ 命令行 ══════════════════════ */

struct KSpecCli {
    KSpecCli()
        /* 初始化顺序与成员声明顺序一致（-Wreorder：实际按声明顺序初始化，列表乱序只是让人误读） */
        : haveMode(false), mode(KSpecAllScreens), launchOnly(false), background(false), dbus(false),
          nonotify(false), haveOutput(false), haveDelay(false), delay(0), transientOnly(false),
          copyImage(false), copyPath(false), onClick(false), newInstance(false), pointer(false),
          noDecoration(false), releaseCapture(false), record(false), haveEdit(false), help(false),
          version(false) {}
    bool haveMode;
    int mode;
    bool launchOnly, background, dbus, nonotify;
    bool haveOutput;
    QString output;
    bool haveDelay;
    int delay;
    bool transientOnly, copyImage, copyPath, onClick, newInstance, pointer, noDecoration, releaseCapture, record;
    bool haveEdit;
    QString editFile;
    bool help, version;
};

/* 帮助文案逐条取自 Spectacle 的命令行选项说明（zh_CN 官方翻译） */
static void printUsage()
{
    /* 用法信息写标准输出：与 QCommandLineParser::showHelp() 的约定一致（--help → stdout，
     * 这样 `kspectacle --help | less` 可用；出错信息才走 stderr） */
    FILE *out = stdout;
    fprintf(out, "%s\n", i18n("Usage: kspectacle [options]"));
    fprintf(out, "%s\n", i18n("KDE Screenshot Utility"));
    fprintf(out, "\n");
    fprintf(out, "  -f, --fullscreen        %s\n", i18n("Capture the entire desktop (default)"));
    fprintf(out, "  -m, --current           %s\n", i18n("Capture the current monitor"));
    fprintf(out, "  -a, --activewindow      %s\n", i18n("Capture the active window"));
    fprintf(out, "  -u, --windowundercursor %s\n", i18n("Capture the window currently under the cursor, including parents of pop-up menus"));
    fprintf(out, "  -t, --transientonly     %s\n", i18n("Capture the window currently under the cursor, excluding parents of pop-up menus"));
    fprintf(out, "  -r, --region            %s\n", i18n("Capture a rectangular region of the screen"));
    fprintf(out, "  -l, --launchonly        %s\n", i18n("Launch Spectacle without taking a screenshot"));
    fprintf(out, "  -g, --gui               %s\n", i18n("Start in GUI mode (default)"));
    fprintf(out, "  -b, --background        %s\n", i18n("Take a screenshot and exit without showing the GUI"));
    fprintf(out, "  -s, --dbus              %s\n", i18n("Start in DBus-Activation mode"));
    fprintf(out, "  -n, --nonotify          %s\n", i18n("In background mode, do not pop up a notification when the screenshot is taken"));
    fprintf(out, "  -o, --output <fileName> %s\n", i18n("In background mode, save image to specified file"));
    fprintf(out, "  -d, --delay <delayMsec> %s\n", i18n("In background mode, delay before taking the shot (in milliseconds)"));
    fprintf(out, "  -c, --copy-image        %s\n", i18n("In background mode, copy screenshot image to clipboard, unless -o is also used."));
    fprintf(out, "  -C, --copy-path         %s\n", i18n("In background mode, copy screenshot file path to clipboard"));
    fprintf(out, "  -w, --onclick           %s\n", i18n("Wait for a click before taking screenshot. Invalidates delay"));
    fprintf(out, "  -i, --new-instance      %s\n", i18n("Starts a new GUI instance of spectacle without registering to DBus"));
    fprintf(out, "  -p, --pointer           %s\n", i18n("In background mode, include pointer in the screenshot"));
    fprintf(out, "  -e, --no-decoration     %s\n", i18n("In background mode, exclude decorations in the screenshot"));
    fprintf(out, "  -E, --edit-existing <existingFileName>\n"
                    "                          %s\n", i18n("Open and edit existing screenshot file"));
    fprintf(out, "  -k, --release-capture   %s\n", i18n("Accept region selection on click-and-release"));
    fprintf(out, "      --scaled            %s\n", i18n("When used with -f/--fullscreen, capture all screens scaled to the same size"));
    fprintf(out, "  -h, --help              %s\n", i18n("Show this help"));
    fprintf(out, "  -v, --version           %s\n", i18n("Show version information"));
}

/* 解析命令行（KApplication 构造后调用：Qt 自己的参数已被它摘掉）。
 * 返回 0 成功；1 出错（已向 stderr 报原因）。 */
static int parseCli(int argc, char *argv[], KSpecCli &cli)
{
    int i = 1;
    while (i < argc) {
        QString a = argv[i];
        const char *err = 0;
        bool ok = true;
        QString val;
        bool haveVal = false;
        if (a.startsWith("--") && a.find('=') > 0) {
            val = a.mid(a.find('=') + 1);
            haveVal = true;
            a = a.left(a.find('='));
        }
        QString longName = a.startsWith("--") ? a.mid(2) : QString();
        QChar shortName = (a.length() >= 2 && a[0] == '-' && a[1] != '-') ? a[1] : QChar();
        QString inlineVal = (a.length() > 2 && a[0] == '-' && a[1] != '-') ? a.mid(2) : QString();

        /* 取「下一个参数」或「贴在短选项后面的值」 */
        #define KSPEC_VAL()                                                     \
            (haveVal ? val : (!inlineVal.isEmpty() ? inlineVal                  \
                                                   : (i + 1 < argc ? QString(argv[++i]) : QString())))
        #define KSPEC_NEEDVAL()                                                 \
            (haveVal || !inlineVal.isEmpty() || i + 1 < argc)

        if (a == "--help" || a == "-h") { cli.help = true; }
        else if (a == "--version" || a == "-v") { cli.version = true; }
        else if (longName == "fullscreen" || shortName == 'f') { cli.mode = KSpecAllScreens; cli.haveMode = true; }
        else if (longName == "current" || shortName == 'm') { cli.mode = KSpecCurrentScreen; cli.haveMode = true; }
        else if (longName == "activewindow" || shortName == 'a') { cli.mode = KSpecActiveWindow; cli.haveMode = true; }
        else if (longName == "windowundercursor" || shortName == 'u') { cli.mode = KSpecWindowUnderCursor; cli.haveMode = true; }
        else if (longName == "transientonly" || shortName == 't') { cli.mode = KSpecWindowUnderCursor; cli.haveMode = true; cli.transientOnly = true; }
        else if (longName == "region" || shortName == 'r') { cli.mode = KSpecRectangularRegion; cli.haveMode = true; }
        else if (longName == "launchonly" || shortName == 'l') { cli.launchOnly = true; }
        else if (longName == "gui" || shortName == 'g') { }
        else if (longName == "background" || shortName == 'b') { cli.background = true; }
        else if (longName == "dbus" || shortName == 's') { cli.dbus = true; }
        else if (longName == "nonotify" || shortName == 'n') { cli.nonotify = true; }
        else if (longName == "output" || shortName == 'o') {
            if (!KSPEC_NEEDVAL()) { err = "--output"; ok = false; }
            else { cli.output = KSPEC_VAL(); cli.haveOutput = true; }
        }
        else if (longName == "delay" || shortName == 'd') {
            if (!KSPEC_NEEDVAL()) { err = "--delay"; ok = false; }
            else { bool n = false; cli.delay = KSPEC_VAL().toInt(&n); cli.haveDelay = true; if (!n || cli.delay < 0) { err = "--delay"; ok = false; } }
        }
        else if (longName == "copy-image" || shortName == 'c') { cli.copyImage = true; }
        else if (longName == "copy-path" || shortName == 'C') { cli.copyPath = true; }
        else if (longName == "onclick" || shortName == 'w') { cli.onClick = true; }
        else if (longName == "new-instance" || shortName == 'i') { cli.newInstance = true; }
        else if (longName == "pointer" || shortName == 'p') { cli.pointer = true; }
        else if (longName == "no-decoration" || shortName == 'e') { cli.noDecoration = true; }
        else if (longName == "no-shadow" || shortName == 'S') { /* KDE 1 的窗口没有阴影：无操作 */ }
        else if (longName == "edit-existing" || shortName == 'E') {
            if (!KSPEC_NEEDVAL()) { err = "--edit-existing"; ok = false; }
            else { cli.editFile = KSPEC_VAL(); cli.haveEdit = true; }
        }
        else if (longName == "release-capture" || shortName == 'k') { cli.releaseCapture = true; }
        else if (longName == "scaled") { /* 单屏/多屏等比缩放只对多屏有意义：按原尺寸截取 */ }
        else if (longName == "record" || shortName == 'R') { cli.record = true; break; }
        else {
            fprintf(stderr, "kspectacle: %s: %s\n", (const char *)a.utf8(), i18n("Unknown option"));
            return 1;
        }
        if (!ok) {
            fprintf(stderr, "kspectacle: %s: %s\n", err, i18n("Missing value for option"));
            return 1;
        }
        i++;
    }
    return 0;
}

/* ══════════════════════ 入口 ══════════════════════ */

/* ┌─ What : 进程入口：按命令行决定启动模式并运行
 * │ How  : 伪代码：
 *          建应用 → 解析命令行 → --help/--version/-R(不支持) → 退出
 *          取会话总线上 org.kde.Spectacle 的属主状态：
 *            已有属主，且本次是「纯后台」（没给 -o/-c/-C）或「只是打开界面」
 *              → 把请求转交给属主实例后退出（与 Spectacle 的单实例行为一致）
 *          建主窗口；参与单实例的进程注册 org.kde.Spectacle
 *          -s（DBus 激活）：不截图，只等 DBus 调用；每次调用截完并发信号后退出
 *          -b（后台）：截取 → 保存/复制 → 通知 → 退出（退出码 0/1）
 *          -E：在界面里打开已有图片
 *          其余（图形界面）：按命令行给的模式截图，没给则按设置的启动动作
 *            （Spectacle 缺省启动即进入「绘制矩形区域」）；-l 只打开界面 */
int main(int argc, char *argv[])
{
    KApplication app(argc, argv, "kspectacle");
    KSpecCli cli;
    if (parseCli(argc, argv, cli) != 0)
        return 1;
    if (cli.help) { printUsage(); return 0; }
    if (cli.version) {
        fprintf(stderr, "kspectacle %s (KDE 1 port of KDE Spectacle)\n", KSPEC_VERSION);
        return 0;
    }
    if (cli.record) {
        fprintf(stderr, "kspectacle: %s\n",
                i18n("Screen recording is not available in the KDE 1 port of Spectacle."));
        return 1;
    }

    bool single = !cli.newInstance && !cli.dbus;
    bool plainBackground = cli.background && !cli.haveOutput && !cli.copyImage && !cli.copyPath;
    bool justOpenGui = !cli.background && !cli.haveMode && !cli.haveEdit;
    if (single && (plainBackground || justOpenGui)) {
        if (SpectacleDBus::forward(cli.mode, cli.pointer ? 1 : -1, cli.noDecoration ? 0 : -1,
                                   cli.transientOnly ? 1 : -1, justOpenGui && !cli.launchOnly ? true : false))
            return 0;
    }

    bool ok = false;
    KSpectacle *win = new KSpectacle(ok);
    if (!ok)
        return 1;
    SpectacleDBus *dbus = new SpectacleDBus(0);
    win->dbus = dbus;
    /* 参与单实例的两种模式——图形界面的唯一实例（single）与 DBus 激活模式（-s）——都要先取得
     * org.kde.Spectacle 的属主权；申请不到说明已有实例在运行（上面转交没成功）：按失败退出，
     * 否则两个实例并存、调用方不知该发给谁。两模式的差别只在把哪个槽挂到「请求截图」信号上：
     *   图形界面 → 交互流程（slotDbusCapture）；-s → 后台流程（slotDbusBackground，截完发信号即退出）。
     * 同一信号上只能挂其中一个，否则一次调用会先按界面流程截一张、再按后台流程截一张。 */
    if (single || cli.dbus) {
        if (!dbus->registerService()) {
            fprintf(stderr, "kspectacle: %s\n", i18n("Another instance of Spectacle is already running."));
            return 1;
        }
        if (single) {
            QObject::connect(dbus, SIGNAL(captureRequested(int,int,int,int)), win, SLOT(slotDbusCapture(int,int,int,int)));
        } else {
            QObject::connect(dbus, SIGNAL(captureRequested(int,int,int,int)), win, SLOT(slotDbusBackground(int,int,int,int)));
        }
        QObject::connect(dbus, SIGNAL(startAgentRequested()), win, SLOT(slotDbusStartAgent()));
        QObject::connect(dbus, SIGNAL(openWithoutScreenshotRequested()), win, SLOT(slotDbusOpenWithoutScreenshot()));
    }

    int rc = 0;
    if (cli.dbus) {
        /* DBus 激活模式：等调用，截完即走（属主权与全部信号连接已在上面完成） */
        app.setMainWidget(win);
        return app.exec();
    }

    if (cli.background) {
        KSpecCaptureParams p = win->options();
        p.mode = cli.haveMode ? cli.mode : KSpecAllScreens;
        p.includePointer = cli.pointer;
        p.includeDecorations = !cli.noDecoration;
        p.transientOnly = cli.transientOnly;
        p.delayMsec = cli.haveDelay ? cli.delay : 0;
        p.waitClick = cli.onClick;
        p.releaseToCapture = cli.releaseCapture;
        QString saved, err;
        /* [KDE1 Revival 2026] 记下复制前的剪贴板属主：复制后属主变了才说明本进程真的接管了剪贴板 */
        Window prevOwner = XGetSelectionOwner(xdpy(), XInternAtom(xdpy(), "CLIPBOARD", False));
        if (!win->captureBackground(p, cli.output, cli.copyImage, cli.copyPath, !cli.nonotify, true, saved, err)) {
            /* 后台模式不弹对话框： Spectacle 的 showErrorMessage 只在图形界面/DBus 模式才弹框，
             * 后台模式只写 stderr——这里是脚本、快捷键和定时任务的调用路径，模态框会让调用方
             * 永远等不到进程退出（KDE 1 的 KMsgBox 是阻塞的，哪怕没人在屏幕前点「确定」） */
            fprintf(stderr, "kspectacle: %s\n", (const char *)err.utf8());
            rc = 1;
        } else if (!saved.isEmpty()) {
            /* 让「复制到剪贴板」的内容在别的程序粘贴时还在：X11 剪贴板要求属主进程存活。
             * 留在事件循环里，直到别的程序接管剪贴板（或超时）再退出。 */
            fprintf(stdout, "%s\n", (const char *)saved.utf8());
        }
        if (rc == 0 && (cli.copyImage || cli.copyPath)) {
            /* ┌─ [KDE1 Revival 2026] 事件驱动保活（原 50ms 轮询）
             * │  What : 进入事件循环，别的程序接管剪贴板时 TQt 发 dataChanged()（SelectionClear）
             * │        即退出；1 小时无人接管也退出。零轮询
             * │  Why  : 原写法每 50ms 一次 XGetSelectionOwner 同步往返 + processEvents，持续最多
             * │        1 小时——Print 键/脚本连按几次就是多个进程各 20 次/秒的 X 往返；
             * │        且 QTime::secsTo 跨午夜为负，< 3600 恒成立，超时反而失效
             * │  Who  : 后台模式 -c/-C 的复制路径
             * │  When : 截图并复制完成之后、进程退出之前
             * │  Where: kdebase/kspectacle/kspectacle.cpp main
             * │  How  : 伪代码：连接 clipboard.dataChanged → qApp.quit；singleShot(3600000) → quit；
             * │        仅当复制后属主确实换成了新属主（即本进程）时才进入事件循环
             * └─────────────────────────────────────────────────────────────────────────── */
            Window owner = XGetSelectionOwner(xdpy(), XInternAtom(xdpy(), "CLIPBOARD", False));
            if (owner != None && owner != prevOwner) {
                QObject::connect(QApplication::clipboard(), SIGNAL(dataChanged()), qApp, SLOT(quit()));
                QTimer::singleShot(3600 * 1000, qApp, SLOT(quit()));
                app.exec();
            }
        } else {
            sleepMs(400);                     // 通知小窗已经交给自己删除；这里只等它显示出来 */
        }
        return rc;
    }

    /* 图形界面 */
    app.setMainWidget(win);
    if (cli.haveEdit) {
        QImage img(cli.editFile);
        if (img.isNull()) {
            KMsgBox::message(0, "Spectacle", i18n("Cannot open the screenshot file."), KMsgBox::STOP);
            return 1;
        }
        win->showImage(img, cli.editFile);
        win->show();
    } else if (cli.launchOnly) {
        win->show();
    } else {
        KSpecCaptureParams p = win->options();
        if (cli.haveMode) {
            p.mode = cli.mode;
            p.transientOnly = cli.transientOnly;
            p.releaseToCapture = cli.releaseCapture;
        } else {
            /* Spectacle 的启动动作缺省是「截取矩形区域」（launchAction），与上次用的模式无关 */
            p.mode = KSpecRectangularRegion;
            p.releaseToCapture = cli.releaseCapture;
        }
        /* ┌─ What : 启动即截图时不预先 show 主窗口，截完或取消后再显示主窗口
         * │  Why  : 先 win->show() 再立刻进 captureInteractive() 调 hide()，映射请求与撤回请求
         * │         先后脚到达：① 闪现空窗并白等 300ms；② 撤回可能被 kwm 丢掉（ICCCM 发往根窗的
         * │         合成撤回通知，kwm 一侧已另行修复），主窗口留在屏幕上——实测矩形选区的底图里
         * │         截进了主窗口自己的画面（回归用例「主窗口画幅里显示了截图」因此失败）
         * │  Who  : kspectacle 默认 GUI 启动路径（非 -l / -E / -b / -s）
         * │  When : 应用启动完成初始化、尚未进入主事件循环前
         * │  Where: kdebase/kspectacle/kspectacle.cpp main()
         * │  How  : 伪代码：
         * │         直接调用 win->captureInteractive(p)：
         * │         - 成功：其内部已把图像放进画幅并 show()+raise()+updateUi()
         * │         - 取消/失败：调用 win->updateUi(); win->show()，展示空主窗口（不凭空退出） */
        if (!win->captureInteractive(p)) {
            win->updateUi();
            win->show();
        }
    }
    rc = app.exec();
    delete win;
    return rc;
}

#include "kspectacle.moc"
