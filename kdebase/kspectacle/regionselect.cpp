/* regionselect.cpp — 矩形区域选择覆盖层（KDE 1 版 Spectacle）
 * Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
 *
 * 交互（对齐 Spectacle 6.8.3 的选区编辑器）：
 *   · 空白处按下并拖动：新建选区
 *   · 选区内拖动：移动选区          · 拖手柄：调整大小（四角 + 四边中点）
 *   · 双击选区 / 回车：接受          · Esc：取消
 *   · 右键：有选区则清除，无选区则取消
 *   · 方向键移动、Ctrl+方向键调整大小；按住 Shift 步长 ×10，同时显示放大镜
 *   · -k（松开即截）：新建选区松开左键立即接受
 */
#include <qapplication.h>
#include <qcursor.h>
#include <qpainter.h>
#include <qimage.h>
#include <qtimer.h>
#include <qpopupmenu.h>
#include <klocale.h>
#include <kapp.h>

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <unistd.h>
#include <time.h>

#include "regionselect.h"

/* 手柄边长（像素） */
#define KSPEC_HANDLE 9

KSpecRegionSelect::KSpecRegionSelect(const QPixmap &desktop, QWidget *parent, const char *name)
    : QWidget(parent, name, WType_Popup | WStyle_Customize | WStyle_NoBorder | WStyle_StaysOnTop),
      m_shot(desktop), m_action(ActNone), m_handle(-1), m_releaseToCapture(false),
      m_shift(false), m_finished(false), m_result(Rejected)
{
    setBackgroundMode(NoBackground);
    setMouseTracking(TRUE);
    setFocusPolicy(StrongFocus);

    /* 变暗底图：整幅快照每个通道压到 2/3（一次性计算，绘制时只是位块传输） */
    m_shotImg = m_shot.convertToImage().convertDepth(32);
    QImage dim = m_shotImg.copy();
    for (int y = 0; y < dim.height(); y++) {
        QRgb *line = (QRgb *)dim.scanLine(y);
        for (int x = 0; x < dim.width(); x++) {
            QRgb c = line[x];
            line[x] = qRgba(qRed(c) * 2 / 3, qGreen(c) * 2 / 3, qBlue(c) * 2 / 3, 0xff);
        }
    }
    m_dim.convertFromImage(dim);

    /* 覆盖整个屏幕（多屏时是整个虚拟桌面） */
    setGeometry(QApplication::desktop()->geometry());
    setCursor(crossCursor);

    /* 不受窗口管理器管理、总在最上：WType_Popup 已是覆盖重定向窗，这里再显式置顶 */
    XSetWindowAttributes sa;
    sa.override_redirect = True;
    XChangeWindowAttributes(qt_xdisplay(), winId(), CWOverrideRedirect, &sa);
}

KSpecRegionSelect::~KSpecRegionSelect()
{
}

void KSpecRegionSelect::setInitialRect(const QRect &r)
{
    QRect geo = QRect(0, 0, width(), height());
    m_sel = r & geo;
}

/* ┌─ What : 运行选区：显示覆盖窗、独占输入，直到接受或取消
 * │ How  : 伪代码：
 *          显示并置顶 → 抓指针/键盘（抓取需要服务器处理，稍等重试）→ 进入局部事件循环
 *          → accept()/reject() 经 singleShot(0) 退出循环（不能在鼠标事件处理函数里直接退，
 *            否则退出时鼠标按键还按着）→ 释放抓取 → 隐藏 → 返回结果 */
int KSpecRegionSelect::exec()
{
    show();
    XRaiseWindow(qt_xdisplay(), winId());
    XSync(qt_xdisplay(), False);
    int i;
    for (i = 0; i < 50; i++) {
        if (XGrabPointer(qt_xdisplay(), winId(), False,
                         ButtonPressMask | ButtonReleaseMask | PointerMotionMask,
                         GrabModeAsync, GrabModeAsync, None, None, CurrentTime) == GrabSuccess)
            break;
        {
            /* 稍等再试（抓取请求需要服务器处理）。用 nanosleep：usleep 在 POSIX.1-2008 已被删除 */
            struct timespec ts;
            ts.tv_sec = 0;
            ts.tv_nsec = 10 * 1000 * 1000L;
            nanosleep(&ts, 0);
        }
    }
    XGrabKeyboard(qt_xdisplay(), winId(), False, GrabModeAsync, GrabModeAsync, CurrentTime);
    XSync(qt_xdisplay(), False);
    setFocus();
    m_finished = false;
    m_result = Rejected;
    qApp->enter_loop();
    XUngrabPointer(qt_xdisplay(), CurrentTime);
    XUngrabKeyboard(qt_xdisplay(), CurrentTime);
    XSync(qt_xdisplay(), False);
    hide();
    return m_result;
}

