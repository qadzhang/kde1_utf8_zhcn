/*
 * snitray.h -- StatusNotifierItem（SNI）托盘 host + watcher 实现
 *
 *   Written with GLM-5.3 (Z.ai) for the KDE1 Revival Project
 *
 * ┌─ What : 按现代 StatusNotifierItem / StatusNotifierWatcher / dbusmenu 三份规范重做
 * │        kpanel 的托盘：一个进程里同时扮演 watcher（登记所有指示器）与 host
 * │        （把指示器画进面板、转发点击、代理菜单），让 zcode、workbuddy、fcitx5
 * │        这类只走 SNI 的现代程序的托盘图标正常显示、可交互。
 * │  Why  : AGENTS.md §6.7——KDE1 主动适配现代软件生态。原实现只认 256 像素以内
 * │        的像素图（Electron 应用只提供一张 1024x1024 的 ARGB32，于是留下空格子）、
 * │        不订阅指示器的变化信号、右键菜单在界面线程同步阻塞三次、靠 100ms
 * │        轮询驱动 DBus——都与现代 Electron/Qt 应用（zcode、workbuddy）的
 * │        真实形态不符。
 * │  Who  : kpanel（main.C 创建 the_snitray；kPanel::layoutDockArea 负责摆放本类
 * │        提供的条目控件）；tests/gui/sni_fake_item.py 是仿 ZCode 形态的假指示器
 * │  When : kpanel 启动即 init()；此后全靠 DBus 事件驱动（QSocketNotifier）
 * │  Where: kdebase/kpanel/snitray.cpp；DBus 走 libdbus C API，不引入 QtDBus
 * │  How  : 伪代码（整体流程）——
 * │          1. init：连会话总线 → 请求 org.kde 与 org.freedesktop 两个
 * │             StatusNotifierWatcher 总线名（允许被替换）→ 订阅 NameOwnerChanged、
 * │             指示器接口信号、PropertiesChanged、dbusmenu 信号 → DBus fd 挂
 * │             QSocketNotifier → 广播 StatusNotifierHostRegistered
 * │          2. messageFilter（主线程同步派发，全程无阻塞调用）：
 * │             - 调到 /StatusNotifierWatcher 的方法（两个接口同名）：Register/
 * │               Unregister Item/Host、Properties.Get/GetAll、Introspect
 * │             - 应答：按 reply_serial 在待处理表里路由到条目/菜单会话；找不到即丢弃
 * │             - NameOwnerChanged：新属主为空 → 摘除服务名或属主唯一名命中的条目
 * │             - 指示器信号（NewIcon/NewStatus/…）：按（发送者, 对象路径）归属到条目
 * │               （clientForMessage：同一进程导出多个对象时不得张冠李戴），异步重取属性
 * │             - dbusmenu 信号：LayoutUpdated / ItemsPropertiesUpdated / ItemActivationRequested
 * │               （归属同上；就地更新的还必须是菜单对象路径与本信号路径一致的那个会话）
 * │          3. 条目：按（服务名, 对象路径）跟踪。注册即建 TQWidget 子控件；
 * │             先 Properties.GetAll 取全部属性，失败再逐项 Get；任何一项缺失/报错/
 * │             类型不符只取默认值。图标：IconName（先查 IconThemePath，再查 XDG
 * │             主题）→ IconPixmap（大端 ARGB32，取高度最接近格子的一张，整数倍盒式
 * │             预缩再 smoothScale，透明处合成面板底色，结果缓存）→ 空则画占位框
 * │          4. 状态：Passive 隐藏；Active 画图标并叠加 Overlay；NeedsAttention 画
 * │             Attention 图标（没有则用普通图标）
 * │          5. 交互（根坐标）：左键 ItemIsMenu 为真弹菜单否则 Activate；中键
 * │             SecondaryActivate；右键 Menu 非空走 dbusmenu 代理否则 ContextMenu；
 * │             滚轮 Scroll(delta, "vertical"/"horizontal")
 * │          6. dbusmenu 全异步：AboutToShow(0) → GetLayout(0,-1) → 生成 TQPopupMenu
 * │             → popup()；选中回发 Event(id,"clicked",<i32 0>,时间戳)；接口名先试
 * │             com.canonical.dbusmenu，报 UnknownMethod/UnknownInterface 再试
 *             org.kde.dbusmenu；惰性子菜单在 aboutToShow 时 AboutToShow(id)+GetLayout(id,1)。
 *             每个菜单会话带单调递增的代号，待处理调用按代号归属；会话销毁统一走
 *             destroyMenuSession（作废其待处理调用）——堆地址复用不会把旧会话的应答路由进新会话
 * └────────────────────────────────────────────────────────────────────────────
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef SNITRAY_H
#define SNITRAY_H

#include <qobject.h>
#include <qptrlist.h>
#include <qmap.h>
#include <qstring.h>
#include <qstringlist.h>
#include <qimage.h>
#include <qpixmap.h>
#include <dbus/dbus.h>

class TQWidget;
class TQFrame;
class TQPopupMenu;
class TQPoint;
class SNITray;
class SNIItemWidget;
struct SNIMenuSession;

/* a(iiay) 里的一张像素图：data 为大端 ARGB32 字节流（长度 w*h*4，本结构持有） */
struct SNIARGBImage {
    int w, h;
    unsigned char *data;
    SNIARGBImage() : w(0), h(0), data(0) {}
    ~SNIARGBImage() { delete [] data; }
private:
    SNIARGBImage(const SNIARGBImage &);            /* 禁止复制：按指针放进清单 */
    SNIARGBImage &operator=(const SNIARGBImage &);
};

