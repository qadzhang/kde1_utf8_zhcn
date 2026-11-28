/* spectacledbus.cpp — org.kde.Spectacle DBus 接口（KDE 1 版 Spectacle）
 * Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
 *  设计说明（What/Why/How）见 spectacledbus.h 头注释。
 */
#include <qapplication.h>
#include <qtimer.h>

#include "spectacledbus.h"

#define KSPEC_DBUS_NAME    "org.kde.Spectacle"
#define KSPEC_DBUS_PATH    "/"
#define KSPEC_DBUS_IFACE   "org.kde.Spectacle"

#include <string.h>

SpectacleDBus::SpectacleDBus(QObject *parent, const char *name)
    : QObject(parent, name), conn(0), notifier(0), m_registered(false), dispatching(false)
{
    DBusError err;
    dbus_error_init(&err);
    conn = dbus_bus_get(DBUS_BUS_SESSION, &err);
    if (dbus_error_is_set(&err)) {
        /* 没有会话总线（手工 startx 等场景）：不用 DBus，其余功能照常 */
        dbus_error_free(&err);
        conn = 0;
        return;
    }
    dbus_connection_set_exit_on_disconnect(conn, FALSE);
    dbus_connection_add_filter(conn, messageFilter, this, 0);
    int fd = -1;
    if (dbus_connection_get_unix_fd(conn, &fd) && fd >= 0) {
        notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
        connect(notifier, SIGNAL(activated(int)), this, SLOT(socketActivated(int)));
    }
}

SpectacleDBus::~SpectacleDBus()
{
    if (notifier) {
        notifier->setEnabled(FALSE);
        delete notifier;
        notifier = 0;
    }
    if (m_registered) {
        DBusError err;
        dbus_error_init(&err);
        dbus_bus_release_name(conn, KSPEC_DBUS_NAME, &err);
        dbus_error_free(&err);
    }
    if (conn) {
        dbus_connection_remove_filter(conn, messageFilter, this);
        dbus_connection_unref(conn);
        conn = 0;
    }
}

/* ┌─ What : 取得 org.kde.Spectacle 的属主权
 * │ How  : 伪代码：以「不排队」方式申请 → 结果为 PRIMARY_OWNER 才算成功；
 * │        已有属主 / 在队列里 → FALSE（调用方据此决定转交或不转交） */
bool SpectacleDBus::registerService()
{
    if (!conn)
        return false;
    DBusError err;
    dbus_error_init(&err);
    int rc = dbus_bus_request_name(conn, KSPEC_DBUS_NAME, DBUS_NAME_FLAG_DO_NOT_QUEUE, &err);
    if (dbus_error_is_set(&err)) {
        dbus_error_free(&err);
        return false;
    }
    m_registered = (rc == DBUS_REQUEST_NAME_REPLY_PRIMARY_OWNER);
    return m_registered;
}

/* 总线上有属主 → 回 TRUE（用于第二实例判断要不要转交） */
static bool serviceOwned(DBusConnection *c)
{
    if (!c)
        return false;
    DBusError err;
    dbus_error_init(&err);
    bool has = dbus_bus_name_has_owner(c, KSPEC_DBUS_NAME, &err);
    if (dbus_error_is_set(&err)) {
        dbus_error_free(&err);
        return false;
    }
    return has;
}

/* 把 Qt 字符串按 UTF-8 塞进 DBus 消息 */
static void appendUtf8(DBusMessageIter *it, const QString &s)
{
    QCString u = s.utf8();
    const char *p = u.data() ? u.data() : "";
    dbus_message_iter_append_basic(it, DBUS_TYPE_STRING, &p);
}

void SpectacleDBus::emitScreenshotTaken(const QString &fileName)
{
    if (!conn)
        return;
    DBusMessage *sig = dbus_message_new_signal(KSPEC_DBUS_PATH, KSPEC_DBUS_IFACE, "ScreenshotTaken");
    if (!sig)
        return;
    DBusMessageIter it;
    dbus_message_iter_init_append(sig, &it);
    appendUtf8(&it, fileName);
    dbus_connection_send(conn, sig, 0);
    dbus_message_unref(sig);
    dbus_connection_flush(conn);
}

void SpectacleDBus::emitScreenshotFailed(const QString &message)
{
    if (!conn)
        return;
    DBusMessage *sig = dbus_message_new_signal(KSPEC_DBUS_PATH, KSPEC_DBUS_IFACE, "ScreenshotFailed");
    if (!sig)
        return;
    DBusMessageIter it;
    dbus_message_iter_init_append(sig, &it);
    appendUtf8(&it, message);
    dbus_connection_send(conn, sig, 0);
    dbus_message_unref(sig);
    dbus_connection_flush(conn);
}

/* 取第 idx 个 int32 实参；没有则返回缺省值 def */
static int getIntArg(DBusMessage *msg, int idx, int def)
{
    DBusMessageIter it;
    if (!dbus_message_iter_init(msg, &it))
        return def;
    for (int i = 0; i < idx; i++) {
        if (dbus_message_iter_get_arg_type(&it) != DBUS_TYPE_INT32)
            return def;
        dbus_message_iter_next(&it);
    }
    if (dbus_message_iter_get_arg_type(&it) != DBUS_TYPE_INT32)
        return def;
    int v = def;
    dbus_message_iter_get_basic(&it, &v);
    return v;
}

/* ┌─ What : 服务方的消息过滤：识别 org.kde.Spectacle 的方法调用
 * │ How  : 伪代码：
 *            不是方法调用，或接口名不是本接口 → 不处理
 *            按方法名解析参数 → 发 Qt 信号交给 KSpectacle → 回一个空应答
 *            （先应答后截图：调用方不等待截图完成，结果经 ScreenshotTaken/Failed 信号回来） */
