//
// kpanel. Part of the KDE project.
//
// Copyright (C) 1996,97 Matthias Ettrich
//

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef KPANEL_H
#define KPANEL_H

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif
#include <qwidget.h>
#include <qmenubar.h>
#include <qlabel.h>
#include <qbttngrp.h>
#include <qpushbt.h>
#include <qpixmap.h>
#include <qpainter.h>
#include <qcolor.h>
#include <qpaintd.h>
#include <qpalette.h>
#include <qscrbar.h>
#include <qpopmenu.h>
#include <qtabdlg.h>
#include <qfiledlg.h>
#include <qtooltip.h>
#include <qdatetm.h>
#include <qlined.h>
#include <qcombo.h>
#include <qlabel.h>
#include <qradiobt.h>
#include <qtimer.h>
#include <qchkbox.h>
#include <qslider.h>
#include <qdrawutl.h>
#include <qptrdict.h>


// KDE includes
#include <kconfig.h>
#include <kwmmapp.h>
#include <kiconloader.h>
#include <kprocess.h>
#include <X11/Xlib.h>

#include "pmenu.h"

enum Orientation {horizontal, vertical};
enum Position {top_left, bottom_right};
enum TaskbarPosition {hidden, top, bottom, taskbar_top_left};

/* ┌─ [KDE1 Revival 2026] 桌面数上限
// │  What : kpanel 里按桌面号索引的数组（panelHidden / panelHiddenLeft / doGeometry_called）原为 8+1 项；
// │        现按 kwm 的硬上限（kwm main.C 把 NumberOfDesktops 夹到 2..32）定为 32+1，并把桌面号夹进 [1, 32]
// │  Why  : 用户在 kwmrc 里把 NumberOfDesktops 设成 10 以上时，panelHidden[nd] 等写入越过数组末尾，
// │        踩进相邻成员（panelHiddenLeft、panelCurrentlyHidden…）——面板隐藏态在各桌面间串台；
// │        syncWindowRegions 对每个桌面写 doGeometry_called[i] 同样越界
// │  Who  : kPanel 的桌面相关成员与 kwmDesktopChange / syncWindowRegions / 隐藏态的保存循环
// │  How  : 数组开到 K1_MAX_DESKTOPS+1；进数组前经 k1_desktop_slot() 夹一下（越界的号当桌面 1）；
// │        1999 年写死的 i<=8 循环改为走到上限（读 PanelHiddenLeft 串时越界取空串、等同假，行为不变） */
enum { K1_MAX_DESKTOPS = 32 };
inline int k1_desktop_slot(int d){ return (d >= 1 && d <= K1_MAX_DESKTOPS) ? d : 1; }

void restart_the_panel();

/* [KDE1 Revival 2026] 屏幕真实尺寸（分辨率热变更根治的基石）
 * ┌─ What : 经 XGetGeometry 直查根窗当前几何，写回 *w/*h
 * │  Why  : TQt3 底座最初以 -no-xrandr 构建（2026-12 起底座启用 XRandr，见 build.sh，desktop() 缓存会随分辨率更新；直查根窗的做法保留——不依赖缓存刷新的时机），QApplication::desktop() 的宽高是
 * │        构造时刻的一次性缓存（qdesktopwidget_x11.cpp 的 d->rects），
 * │        虚拟机登录后热改分辨率（如 1280x976→1920x976）后永不过期——
 * │        面板重启后仍按缓存旧宽布局，即用户 2026-09-01 报障的
 * │        "面板始终 1280 宽、右侧缺失"。XGetGeometry 是 X 协议级
 * │        实时查询，恒为真值。
 * │  Who  : kpanel 全部布局代码（构造器/doGeometry/弹出菜单钳位/
 * │        tooltip 定位/自动隐藏动画/迷你面板）；与 kwm 侧 manager.h
 * │        的实时几何助手同一思路
 * │  When : 每次需要屏幕尺寸时调用（一次 X 往返，成本可忽略）
 * │  Where: 声明 kpanel.h，实现 tools.C
 * │  How  : XGetGeometry( qt_xdisplay(), qt_xrootwin() ) 取 w/h；
 * │        极端失败（根窗无效，实际不可能）回退 desktop() 缓存值
 * └────────────────────────────────────────────────────────────── */