/* 属性分组（位掩码）：一次异步请求只取一组，信号到达时按组重取 */
enum SNIPropGroup {
    SNI_GRP_BASIC   = 0x001,   /* Category Id Title Status WindowId ItemIsMenu */
    SNI_GRP_ICON    = 0x002,   /* IconName IconThemePath IconPixmap */
    SNI_GRP_OVERLAY = 0x004,   /* OverlayIconName OverlayIconPixmap */
    SNI_GRP_ATTENTION = 0x008, /* AttentionIconName AttentionIconThemePath AttentionIconPixmap */
    SNI_GRP_TOOLTIP = 0x010,   /* ToolTip */
    SNI_GRP_MENU    = 0x020,   /* Menu */
    SNI_GRP_LABEL   = 0x040,   /* XAyatanaLabel */
    SNI_GRP_ALL     = 0x07f
};

/* 一个已注册的指示器 */
struct SNIClient {
    SNIClient();
    ~SNIClient();

    QString service;      /* 注册时的总线名（well-known 或唯一名） */
    QString owner;        /* 注册时属主唯一名（:1.x）——NameOwnerChanged 匹配用 */
    QString objectPath;   /* 指示器对象路径 */

    /* ---- org.kde.StatusNotifierItem 属性（缺省值即规范缺省） ---- */
    QString category, id, title, status;
    int     windowId;
    bool    itemIsMenu;
    QString iconName, iconThemePath;
    QString overlayIconName;
    QString attentionIconName, attentionIconThemePath;
    QString menuPath;
    QString xAyatanaLabel;
    QString tipIconName, tipTitle, tipDesc;

    /* ---- 图像派生结果（解析时即挑好、预缩好，原始字节不保留） ---- */
    QImage  imgIconPix, imgAttentionPix, imgOverlayPix;  /* 来自 a(iiay) 像素图 */
    QImage  imgIcon, imgAttention, imgOverlay;   /* 最终采用（按名取图优先于像素图）；空图 = 没有 */
    QString tipText;             /* 工具提示文本（富文本），空 = 无提示 */
    bool    propsLoaded;         /* 第一次属性读取已完成 */
    int     inflight;            /* 正在异步请求中的属性组（SNIPropGroup 掩码） */
    int     dirty;               /* 请求进行中又收到该组的信号 → 应答后补取一次 */
    int     attempts[8];         /* 每组连续超时/失败次数，防无应答指示器反复重试 */
    bool    overflowed;          /* 由 kPanel::layoutDockArea 置位：本条目进了溢出区 */

    /* ---- 渲染缓存 ---- */
    TQPixmap cache;              /* 当前状态合成后的格子图（含面板底色，不透明） */
    int     cacheCell;           /* cache 对应的格子尺寸，0 = 未渲染 */
    int     lastExtent;          /* 上次通知布局时的主轴占宽（变化才重排） */
    bool    lastShown;           /* 上次通知布局时的可见性 */

    /* ---- dbusmenu 接口选择（按报错切换） ---- */
    bool    menuIfaceKde;        /* false=com.canonical.dbusmenu，true=org.kde.dbusmenu */