/* 手柄矩形：0-3 四角（左上、右上、右下、左下），4-7 四边中点（上、右、下、左） */
static QRect handleRect(int i, const QRect &s)
{
    int cx = (s.left() + s.right()) / 2, cy = (s.top() + s.bottom()) / 2;
    int x = 0, y = 0;
    switch (i) {
    case 0: x = s.left();  y = s.top(); break;
    case 1: x = s.right(); y = s.top(); break;
    case 2: x = s.right(); y = s.bottom(); break;
    case 3: x = s.left();  y = s.bottom(); break;
    case 4: x = cx; y = s.top(); break;
    case 5: x = s.right(); y = cy; break;
    case 6: x = cx; y = s.bottom(); break;
    default: x = s.left(); y = cy; break;
    }
    return QRect(x - KSPEC_HANDLE / 2, y - KSPEC_HANDLE / 2, KSPEC_HANDLE, KSPEC_HANDLE);
}

int KSpecRegionSelect::hitTest(const QPoint &p) const
{
    if (m_sel.isEmpty())
        return -1;
    for (int i = 0; i < 8; i++)
        if (handleRect(i, m_sel).contains(p))
            return i;
    if (m_sel.contains(p))
        return -2;
    return -1;
}

void KSpecRegionSelect::repaintSel(const QRect &extra)
{
    QRect r = m_sel.unite(extra);
    /* 选区外沿多刷一圈（手柄、尺寸标签、放大镜都画在选区附近） */
    r.setRect(r.x() - 300, r.y() - 300, r.width() + 600, r.height() + 600);
    r = r & rect();
    if (!r.isEmpty())
        repaint(r, FALSE);
}

void KSpecRegionSelect::updateCursor(const QPoint &pos)
{
    if (m_action == ActCreating) { setCursor(crossCursor); return; }
    switch (hitTest(pos)) {
    case 0: case 2: setCursor(sizeFDiagCursor); break;
    case 1: case 3: setCursor(sizeBDiagCursor); break;
    case 4: case 6: setCursor(sizeVerCursor); break;
    case 5: case 7: setCursor(sizeHorCursor); break;
    case -2:      setCursor(sizeAllCursor); break;
    default:      setCursor(crossCursor); break;
    }
}

/* 放大镜占用的屏幕矩形（指针右下方，放不下时翻到另一侧） */
static QRect magnifierRect(const QPoint &c, int W, int H)
{
    int zw = 240, zh = 160;
    int px = c.x() + 28, py = c.y() + 28;
    if (px + zw > W) px = c.x() - zw - 28;
    if (py + zh > H) py = c.y() - zh - 28;
    if (px < 0) px = 0;
    if (py < 0) py = 0;
    return QRect(px, py, zw, zh);
}

/* ┌─ What : 绘制：选区外变暗、选区内原图，再画边框、手柄、尺寸标签与放大镜
 * │ How  : 伪代码：
 *          1. 在暴露矩形范围内位块传输变暗底图
 *          2. 有选区：选区 ∩ 暴露矩形 部分位块传输原快照；画边框与 8 个手柄；
 *             画尺寸标签“宽 x 高”（贴选区右下角外侧，屏底放不下时改放内侧）
 *          3. 没有选区：屏幕中央画操作提示
 *          4. Shift 按住：在指针旁画 4 倍放大镜（60x40 像素区域）并标出指针所在像素 */