void kpanel_screen_size( int *w, int *h );

/* [KDE1 Revival 2026] 面板固定件映射前向 kwm 的自声明：无装饰、不参与焦点、所有虚拟桌面可见
 * （5W1H 见实现处 kpanel.C）*/
void kpanel_declare_fixture( Window w );

extern char* applications_path;
extern char* personal_applications_path;
extern char* personal_applications_path_name;
extern bool ready_for_event_loop;


enum {
  OP_MAXIMIZE = 5000,
  OP_RESTORE,
  OP_ICONIFY,
  OP_UNICONIFY,
  OP_MOVE,
  OP_RESIZE,
  OP_CLOSE,
  OP_STICKY,
  OP_ONTO_CURRENT_DESKTOP,
  OP_ICONIFY_OTHER_WINDOWS
};

enum StyleSize { tiny = 0, normal, large };



class myPushButton: public QPushButton
{
  Q_OBJECT
public:
  myPushButton ( QWidget *parent=0, const char* name=0);
  ~myPushButton ();
  bool flat;
  int last_button;
  static myPushButton* most_recent_pressed;
  Window swallowed_window;
protected:
  void enterEvent( QEvent * );
  void leaveEvent( QEvent * );
  void mousePressEvent( QMouseEvent *e);
  void mouseReleaseEvent( QMouseEvent *e);
  void mouseMoveEvent( QMouseEvent *e);
  void paint( QPainter *_painter );
  void drawButton( QPainter *p ){paint(p);}
  virtual void drawButtonLabel( QPainter *painter );
  bool never_flat;
  bool flat_means_down;
  bool draw_down;
};


class myFrame: public QFrame
{
  Q_OBJECT
public:
  myFrame( bool _autoHide, unsigned int delay, QWidget *parent=0, const char* name=0, WFlags f=0);
  ~myFrame(){};
  bool autoHidden;
  bool autoHide;
  int hide_delay;

signals:
  void showMe();
  void hideMe();

protected:
  void enterEvent( QEvent * );
  void drawContents( QPainter *p );

 private slots:
 void hideTimerDone();

private:
  QTimer *hideTimer;
};



/* ┌─ [KDE1 Revival 2026] 任务按钮的镜像与活动态
// │  What : myTaskButton 新增三个成员：k1_peer（同一个窗口在另一处任务条里的镜像按钮，无则 0）、
// │        k1_active（本按钮是否处于活动态）、k1_icon_only（只画图标不画标题）
// │  Why  : 主面板任务条与独立任务栏各有一个按钮对应同一个窗口（互为 k1_peer）。原实现用单一静态指针
// │        active 判定活动态（drawButtonLabel 里 this == active），镜像按钮永远画不出高亮；
// │        改为每个按钮各自记 k1_active，setActive 时把外观同时落到自身与镜像上。
// │        竖直面板放不下标题，k1_icon_only 让图标在整个按钮里居中并跳过文字。
// │  Who  : kPanel::windowAdd（建立镜像对）、windowActivate / myTaskButton::setActive（同步活动态）、
// │        kPanel::layoutPanelTasks（按宽度切换 icon_only）
// │  When : 随按钮生命周期
// │  Where: kpanel tools.C（实现）
// │  How  : 见 tools.C 各函数处的说明
// └──────────────────────────────────────────────────────────────────────────── */
class myTaskButton: public myPushButton
{
  Q_OBJECT
public:
  myTaskButton ( QWidget *parent=0, const char* name=0 );
  ~myTaskButton();
  void setText(const char*);
  void setActive(bool value = TRUE);
  bool isActive() const;
  static void setNoActive();
  Window win;
  int virtual_desktop;
  myTaskButton *k1_peer;     /* [KDE1 Revival 2026] 同一窗口在另一处任务条里的镜像按钮（无则 0） */
  bool k1_active;            /* [KDE1 Revival 2026] 本按钮的活动态（自身与镜像各记一份） */
  bool k1_icon_only;         /* [KDE1 Revival 2026] 只画图标、不画标题（竖直面板 / 收窄到下限时） */
  const QString& k1_title() const { return s; }  /* [KDE1 Revival 2026] 按钮当前标题（排布量自然宽度用，免 X 往返） */
 protected:
  virtual void drawButtonLabel( QPainter *painter );
 private:
  void k1_setActiveVisual(bool value);  /* [KDE1 Revival 2026] 把活动/非活动外观落到本按钮上 */
  QString s;
  static myTaskButton* active;
};


