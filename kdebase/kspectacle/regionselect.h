/* regionselect.h — 矩形区域选择覆盖层（KDE 1 版 Spectacle）
 * Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
 *
 * ┌─ What : 全屏幕、置顶、不受窗口管理器管理的覆盖窗：底图是刚抓下的整屏快照，
 * │        选区外变暗、选区内保持原样，带 8 个拖拽手柄、尺寸标签、Shift 放大镜。
 * │ Why  : Spectacle 的「绘制矩形区域」模式。KDE 1 没有现成的选区部件，kpaint/kimage
 * │        的裁剪框都只是部件内的，不能覆盖别的窗口，故自写。
 * │ When : captureInteractive() 遇到矩形区域模式时创建，exec() 返回 Accepted/Rejected。
 * │ Where: kdebase/kspectacle/regionselect.cpp
 * └────────────────────────────────────────────────────────────────────────────
 */
#ifndef KSPECREGIONSELECT_H
#define KSPECREGIONSELECT_H

#include <qwidget.h>
#include <qpixmap.h>
#include <qrect.h>
#include <qpoint.h>

class KSpecRegionSelect : public QWidget {
    Q_OBJECT
public:
    /* desktop：整屏快照（覆盖窗按它的尺寸铺满屏幕） */
    KSpecRegionSelect(const QPixmap &desktop, QWidget *parent = 0, const char *name = 0);
    ~KSpecRegionSelect();

    void setReleaseToCapture(bool on) { m_releaseToCapture = on; }
    void setInitialRect(const QRect &r);

    enum { Rejected = 0, Accepted = 1 };
    int exec();                              // 进入局部事件循环直到接受/取消
    QRect selection() const { return m_sel; }
    bool isEmpty() const { return m_sel.isNull(); }

signals:
    void accepted(const QRect &);
    void rejected();

protected:
    void paintEvent(QPaintEvent *);
    void mousePressEvent(QMouseEvent *);
    void mouseReleaseEvent(QMouseEvent *);
    void mouseMoveEvent(QMouseEvent *);
    void mouseDoubleClickEvent(QMouseEvent *);
    void keyPressEvent(QKeyEvent *);
    void keyReleaseEvent(QKeyEvent *);

private slots:
    /* 退出 exec() 的局部事件循环（由 accept()/reject() 经零延时定时器触发）
     * Why  : Qt1 里 KApplication::exit_loop() 是槽，可以 singleShot(0, qApp, SLOT(exit_loop()))
     *        直接挂；TQt3 里它只是普通静态成员函数，那样写在运行时会报
     *        「No such slot KApplication::exit_loop()」且循环永远退不出来。 */
    void quitLoop();

private:
    enum Action { ActNone, ActCreating, ActMoving, ActResizing };
    int hitTest(const QPoint &pos) const;    // -1 无；-2 选区内部；0-7 手柄
    void setSelection(const QRect &r);
    void repaintSel(const QRect &extra = QRect());
    void updateCursor(const QPoint &pos);
    void accept();
    void reject();
    void nudge(int dx, int dy, bool resize);

    QPixmap m_shot;          // 整屏快照
    QPixmap m_dim;           // 变暗后的快照
    QImage m_shotImg;        // 快照的图像副本（放大镜用）
    QRect m_sel;             // 选区（部件坐标 = 屏幕坐标）
    Action m_action;
    QPoint m_pressPos;       // 按下点
    QRect m_pressSel;        // 按下时的选区
    int m_handle;            // 正在拖的手柄编号
    bool m_releaseToCapture; // 松开左键即完成（-k）
    bool m_shift;            // Shift 按住：放大镜
    bool m_finished;
    int m_result;            // Accepted / Rejected
};

#endif // KSPECREGIONSELECT_H