void KSpecRegionSelect::paintEvent(QPaintEvent *e)
{
    QRect r = e->rect();
    bitBlt(this, r.topLeft(), &m_dim, r);
    QPainter p(this);
    bool hasSel = !m_sel.isEmpty();
    if (hasSel) {
        QRect inner = m_sel & r;
        if (!inner.isEmpty())
            bitBlt(this, inner.topLeft(), &m_shot, inner);
        p.setPen(white);
        p.setRasterOp(XorROP);
        p.drawRect(m_sel);
        p.setRasterOp(CopyROP);
        for (int i = 0; i < 8; i++) {
            QRect hr = handleRect(i, m_sel);
            p.fillRect(hr, white);
            p.setPen(black);
            p.drawRect(hr);
        }
        /* 尺寸标签 */
        QString label = QString("%1 x %2").arg(m_sel.width()).arg(m_sel.height());
        QFontMetrics fm = p.fontMetrics();
        int tw = fm.width(label) + 12, th = fm.height() + 6;
        int lx = m_sel.right() - tw;
        int ly = m_sel.bottom() + KSPEC_HANDLE;
        if (ly + th > height())
            ly = m_sel.bottom() - th - KSPEC_HANDLE;
        lx = QMAX(0, lx);
        ly = QMAX(0, ly);
        p.fillRect(lx, ly, tw, th, white);
        p.setPen(black);
        p.drawText(lx + 6, ly + fm.ascent() + 3, label);
    } else {
        /* 没有选区时给出操作提示（Spectacle 选区编辑器的同款文案） */
        QStringList lines = QStringList::split('\n',
            QString(i18n("Click and drag to make a selection.\nDouble click the selection to accept and crop.\nRight click to clear the selection.")));
        int lh = p.fontMetrics().height() + 4;
        int tw = 0;
        for (unsigned i = 0; i < lines.count(); i++)
            tw = QMAX(tw, p.fontMetrics().width(lines[i]));
        QRect box(width() / 2 - tw / 2 - 16, height() / 2 - (int)lines.count() * lh / 2 - 12,
                  tw + 32, (int)lines.count() * lh + 24);
        p.fillRect(box, QColor(0, 0, 0));
        p.setPen(white);
        p.drawRect(box);
        for (unsigned i = 0; i < lines.count(); i++)
            p.drawText(box.left() + 16, box.top() + 12 + (int)i * lh + p.fontMetrics().ascent(), lines[i]);
    }
    if (m_shift && m_action == ActNone) {
        QPoint c = mapFromGlobal(QCursor::pos());
        QRect mr = magnifierRect(c, width(), height());
        QRect src(c.x() - mr.width() / 8, c.y() - mr.height() / 8, mr.width() / 4, mr.height() / 4);
        src = src & m_shotImg.rect();
        if (!src.isEmpty()) {
            QImage zoom = m_shotImg.copy(src).smoothScale(mr.width(), mr.height());
            QPixmap pm;
            pm.convertFromImage(zoom);
            bitBlt(this, mr.topLeft(), &pm);
            QPainter p2(this);
            p2.setPen(black);
            p2.drawRect(mr.left() - 1, mr.top() - 1, mr.width() + 1, mr.height() + 1);
            /* 十字线标出指针所在的那个像素 */
            int cx = mr.left() + (c.x() - src.left()) * 4 + 2, cy = mr.top() + (c.y() - src.top()) * 4 + 2;
            p2.setPen(red);
            p2.drawLine(mr.left(), cy, mr.right(), cy);
            p2.drawLine(cx, mr.top(), cx, mr.bottom());
        }
    }
}

void KSpecRegionSelect::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == RightButton) {
        if (!m_sel.isEmpty()) {
            QRect old = m_sel;
            m_sel = QRect();
            m_action = ActNone;
            repaintSel(old);
        } else {
            reject();
        }
        return;
    }
    if (e->button() != LeftButton)
        return;
    m_pressPos = e->pos();
    m_pressSel = m_sel;
    m_handle = hitTest(e->pos());
    if (m_handle >= 0) {
        m_action = ActResizing;
    } else if (m_handle == -2) {
        m_action = ActMoving;
    } else {
        m_action = ActCreating;
        QRect old = m_sel;
        m_sel = QRect();
        repaintSel(old);
    }
}

void KSpecRegionSelect::mouseMoveEvent(QMouseEvent *e)
{
    QRect old = m_sel;
    if (m_action == ActNone) {
        updateCursor(e->pos());
        if (m_shift) {
            QPoint c = mapFromGlobal(QCursor::pos());
            repaint(magnifierRect(c, width(), height()).unite(magnifierRect(e->pos(), width(), height())), FALSE);
        }
        return;
    }
    QPoint p = e->pos();
    if (m_action == ActCreating) {
        m_sel = QRect(m_pressPos, p).normalize() & QRect(0, 0, width() - 1, height() - 1);
    } else if (m_action == ActMoving) {
        QRect r = m_pressSel;
        r.moveBy(p.x() - m_pressPos.x(), p.y() - m_pressPos.y());
        /* 不许拖出屏幕 */
        int dx = 0, dy = 0;
        if (r.left() < 0) dx = -r.left();
        if (r.top() < 0) dy = -r.top();
        if (r.right() > width() - 1) dx = width() - 1 - r.right();
        if (r.bottom() > height() - 1) dy = height() - 1 - r.bottom();
        r.moveBy(dx, dy);
        m_sel = r;
    } else if (m_action == ActResizing && m_handle >= 0) {
        int l = m_pressSel.left(), t = m_pressSel.top(), rgt = m_pressSel.right(), b = m_pressSel.bottom();
        if (m_handle == 0 || m_handle == 3 || m_handle == 7) l = QMIN(p.x(), rgt);
        if (m_handle == 1 || m_handle == 2 || m_handle == 5) rgt = QMAX(p.x(), l);
        if (m_handle == 0 || m_handle == 1 || m_handle == 4) t = QMIN(p.y(), b);
        if (m_handle == 2 || m_handle == 3 || m_handle == 6) b = QMAX(p.y(), t);
        l = QMAX(0, l); t = QMAX(0, t);
        rgt = QMIN(width() - 1, rgt); b = QMIN(height() - 1, b);
        m_sel = QRect(QPoint(l, t), QPoint(rgt, b));
    }
    repaintSel(old);
}