class DesktopEntry {
public:
  DesktopEntry();
  myPushButton* button;
  QPopupMenu* popup;
  PMenuItem* pmi;
  KDNDDropZone* drop_zone;

  QString swallow;
  Window swallowed;
  int app_id;
  QString identity;
  QPixmap* icon[4];
};


class myToolTip : QToolTip {
public:
  myToolTip(QWidget *w) : QToolTip(w) {}
  virtual ~myToolTip() {}
  void setText(const QString &);
protected:
  void maybeTip(const QPoint &);
private:
  QString text;
};


class kPanel : public QFrame
{
  Q_OBJECT
public:
  kPanel(KWMModuleApplication* kwmapp_arg,
	 QWidget *parent=0, const char *name=0 );
  ~kPanel() {}


  void show();
  void doGeometry (bool do_not_change_taskbar = FALSE);

  void showSystem();

 public slots:

 // kwm communication
  void kwmInit();
  void windowAdd(Window);
  void dialogWindowAdd(Window);
  void windowRemove(Window);
  void windowChange(Window);
  void windowActivate(Window);
  void windowIconChanged(Window);
  void windowRaise(Window);
  void kwmDesktopChange(int);
  void kwmDesktopNameChange(int, QString);
  void kwmDesktopNumberChange(int);
  void kwmCommandReceived(QString);
  void dockWindowAdd(Window);
  void dockWindowRemove(Window);
  /* [KDE1 Revival 2026] dock 图标右键退出：记录 dock 窗口、弹退出菜单 */
  void dockAppContextMenu(Window w);
  Window dockWindowAt(const QPoint &globalPos);
  Window pendingDockContextWindow;
public:
  QWidget *dockAreaWidget() { return dock_area; }
public slots:
  void dockAppContextMenuSlot();
  void dockClientsChanged(); /* [KDE1 Revival 2026] SNI 客户数变化重排 */
  /* [KDE1 Revival 2026] XEmbed 系统托盘（_NET_SYSTEM_TRAY）：fcitx5、
     钉钉等现代程序的指示栏协议。1999 年 kpanel 只有自家 KWM_DOCKWINDOW，
     现代图标无处停靠——实现 manager 角色：
     ① 启动时 acquire _NET_SYSTEM_TRAY_S<screen> selection 并广播 MANAGER；
     ② 客户端经 SYSTEM_TRAY_REQUEST_DOCK 申请停靠 → 嵌入 dock_area；
     ③ 客户端销毁时自动回收槽位。 */
  void setupSystemTray();
  void embedTrayClient(Window client);

/*   void playSound(QString); */

  void windowlistActivated(int);

  void taskbarClicked(int);
  /* [KDE1 Revival 2026] 按下阶段已处理的任务按钮（clicked 重复触发抑制，成因见 kpanel.C taskButtonPressed）。
   * 原为独立任务栏的按钮 id；主面板任务条的按钮不经 QButtonGroup，改为直接记按钮指针 */
  myTaskButton* k1_taskpress_handled;
  void taskbarPressed(int);
  /* [KDE1 Revival 2026] 主面板任务条：按钮不带 id（直连信号），按下/点击经 sender() 取按钮 */
  void ptaskClicked();
  void ptaskPressed();
  /* [KDE1 Revival 2026] 主面板任务条末尾的「更多任务」按钮：弹出被收起任务的列表 */
  void ptaskMoreClicked();
  void ptaskMoreActivated(int);

  void button_clicked();
  void button_pressed();

  void add_windowlist();
  // --sven: kdisknav button start --
  void add_kdisknav();
  // --sven: kdisknav button end --
  void ask_logout();
  void call_help();
  void call_klock();

  void showPanel();

  void hidePanelLeft ();
  void hidePanelRight();
  void showPanelFromLeft (bool smooth = TRUE);
  void showPanelFromRight(bool smooth = TRUE);

