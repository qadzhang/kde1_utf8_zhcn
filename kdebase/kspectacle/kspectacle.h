/* kspectacle.h — KDE 1 版 Spectacle：截图工具的主窗口与截图引擎声明
 * Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
 *
 * ┌─ What : KDE Spectacle（KDE Gear 的截图工具）在 KDE 1 / TQt3 上的移植：截取模式、
 * │        命令行、DBus 接口、保存命名规则与界面用语全部对齐 Spectacle 6.8.3。
 * │ Why  : 原来的截图工具 ksnapshot 是 1999 年的产物（交互陈旧、字体硬编码、保存类型
 * │        失效）；用户要求换成当今 KDE 的 Spectacle。Spectacle 本体依赖 Qt6/KF6/QML，
 * │        无法直接搬进 KDE 1，故按其对外行为（命令行、DBus、模式、命名、术语）重写，
 * │        界面用 KDE 1 的部件实现。
 * │ Who  : main() 在 kspectacle.cpp；区域选择见 regionselect.h；DBus 见 spectacledbus.h。
 * │ When : 用户从 K 菜单/命令行/DBus/Print 键启动时。
 * │ Where: kdebase/kspectacle。
 * └────────────────────────────────────────────────────────────────────────────
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef KSPECTACLE_H
#define KSPECTACLE_H

#include <qwidget.h>
#include <qimage.h>
#include <qrect.h>
#include <qlabel.h>
#include <qscrollview.h>
#include <qtimer.h>

class QPushButton;
class QButtonGroup;
class QCheckBox;
class QSpinBox;
class QPopupMenu;
class SpectacleDBus;

/* 截图模式（与 Spectacle 的 CaptureModeModel::CaptureMode 一一对应） */
enum KSpecCaptureMode {
    KSpecAllScreens = 0,        // Full Screen：全部屏幕（单屏即整屏）
    KSpecCurrentScreen,         // Current Screen：光标所在的那块屏幕
    KSpecActiveWindow,          // Active Window：活动窗口
    KSpecWindowUnderCursor,     // Window Under Cursor：光标所在窗口
    KSpecRectangularRegion      // Rectangular Region：绘制矩形区域
};

/* 「截图之后」自动执行的动作（Spectacle 的 ClipboardGroup） */
enum KSpecAfterCapture {
    KSpecAfterNothing = 0,      // 不复制任何内容
    KSpecAfterAutosave,         // 保存文件到默认文件夹
    KSpecAfterCopyImage,        // 复制图像到剪贴板
    KSpecAfterCopyPath          // 复制文件位置到剪贴板（先自动保存）
};

/* 一次截图的参数 */
struct KSpecCaptureParams {
    int mode;                   // KSpecCaptureMode
    int delayMsec;              // 截图前延迟（毫秒）；waitClick 为真时忽略
    bool waitClick;             // 等待鼠标点击再截
    bool includePointer;        // 包含鼠标指针
    bool includeDecorations;    // 窗口模式：包含标题栏和边框
    bool transientOnly;         // 窗口模式：只截弹出窗口本身
    bool releaseToCapture;      // 区域模式：松开鼠标即完成（-k）
    KSpecCaptureParams()
        : mode(KSpecAllScreens), delayMsec(0), waitClick(false), includePointer(false),
          includeDecorations(true), transientOnly(false), releaseToCapture(false) {}
};

/* ── 画幅视图：把截图按窗口大小等比缩放显示 ───────────────────────────────── */
class KSpecView : public QScrollView {
    Q_OBJECT
public:
    KSpecView(QWidget *parent, const char *name = 0);
    void setImage(const QImage &image);        // image 为空则显示提示
    const QImage &image() const { return m_image; }
    QSize sizeHint() const;
protected:
    void resizeEvent(QResizeEvent *);
    void drawContents(QPainter *, int, int, int, int);
private:
    void updateScale();
    QImage m_image;
    QPixmap m_pixmap;            // 缩放后的图
    double m_scale;              // 缩放比例（≤ 1）
};

/* ── 通知小窗：屏幕右下角的被动提示（KDE 1 没有通知系统，用自绘小窗代替） ────── */
class KSpecNote : public QLabel {
    Q_OBJECT
public:
    KSpecNote(const QString &title, const QString &text, int msec = 6000);
private slots:
    void goAway();
};

/* ── 主窗口 ──────────────────────────────────────────────────────────────── */
class KSpectacle : public QWidget {
    Q_OBJECT
public:
    KSpectacle(bool &ok);
    ~KSpectacle();

    void loadSettings();
    void saveSettings();

    /* 界面流程的截图：主窗口若可见先隐藏 → 等待延迟/点击 → 截取 → 重新显示并展示结果。
     * 取消或失败返回 FALSE；失败时弹出错误信息。 */
    bool captureInteractive(const KSpecCaptureParams &p);