DBusHandlerResult SpectacleDBus::messageFilter(DBusConnection *c, DBusMessage *msg, void *user)
{
    SpectacleDBus *self = (SpectacleDBus *)user;
    if (dbus_message_get_type(msg) != DBUS_MESSAGE_TYPE_METHOD_CALL)
        return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
    const char *iface = dbus_message_get_interface(msg);
    if (!iface || strcmp(iface, KSPEC_DBUS_IFACE) != 0)
        return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
    const char *member = dbus_message_get_member(msg);
    if (!member)
        return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;

    if (strcmp(member, "FullScreen") == 0) {
        emit self->captureRequested(0 /*KSpecAllScreens*/, getIntArg(msg, 0, -1), -1, -1);
    } else if (strcmp(member, "CurrentScreen") == 0) {
        emit self->captureRequested(1 /*KSpecCurrentScreen*/, getIntArg(msg, 0, -1), -1, -1);
    } else if (strcmp(member, "ActiveWindow") == 0) {
        emit self->captureRequested(2 /*KSpecActiveWindow*/, getIntArg(msg, 1, -1), getIntArg(msg, 0, -1), -1);
    } else if (strcmp(member, "WindowUnderCursor") == 0) {
        emit self->captureRequested(3 /*KSpecWindowUnderCursor*/, getIntArg(msg, 1, -1),
                                    getIntArg(msg, 0, -1), getIntArg(msg, 3, -1));
    } else if (strcmp(member, "RectangularRegion") == 0) {
        emit self->captureRequested(4 /*KSpecRectangularRegion*/, getIntArg(msg, 0, -1), -1, -1);
    } else if (strcmp(member, "StartAgent") == 0) {
        emit self->startAgentRequested();
    } else if (strcmp(member, "OpenWithoutScreenshot") == 0) {
        emit self->openWithoutScreenshotRequested();
    } else {
        /* 录屏等方法不在移植范围：按 DBus 约定回「未知方法」错误 */
        DBusMessage *err = dbus_message_new_error(msg, "org.freedesktop.DBus.Error.UnknownMethod",
                                                  "This method is not implemented by the KDE 1 port of Spectacle.");
        if (err) {
            dbus_connection_send(c, err, 0);
            dbus_message_unref(err);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    DBusMessage *reply = dbus_message_new_method_return(msg);
    if (reply) {
        dbus_connection_send(c, reply, 0);
        dbus_message_unref(reply);
    }
    dbus_connection_flush(c);
    return DBUS_HANDLER_RESULT_HANDLED;
}

void SpectacleDBus::socketActivated(int)
{
    if (!conn)
        return;
    /* 重入保护：派发一条消息 = 同步运行本进程的槽（截图流程），槽里会跑局部事件循环
     * （等待点击、选区覆盖层的 enter_loop、带 processEvents 的延时）。期间套接字若还有数据，
     * 通知器会再次触发本槽——此时绝不能再进 dbus_connection_dispatch()：libdbus 在一次派发
     * 未返回前再次派发会在内部锁上永久等待（整个进程冻住，而选区覆盖层还抓着指针和键盘）。
     * 新消息先留在 libdbus 的队列里，外层派发返回后下面的循环自然会处理它们。 */
    if (dispatching)
        return;
    dispatching = true;
    dbus_connection_read_write(conn, 0);
    while (dbus_connection_get_dispatch_status(conn) == DBUS_DISPATCH_DATA_REMAINS)
        dbus_connection_dispatch(conn);
    dispatching = false;
}

/* ┌─ What : 第二实例把启动请求转交给属主实例
 * │ How  : 伪代码：
 *            连会话总线 → 无属主 → FALSE
 *            按模式选方法名并按 XML 的参数表填入（-1 = 沿用用户设置）
 *            同步发送并等应答（属主先回空应答再截图，所以这里不会长时间阻塞） */
bool SpectacleDBus::forward(int mode, int includePointer, int includeDecorations,
                            int transientOnly, bool launchGui)
{
    DBusError err;
    dbus_error_init(&err);
    DBusConnection *c = dbus_bus_get(DBUS_BUS_SESSION, &err);
    if (!c)
        return false;
    bool ok = false;
    if (serviceOwned(c)) {
        const char *m = 0;
        int a[3] = { -1, -1, -1 }, n = 0;
        if (launchGui) {
            m = "StartAgent";
        } else {
            switch (mode) {
            case 0: m = "FullScreen";       a[n++] = includePointer; break;
            case 1: m = "CurrentScreen";   a[n++] = includePointer; break;
            case 2: m = "ActiveWindow";
                a[n++] = includeDecorations; a[n++] = includePointer; a[n++] = -1; break;
            case 3: m = "WindowUnderCursor";
                a[n++] = includeDecorations; a[n++] = includePointer; a[n++] = transientOnly; break;
            default: m = "RectangularRegion"; a[n++] = includePointer; break;
            }
        }
        DBusMessage *msg = dbus_message_new_method_call(KSPEC_DBUS_NAME, KSPEC_DBUS_PATH,
                                                        KSPEC_DBUS_IFACE, m);
        if (msg) {
            DBusMessageIter it;
            dbus_message_iter_init_append(msg, &it);
            for (int i = 0; i < n; i++)
                dbus_message_iter_append_basic(&it, DBUS_TYPE_INT32, &a[i]);
            DBusMessage *reply = dbus_connection_send_with_reply_and_block(c, msg, 30 * 1000, &err);
            dbus_message_unref(msg);
            if (reply) {
                dbus_message_unref(reply);
                ok = true;
            } else if (dbus_error_is_set(&err)) {
                dbus_error_free(&err);
            }
        }
    }
    dbus_connection_unref(c);
    return ok;
}

#include "spectacledbus.moc"