  void miniButtons (int); // sven
  void desktop_change(int);
  void grabEditButtonInput(); /* [KDE1 Revival 2026] 内联重命名框弹出后抓取键盘/鼠标输入，见 kpanel.C */

  void standalonePanelButtonClicked();
  void standalonePanelButton2Clicked();

  void configurePanel();
  void editMenus();


  void restart();

  /* [KDE1 Revival 2026] 分辨率热变更自愈：定时直查根窗口实际几何，
   * 与上次记录不一致（VMware/虚拟机动态改分辨率）时整面板重启重建
   * ——TQt3 底座最初以 -no-xrandr 构建，Qt 的 desktop() 宽高永不过期更新
   * （2026-12 起底座启用 XRandr，并接上 desktop()->resized() 即时触发），
   * 1999 年的面板只在构造时按当时屏幕布局一次（面板浮空/宽度截断
   * 报障的根源）。实现见 kpanel.C checkScreenResize()。 */
  void checkScreenResize();


  void slotDropEvent( KDNDDropZone *_zone );

  void addButton(PMenuItem* pmi);
  void showToolTip(QString s);

  void kdisplayPaletteChanged();

  void tipTimerDone();
  void tipSleepTimerDone();
  void hideTimerDone();

  // the autoHideTaskbar feature
  void showTaskbar();
  void hideTaskbar();


  QWidget * parentOfSwallowed(Window);

  void launchSwallowedApplications();
  void parseMenus();


protected:
    void    resizeEvent( QResizeEvent * );
    void enterEvent( QEvent *);
    void leaveEvent( QEvent * );
    void syncWindowRegions();

    bool eventFilter(QObject *, QEvent *);
    void mousePressEvent( QMouseEvent * );

private slots:
    void slotUpdateClock();
    void slotSwallowedChildDied(KProcess *);

private:
  /* [KDE1 Revival 2026] 分辨率热变更检测（见公共槽 checkScreenResize 注释） */
  int last_screen_w;
  int last_screen_h;

signals:

private:
  void     writeInitStyle(KConfig *config, int size);
  bool     initConfigFile(KConfig *config);
  void     createPixmap();

  QPixmap mBackTexture;
  KWMModuleApplication* kwmmapp;
  Window* callbacklist;

  DesktopEntry entries[100];
  int nbuttons;

  QFrame *control_group;
  QButtonGroup *desktopbar;
  QPushButton *exit_button;
  QPushButton *lock_button;
  QPushButton *panel_button;
  QPushButton *panel_button_standalone;
  QPushButton *panel_button2;
  QPushButton *panel_button_standalone2;
  QFrame *panel_button_frame_standalone;
  QFrame *panel_button_frame_standalone2;
  QPushButton *mock_button;

  QButtonGroup *taskbar;
  QList <myTaskButton> taskbar_buttons;
  myTaskButton* taskButtonFromWindow(Window);
  myFrame* taskbar_frame;
  int taskbar_height;