    TQWidget *widget;            /* 面板条目控件 SNIItemWidget（dock_area 的子控件，由 SNITray 建删；类定义在 .cpp） */
};

/* 待处理的异步调用：应答按序号路由到这里 */
struct SNIPending {
    dbus_uint32_t serial;
    long          startedMs;     /* 发出时刻（单调毫秒），超时清扫用 */
    SNIClient    *item;          /* 对应条目；0 = 非条目调用（属主查询/菜单） */
    int           what;          /* SNI_PENDING_* */
    int           group;         /* SNI_GRP_*：正在取的属性组 */
    int           prop;          /* SNI_PENDING_GET：属性表下标（sni_props） */
    void         *tag;           /* 菜单会话指针（SNI_PENDING_MENU_*）：只拿来查表，归属判定以 menuGen 为准
                                    ——堆地址会复用，单凭指针会把旧会话的应答错路由进新会话 */
    long          menuGen;       /* 菜单：发出时所属会话的代号（SNIMenuSession::gen）；会话销毁即作废；0 = 非菜单调用 */
    TQPopupMenu  *menuPop;       /* 菜单：应答到达后要填充的弹出菜单 */
    int           menuParentId;  /* 菜单：GetLayout 的 parent id */
    int           menuDepth;     /* 菜单：GetLayout 的 recursionDepth */
    int           menuStep;      /* 菜单：当前在流水线的哪一步（用于接口名切换重试） */
};
enum {
    SNI_PENDING_GETALL = 1, SNI_PENDING_GET = 2, SNI_PENDING_OWNER = 3,
    SNI_PENDING_MENU_ABOUTTOSHOW = 10, SNI_PENDING_MENU_GETLAYOUT = 11
};

class SNITray : public QObject
{
    Q_OBJECT
public:
    SNITray(QWidget *dockArea, QObject *parent = 0);
    ~SNITray();

    bool init();                                /* 连接 DBus、请求名、注册回调 */
    bool isConnected() const { return conn != 0; }

    QPtrList<SNIClient> clients;                /* 注册顺序 */
    int count() const { return clients.count(); }
    SNIClient *findClient(const QString &service, const QString &path);

    /* ---- 面板布局接口（kPanel::layoutDockArea 调用） ---- */
    int  cellSize() const { return cell; }
    void setCellSize(int px);                   /* 格子尺寸变化：重绘全部缓存 */
    void setPanelLayout(bool horizontal, bool atBottomOrRight); /* 面板朝向：决定标签文字与溢出面板弹出方向 */
    int  itemExtent(SNIClient *c, int cellPx);  /* 主轴占宽（格子 + 右侧标签文字） */
    int  labelWidth(SNIClient *c);              /* XAyatanaLabel 文字宽（水平面板才有） */
    bool itemShown(SNIClient *c);               /* Passive 为假，其余为真 */
    TQWidget *overflowButton() { return overBtn; }
    void showOverflow();                        /* 在溢出按钮旁弹出含其余图标的面板 */
    void closeOverflow();
    void clearIconCache();                      /* 调色板/背景变化时重绘 */

    /* ---- 交互（由条目控件转发；坐标为根坐标） ---- */
    void itemClicked(SNIClient *c, int button, const TQPoint &rootPos, bool fromPopup);
    void itemScrolled(SNIClient *c, int delta, bool vertical);
    void itemMenuRequested(SNIClient *c, const TQPoint &rootPos);  /* 弹 dbusmenu */
    bool validItem(SNIClient *c) { return c && clients.findRef(c) >= 0; }

signals:
    void clientsChanged();      /* 条目增删 / 可见性 / 占宽 变化 → 面板重排 */

public slots:
    void slotDispatch();        /* QSocketNotifier：读并排空 DBus 队列 */
    void slotFlush();           /* 事件循环安全点冲刷写缓冲 */
    void slotSweep();           /* 低频兜底：清扫超时的待处理调用（见 .cpp 理由） */
    void slotMenuActivated(int qtId);   /* 代理菜单条目被选中 */
    void slotMenuAboutToShow();         /* 惰性子菜单打开：异步填充 */
    void slotMenuHighlighted(int qtId); /* 高亮惰性子菜单项：预取 */
    void slotMenuHidden();              /* 顶层代理菜单关闭：安排延迟销毁会话 */
    void slotMenuCleanup();             /* 事件循环安全点：销毁已关闭的菜单会话 */

private:
    void handleItemRegister(const char *arg, const char *sender);
    void handleItemUnregister(const QString &serviceOrOwner);
    void removeClient(SNIClient *c);
    void emitItemChange(const char *member, const QString &service);
    void emitHostChange(const char *member);
    void emitItemsPropertyChanged(const char *iface);
    QString clientKey(const SNIClient *c);      /* "服务名/对象路径" */
    void scheduleFlush();                       /* 写缓冲延后到事件循环冲刷 */