void KSpecRegionSelect::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() != LeftButton)
        return;
    bool wasCreating = (m_action == ActCreating);
    m_action = ActNone;
    updateCursor(e->pos());
    if (wasCreating) {
        if (m_sel.width() < 3 && m_sel.height() < 3) {
            /* 只是点了一下：不算选区 */
            QRect old = m_sel;
            m_sel = QRect();
            repaintSel(old);
        } else if (m_releaseToCapture) {
            accept();
        }
    }
}

void KSpecRegionSelect::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (e->button() == LeftButton && !m_sel.isEmpty() && m_sel.contains(e->pos()))
        accept();
}

/* 键盘：Esc 取消；回车接受；方向键移动 / Ctrl+方向键调整大小（Shift 步长 ×10） */
void KSpecRegionSelect::keyPressEvent(QKeyEvent *e)
{
    int step = (e->state() & ShiftButton) ? 10 : 1;
    switch (e->key()) {
    case Key_Escape:
        reject();
        return;
    case Key_Return:
    case Key_Enter:
        if (!m_sel.isEmpty()) accept(); else reject();
        return;
    case Key_Shift:
        m_shift = true;
        break;
    case Key_Left:  if (!m_sel.isEmpty()) nudge(-step, 0, (e->state() & ControlButton) != 0); return;
    case Key_Right: if (!m_sel.isEmpty()) nudge(step, 0, (e->state() & ControlButton) != 0); return;
    case Key_Up:    if (!m_sel.isEmpty()) nudge(0, -step, (e->state() & ControlButton) != 0); return;
    case Key_Down:  if (!m_sel.isEmpty()) nudge(0, step, (e->state() & ControlButton) != 0); return;
    default:
        break;
    }
    QWidget::keyPressEvent(e);
    if (m_shift) {
        QPoint c = mapFromGlobal(QCursor::pos());
        repaint(magnifierRect(c, width(), height()), FALSE);
    }
}

void KSpecRegionSelect::keyReleaseEvent(QKeyEvent *e)
{
    if (e->key() == Key_Shift) {
        m_shift = false;
        QPoint c = mapFromGlobal(QCursor::pos());
        repaint(magnifierRect(c, width(), height()), FALSE);
    }
}

/* 移动（resize=FALSE）或调整大小（resize=TRUE：右/下边沿伸缩） */
void KSpecRegionSelect::nudge(int dx, int dy, bool resize)
{
    QRect old = m_sel;
    QRect r = m_sel;
    if (resize) {
        r.setRight(QMIN(width() - 1, QMAX(r.left(), r.right() + dx)));
        r.setBottom(QMIN(height() - 1, QMAX(r.top(), r.bottom() + dy)));
    } else {
        r.moveBy(dx, dy);
        if (r.left() < 0 || r.top() < 0 || r.right() > width() - 1 || r.bottom() > height() - 1)
            return;
    }
    m_sel = r;
    repaintSel(old);
}

void KSpecRegionSelect::accept()
{
    if (m_finished)
        return;
    m_finished = true;
    m_result = Accepted;
    emit accepted(m_sel);
    QTimer::singleShot(0, this, SLOT(quitLoop()));
}

void KSpecRegionSelect::reject()
{
    if (m_finished)
        return;
    m_finished = true;
    m_result = Rejected;
    m_sel = QRect();
    emit rejected();
    QTimer::singleShot(0, this, SLOT(quitLoop()));
}

void KSpecRegionSelect::quitLoop()
{
    qApp->exit_loop();
}

#include "regionselect.moc"