  /* ┌─ [KDE1 Revival 2026] 主面板任务条（配置 [kpanel] ShowTasksInPanel=on，缺省 off）
  // │  What : 独立任务栏之外，主面板里也按「一个窗口一个按钮」列出运行中的任务：位于启动器按钮之后、
  // │        右侧区段（托盘/时钟/手柄）之前；按钮是 myTaskButton，与独立任务栏的按钮互为镜像（k1_peer），
  // │        共用同一套窗口增删改/激活处理与左键最小化恢复、右键操作菜单。两者互不耦合：
  // │        独立任务栏窗口仍由 TaskbarPosition 独立控制。
  // │  Why  : 用户报障「面板无法显示运行的任务信息，目前只能靠独立的任务栏显示」——现代桌面的面板
  // │        都自带任务管理器；本项做成开关，缺省保持 1999 年的行为不变。
  // │  Who  : kPanel（events.C 的 windowAdd/Remove/Change/Activate 建改镜像；layout.C 的 layoutPanelTasks 排布）
  // │  When : 开关只在启动时读一次（设置模块改完经「应用」重启面板生效，沿用既有流程）
  // │  Where: 按钮直接挂在主面板上（不经 QButtonGroup，信号直连）；「更多」按钮条末尾
  // │  How  : 排布算法见 layout.C layoutPanelTasks 的伪代码
  // └──────────────────────────────────────────────────────────────────────────── */
  bool ptasks_enabled;               /* 配置开关 */
  QList <myTaskButton> ptask_buttons; /* 主面板里的任务按钮（与 taskbar_buttons 同序、一一对应） */
  myPushButton* ptask_more;          /* 「更多任务」按钮（放不下的任务收进它的弹出列表） */
  QPopupMenu* ptask_more_menu;       /* 「更多任务」的弹出列表 */
  QList <Window> ptask_hidden_wins;  /* 弹出列表各项对应的任务窗口（菜单项 id = 下标；菜单开着时窗口增删不会错位） */
  int ptask_shown;                   /* 本次排布显示出来的任务数（其余进「更多」） */
  void layoutPanelTasks();           /* 主面板任务条的排布：起点取启动器右缘，终点取右侧区段左缘 */
  void removePanelTask(myTaskButton* b);  /* 删除 b 的镜像按钮并从清单摘除 */
  void taskButtonClicked(myTaskButton* b); /* 独立任务栏与主面板任务条共用的点击处理 */
  void taskButtonPressed(myTaskButton* b); /* 共用的按下处理（左键最小化/恢复、右键操作菜单） */
  QPixmap ptask_more_pixmap();       /* 「更多任务」按钮上的箭头像素图（指向弹出方向） */
  void fillPanelTaskOverflowMenu(QPopupMenu* p);  /* 「更多任务」列表：只列本次被收起的任务 */

  QLabel *info_label;
  bool info_label_is_sleeping;
  QTimer *tipTimer;
  QTimer *tipSleepTimer;
  QTimer *hideTimer;
  QWidget* last_tip_widget;

  int bound_top_left;
  int bound_bottom_right;

  QPopupMenu *popup_item;

  /* [KDE1 Revival 2026] 右侧区段（托盘/时钟/隐藏手柄）布局：唯一公式在 layoutRightSection()，
     构造器与 doGeometry 共用。下面是它算出、供 layoutDockArea 使用的锚点（面板自身坐标） */
  bool dateVisible;            /* 配置 DateVisible；假则时钟挪出屏外、托盘直接贴手柄 */
  int trayEdgeRight;           /* 水平面板：托盘右缘 */
  int trayEdgeBottom;          /* 竖面板：托盘下缘 */
  int trayX, trayY;            /* 托盘区横向/纵向起点 */
  int trayCross;               /* 托盘区 cross 轴尺寸（水平面板为高，竖面板为宽） */
  int trayMaxExtent;           /* 托盘主轴上限 = 面板主轴 40% */

  PMenu* pmenu;
  PMenu* pmenu_add;
  PMenu* p_pmenu;

  int wId;
  QPopupMenu *taskbarPopup;

  QLabel *label_date;
  myToolTip *date_tip;
  QFrame *dock_area;
  /* [KDE1 Revival 2026] 已停靠窗口清单（供右键退出定位目标） */
  QList<Window> dock_windows;
  Atom xembed_atom, manager_atom;
  Window tray_manager_window;      /* selection owner 窗（即 dock_area 的 input-only 代理） */
public:
  /* MyApp::x11EventFilter 转发判断用 */
  Atom tray_opcode_atom;

  QWidget *moving_button;
  QPoint moving_button_offset;
// tu
  QPoint moving_button_oldpos;

  QWidget *wait_cursor_button;
  QLineEdit *edit_button; // used for the editable desktop buttons
  int edit_grab_tries;    /* [KDE1 Revival 2026] 重命名框抓取鼠标输入的重试计数 */

  QPoint position_of_new_item;

  QWidget *button_to_be_modified;

  KDNDDropZone* drop_zone;


  // options
  Orientation orientation;
  Position position;
  TaskbarPosition taskbar_position;

  int box_width;
  int box_height;
  int margin;
  int dbhs;
  int dbrows;
  int number_of_desktops;

  int tbhs;
  int tbmhs;

  bool foldersFirst;
  bool personalFirst;
  bool autoHide;
  bool autoHidden;
  unsigned int autoHideDelay;
  int autoHideSpeed;

  bool autoHideTaskbar;
  unsigned int autoHideTaskbarDelay;
  int autoHideTaskbarSpeed;

  bool clockAmPm;
  bool clockBeats;