    /* 后台流程的截图：不显示主窗口，截取后按下述规则处理并通知。
     *   savedPath 带出保存到的文件；失败返回 FALSE，errMsg 带原因。
     *   backgroundCli：由命令行 -b 直接发起（为 FALSE 表示 DBus 调用）。
     * 处理规则照搬 SpectacleCore::autoExportActions()：
     *   保存 = 指定了输出文件 ‖（非 -b 发起 且 设置了自动保存）‖ 没有复制图像
     *   复制图像 = -c ‖（非 -b 发起 且「截图之后」设为复制图像）
     *   复制位置 = 保存 ∧（-C ‖「截图之后」设为复制位置） */
    bool captureBackground(const KSpecCaptureParams &p, const QString &outFile,
                           bool copyImage, bool copyPath, bool notify, bool backgroundCli,
                           QString &savedPath, QString &errMsg);

    /* 在界面里显示一幅已有图片（-E：打开并编辑已有截图文件） */
    void showImage(const QImage &image, const QString &path);

    bool hasImage() const { return !m_view->image().isNull(); }
    QString currentPath() const { return m_path; }
    void updateUi();

    /* 选项当前值 */
    KSpecCaptureParams options() const;
    void setOptions(const KSpecCaptureParams &p);
    int afterAction() const { return m_afterAction; }
    bool autoSaveEnabled() const { return m_afterAction == KSpecAfterAutosave; }

    /* 保存：按「保存位置 + 文件名模板 + 自增序号」生成文件名并保存 */
    bool autosave(const QImage &image, const QString &windowTitle, QString &path, QString &errMsg);
    bool saveImageAs(const QImage &image, const QString &path, QString &errMsg);

    QString defaultSaveLocation();
    QString preferredFormat() const { return m_format; }
    QString formattedFilename(const QDateTime &t, const QString &windowTitle);
    static QString sanitizeName(const QString &s);

    /* 发通知（notify 为假或主窗口可见时不弹） */
    void notifySaved(const QString &title, const QString &text);

    SpectacleDBus *dbus;                      // DBus 接口（没有会话总线时为 0）

signals:
    void screenshotTaken(const QString &fileName);
    void screenshotFailed(const QString &message);

public slots:
    void slotTakeNew();
    void slotSave();
    void slotSaveAs();
    void slotCopyImage();
    void slotCopyPath();
    void slotEdit();
    void slotHelp();
    void slotOptions();
    void slotAbout();
    void slotOpenFolder();

protected:
    void closeEvent(QCloseEvent *);

private slots:
    void slotModeClicked(int id);
    void slotOptionToggled(bool);
    void slotDelayChanged(int);
    void slotOptionsActivated(int id);
    void slotDbusCapture(int mode, int includePointer, int includeDecorations, int transientOnly);
    void slotDbusBackground(int mode, int includePointer, int includeDecorations, int transientOnly);
    void slotDbusStartAgent();
    void slotDbusOpenWithoutScreenshot();

private:
    void buildUi();
    void applyOptionsToUi();
    bool grabNow(const KSpecCaptureParams &p, QImage &image, QString &title);
    bool regionCapture(const KSpecCaptureParams &p, QImage &image, bool *cancelled = 0);
    bool waitForTrigger(const KSpecCaptureParams &p);
    void applyAfterAction();
    void maybeQuitAfterManualAction();

    KSpecView *m_view;
    QButtonGroup *m_modeGroup;
    QPushButton *m_takeBtn, *m_saveBtn, *m_saveAsBtn, *m_copyBtn, *m_copyPathBtn, *m_editBtn;
    QPushButton *m_optionsBtn, *m_helpBtn, *m_quitBtn;
    QSpinBox *m_delay;
    QLabel *m_sizeLabel, *m_pathLabel;
    QPopupMenu *m_optionsMenu;
    QPopupMenu *m_helpMenu;
    QCheckBox *m_optPointer, *m_optDecor, *m_optTransient, *m_optClick;

    /* 持久化选项 */
    KSpecCaptureParams m_opts;             // delayMsec 不用，延迟按秒存 m_delaySec
    int m_delaySec;
    int m_afterAction;                     // KSpecAfterCapture
    bool m_quitAfterManual;
    int m_remember;                        // 0 从不；1 直到 Spectacle 关闭
    QRect m_lastRegion;                    // 上次的选区（屏幕坐标）
    QString m_saveLocation;                // 保存位置（带尾斜杠）
    QString m_template;                    // 文件名模板
    QString m_format;                      // 默认图像格式（PNG/JPEG…）
    int m_quality;                         // 有损格式的压缩质量

    QString m_path;                        // 当前图片对应的文件（未保存则空）
    QString m_title;                       // 被截窗口的标题（命名模板用）
};

#endif // KSPECTACLE_H