    bool requestAllProps(SNIClient *c);         /* Properties.GetAll */
    void requestGroup(SNIClient *c, int group); /* 逐项 Get 一组 */
    bool sendTracked(DBusMessage *m, SNIClient *c, int what, int group, int prop = 0);
    void sendMenuTracked(DBusMessage *m, SNIClient *c, struct SNIMenuSession *session,
                         TQPopupMenu *pop, int parentId, int depth, int step);
    void dropPendingsFor(SNIClient *c);
    void dropMenuPendings(SNIMenuSession *s);    /* 作废归属到某菜单会话的全部待处理调用（按会话代号） */
    bool hasPendingFor(SNIClient *c, int group);

    void applyProperty(SNIClient *c, const char *key, DBusMessageIter *val);
    void applyDefault(SNIClient *c, int propIdx);
    void resolveIcons(SNIClient *c);
    void propsArrived(SNIClient *c, int group, bool ok);
    void afterProps(SNIClient *c, int group);
    void updateToolTip(SNIClient *c);
    void renderItem(SNIClient *c);
    void itemChanged(SNIClient *c);

    /* dbusmenu 代理 */
    struct SNIMenuSession *menuSessionFor(SNIClient *c);
    void destroyMenuSession(struct SNIMenuSession *s);  /* 销毁菜单会话的唯一出口：先作废其待处理调用再删 */
    void menuStart(SNIClient *c, int step, struct SNIMenuSession *s, TQPopupMenu *pop,
                   int parentId, int depth);
    void menuReply(DBusMessage *m, SNIPending &p);
    void menuFill(struct SNIMenuSession *s, TQPopupMenu *pop, DBusMessageIter *node,
                  int depth);
    void menuAddNode(struct SNIMenuSession *s, TQPopupMenu *pop, DBusMessageIter *node,
                     int depth);
    void menuFallbackContextMenu(SNIClient *c, const TQPoint &pos);
    void menuEvent(SNIClient *c, const char *path, const char *iface, int itemId,
                   const char *eventId);
    void menuPropertiesUpdated(DBusMessageIter *it, struct SNIMenuSession *s);

    static DBusHandlerResult messageFilter(DBusConnection *, DBusMessage *, void *);
    static void dispatchStatus(DBusConnection *, DBusDispatchStatus, void *);
    DBusHandlerResult handleMessage(DBusMessage *m);
    void handleWatcherCall(DBusMessage *m);
    void handleReply(DBusMessage *m);
    void handleNameOwnerChanged(DBusMessage *m);
    SNIClient *clientForMessage(DBusMessage *m);  /* 信号归属：按（发送者, 对象路径）路由到唯一条目 */
    void handleItemSignal(DBusMessage *m);
    void handlePropertiesChanged(DBusMessage *m);
    void handleMenuSignal(DBusMessage *m);

    TQWidget  *dockArea;
    DBusConnection *conn;
    QSocketNotifier *notifier;
    int       cell;                 /* 当前面板格子尺寸（像素） */
    bool      panelHorizontal;      /* 面板朝向（kPanel::layoutDockArea 告知） */
    bool      panelAtBottomOrRight; /* 面板贴底/贴右：决定溢出面板往哪边弹 */
    bool      inDispatch;
    bool      flushPending;
    QMap<dbus_uint32_t, SNIPending> pendings;
    QStringList hosts;              /* 已登记的 StatusNotifierHost 服务名 */
    TQWidget  *overBtn;             /* 溢出按钮（dock_area 子控件） */
    TQFrame   *overPopup;           /* 溢出弹出面板（按需创建，关闭即销毁） */
    QPtrList<struct SNIMenuSession> menuSessions;
    friend class SNIItemWidget;
    friend class SNIOverflowButton;
    friend class SNITrayOverflowPopup;
    friend struct SNIMenuSession;
};

#endif