  int hide_show_animation;

  // tools
  QString findMenuEditor(const QString& folder);

  QPixmap create_arrow_pixmap(QPixmap pm);
  void arrow_on_pixmap(QPixmap* pm, ArrowType rt);

  void set_button_text(QButton* button, const char* s);
  int show_popup(QPopupMenu* popup, QWidget* button, bool isTaskButton = False);
  void init_popup(QPopupMenu* popup);
  void set_label_date();
  void delete_button(QWidget* button);
  void cleanup();
  void restore_editbutton( bool takeit ); // Stephan

  void addButtonInternal(PMenuItem* pmi, int x = -1, int y = -1, QString name = "");

  // swallowing stuff
  void swallowApplication(const char *s);

  //layout
  void layoutTaskbar();
  int numberOfTaskbarRows();
  void layoutRightSection();   /* [KDE1 Revival 2026] 托盘/时钟/手柄的唯一布局公式（构造器与 doGeometry 共用） */
  void layoutDockArea();
  bool isTrayClient(Window w); /* [KDE1 Revival 2026] 该 X 窗口是否为已停靠的托盘客户（DestroyNotify 回收用） */
  void reposition(int l = 0);
  void find_a_free_place();
  void check_button_bounds(QWidget* button);
  void reflow_buttons(QWidget* button);

  void load_and_set_some_fonts();

  // dialogs
  QTabDialog* tab;

  QLineEdit *led[8];
  QComboBox *costy;

  QButtonGroup
    *bgrloc, // panel location
    *bgrta,  // taskbar location
    *bgrl,   // style
    *bgro,   // others
    *bgrt,   // clock
    *bgrm;   // menu tool tips
  QCheckBox    *cbpf;
  QCheckBox    *cbah;
  QCheckBox    *cbaht;
  QLabel       *mtts_actual;
  QSlider      *mtts;
  QRadioButton *mttb;
  QRadioButton *mttt;





  int old_style;
  QSlider *sl_dbhs, *sl_nr_db;

  int menu_tool_tips;
  bool menu_tool_tips_disabled;

  // kdisknav

  friend class PFileMenu;

  QStrList recent_folders;
  QStrList recent_files;

  uint max_recent_folders_entries;
  uint max_recent_files_entries;
  int head_recent_id;
  uint max_navigable_folder_entries;

  bool show_dot_files;
  bool ignore_case;   // ignore case when sorting
  bool show_shared_section;
  bool show_personal_section;
  bool show_recent_section;
  bool show_option_entry;

  // development

  myPushButton* kde_button;
  QPopupMenu* kmenu;
  PMenu*      personal_menu;
  PMenu*      global_menu;
  PMenuItem*  personal_pmi;

  QPopupMenu* windows;
  QPopupMenu* windowlist;
  // --sven: kdisknav button start --
  myPopupMenu *kdisknav;
  // --sven: kdisknav button end --
  void generateWindowlist(QPopupMenu*);

  QPixmap load_pixmap(const char* name, bool is_folder = false);


  void writeOutConfiguration();
  void writeOutRecentList(bool sync = false);
  void readInConfiguration();

  void showMiniPanel(); // sven
  void hideMiniPanel ();

  int currentDesktop;

  bool panelHidden[K1_MAX_DESKTOPS+1];     /* [KDE1 Revival 2026] 原 [8+1]，见 K1_MAX_DESKTOPS 处说明 */
  bool panelHiddenLeft[K1_MAX_DESKTOPS+1];
  bool panelCurrentlyHidden;
  bool panelCurrentlyLeft;
  bool miniPanelHidden;
  bool doGeometry_called[K1_MAX_DESKTOPS+1];

  QFrame *miniPanelFrame;
  QButtonGroup *miniPanel;
  QPushButton *miniSystem;
  QPushButton *miniDesk;
  QPushButton *miniDiskNav;

  int clock_timer_id;
  QTimer* clock_timer;

  bool initing;

  QStrList swallowed_applications;

  QRect taskbar_frame_geometry;

  QPixmap defaultPixmap;

  bool has_kdisknav_button;
  bool has_windowlist_button;
  int add_disknav_entry;
  int add_windowlist_entry;
  QPopupMenu* panel_popup;

};


#endif // KPANEL_H
