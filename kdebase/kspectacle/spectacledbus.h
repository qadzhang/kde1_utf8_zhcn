/* spectacledbus.h — org.kde.Spectacle DBus 接口（KDE 1 版 Spectacle）
 * Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
 *
 * ┌─ What : 两件事：① 作为服务方注册 org.kde.Spectacle，接收 Spectacle 标准接口的方法调用
 * │            并发出其信号；② 作为客户方，把第二个实例的启动请求转交给已在运行的实例。
 * │ Why  : 现代桌面上的截图快捷键、脚本、别的程序都靠这个接口调用 Spectacle
 * │        （kglobalaccel 的动作、Plasma 的「截图」小部件都发 org.kde.Spectacle 的方法）。
 * │        KDE 1 的库没有 DBus 绑定，本项目约定直接用系统 libdbus-1 的现行 API
 * │        （与 kpanel 的系统托盘/SNI 实现同一路数），不写兼容层。
 * │ Who  : kspectacle.cpp 的 main() / KSpectacle 槽。
 * │ When : 进程启动时注册；会话期间持续处理调用；退出时随连接释放。
 * │ Where: kdebase/kspectacle/spectacledbus.cpp
 * │ How  : 接口照搬 Spectacle 6.8.3 的 dbus/org.kde.Spectacle.xml：
 *            方法（参数 -1 = 沿用用户设置，0 = 否，1 = 是）：
 *              StartAgent()                         显示图形界面
 *              FullScreen(i includePointer)
 *              CurrentScreen(i includePointer)
 *              ActiveWindow(i includeDecorations, i includePointer, i includeWindowShadow)
 *              WindowUnderCursor(i includeDecorations, i includePointer, i includeWindowShadow)
 *              RectangularRegion(i includePointer)  弹出选区
 *              OpenWithoutScreenshot()              不截图，只显示图形界面
 *            信号：ScreenshotTaken(s fileName)、ScreenshotFailed(s message)
 *            （录屏相关方法/信号不在移植范围：KDE 1 没有录屏管线。）
 *          转交：第二实例发现 org.kde.Spectacle 已有属主时，把自己的启动模式发成一个方法调用，
 *                由属主实例执行；属主收到后先回空应答，再异步执行截图。
 * └────────────────────────────────────────────────────────────────────────────
 */
#ifndef KSPECTACLEDBUS_H
#define KSPECTACLEDBUS_H

#include <qobject.h>
#include <qstring.h>
#include <qsocketnotifier.h>
#include <dbus/dbus.h>

class SpectacleDBus : public QObject {
    Q_OBJECT
public:
    SpectacleDBus(QObject *parent, const char *name = 0);
    ~SpectacleDBus();

    /* 当前正在派发（见 spectacledbus.cpp 的 socketActivated 重入保护） */
    bool isDispatching() const { return dispatching; }

    /* 注册 org.kde.Spectacle：成功 TRUE；总线上已有别的属主（另一个实例在跑）FALSE */
    bool registerService();
    bool registered() const { return m_registered; }

    void emitScreenshotTaken(const QString &fileName);
    void emitScreenshotFailed(const QString &message);

    /* 把启动请求转交给已在运行的属主实例。mode 取 KSpecCaptureMode，
     * launchGui=TRUE 表示「只启动界面」（StartAgent）。成功 TRUE。 */
    static bool forward(int mode, int includePointer, int includeDecorations,
                        int transientOnly, bool launchGui);

signals:
    /* 方法调用到达：由 KSpectacle 执行 */
    void captureRequested(int mode, int includePointer, int includeDecorations, int transientOnly);
    void startAgentRequested();
    void openWithoutScreenshotRequested();

private slots:
    void socketActivated(int);

private:
    static DBusHandlerResult messageFilter(DBusConnection *conn, DBusMessage *msg, void *user);
    DBusConnection *conn;
    QSocketNotifier *notifier;
    bool m_registered;
    bool dispatching;
};

#endif // KSPECTACLEDBUS_H
