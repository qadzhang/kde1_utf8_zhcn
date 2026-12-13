// kpanel. Part of the KDE project.
//
// Copyright (C) 1996,97 Matthias Ettrich
//

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   [2026-08-29] 试验过 taskbar_frame 登记 KWM_DOCKWINDOW 求贴边，因主窗口
//   整体消失已回退；面板贴边（kwm 智能摆位抬高一个自身高度）问题已定位待续
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)

#include "kpanel.h"
#include <qapp.h>
#include <qmsgbox.h>
#include <qfontdatabase.h> /* [KDE1 Revival 2026] 配置字体族合法性校验 */
#include <stdio.h>
#include <unistd.h>
#include <time.h>
#include <stdlib.h>
#include <math.h>
#include <kfm.h>
#include <qbitmap.h>
#include <ksimpleconfig.h>
#include <X11/Xlib.h>	/* [KDE1 Revival 2026] checkScreenResize 直查根窗几何 */
#include <X11/Xatom.h>	/* [KDE1 Revival 2026] 「更多任务」按钮的 _KDE1_TASK_MORE 测试定位属性要 XA_STRING */

#define DEFAULT_BOX_WIDTH 45

/* 1 is the initial speed, hide_show_animation is the top speed. */
#define PANEL_SPEED(x, c) (int)((1.0-2.0*fabs((x)-(c)/2.0)/c)*hide_show_animation+1.0)

extern void execute(const char*);

DesktopEntry::DesktopEntry(){
  button = 0;
  popup = 0;
  pmi = 0;
  drop_zone = 0;
  app_id = 0;
  swallow="";
  swallowed = 0;
  identity = "";
  icon[0] = 0;
  icon[1] = 0;
  icon[2] = 0;
  icon[3] = 0;
};


/* ┌─ [KDE1 Revival 2026] 面板固定件映射前向 kwm 做的自声明
 * │  What : 面板的每个顶层窗口——主面板、独立任务栏、提示窗、两个「显示面板」手柄——
 * │        在映射之前统一声明两件事：① 无装饰且不参与焦点；② 粘滞（所有虚拟桌面可见）
 * │  Why  : ① 面板/任务栏/提示窗是桌面固定件：不声明会被 kwm 当普通客户加框摆位
 * │           （任务栏被加标题栏、挪离屏幕上沿），也会在焦点跟随鼠标下夺走应用焦点
 * │           （任务栏按钮对活动窗口首击变成只夺焦点、不最小化）。
 * │        ② kwm 切换虚拟桌面时把不属于目标桌面的窗口全部收起，只有带 KWM_WIN_STICKY
 * │           的窗口留在每个桌面。面板从来没有这项声明，全库也没有任何默认配置替它声明：
 * │           点一下桌面按钮切到桌面 2，面板和任务栏整个消失，用户回不到桌面 1——
 * │           用户真机报障 2026-11-29「切换虚拟桌面必崩」的实锤形态（沙箱 :95 复现：
 * │           切换后 KWM_CURRENT_DESKTOP=2，两个 kpanel 窗口 IsUnMapped、KWM_WIN_STICKY=0；
 * │           用户那次会话的日志末尾是桌面右键菜单的注销流程）。
 * │           kpager 与 krootwm 的菜单栏正是这样自声明的（KDE1 原生协议，kwm 管理窗口时读取）。
 * │  Who  : kPanel 构造器（四个子窗口）与 main()（主面板窗口）
 * │  When : 各窗口创建之后、首次映射之前。winId() 先把 X 窗口建出来，属性先于 kwm 的
 * │        启动期扫描与 MapRequest 存在——与装饰声明同一条时间约束
 * │  Where: kpanel（声明在 kpanel.h；实现本文件，main.C 也调用）
 * │  How  : 伪代码：setDecoration(win, noDecoration | noFocus) → setSticky(win, true)
 * └────────────────────────────────────────────────────────────────────────── */
void kpanel_declare_fixture( Window w )
{
  KWM::setDecoration( w, KWM::noDecoration | KWM::noFocus );
  KWM::setSticky( w, true );
}

kPanel::kPanel( KWMModuleApplication* kwmapp_arg,
		QWidget *parent, const char *name )
  : QFrame( parent, name,WStyle_Customize | WStyle_NoBorder | WStyle_Tool ){
    //: QFrame( parent, name){

    int i;
    for(i=1; i<=K1_MAX_DESKTOPS; i++)	/* [KDE1 Revival 2026] 原 i<=8：桌面数组按 kwm 上限 32 开（见 kpanel.h K1_MAX_DESKTOPS） */
      doGeometry_called[i]=false;

    k1_taskpress_handled = 0;	/* [KDE1 Revival 2026] 按下阶段处理徽标初始化 */
    initing = true;

    kwmmapp = kwmapp_arg;

    tab = 0;

    last_tip_widget = 0;

    callbacklist = 0L;

    setFrameStyle(QFrame::Panel| QFrame::Raised);

    setMouseTracking(true);

    orientation = (TQt::Orientation)horizontal;  // TQt3 迁移：KDE 枚举到 TQt 枚举显式转
    position = bottom_right;

    currentDesktop = k1_desktop_slot(KWM::currentDesktop());	/* [KDE1 Revival 2026] 夹进 [1, K1_MAX_DESKTOPS]，防桌面号越界写数组 */

    defaultPixmap = KApplication::getKApplication()->getIconLoader()->loadApplicationMiniIcon("mini-default.xpm", 16, 16);


    box_width = 47;
    box_height = 47;
    margin = 4;
    dbhs = 4;
    dbrows = 2;

    menu_tool_tips = 1000;
    menu_tool_tips_disabled = false;

    has_kdisknav_button = false;
    has_windowlist_button = false;

    tbhs = 4;
    tbmhs = 3;
    number_of_desktops = KWM::numberOfDesktops();
    if (number_of_desktops == 1)
       number_of_desktops = 0;

    tipTimer = new QTimer( this );
    connect( tipTimer, SIGNAL(timeout()),
	     this, SLOT(tipTimerDone()) );
    tipSleepTimer = new QTimer( this );
    connect( tipSleepTimer, SIGNAL(timeout()),
	     this, SLOT(tipSleepTimerDone()) );

    hideTimer = new QTimer( this );
    connect( hideTimer, SIGNAL(timeout()),
	     this, SLOT(hideTimerDone()) );

    // parse the configuration
    KConfig *config = KApplication::getKApplication()->getConfig();
    // Don't write dirty entries at destruction time.
    config->rollback();

    config->setGroup("kpanel");
    if (!config->hasKey("Style")) {
      config->writeEntry("Style", "normal");
      config->writeEntry("BoxWidth", DEFAULT_BOX_WIDTH);
      config->writeEntry("BoxHeight", DEFAULT_BOX_WIDTH);
      config->writeEntry("Margin",0);
      config->writeEntry("TaskbarButtonHorizontalSize",4);
      config->writeEntry("TaskbarButtonMinimumHorizontalSize",3);
      config->writeEntry("DesktopButtonRows",2);
      // [KDE1 Revival 2026] 删除 DateFont/DesktopButtonFont 的 1999 XLFD
      // 默认值写入（"*-times-medium-i-normal--12-*"）：TQt3 的
      // readFontEntry 按 QFont::toString 逗号格式解析，把 XLFD 串拆成
      // 乱码字体族（实测固化为 "`@,10,5,unknown,50,0"），时钟/桌面按钮
      // 因此拿不到合法字体。缺省=不写键，load_and_set_some_fonts 的
      // hasKey 分支自然跳过，沿用应用字体（fontconfig 现代回退）。
    }

    QString a = config->readEntry("Position");

    if ( a == "left"){
      orientation = (TQt::Orientation)vertical;  /* TQt3 迁移 */
      position = top_left;
    }
    else if ( a == "right"){
      // no longer valid! Do left instead
      orientation = (TQt::Orientation)vertical;  /* TQt3 迁移 */
      //position = top_left;
      position = bottom_right;

    }
    else if ( a == "top"){
      orientation = (TQt::Orientation)horizontal;  // TQt3 迁移：KDE 枚举到 TQt 枚举显式转
      position = top_left;
    }
    else if ( a == "bottom"){
      orientation = (TQt::Orientation)horizontal;  // TQt3 迁移：KDE 枚举到 TQt 枚举显式转
      position = bottom_right;
    }
	
    // Read in our background pixmap (if any )
    if ( config->hasKey("BackgroundTexture") )
      {
	mBackTexture = kapp->getIconLoader()
	  ->loadIcon(config->readEntry( "BackgroundTexture" ) );
	if (!mBackTexture.isNull()) {
	  //CT 15Jan1998 - little trick (rotate pixmap) to make vertical kpanel
	  // beautier -  thanks to Stefan Taferner for the idea
	  if (orientation == vertical) {
	    QWMatrix tmp_mtx;
	    tmp_mtx.rotate(90);
	    mBackTexture = mBackTexture.xForm(tmp_mtx);
	  }
	  //CT
	  setBackgroundPixmap( mBackTexture );
	}
      }

    if (config->hasKey("BoxWidth"))
      box_width = config->readNumEntry("BoxWidth");
    if (config->hasKey("BoxHeight"))
      box_height = config->readNumEntry("BoxHeight");
    if (config->hasKey("Margin"))
      margin = config->readNumEntry("Margin");

    if (config->hasKey("DesktopButtonHorizontalSize"))
      dbhs = config->readNumEntry("DesktopButtonHorizontalSize");

    if (dbhs<1) dbhs = 1;
    if (dbhs>6) dbhs = 6;

    if (config->hasKey("DesktopButtonRows"))
      dbrows = config->readNumEntry("DesktopButtonRows");

    if (dbrows<1) dbrows = 1;
    if (dbrows>2) dbrows = 2;



    if (config->hasKey("MenuToolTips"))
      menu_tool_tips = config->readNumEntry("MenuToolTips");
    else
      config->writeEntry("MenuToolTips", menu_tool_tips);


    foldersFirst = true;
    if (config->hasKey("FoldersFirst"))
      foldersFirst = (config->readEntry("FoldersFirst") == "on");
    else
      config->writeEntry("FoldersFirst", "on");

    personalFirst = false;
    if (config->hasKey("PersonalFirst"))
      personalFirst = (config->readEntry("PersonalFirst") == "on");
    else
      config->writeEntry("PersonalFirst", "off");

    //panel: autoHide, speed, delay
    autoHide = false;
    if (config->hasKey("AutoHide"))
      autoHide = (config->readEntry("AutoHide") == "on");
    else
      config->writeEntry("AutoHide", "off");

    //CT 16Oct1998 delay
    if (config->hasKey("AutoHideDelay")) {
      autoHideDelay = config->readNumEntry("AutoHideDelay");
      if (autoHideDelay < 10) autoHideDelay =  10;
      if (autoHideDelay > 10000) autoHideDelay = 10000;
    }
    else
      config->writeEntry ("AutoHideDelay", autoHideDelay=6000);
    //CT

    autoHidden = False;
    if (autoHide)
      hideTimer->start(autoHideDelay+2000, true);

    if (config->hasKey("AutoHideSpeed")) {
      autoHideSpeed = config->readNumEntry("AutoHideSpeed");
      if (autoHideSpeed < 1) autoHideSpeed = 1;//CT
    }
    else
      config->writeEntry("AutoHideSpeed", autoHideSpeed=4);

    //taskbar: autoHide, speed, delay
    autoHideTaskbar = false;
    if (config->hasKey("AutoHideTaskbar"))
      autoHideTaskbar = (config->readEntry("AutoHideTaskbar") == "on");
    else
      config->writeEntry("AutoHideTaskbar", "off");

    //CT 16Oct1998 delay
    if (config->hasKey("AutoHideTaskbarDelay")) {
      autoHideTaskbarDelay = config->readNumEntry("AutoHideTaskbarDelay");
      if (autoHideTaskbarDelay < 10) autoHideTaskbarDelay =  10;
      if (autoHideTaskbarDelay >10000) autoHideTaskbarDelay = 10000;
    }
    else
      config->writeEntry ("AutoHideTaskbarDelay", autoHideTaskbarDelay=6000);

    if (config->hasKey("AutoHideTaskbarSpeed")) {
      autoHideTaskbarSpeed = config->readNumEntry("AutoHideTaskbarSpeed");
      if (autoHideTaskbarSpeed < 1) autoHideTaskbarSpeed = 1;//CT
    }
    else
      config->writeEntry("AutoHideTaskbarSpeed", autoHideTaskbarSpeed=4);

    /* [KDE1 Revival 2026] 主面板任务条开关（[kpanel] ShowTasksInPanel，"on"/"off"，缺省 off——保持 1999 年
       的行为不变）。与 AutoHide 等布尔项同一写法：首启把缺省值写回配置。只在启动时读一次：设置模块
       「应用」后经 kpanel:restart 重启面板生效（沿用既有流程）。面板设置模块 kcontrol/kpanel 写入同一键 */
    ptasks_enabled = false;
    if (config->hasKey("ShowTasksInPanel"))
      ptasks_enabled = (config->readEntry("ShowTasksInPanel") == "on");
    else
      config->writeEntry("ShowTasksInPanel", "off");
    ptask_more = 0;
    ptask_more_menu = 0;
    ptask_shown = 0;


    clockAmPm = false;
    if (config->hasKey("ClockAmPm"))
      clockAmPm = (config->readEntry("ClockAmPm") == "on");
    else
      config->writeEntry("ClockAmPm", "off");

    clockBeats = false;
    if( config->hasKey("ClockBeats"))
      clockBeats = (config->readEntry("ClockBeats") == "on");
    else
      config->writeEntry("ClockBeats", "off" );

    /* ┌─ [KDE1 Revival 2026] 面板隐藏态不再跨会话恢复（“任务栏乱跑/点不动”总根之一）
    * │  隐藏态是用户点击边缘手柄的临时交互态，原实现会把它写进 kpanelrc、
    * │  下次登录面板直接以隐藏态启动（主窗 Withdrawn）——屏上只剩上一层残影（背衬存储保留的最后一帧），
    * │  任务栏/按钮的点击全部落空（实测：主窗 IsUnMapped、隐藏手柄与残影重叠）。现代桌面
    * │  面板不会跨登录保持隐藏：每次会话以可见态启动，隐藏仅在本次会话内生效。
    * └──────────────────────────────────────────────── */
    for (i=1;i<=K1_MAX_DESKTOPS;i++)	/* [KDE1 Revival 2026] 原 i<=8 */
      panelHidden[i] = false;		/* 隐藏态不跨会话恢复（见上方注释） */
    QString panelHiddenLeftString = "11111111";
    panelHiddenLeftString = config->readEntry("PanelHiddenLeft",
					  panelHiddenLeftString);
    for (i=1;i<=K1_MAX_DESKTOPS;i++)	/* [KDE1 Revival 2026] 原 i<=8；串比 8 位短时 mid 取空串，等同假 */
      panelHiddenLeft[i] = (panelHiddenLeftString.mid(i-1,1)=="1");
    panelCurrentlyHidden = false;
    panelCurrentlyLeft = panelHiddenLeft[currentDesktop];
    miniPanelHidden = True;

    /* Let's read the top speed here:  */
    /*CT verify a bit ( negative values were allowed rendering edge
      buttons unuseful */
    if (config->hasKey("HideShowAnimation")) {
      hide_show_animation = config->readNumEntry("HideShowAnimation");
      if (hide_show_animation <  0) hide_show_animation =   0;
      if (hide_show_animation >200) hide_show_animation = 200;
    }
    else
      config->writeEntry("HideShowAnimation",hide_show_animation=50);
    //CT

    nbuttons = 0;
    moving_button = 0;
    wait_cursor_button = 0;


    popup_item = new myPopupMenu;
    CHECK_PTR(popup_item);
    popup_item->insertItem(i18n("&Move"));
    popup_item->insertItem(i18n("&Remove"));
    popup_item->insertSeparator();
    popup_item->insertItem(i18n("&Properties"));
    init_popup(popup_item);

    windows = new myPopupMenu;
    CHECK_PTR( windows );
    init_popup(windows);

    windowlist = new myPopupMenu;
    CHECK_PTR( windowlist );
    windowlist->setCheckable(true);
    connect( windowlist, SIGNAL(activated( int )),
	     SLOT(windowlistActivated(int)) );
    init_popup(windowlist);
// --sven: kdisknav button start --
    kdisknav = new myPopupMenu;
    CHECK_PTR( kdisknav );
    windowlist->setCheckable(true);
    //init_popup(kdisknav); Not needed? Guess so...
// --sven: kdisknav button end --

    QPushButton* tmp_push_button = 0;
    QButton* tmp_button = 0;
    /* [KDE1 Revival 2026] 布局用屏幕真值（XGetGeometry），弃用 desktop()
       缓存——底座当时以 -no-xrandr 构建，分辨率热变更后缓存永不过期，致面板按旧尺寸布局。
       [KDE1 Revival 2026-12] 底座已启用 XRandr，缓存会随分辨率更新；这里仍直查根窗——不依赖
       缓存刷新的时机（事件可能还在队列里） */
    int w, h;
    kpanel_screen_size( &w, &h );


    label_date = new QLabel(this);
    date_tip = new myToolTip(label_date);
    /* [KDE1 Revival 2026] DateVisible 原是构造器局部量，右侧区段布局收进 layoutRightSection()
       后要在每次 doGeometry 里重算，故提为成员 */
    dateVisible = true;
    if (config->hasKey("DateVisible")){
      QString aString = config->readEntry("DateVisible");
      if (aString == "false"){
	dateVisible = false;
	label_date->hide();
      }
    }
    label_date->setText("KDE 88");
    label_date->adjustSize();

    dock_area = new QFrame(this);
    pendingDockContextWindow = None; /* [KDE1 Revival 2026] */
    dock_windows.setAutoDelete( true );
    dock_area->setFrameStyle(QFrame::Panel| QFrame::Sunken);
    dock_area->hide();

    // Note: nbuttons _must_ be 0 here!
    entries[nbuttons++].button = (myPushButton*) new myPushButton( this, klocale->translate("Go!"));
    entries[nbuttons-1].button->setCursor(waitCursor);
    entries[nbuttons-1].button->installEventFilter( this );

    connect( entries[nbuttons-1].button, SIGNAL(clicked()),
	     SLOT(button_clicked()) );
    connect( entries[nbuttons-1].button, SIGNAL(pressed()),
	     SLOT(button_pressed()) );
    kde_button = entries[nbuttons-1].button;
    kmenu = 0;
     if (!mBackTexture.isNull())
       kde_button->setBackgroundPixmap( mBackTexture );


    // The control group
    control_group = new QFrame( this);
    control_group->setMouseTracking( true );;
    control_group->setBackgroundColor(backgroundColor());
    control_group->installEventFilter( this );
    if ( !mBackTexture.isNull() )
      control_group->setBackgroundPixmap( mBackTexture );

    desktopbar = new QButtonGroup(control_group);
    CHECK_PTR( desktopbar );
    desktopbar->setFrameStyle(QFrame::NoFrame);
    desktopbar->setExclusive(true);
    desktopbar->setBackgroundColor(backgroundColor());
    if ( !mBackTexture.isNull() )
      desktopbar->setBackgroundPixmap( mBackTexture );
    desktopbar->installEventFilter( this );
    edit_button = 0;
    edit_grab_tries = 0;


    //     QColorGroup motif_nor( black, lightGray,
    // 			   white, lightGray.dark(), gray,
    // 			   black, white );

//     QColor col = backgroundColor().light(96);
//     QColorGroup colgrp = QColorGroup( black, col, white, col.dark(), col.dark(120),
// 				      black, white );
//     QPalette pal = QPalette(colgrp,colgrp,colgrp);



    for (i=0; i < number_of_desktops; i++){
      tmp_push_button = new QPushButton("Desktop", desktopbar);
      tmp_push_button->installEventFilter( this );
      tmp_push_button->setToggleButton(true);
      tmp_push_button->setFocusPolicy(NoFocus);
    }
    tmp_push_button = (QPushButton*) desktopbar->find(currentDesktop-1);
    if (tmp_push_button)
      tmp_push_button->toggle();
    connect(desktopbar, SIGNAL(clicked(int)), SLOT(desktop_change(int)));

    taskbar_frame = new myFrame(autoHideTaskbar, autoHideTaskbarDelay, 0, 0,
				   WStyle_Customize | WStyle_NoBorder | WStyle_Tool);

    // [KDE1 Revival 2026] 曾试验登记 KWM_DOCKWINDOW（setDockWindow）求贴边，
    // 与主面板同批回退——dock 化后任务栏整体消失，机理待查（见 main.C 标注）。
    // [2026-09-01] 任务栏/面板被 kwm 加框摆位的间歇性回归根治：向 kwm 声明
    // KWM_WIN_DECORATION=noDecoration（KDE1 原生协议，客户自声明优先于
    // kwm 默认，启动期初始扫描与 MapRequest 两条管理路径都会读取）。
    // 背景机理：TaskbarPosition=top 时任务栏是独立顶层窗，会话启动若
    // 其映射早于 kwm 初始窗口扫描，会被当成普通客户加框+挪位（用户
    // 报障"任务栏没有修复"的实锤形态之一；实测偶发，沙箱两次启动
    // 一次复现）。winId() 强制先行创建 X 窗口，保证任何扫描/映射前
    // 属性已在窗口上。2026-11 起连同粘滞声明一并交给 kpanel_declare_fixture。
    kpanel_declare_fixture( taskbar_frame->winId() );

    connect(taskbar_frame, SIGNAL(showMe()), SLOT(showTaskbar()));
    connect(taskbar_frame, SIGNAL(hideMe()), SLOT(hideTaskbar()));

    info_label = new QLabel(0, 0, WStyle_Customize | WStyle_NoBorder | WStyle_Tool);
    info_label->setMouseTracking(true);
    /* [KDE1 Revival 2026] 同 taskbar_frame：向 kwm 声明无装饰，防被加框摆位 */
    kpanel_declare_fixture( info_label->winId() );
    info_label_is_sleeping = False;
    {
      QColorGroup g( black, QColor(255,255,220),
		     QColor(96,96,96), black, black,
		     black, QColor(255,255,220) );
      info_label->setPalette( QPalette( g, g, g ) );
      if ( QApplication::style().inherits("TQMotifStyle") )
	info_label->setFrameStyle( QFrame::Plain | QFrame::Box );
      else
	info_label->setFrameStyle( QFrame::Raised | QFrame::Panel );
      info_label->setLineWidth( 1 );
      info_label->setMargin( 1 );
      info_label->setAlignment( AlignLeft | AlignTop );
      info_label->setAutoResize( true );
      info_label->setText(klocale->translate("No info available"));
    }


    taskbar = new QButtonGroup(taskbar_frame);
    taskbar->setFrameStyle(QFrame::Panel| QFrame::Raised);
    connect( taskbar, SIGNAL(clicked( int )),
	     SLOT(taskbarClicked(int)) );
    connect( taskbar, SIGNAL(pressed( int )),
	     SLOT(taskbarPressed(int)) );

    taskbar_position = taskbar_top_left;
    a = config->readEntry("TaskbarPosition");
    if ( a == "top"){
      taskbar_position = top;
    }
    else if (a == "bottom"){
      taskbar_position = bottom;
    }
    else if (a == "hidden"){
      taskbar_position = hidden;
    }
    else if (a == "top_left"){
      taskbar_position = taskbar_top_left;
    }

    if (config->hasKey("TaskbarButtonHorizontalSize"))
      tbhs = config->readNumEntry("TaskbarButtonHorizontalSize");

    if (config->hasKey("TaskbarButtonMinimumHorizontalSize"))
      tbmhs = config->readNumEntry("TaskbarButtonMinimumHorizontalSize");

    load_and_set_some_fonts();



    exit_button = new QPushButton("Exit", control_group);
    exit_button->setFocusPolicy(NoFocus);
    exit_button->setMouseTracking(true);
    QToolTip::add(exit_button, klocale->translate("Logout"));
    connect(exit_button, SIGNAL(clicked()), SLOT(ask_logout()));
    exit_button->installEventFilter( this );
    //     exit_button->setPalette(pal);

    lock_button = new QPushButton("lock", control_group);
    lock_button->setFocusPolicy(NoFocus);
    lock_button->setMouseTracking(true);
    QToolTip::add(lock_button, klocale->translate("Lock screen"));
    connect(lock_button, SIGNAL(clicked()), SLOT(call_klock()));
    lock_button->installEventFilter( this );
    //     lock_button->setPalette(pal);


    panel_button = new QPushButton("panel", this);
    panel_button->setFocusPolicy(NoFocus);
    panel_button->setMouseTracking(true);
    QToolTip::add(panel_button, klocale->translate("Hide the panel"));
    panel_button->installEventFilter( this );

    connect( panel_button, SIGNAL(clicked()),
	     SLOT(hidePanelLeft()) );

	panel_button2 = new QPushButton("panel2", this );
	panel_button2->setFocusPolicy( NoFocus );
	panel_button2->setMouseTracking( true );
	QToolTip::add( panel_button2, klocale->translate( "Hide the panel" ) );
	panel_button2->installEventFilter( this );

	connect( panel_button2, SIGNAL( clicked() ),
			 SLOT( hidePanelRight() ) );

    panel_button_frame_standalone  = new QFrame(0, 0, WStyle_Customize | WStyle_NoBorder | WStyle_Tool );
    panel_button_frame_standalone->setMouseTracking(true);
    panel_button_frame_standalone->installEventFilter( this );
    panel_button_standalone  = new QPushButton("panel", panel_button_frame_standalone);
    QToolTip::add(panel_button_standalone, klocale->translate("Show the panel"));
    panel_button_standalone->setFocusPolicy(NoFocus);
    panel_button_standalone->setMouseTracking(true);
    panel_button_standalone->installEventFilter( this );

    connect( panel_button_standalone, SIGNAL(clicked()),
	     SLOT(standalonePanelButtonClicked()) );

    /* [KDE1 Revival 2026] 面板隐藏后留在屏幕边缘的"显示面板"手柄同样要在映射前声明
     * （无装饰、不参与焦点、所有桌面可见）：它们原先未声明，映射时会被 kwm 当普通窗口加标题栏并摆位 */
    kpanel_declare_fixture( panel_button_frame_standalone->winId() );

    panel_button_frame_standalone2  = new QFrame(0, 0, WStyle_Customize | WStyle_NoBorder | WStyle_Tool );
    panel_button_frame_standalone2->setMouseTracking(true);
    panel_button_frame_standalone2->installEventFilter( this );
    panel_button_standalone2  = new QPushButton("panel", panel_button_frame_standalone2);
    QToolTip::add(panel_button_standalone2, klocale->translate("Show the panel"));
    panel_button_standalone2->setFocusPolicy(NoFocus);
    panel_button_standalone2->setMouseTracking(true);
    panel_button_standalone2->installEventFilter( this );

    connect( panel_button_standalone2, SIGNAL(clicked()),
	     SLOT(standalonePanelButton2Clicked()) );
    kpanel_declare_fixture( panel_button_frame_standalone2->winId() );

    if (orientation == horizontal){


      if (dbrows == 2){
	exit_button->setGeometry(0,0,
				 (box_width-1)/2,
				 (box_height-1)/2
				 );
	
	lock_button->setGeometry(0,
				 box_height - exit_button->height(),
				 exit_button->width(),
				 exit_button->height());

	//CT 29Jan1999 - fix for more than 8 buttons and cleaner code
	for (i=0; (tmp_button = desktopbar->find(i)); i++){
	  tmp_button->setGeometry( (i / 2)*(exit_button->width() * dbhs+1)+1,
				  !(i % 2)?0:lock_button->y(),
				    exit_button->width() * dbhs,
				    exit_button->height());
	}
	//CT	
	
	desktopbar->setGeometry(exit_button->width(),
				0,
				(exit_button->width() * dbhs + 1) * (number_of_desktops/2),
				box_height);
	
	control_group->setGeometry(
				   5 * box_width,
// 				   w/2 - (exit_button->width() + desktopbar->width())/2,
				   margin,
				   exit_button->width() + desktopbar->width(),
				   box_height);
      }
      else {
	// dbrows == 1
 	exit_button->setGeometry(0, 0,
 				 box_width,
 				 box_height
 				 );
	
 	lock_button->setGeometry(exit_button->width()+1,
 				0,
 				 box_width,
 				 box_height);
	
	for (i=0; (tmp_button = desktopbar->find(i)); i++){
	  tmp_button->setGeometry(i*(box_width/2) * dbhs + (i+1),
				  0,
				  box_width/2 * dbhs,
				  box_height);
	}
	
	desktopbar->setGeometry(lock_button->x() + lock_button->width(),
				0,
				(box_width/2 * dbhs +1) * number_of_desktops ,
				box_height);
	
	control_group->setGeometry(
				   5 * box_width,
// 				   w/2 - (2 * box_width + 1 + desktopbar->width())/2,
				   margin,
				   2*box_width + 1 + desktopbar->width() ,
				   box_height);

	

      }

      panel_button->setGeometry(0,
				0,
				12,
				box_height+2*margin);



      kde_button->setGeometry(panel_button->x()+panel_button->width()
			      + box_width,
			      margin?margin:1,
 			      box_width-(margin?0:2), box_height-(margin?0:2));

      bound_top_left = control_group->x();
      bound_bottom_right = control_group->x() + control_group->width();




      if (position == top_left) {
	setGeometry(0,
		    0,
		    w,
		    box_height+2*margin);
      }
      else {
	setGeometry(0,
		    h - box_height-2*margin,
		    w,
		    box_height+2*margin);
      }
    }
    else { // orientation == vertical


      exit_button->setGeometry(0,0,
			       box_width/2,
			       box_height/2
			       );

      lock_button->setGeometry(box_width-exit_button->width(),
			       0,
			       exit_button->width(),
			       exit_button->height());

      for (i=0; (tmp_button = desktopbar->find(i)); i++){
	tmp_button->setGeometry(0,i*(box_height/2) + (i+1),
				box_width, box_height/2);
      }

      desktopbar->setGeometry(0,
			      exit_button->height(),
			      box_width,
			      number_of_desktops*(box_height/2+1));

      control_group->setGeometry(margin,
				 h/2 - (exit_button->height() + desktopbar->height())/2,
				 box_width,
				 exit_button->height() + desktopbar->height());

      panel_button->setGeometry(0,
				0,
				box_width + 2*margin,
				12);

      kde_button->setGeometry(margin?margin:1,
 			      panel_button->y()+panel_button->height()
			      + box_height,
 			      box_width-(margin?0:2), box_height-(margin?0:2));


      bound_top_left = control_group->y();
      bound_bottom_right = control_group->y() + control_group->height();




      if (position == top_left){
	setGeometry(0,
		    0,
		    box_width+2*margin,
		    h);
      }
      else{
	setGeometry(w - box_width - 2*margin,
		    0,
		    box_width+2*margin,
		    h);
      }
    }

    /* ┌─ [KDE1 Revival 2026] 主面板任务条末尾的「更多任务」按钮与其弹出列表
    // │  What : 建 myPushButton ptask_more（与面板上其它按钮同款的扁平静默/悬停凸起外观）、弹出菜单
    // │        ptask_more_menu（可勾选，选中即激活该任务窗口）；按钮挂 _KDE1_TASK_MORE 属性供测试定位
    // │  Why  : 任务多到收窄到「只显示图标」仍放不下时，其余任务收进这个按钮的列表——不得静默丢失任务。
    // │        必须在下方的 layoutRightSection() 之前建好：那条链会调 layoutPanelTasks()，它以 ptask_more
    // │        是否存在作守卫。不装面板的事件过滤器——过滤器把 myPushButton 的中键拖动当成「移动启动器」，
    // │        对这个按钮没有意义
    // │  When : 构造期一次；按钮平时隐藏，只在有任务放不下时由 layoutPanelTasks 显示
    // │  How  : 伪代码：ptask_more = new myPushButton(this) → 工具提示 i18n("More tasks") → 箭头像素图
    // │        → clicked() 接 ptaskMoreClicked() → 挂 X 属性 → hide()
    // │        ptask_more_menu = new myPopupMenu → setCheckable → activated(int) 接 ptaskMoreActivated(int) */
    ptask_more = new myPushButton(this);
    QToolTip::add(ptask_more, i18n("More tasks"));
    ptask_more->setPixmap(ptask_more_pixmap());
    connect(ptask_more, SIGNAL(clicked()), SLOT(ptaskMoreClicked()));
    {
      Atom k1_more_atom = XInternAtom(tqt_xdisplay(), "_KDE1_TASK_MORE", False);
      XChangeProperty(tqt_xdisplay(), ptask_more->winId(), k1_more_atom, XA_STRING, 8, PropModeReplace,
                      (const unsigned char *) "1", 1);
    }
    ptask_more->hide();
    ptask_more_menu = new myPopupMenu;
    CHECK_PTR( ptask_more_menu );
    ptask_more_menu->setCheckable(true);
    connect( ptask_more_menu, SIGNAL(activated( int )),
	     SLOT(ptaskMoreActivated(int)) );
    init_popup(ptask_more_menu);
    ptask_hidden_wins.setAutoDelete( true );

    /* [KDE1 Revival 2026] 右侧区段（隐藏手柄 / 时钟 / 托盘）的唯一布局公式在 layoutRightSection()：
       水平与竖直两种朝向各自原本写死在这里的手柄、时钟、托盘几何全部收入其中，doGeometry 也
       调它，两处不再漂移；托盘宽度随图标数量变化（见 layoutDockArea） */
    layoutRightSection();

    lock_button->setPixmap(kapp->getIconLoader()
			   ->loadIcon("key.xpm"));
// 				      lock_button->width()-4,
// 				      lock_button->height()-4));
    exit_button->setPixmap(kapp->getIconLoader()
			   ->loadIcon("exit.xpm"));
// 				      exit_button->width()-4,
// 				      exit_button->height()-4));


//     if (orientation == vertical){
//       QWMatrix m;
//       m.rotate(90);
//       QPixmap pm = kapp->getIconLoader()
// 			      ->loadIcon("kpanel.xpm",
// 					 panel_button->height(),
// 					 panel_button->width());
//       panel_button->setPixmap(pm.xForm(m));
//     }else{
//       panel_button->setPixmap(kapp->getIconLoader()
// 			      ->loadIcon("kpanel.xpm",
// 					 panel_button->width(),
// 					 panel_button->height()));

//     }


    {
      // create the stipple pixmap for the panel button
      QPixmap pm;
      QBitmap bm;
      QPainter paint;
      QPainter paint2;
      pm.resize(9, (orientation == horizontal)?panel_button->height():panel_button->width());
      bm.resize(pm.width(), pm.height());  /* TQt3 迁移 */
      bm.fill(color0);
      pm.setMask(bm);
      paint.begin(&pm);
      paint2.begin(pm.mask());
      int stipple_height = 3;
      paint.setPen( colorGroup().light() );
      paint2.setPen( color1 );
      while ( stipple_height < pm.height()-4 ) {
	paint.drawPoint( 1, stipple_height+1);
	paint.drawPoint( 4, stipple_height);
	paint2.drawPoint( 1, stipple_height+1);
	paint2.drawPoint( 4, stipple_height);
	stipple_height+=3;
      }
      paint.setPen( colorGroup().dark() );
      stipple_height = 4;
      while ( stipple_height < pm.height()-4 ) {
	paint.drawPoint( 2, stipple_height+1);
	paint.drawPoint( 5, stipple_height);
	paint2.drawPoint( 2, stipple_height+1);
	paint2.drawPoint( 5, stipple_height);
	stipple_height+=3;
      }

      paint.end();
      paint2.end();
      QPixmap pm2 = pm;
      arrow_on_pixmap(&pm, LeftArrow);
      arrow_on_pixmap(&pm2, RightArrow);

      QWMatrix m;
      m.rotate((orientation == horizontal)?0:90);
      panel_button->setPixmap(pm.xForm(m));
      panel_button_standalone->setPixmap(pm2.xForm(m));
	  panel_button2->setPixmap(pm2.xForm(m));
	  panel_button_standalone2->setPixmap(pm.xForm(m));
    }

    if (margin == 0){
      margin++;
      box_width-=2;
      box_height-=2;
    }

    kde_button->setPixmap(create_arrow_pixmap(load_pixmap("go.xpm")));

    panel_button_frame_standalone->setGeometry(x() + panel_button->x(),
					       y() + panel_button->y(),
					       panel_button->width(),
					       panel_button->height());
    panel_button_standalone->setGeometry(0,0,panel_button->width(), panel_button->height());

    panel_button_frame_standalone2->setGeometry(x() + width() - panel_button2->width(),
						y() + panel_button2->y(),
						panel_button2->width(),
						panel_button2->height() );
    panel_button_standalone2->setGeometry(0, 0, panel_button2->width(), panel_button2->height());

    taskbar_frame->hide();

    drop_zone = new KDNDDropZone(this,
				 DndURL);
    connect(drop_zone,
	    SIGNAL( dropAction( KDNDDropZone *) ),
	    this,
	    SLOT( slotDropEvent( KDNDDropZone *) ) );


    // to make the clock more precise, start the clock
    // on the next minute break
    set_label_date();

    // fix label_date size (PGB)
    // [KDE1 Revival 2026] 加下限护栏：pointSize 可能因乱码字体配置为 -1
    // （像素定义），原 while 会无限自减到负值；现以 4pt 为下限，配不出
    // 就维持当前字号（doGeometry 的标签宽度另有限定）。
    QFont tmpfont = label_date->font();
    QString teststr = (clockAmPm ? "00:00AM" : "00:00");
    while(label_date->fontMetrics().width(teststr) >
	  label_date->width()) {
      if (tmpfont.pointSize() <= 4)
	break;
      tmpfont.setPointSize(tmpfont.pointSize()-1);
      label_date->setFont(tmpfont);
    }
    label_date->adjustSize();

    QTime cur_time = QTime::currentTime();
    clock_timer_id = 0;
    int next_minute_break = (60 - cur_time.second()) * 1000 - cur_time.msec();
    QTimer::singleShot(next_minute_break, this, SLOT(slotUpdateClock()));


    pmenu = new PMenu;
    pmenu->setAltSort(foldersFirst);

    readInConfiguration();
    KApplication::getKApplication()->getConfig()->sync();
    doGeometry();
    {   /* [新语义] 面板始终可见启动，旧判断依据已删的 panelHiddenString */
      /* [KDE1 Revival 2026] 原写死 i<=8：桌面多于 8 个时，第 9 个起拿不到面板占用的工作区；改按实际桌面数（夹到上限） */
      for (i=1; i<=KWM::numberOfDesktops() && i<=K1_MAX_DESKTOPS; i++)
	KWM::setWindowRegion(i, KWM::getWindowRegion(currentDesktop));
    }
    layoutTaskbar();
    for (i=0; i < number_of_desktops; i++){
      set_button_text(desktopbar->find(i),
		      KWM::getDesktopName(i+1));
    }

    initing = false;

    // [KDE1 Revival 2026] 分辨率热变更监测：记录当前根窗实际几何，
    // 2 秒周期比对（VMware 等动态改分辨率后面板需整体重建，见
    // checkScreenResize 的 5W1H 注释）。XGetGeometry 直查根窗，不依赖 Qt 的缓存。
    // [KDE1 Revival 2026-12] 底座启用 XRandr 之后，分辨率一变 TQt3 就更新 desktop() 并发出
    // resized()：接上它即时触发检查；轮询保留，作为收不到 XRandR 事件时的兜底。
    connect( QApplication::desktop(), SIGNAL(resized(int)),
	     SLOT(checkScreenResize()) );
    {
	Window root_ret; int x_ret, y_ret;
	unsigned int w, h, border, depth;
	if ( XGetGeometry( qt_xdisplay(), qt_xrootwin(), &root_ret,
			   &x_ret, &y_ret, &w, &h, &border, &depth ) ) {
	    last_screen_w = (int)w;
	    last_screen_h = (int)h;
	} else {
	    last_screen_w = QApplication::desktop()->width();
	    last_screen_h = QApplication::desktop()->height();
	}
	QTimer *screen_watch = new QTimer( this );
	connect( screen_watch, SIGNAL(timeout()),
		 SLOT(checkScreenResize()) );
	screen_watch->start( 2000 );
    }
}

// ┌─ [KDE1 Revival 2026] 分辨率热变更自愈（面板浮空/宽度截断根治）
// │  What : 周期比对根窗口实际几何与上次记录，变化时整面板重启重建
// │  Why  : 1999 年的面板只在构造时按当时屏幕尺寸布局一次（children
// │        坐标 + 面板 setGeometry 一次性写死）。VMware/虚拟机在登录后
// │        动态改分辨率（如 1288x960 → 1920x976）后：面板窗口仍按旧宽
// │        度旧贴边坐标摆放——右段缺失、底部浮空、时钟/指示器越界不可
// │        见（用户 2026-09-01 报障实测：面板 1288 宽、离底 21px）。
// │        重算布局需复刻构造器 800 行的 children 排布，重启进程是最
// │        小且语义完备的重建方式（复用既有 restart 路径，托盘/任务栏
// │        按钮等全部状态由各组件自恢复）
// │  Who  : kpanel 自身（构造器起的 2 秒 QTimer）
// │  When : 每 2 秒检查一次；仅在实际几何变化时触发一次重启
// │  Where: kdebase/kpanel/kpanel.C
// │  How  : 伪代码——
// │        1. XGetGeometry 取根窗当前 w/h（X 级真值）
// │        2. 与 last_screen_w/h 相同 → 返回（99.99% 的常规路径）
// │        3. 不同 → 更新记录 → restart()（cleanup + execvp 自重启，
// │           构造器按新分辨率完整重建，含 KWM 工作区排除区重申报）
// └───────────────────────────────────────────────────────────────────
void kPanel::checkScreenResize()
{
    Window root_ret; int x_ret, y_ret;
    unsigned int w, h, border, depth;
    if ( !XGetGeometry( qt_xdisplay(), qt_xrootwin(), &root_ret,
			&x_ret, &y_ret, &w, &h, &border, &depth ) )
	return;
    if ( (int)w == last_screen_w && (int)h == last_screen_h )
	return;
    last_screen_w = (int)w;
    last_screen_h = (int)h;
    tqWarning("kpanel: 屏幕分辨率已变更为 %dx%d，面板按新分辨率重建",
	      (int)w, (int)h);
    restart();
}

void kPanel::restart(){
  cleanup();
  restart_the_panel();
}

/* ┌─ [KDE1 Revival 2026] 内联重命名框的输入抓取
 * │  What : 给 edit_button 抓键盘与鼠标：X 级抓取用 CurrentTime 并核对返回值，抓到之后再调 TQt 的
 * │        grabKeyboard() / grabMouse()，让 TQt 把后续按键、指针事件路由到编辑框
 * │  Why  : 面板向 kwm 声明了「不参与焦点」（kpanel_declare_fixture），X 焦点永远不会落到面板上，
 * │        重命名框能收到按键的唯一途径是键盘抓取。而 TQt 的 grabKeyboard() 不检查 XGrabKeyboard 的
 * │        返回值就把自己记成抓取者（tqt3/src/kernel/qwidget_x11.cpp），时间戳过期（GrabInvalidTime）
 * │        时静默失败——表现：重命名框弹出后 Esc 关不掉、打字没反应，框赖在按钮上不走
 * │        （沙箱 :95 实测，2026-11-29）。grabMouse() 同样带着可能过期的 tqt_x_time，而且刚 show()
 * │        的子窗口此刻未必已是可视图，实测报 GrabNotViewable。
 * │  Who  : kPanel::desktop_change（弹出重命名框时经 singleShot 调用）
 * │  When : edit_button show() 之后的下一轮事件循环（窗口肯定已映射）；鼠标抓取失败则每 50 毫秒重试
 * │  Where: kpanel kpanel.C
 * │  How  : 伪代码：XSync → XGrabKeyboard(编辑框, CurrentTime) 成功且当前没有别的抓取者
 * │          → edit_button->grabKeyboard()（TQt 记为 keyboardGrabber；它自己那次抓取因「已被本客户
 * │            抓住」而无效，无妨）→ XGrabPointer(编辑框, CurrentTime)：成功 → grabMouse()（同理，
 * │            TQt 记为 mouseGrabber）；失败 → 重试至多 10 次，期间 TQt 仍按 mouseGrabber 把落在面板上
 * │            的点击路由给编辑框，框外的点击照样关闭它
 * └──────────────────────────────────────────────────────────────────────────── */
void kPanel::grabEditButtonInput(){
  if (!edit_button)
    return;
  XSync(qt_xdisplay(), False);
  if (!TQWidget::keyboardGrabber()
      && XGrabKeyboard(qt_xdisplay(), edit_button->winId(), True,
                       GrabModeAsync, GrabModeAsync, CurrentTime) == GrabSuccess)
    edit_button->grabKeyboard();
  int st = XGrabPointer(qt_xdisplay(), edit_button->winId(), False,
                        ButtonPressMask | ButtonReleaseMask | PointerMotionMask,
                        GrabModeAsync, GrabModeAsync, None, None, CurrentTime);
  if (st == GrabSuccess) {
    if (!TQWidget::mouseGrabber())
      edit_button->grabMouse();
  }
  else if (++edit_grab_tries < 10) {
    QTimer::singleShot(50, this, SLOT(grabEditButtonInput()));
    return;
  }
  if (TQWidget::keyboardGrabber() != edit_button || st != GrabSuccess)
    tqWarning("kpanel: 桌面重命名框的输入抓取未完全成功（键盘 %s，鼠标 %s）",
              TQWidget::keyboardGrabber() == edit_button ? "已抓到" : "未抓到",
              st == GrabSuccess ? "已抓到" : "未抓到");
}

void kPanel::desktop_change(int new_desk) {
  new_desk++;

  if ( new_desk == currentDesktop) {
    QPushButton *tmp_button = (QPushButton*)desktopbar->find(new_desk-1);
    if ( edit_button != 0)
      restore_editbutton( False );
    edit_button = new QLineEdit(desktopbar,"edit_button");
    edit_button->setGeometry(tmp_button->geometry());
    edit_button->setText(KWM::getDesktopName(new_desk));
    edit_button->raise();
    edit_button->show();
    /* [KDE1 Revival 2026] 输入抓取改到下一轮事件循环里做并核对结果——原先在这里直接
     * grabKeyboard()/grabMouse()：键盘抓取静默失败，框收不到任何按键（机理见 grabEditButtonInput） */
    edit_grab_tries = 0;
    QTimer::singleShot(0, this, SLOT(grabEditButtonInput()));
    edit_button->setFocus();
    edit_button->installEventFilter(this);
    QColorGroup g = tmp_button->palette().active();
    g = QColorGroup( g.foreground(),
		     g.background(),
		     g.light(),
		     g.dark(),
		     g.mid(),
		     g.text(),
		     g.background());
    edit_button->setPalette( QPalette( g, g, g) );
  } else {
    if ( edit_button != 0)
      restore_editbutton( False );
    currentDesktop = new_desk;
    KWM::switchToDesktop(currentDesktop);
  }
};

void kPanel::restore_editbutton( bool takeit ) {
  if ( takeit ) {
    KWM::setDesktopName(currentDesktop, edit_button->text());
  }
  if (edit_button != 0) {
    edit_button->releaseKeyboard();
    edit_button->releaseMouse();
    edit_button->hide();
    delete edit_button;
    edit_button = 0;
  };
};



void kPanel::button_clicked(){
  int i;
  for (i=0; i<nbuttons && entries[i].button != myPushButton::most_recent_pressed;i++);

  if (i<nbuttons){
    if (entries[i].button->last_button == LeftButton &&
	entries[i].pmi && entries[i].pmi->getType() == unix_com){
      entries[i].pmi->exec();
      //  	// visual feedback to avoid doubleclicks
      //       if (wait_cursor_button)
      // 	wait_cursor_button->setCursor(arrowCursor);
      //       wait_cursor_button = active_button;
      //       wait_cursor_button->setCursor(waitCursor);
    }	
  }
}

void kPanel::button_pressed(){

  int i;
  for (i=0; i<nbuttons && entries[i].button != myPushButton::most_recent_pressed;i++);
  if (i<nbuttons){
    if (entries[i].button->last_button == LeftButton && entries[i].popup){
      show_popup(entries[i].popup, entries[i].button);
    }
    else if (entries[i].button->last_button == LeftButton && entries[i].pmi && entries[i].pmi->getQPopupMenu()){
      show_popup(entries[i].pmi->getQPopupMenu(), entries[i].button);
    }
    else if (entries[i].button->last_button == RightButton){
      button_to_be_modified = entries[i].button;

      popup_item->setItemEnabled(0, true);
      popup_item->setItemEnabled(1, true);
      popup_item->setItemEnabled(3, true);

      if (button_to_be_modified == kde_button){
	popup_item->setItemEnabled(0, true);
	popup_item->setItemEnabled(1, false);
	popup_item->setItemEnabled(3, true);
      }
      if (entries[i].popup == windowlist){
	popup_item->setItemEnabled(0, true);
	popup_item->setItemEnabled(1, true);
	popup_item->setItemEnabled(3, false);
      }

      switch (show_popup(popup_item, entries[i].button)){
      case 3:
	  if (button_to_be_modified == kde_button) {
	      editMenus();
	  }
	  else if (entries[i].pmi){
	  KFM* kfm = new KFM;
	  QString a = entries[i].pmi->getFullPathName();
	  a.prepend("file:");
	  if (entries[i].pmi->getType() == submenu)
	    a.append("/.directory");
	  kfm->openProperties(a);
	  delete kfm;
	}
	break;
      case 0: //move
	{
	  moving_button = button_to_be_modified;
	  moving_button_offset = QPoint(moving_button->width()/2,
					moving_button->height()/2);
	  if (moving_button != control_group){
	    ((myPushButton*)moving_button)->flat = False;
	    moving_button->repaint();
	  }
	  moving_button->raise();
	  moving_button->setCursor(sizeAllCursor);
	  // the next line _IS_ necessary!
	  XGrabPointer( qt_xdisplay(), moving_button->winId(), false,
			ButtonPressMask | ButtonReleaseMask |
			PointerMotionMask | EnterWindowMask | LeaveWindowMask,
			GrabModeAsync, GrabModeAsync,
			None, None, CurrentTime );
	  //moving_button->grabMouse();
	  return;
	
	}
	
	break;
      case 1: // remove
	{
	  if (entries[i].swallowed)
	    KWM::close(entries[i].swallowed);
	  delete_button(button_to_be_modified);
	  button_to_be_modified = 0;
	  writeOutConfiguration();
	}
	break;
      default:
	break;
      }
    }
  }
}


/* ┌─ [KDE1 Revival 2026] 任务按钮的点击/按下处理：独立任务栏与主面板任务条共用
// │  What : 原 taskbarClicked(int)/taskbarPressed(int) 按 QButtonGroup 的 id 找到按钮后的主体逻辑抽成
// │        taskButtonClicked(myTaskButton*)/taskButtonPressed(myTaskButton*)；两个入口各自把信号换成按钮指针：
// │        独立任务栏（QButtonGroup::clicked/pressed(int)）经 find(item)，主面板任务条（信号直连、无 id）经 sender()
// │  Why  : 主面板任务条的按钮不经 QButtonGroup（原因见 events.C windowAdd 处注释），却要复用同一套
// │        左键最小化/恢复、中键、右键操作菜单；按下阶段的重复触发抑制徽标也从 id 改为按钮指针
// │  Who  : taskbar 的 clicked/pressed 信号；ptaskClicked/ptaskPressed
// │  When : 每次点击/按下
// │  Where: kdebase/kpanel/kpanel.C
// └──────────────────────────────────────────────────────────────────────────── */
void kPanel::taskbarClicked(int item){
  myTaskButton* b = (myTaskButton*) taskbar->find(item);
  if (!b)
    return;
  taskButtonClicked(b);
}

/* [KDE1 Revival 2026] 主面板任务条的按钮：clicked() 直连到此，按钮即 sender() */
void kPanel::ptaskClicked(){
  myTaskButton* b = (myTaskButton*) sender();
  if (b)
    taskButtonClicked(b);
}

void kPanel::taskbarPressed(int item){
  myTaskButton* b = (myTaskButton*) taskbar->find(item);
  if (!b)
    return;
  taskButtonPressed(b);
}

/* [KDE1 Revival 2026] 主面板任务条的按钮：pressed() 直连到此，按钮即 sender() */
void kPanel::ptaskPressed(){
  myTaskButton* b = (myTaskButton*) sender();
  if (b)
    taskButtonPressed(b);
}

void kPanel::taskButtonClicked(myTaskButton* b){

  /* [KDE1 Revival 2026] 按下阶段已处理的左键：抑制重复触发
   * （成因见 taskButtonPressed 内注释；徽标原为按钮 id，现改为按钮指针——主面板任务条的按钮没有 id） */
  if (k1_taskpress_handled == b){
      k1_taskpress_handled = 0;
      return;
  }

  switch (b->last_button){
  case MidButton:
    KWM::setIconify(b->win, !KWM::isIconified(b->win));
    break;
  case RightButton:

    break;
  default:
      if (b->isActive() && KWM::desktop(b->win) == KWM::currentDesktop())
	  KWM::setIconify(b->win, TRUE );
      else
	  KWM::activate(b->win);
    break;
  }
}

void kPanel::taskButtonPressed(myTaskButton* b){

  /* ┌─ [KDE1 Revival 2026] 左键在「按下」阶段完成恢复/图标化
   * │  What : 任务栏按钮的左键动作提前到 pressed 信号处理
   * │  Why  : release→clicked 链路在 TQt3 + kwm 抓取回放环境下不可靠
   * │         ——实测任务栏按钮只收到按下却收不到成对释放，
   * │         clicked 永不发出，最小化窗口无法从任务栏恢复（用户
   * │         实测“程序最小化有问题”）。而 pressed 链路可靠（右键
   * │         菜单弹出反复实测正常）。语义与 taskbarClicked 默认
   * │         分支一致；随后若 clicked 仍然到达，由 k1_taskpress_handled
   * │         徽标抑制，避免重复动作。
   * │  Who  : taskbar 的 pressed(int) 信号（myTaskButton 按下时发出）。
   * │  When : 每次按下；右键行为不变（仍走下方菜单）。
   * │  Where: kdebase/kpanel/kpanel.C。
   * │  How  : LeftButton → 本地完成动作并记录徽标后 return；
   * │         其余按钮走原有右键菜单路径。
   * └─────────────────────────────────────────────────── */
  if (b->last_button == LeftButton){
      k1_taskpress_handled = b;
      if (b->isActive() && KWM::desktop(b->win) == KWM::currentDesktop())
          KWM::setIconify(b->win, TRUE );
      else
          KWM::activate(b->win);
      return;
  }

  if (b->last_button != RightButton)
    return;

  QPopupMenu pop;
  pop.setMouseTracking(true);

  if (KWM::isMaximized(b->win) && !KWM::fixedSize(b->win))
    pop.insertItem(KWM::getUnMaximizeString(),
		   OP_RESTORE);
  else
    pop.insertItem(KWM::getMaximizeString(),
		   OP_MAXIMIZE);

  if (KWM::fixedSize(b->win))
    pop.setItemEnabled(OP_MAXIMIZE, false);

  if (KWM::isIconified(b->win))
    pop.insertItem(KWM::getUnIconifyString(),
		   OP_UNICONIFY);
  else
    pop.insertItem(KWM::getIconifyString(),
		   OP_ICONIFY);

  if (KWM::isSticky(b->win))
    pop.insertItem(KWM::getUnStickyString(),
		   OP_STICKY);
  else
    pop.insertItem(KWM::getStickyString(),
		   OP_STICKY);


  pop.insertItem(KWM::getOntoCurrentDesktopString(),
		 OP_ONTO_CURRENT_DESKTOP);
  if (b->virtual_desktop == KWM::currentDesktop())
    pop.setItemEnabled(OP_ONTO_CURRENT_DESKTOP, false);

  pop.insertSeparator();
  pop.insertItem(i18n("Iconify other &windows"), OP_ICONIFY_OTHER_WINDOWS);
  if (b->virtual_desktop != KWM::currentDesktop())
    pop.setItemEnabled(OP_ICONIFY_OTHER_WINDOWS, false);
  pop.insertSeparator();
  pop.insertItem(KWM::getCloseString(),
		 OP_CLOSE);


  switch (show_popup(&pop, b, true)){
  case OP_MAXIMIZE:
    KWM::setMaximize(b->win, true);
    break;
  case OP_RESTORE:
    KWM::setMaximize(b->win, false);
    break;
  case OP_ICONIFY:
    KWM::setIconify(b->win, true);
    break;
  case OP_UNICONIFY:
    KWM::setIconify(b->win, false);
    break;
  case OP_CLOSE:
    KWM::close(b->win);
    break;   /* [KDE1 Revival 2026] 原缺 break：选「关闭」会贯穿到下一分支，把窗口顺手切成粘滞/解除粘滞 */
  case OP_STICKY:
    KWM::setSticky(b->win, !KWM::isSticky(b->win));
    break;
  case OP_ONTO_CURRENT_DESKTOP:
    KWM::moveToDesktop(b->win, KWM::currentDesktop());
    break;
  case OP_ICONIFY_OTHER_WINDOWS:
      {
	  myTaskButton* bi;
	  int cd = KWM::currentDesktop();
	  for (bi=taskbar_buttons.first(); bi; bi = taskbar_buttons.next()){
	      if ( b != bi && KWM::desktop(bi->win) == cd)
		  KWM::setIconify(bi->win, true);
	  }
      }
    break;
  default:
    break;
  }
}


void kPanel::addButtonInternal(PMenuItem* pmi, int x, int y, QString name){
   QPixmap pm;
   entries[nbuttons++].button = new myPushButton( this);
   if (!mBackTexture.isNull())
     entries[nbuttons-1].button->setBackgroundPixmap( mBackTexture );

   entries[nbuttons-1].button->installEventFilter( this );
   entries[nbuttons-1].popup = 0;
   entries[nbuttons-1].pmi = pmi;
   entries[nbuttons-1].swallow = "";
   entries[nbuttons-1].swallow = "";
   entries[nbuttons-1].swallowed = 0;
   entries[nbuttons-1].identity = "";
   entries[nbuttons-1].icon[0] = 0;
   entries[nbuttons-1].icon[1] = 0;
   entries[nbuttons-1].icon[2] = 0;
   entries[nbuttons-1].icon[3] = 0;
   entries[nbuttons-1].drop_zone = 0;

   connect( entries[nbuttons-1].button, SIGNAL(clicked()),
	    SLOT(button_clicked()) );
   connect( entries[nbuttons-1].button, SIGNAL(pressed()),
	    SLOT(button_pressed()) );

   if (pmi){
     if (pmi->getType() == submenu){
       PMenu* pm = new PMenu;
       pm->setAltSort(foldersFirst);
       pm->parse(QDir(pmi->getFullPathName()));
       PMenuItem* pmi2 = new PMenuItem;
       QFileInfo fi(pmi->getFullPathName());
       pmi2->parse(&fi, pm);
       pmi = pmi2;
       pm->createMenu(pmi->getQPopupMenu(), this);
       entries[nbuttons-1].pmi = pmi;

       entries[nbuttons-1].button->setPixmap(create_arrow_pixmap( load_pixmap(pmi->getBigIconName(), True)));
     }
     else{
       entries[nbuttons-1].button->setPixmap(load_pixmap(pmi->getBigIconName()));

       QFile myfile(pmi->getFullPathName());
       if (myfile.exists()){
	 if (myfile.open ( IO_ReadOnly )){
	   // kalle	   QTextStream mystream(&myfile);

	   myfile.close(); // kalle
	   KSimpleConfig pConfig(pmi->getFullPathName(),true);
	   pConfig.setGroup("KDE Desktop Entry");
	   QString aString;
	   if (pConfig.hasKey("SwallowTitle")){
	     entries[nbuttons-1].swallow = QString(pConfig.readEntry("SwallowTitle"));
	     if (!entries[nbuttons-1].swallow.isEmpty() &&
		 pConfig.hasKey("SwallowExec")){
	       KWM::doNotManage(entries[nbuttons-1].swallow);
	       aString = QString(pConfig.readEntry("SwallowExec"));
	       if (!initing)
		 swallowApplication(aString.data());
	       else
		 swallowed_applications.append(aString);
	     }
	   }
	   if (pConfig.hasKey("PanelIdentity")){
	     entries[nbuttons-1].icon[0] = new QPixmap();
	     *(entries[nbuttons-1].icon[0]) = *entries[nbuttons-1].button->pixmap();
	     entries[nbuttons-1].identity = QString(pConfig.readEntry("PanelIdentity"));
	     if (pConfig.hasKey("Icon2")){
	       entries[nbuttons-1].icon[1] = new QPixmap();
	       *(entries[nbuttons-1].icon[1]) = load_pixmap(pConfig.readEntry("Icon2"));
	     }
	     if (pConfig.hasKey("Icon3")){
	       entries[nbuttons-1].icon[2] = new QPixmap();
	       *(entries[nbuttons-1].icon[2]) = load_pixmap(pConfig.readEntry("Icon3"));
	     }
	     if (pConfig.hasKey("Icon4")){
	       entries[nbuttons-1].icon[3] = new QPixmap();
	       *(entries[nbuttons-1].icon[3]) = load_pixmap(pConfig.readEntry("Icon4"));
	     }
	   }
	 }
       }

       entries[nbuttons-1].drop_zone = new KDNDDropZone(entries[nbuttons-1].button,
							DndURL);
       connect(entries[nbuttons-1].drop_zone,
	       SIGNAL( dropAction( KDNDDropZone *) ),
	       this,
	       SLOT( slotDropEvent( KDNDDropZone *) ) );

     }
     if (!pmi->getComment().isEmpty())
       QToolTip::add(entries[nbuttons-1].button, pmi->getComment());
     // PI: no useless comments
     // else
     //    QToolTip::add(entries[nbuttons-1].button,
     //	      klocale->translate("No comment available"));


   }
   else {
     if (name == "windowlist"){
       entries[nbuttons-1].popup = windowlist;
       entries[nbuttons-1].button->setPixmap(create_arrow_pixmap(load_pixmap("window_list.xpm")));
       QToolTip::add(entries[nbuttons-1].button, klocale->translate("Windowlist"));
     }
     // --sven: kdisknav button start --
     else if (name == "kdisknav"){
       entries[nbuttons-1].popup = kdisknav;
       // store this buttonand check if release is over this button!!!
       entries[nbuttons-1].button->setPixmap(create_arrow_pixmap(load_pixmap("kdisknav.xpm")));
       QToolTip::add(entries[nbuttons-1].button,
		     klocale->translate("Quickly navigate through the filesystem"));
     }
     // --sven: kdisknav button end --
   }


   if (x != -1 || y != -1)
     entries[nbuttons-1].button->setGeometry(x, y,
					     box_width, box_height);
   else
     find_a_free_place();

   entries[nbuttons-1].button->show();
   check_button_bounds(entries[nbuttons-1].button);
   reposition();
}


void kPanel::swallowApplication(const char *s) {
  // create new process
  KShellProcess *proc = new KShellProcess;
  *proc << s;
  if(proc->start(KShellProcess::NotifyOnExit))
    connect(proc, SIGNAL(processExited(KProcess *)),
	    this, SLOT(slotSwallowedChildDied(KProcess *)));
  else
    delete proc;
}


void kPanel::slotSwallowedChildDied(KProcess *proc) {
  if(proc) {
      // TODO: update the panel to remove the swallow-button
    delete proc;
  }
}

void kPanel::launchSwallowedApplications(){
  char* s;
  for (s = swallowed_applications.first(); s;
       s = swallowed_applications.next())
    swallowApplication(s);
}


void kPanel::show(){
  // [KDE1 Revival 2026] 面板贴边说明：曾试验在映射前把工作区临时还原
  // 全屏（每个窗口映射前各重置一次），因 showEvent 触发的 doGeometry
  // 会在毫秒间收回区域、纯靠时序竞态不可靠而放弃——最终修复在 kwm 侧
  // （manage() 对「屏内且贴住任一屏幕边缘」的窗口豁免钳制，见
  // manager.C「边缘贴边窗口豁免钳制」注释），本函数保持 1999 原样。
  if (!panelCurrentlyHidden) {
     QFrame::show();
    }
  else {
      if (panelCurrentlyLeft) {
	  panel_button_frame_standalone->show();
	  panel_button_frame_standalone->raise();
	  panel_button_frame_standalone2->hide();
      }
      else {
	  panel_button_frame_standalone2->show();
	  panel_button_frame_standalone2->raise();
	  panel_button_frame_standalone->hide();
      }
    showMiniPanel();
  }

  if (taskbar_position != hidden)
   {
    taskbar_frame->show();
   }
}

void kPanel::showPanel()
{
    if (!panelCurrentlyHidden)
	return;
    if (panelCurrentlyLeft)
	showPanelFromLeft();
    else
	showPanelFromRight();
}

extern bool in_animation;

void kPanel::hidePanelLeft(){
  bool old = panelHidden[currentDesktop];

  panelHidden[currentDesktop] = True;
  panelHiddenLeft[currentDesktop] = True;

  if (in_animation)
      return;

  if (panelCurrentlyHidden && !panelCurrentlyLeft) {
      showPanelFromRight(False);
      panelHidden[currentDesktop] = True;
      panelHiddenLeft[currentDesktop] = True;
  }

  if (!panelCurrentlyHidden){
    QPoint p = pos();
    if (autoHidden){
      if (orientation == horizontal){
	if (position == top_left)
	  p.setY(y()+height()-4);
	else
	  p.setY(y()-height()+4);
      }
      else {
	if (position == top_left)
	  p.setX(x()+width()-4);
	else
	  p.setX(x()-width()+4);
      }
    }
    panel_button_frame_standalone->setGeometry(p.x() + panel_button->x(),
					       p.y() + panel_button->y(),
					       panel_button->width(),
					       panel_button->height());
    panelCurrentlyHidden = True;
    panelCurrentlyLeft = True;

    QRect geom = geometry();

    if(hide_show_animation) {
      in_animation = true;
      if (orientation == vertical) {
	for (int i = 0; i < geom.height() - panel_button_frame_standalone->height();
	     i+=PANEL_SPEED(i,geom.height())){
	  move(geom.x(), geom.y()-i);
	  qApp->syncX();
	  qApp->processEvents();
	}
      } else {
	for (int i = 0; i < geom.width() - panel_button_frame_standalone->width();
	     i += PANEL_SPEED(i,geom.width())){
	  move(geom.x()-i, geom.y());
	  qApp->syncX();
	  qApp->processEvents();
	}
      }
    }
    panel_button_frame_standalone->show();
    panel_button_frame_standalone->raise();
    QFrame::hide();
    move(geom.x(), geom.y());
    in_animation = false;


    showMiniPanel();
    //panel_button_frame_standalone->show();
    //panel_button_frame_standalone->raise();


    doGeometry();
    layoutTaskbar (); //geometry changed
   }

  if (!panelHidden[currentDesktop]){
     showPanelFromLeft();
     return;
  }

  if (old != panelHidden[currentDesktop]){
    KConfig *config = KApplication::getKApplication()->getConfig();
    config->setGroup("kpanel");
    QString a;
    int i;
    for (i=1;i<=K1_MAX_DESKTOPS;i++)	/* [KDE1 Revival 2026] 原 i<=8 */
      a.append(panelHidden[i]?"1":"0");
    config->writeEntry("PanelHidden", a);
    a = "";
    for (i=1;i<=K1_MAX_DESKTOPS;i++)	/* [KDE1 Revival 2026] 原 i<=8 */
      a.append(panelHiddenLeft[i]?"1":"0");
    config->writeEntry("PanelHiddenLeft", a);
    config->sync();
  }
}

void kPanel::hidePanelRight(){
  bool old = panelHidden[currentDesktop];

  panelHidden[currentDesktop] = True;
  panelHiddenLeft[currentDesktop] = False;

  if (in_animation)
      return;

  if (panelCurrentlyHidden && panelCurrentlyLeft){
      showPanelFromLeft(False);
      panelHidden[currentDesktop] = True;
      panelHiddenLeft[currentDesktop] = False;
  }

  if (!panelCurrentlyHidden){
    QPoint p = pos();
    if (autoHidden){
      if (orientation == horizontal){
	if (position == top_left)
	  p.setY(y()+height()-4);
	else
	  p.setY(y()-height()+4);
      }
      else {
	if (position == top_left)
	  p.setX(x()+width()-4);
	else
	  p.setX(x()-width()+4);
      }
    }
    panel_button_frame_standalone2->setGeometry(x() + width() - panel_button2->width(),
						p.y() + panel_button2->y(),
						panel_button2->width(),
						panel_button2->height());
    panelCurrentlyHidden = True;
    panelCurrentlyLeft = False;

    QRect geom = geometry();

    if(hide_show_animation) {
      in_animation = true;

      if (orientation == vertical) {
	for (int i = 0; i < geom.height() - panel_button_frame_standalone2->height();
	     i += PANEL_SPEED(i,geom.height())){
	  move(geom.x(), geom.y()+i);
	  qApp->syncX();
	  qApp->processEvents();
	}
      } else {
	for (int i = 0; i < geom.width() - panel_button_frame_standalone2->width();
	     i += PANEL_SPEED(i,geom.width())){
	  move(geom.x()+i, geom.y());
	  qApp->syncX();
	  qApp->processEvents();
	}
      }
    }
    panel_button_frame_standalone2->show();
    panel_button_frame_standalone2->raise();
    QFrame::hide();
    move(geom.x(), geom.y());
    in_animation = false;


    showMiniPanel();
    //panel_button_frame_standalone2->show();
    //panel_button_frame_standalone2->raise();


    doGeometry();
    layoutTaskbar (); //geometry changed
   }

  if (!panelHidden[currentDesktop]){
     showPanelFromRight();
     return;
  }

  if (old != panelHidden[currentDesktop]){
    KConfig *config = KApplication::getKApplication()->getConfig();
    config->setGroup("kpanel");
    QString a;
    int i;
    for (i=1;i<=K1_MAX_DESKTOPS;i++)	/* [KDE1 Revival 2026] 原 i<=8 */
      a.append(panelHidden[i]?"1":"0");
    config->writeEntry("PanelHidden", a);
    a = "";
    for (i=1;i<=K1_MAX_DESKTOPS;i++)	/* [KDE1 Revival 2026] 原 i<=8 */
      a.append(panelHiddenLeft[i]?"1":"0");
    config->writeEntry("PanelHiddenLeft", a);
    config->sync();
  }
}

void kPanel::showPanelFromLeft( bool smooth){
  bool old = panelHidden[currentDesktop];

  panelHidden[currentDesktop] = False;
  if (in_animation)
      return;

  panel_button_frame_standalone->hide();


  if (panelCurrentlyHidden){
    panelCurrentlyHidden = False;

    QRect geom = geometry();
    in_animation = true;
    move(-10000, -10000);
    QFrame::show();
    if(hide_show_animation) {
      if (orientation == vertical) {
	for (int i = geom.height(); i>12;i-=smooth?(PANEL_SPEED(i,geom.height())):hide_show_animation){
	  move(geom.x(), geom.y()-i);
	  qApp->syncX();
	  qApp->processEvents();
	}
      } else {
	for (int i = geom.width(); i>12;i-=smooth?(PANEL_SPEED(i,geom.width())):hide_show_animation){
	  move(geom.x()-i, geom.y());
	  qApp->syncX();
	  qApp->processEvents();
	}
      }
    }
    move(geom.x(), geom.y());
    in_animation = false;

  }
  if (!smooth)
      return;
  hideMiniPanel();
  doGeometry();
  layoutTaskbar();

  if (panelHidden[currentDesktop]){
     hidePanelLeft();
     return;
  }

  if (old != panelHidden[currentDesktop]){
    KConfig *config = KApplication::getKApplication()->getConfig();
    config->setGroup("kpanel");
    QString a;
    int i;
    for (i=1;i<=K1_MAX_DESKTOPS;i++)	/* [KDE1 Revival 2026] 原 i<=8 */
      a.append(panelHidden[i]?"1":"0");
    config->writeEntry("PanelHidden", a);
    config->sync();
  }
}

void kPanel::showPanelFromRight(bool smooth){
  bool old = panelHidden[currentDesktop];

  panelHidden[currentDesktop] = False;
  if (in_animation)
      return;

  panel_button_frame_standalone2->hide();


  if (panelCurrentlyHidden){
    panelCurrentlyHidden = False;

    QRect geom = geometry();
    in_animation = true;
    move(-10000, -10000);
    QFrame::show();
    if(hide_show_animation) {
      if (orientation == vertical) {
	for (int i = geom.height(); i>12;i-=smooth?(PANEL_SPEED(i,geom.height())):hide_show_animation){
	  move(geom.x(), geom.y()+i);
	  qApp->syncX();
	  qApp->processEvents();
	}
      } else {
	for (int i = geom.width(); i>12;i-=smooth?(PANEL_SPEED(i,geom.width())):hide_show_animation){
	  move(geom.x()+i, geom.y());
	  qApp->syncX();
	  qApp->processEvents();
	}
      }
    }
    move(geom.x(), geom.y());
    in_animation = false;

  }
  if (!smooth)
      return;
  hideMiniPanel();
  doGeometry();
  layoutTaskbar();

  if (panelHidden[currentDesktop]){
     hidePanelRight();
     return;
  }

  if (old != panelHidden[currentDesktop]){
    KConfig *config = KApplication::getKApplication()->getConfig();
    config->setGroup("kpanel");
    QString a;
    int i;
    for (i=1;i<=K1_MAX_DESKTOPS;i++)	/* [KDE1 Revival 2026] 原 i<=8 */
      a.append(panelHidden[i]?"1":"0");
    config->writeEntry("PanelHidden", a);
    config->sync();
  }
}

//////////////////////////////////////////////////////////////////////////////
// Set the same WindowRegion for all desktops.
// Called when a window is added/removed and the number of taskbar rows
// changes.
void kPanel::syncWindowRegions() {
  QRect region = KWM::getWindowRegion(currentDesktop);
  int nd = KWM::numberOfDesktops();
  if (nd > K1_MAX_DESKTOPS)      /* [KDE1 Revival 2026] doGeometry_called 只有 K1_MAX_DESKTOPS+1 项 */
    nd = K1_MAX_DESKTOPS;

  for (int i = 1; i <= nd; i++)
    if (i != currentDesktop)
    {
      KWM::setWindowRegion(i, region);
      doGeometry_called[i]=false;
    }
    else{
      doGeometry_called[i]=true;
    }
}

void kPanel::doGeometry (bool do_not_change_taskbar) {

   int space = 0;

   /* [KDE1 Revival 2026] 屏幕真值（XGetGeometry）替代 desktop() 缓存：
      本函数决定面板窗口自身几何与 KWM 窗口区域，若用过期缓存，热改
      分辨率后面板重启仍按旧宽布局（用户报障的根因） */
   int w, h;
   kpanel_screen_size( &w, &h );
   int pw = width()+space; // panel...
   int ph = height()+space;
   int px = x();
   int py = y();
   int pxR = x(); // for the window region
   int pyR = y(); // for the window region
   int pwR = width()+space; // for the window region
   int phR = height()+space;// for the window region
   int mw = 0;       // mini panel...
   int mh = 0;
   int sw = 0;      // standalone...
   int sh = 0;
   int sx = 0;

   int tfx = 0; //correction values for the taskbar autoHide feature
   int tfy = 0;
   int tfxR = 0; //correction values for the taskbar autoHide feature used
   int tfyR = 0; // to set the window region

   int th = (taskbar_position==hidden) ? 0 :
	   taskbar_height * numberOfTaskbarRows();

   int tbw = taskbar_frame->width();
   int tbh = taskbar_frame->height();


   taskbar_frame_geometry = taskbar_frame->geometry();



   if (autoHideTaskbar){
     if (taskbar_position == top){
       tfyR = -th+4;
     }
     else if (taskbar_position == bottom){
       tfyR = th-4;
     }
     else { //taskbar_top_left
	 tfxR = -tbhs*taskbar_height+4;
     }
   }

   if (taskbar_frame->autoHidden){
       tfy = tfyR;
       tfx = tfxR;
   }


   if (panelCurrentlyHidden) // i.e. standalone shown
    {
     pw = pwR = 0;
     ph = phR = 0;
     px = pxR = 0;
     py = pyR = 0;
     sw = panel_button_frame_standalone->width()+space;
     sh = panel_button_frame_standalone->height()+space;
     {
       mw = 3*taskbar_height+space; // miniPanelFrame
       mh = taskbar_height+space; // miniPanelFrame
     }

     sx = sw;
     if (!panelCurrentlyLeft) {
	 //right panel button, grrrrr it is becoming hacky......
	 if (orientation == horizontal) {
	     if (position == top_left) {
		 if (taskbar_position == top)
		     sx = 0;
		 else if (taskbar_position == bottom)
			  ;
		 else
		     sx = 0;
	     }
	     else { // position == bottom_right
		 if (taskbar_position == top)
		     ;
		 else if (taskbar_position == bottom)
		     sx = 0;
		 else
		     sx = 0;
	     }
	 }
	 else { // orientation == vertical
	     if (position == top_left) {
		 if (taskbar_position == top)
		     sx = 0;
		 else if (taskbar_position == bottom)
			  ;
		 else
		     sx = 0;
	     }
	     else { // position == bottom_right
		 if (taskbar_position == top)
		     { sw = 0; sx = 0; }
		 else if (taskbar_position == bottom)
		     ;
		 else
		     sx = 0;
	     }
	 }
     }
     else {
	 // some corrections....
	 if (orientation == vertical) {
	     if (taskbar_position == bottom)
		 { sx = 0; sw = 0; }
	 }
     }
    }
   else if (autoHide) {
       // panel is in autohide mode and not hidden. Adjust the window region to the hidden state.
       if (!autoHidden) {
	   if (orientation == horizontal){
	       if (position == top_left)
		   pyR = pyR -  height() + 4;
	       else
		   pyR = pyR +  height() - 4;
	   }
	   else {
	       if (position == top_left)
		   pxR = pxR - width() + 4;
	       else
		   pxR = pxR + width() - 4;
	   }
       }

       if (pxR<0){
	   pwR += pxR;
	   pxR = 0;
       }
       if (pyR<0){
	   phR += pyR;
	   pyR = 0;
       }
       if (pxR + pwR >w){
	   pwR = w-pxR+space;
       }
       if (pyR + phR >h){
	   phR = h-pyR+space;
       }


       if (autoHidden) {
	   pw = pwR;
	   ph = phR;
	   px = pxR;
	   py = pyR;
       }
   }


   if (orientation == horizontal)
    {
     if (position == top_left)
      {
       if (taskbar_position == top)
	{
	 taskbar_frame_geometry.setRect(tfx+px+sx+mw, tfy+py+ph, w-mw-sw, taskbar_height);
	 KWM::setWindowRegion(currentDesktop,
			      QRect(0, tfyR+pyR+phR+taskbar_height+space,
				    w, -tfyR+h-phR-taskbar_height-space));
	}
       else if (taskbar_position == bottom)
	{
	 taskbar_frame_geometry.setRect(tfx+px+mw, tfy+h-th,
				    w-mw, th);
	 KWM::setWindowRegion(currentDesktop,
			      QRect(0, phR, w, tfyR+h-phR-th-space));
	}
       else
	{
// 	 taskbar_frame_geometry.setRect(tfx+px+sw, tfy+py+ph+mh,
// 				    tbhs*th, th);
	 taskbar_frame_geometry.moveTopLeft(QPoint(tfx+px+sx, tfy+py+ph+mh));
	 if (taskbar_position == taskbar_top_left)
	   KWM::setWindowRegion(currentDesktop,
				QRect(tfxR+tbhs*th+space+sx, phR,
				      -tfxR+w-tbhs*th-sw-space, h-phR));
	 else // if (taskbar_position=hidden)
	   KWM::setWindowRegion(currentDesktop,
				QRect(0, phR, w, h-phR));
	}
      }
     else // (if position == bottom_right)
      {
       if (taskbar_position == bottom)
	{
	 taskbar_frame_geometry.setRect(tfx+px+mw+sx, tfy+h-ph-th,
				    w-mw-sw, th);
	   KWM::setWindowRegion(currentDesktop,
				QRect(0, 0, w, tfyR+h-phR-th-space));
	}
       else if (taskbar_position == top)
	{
	 taskbar_frame_geometry.setRect(tfx+px+mw, tfy+0, w-mw, th);
	 KWM::setWindowRegion(currentDesktop,
			      QRect(0, tfyR+th+space, w, -tfyR+h-phR-th-space));
	}
       else
	{
// 	 taskbar_frame_geometry.setRect(tfx+0, tfy+mh,tbhs*taskbar_height,
// 				    taskbar_height);
	 taskbar_frame_geometry.moveTopLeft(QPoint(tfx+0, tfy+mh));
	 if (taskbar_position == taskbar_top_left)
	   KWM::setWindowRegion(currentDesktop,
				QRect(tfxR+tbhs*taskbar_height+space, 0,
				      -tfxR+w-tbhs*taskbar_height-space, h-phR));
	 else
	   KWM::setWindowRegion(currentDesktop,
				QRect(0, 0, w, h-phR));
	}
      }
    }
   else // if (orientation == vertical)
    {
     if (position == top_left)
      {
       if (taskbar_position == top)
	{
	 taskbar_frame_geometry.setRect(tfx+px+pw+mw+sx, tfy+py, w-pw-mw-sw, th);
	 KWM::setWindowRegion(currentDesktop,
			      QRect(pwR, tfyR+taskbar_frame->height()+space,
				    w-pwR, -tfyR+h-taskbar_frame->height()-space));
	}
       else if (taskbar_position == bottom)
	{
	 taskbar_frame_geometry.setRect(tfx+px+pw+mw+sx, tfy+h-th,
				    w-pw-mw-sw, th);
	 KWM::setWindowRegion(currentDesktop,
			      QRect(pwR, 0, w-pwR, tfyR+h - taskbar_frame->height()-space));
	}
       else
	{
// 	 taskbar_frame_geometry.setRect(tfx+px+pw, tfy+py+mh,
// 				    tbhs*taskbar_height, taskbar_height);
	 taskbar_frame_geometry.moveTopLeft(QPoint(tfx+px+pw+sx, tfy+py+mh));
	 if (taskbar_position == taskbar_top_left)
	 KWM::setWindowRegion(currentDesktop,
			      QRect(tfxR+pwR+tbhs*taskbar_height+space, 0,
 			      -tfxR+w-pwR-tbhs*taskbar_height-space, h));
	 else
	 KWM::setWindowRegion(currentDesktop,
 			      QRect(pwR, 0,
 			      w-pwR, h));
	}
      }
     else // if (position == bottom_right)
      {
       if (taskbar_position == top)
	{
	 taskbar_frame_geometry.setRect(tfx+mw, tfy+0, w-pw-mw-sw, th);
	 KWM::setWindowRegion(currentDesktop,
			      QRect(0, tfyR+taskbar_frame->height()+space,
				    w-pwR, -tfyR+h-taskbar_frame->height()-space));
	}
       else if (taskbar_position == bottom)
	{
	 taskbar_frame_geometry.setRect(tfx+mw, tfy+h-th,
				    w-pw-mw-sw, th);
	 KWM::setWindowRegion(currentDesktop,
			      QRect(0, 0,
				    w-pwR, tfyR+h-taskbar_frame->height()-space));
	}
       else
	{
// 	 taskbar_frame_geometry.setRect(tfx+0, tfy+mh,
// 				    tbhs*th, taskbar_height);
	 taskbar_frame_geometry.moveTopLeft(QPoint(tfx+0, tfy+mh));
	 if (taskbar_position == taskbar_top_left)
	 KWM::setWindowRegion(currentDesktop,
 			      QRect(tfxR+tbhs*taskbar_height+space, 0,
				    -tfxR+w-tbhs*taskbar_height-space-pwR, h));
	 else
	 KWM::setWindowRegion(currentDesktop,
 			      QRect(0, 0,
				    w-pwR, h));
	}
      }
    }
   /* [KDE1 Revival 2026] 右侧区段（手柄/时钟/托盘）与构造器共用同一公式：分辨率热变更后
      时钟与托盘不再停在旧位置，托盘宽度也随图标数在此重算 */
   layoutRightSection();

   if (do_not_change_taskbar)
       return;

   taskbar_frame->setGeometry(taskbar_frame_geometry);
   taskbar->resize(taskbar_frame->width(), taskbar_frame->height());
   if (taskbar_frame->width() != tbw || taskbar_frame->height() != tbh){
     doGeometry();
   }
}



// ┌─ [KDE1 Revival 2026] 配置字体族合法性校验（供 load_and_set_some_fonts 用）
// │  What : 判断 QFont 的字体族在当前 fontconfig 环境中真实可用
// │  Why  : 1999 年 kpanelrc 以 XLFD 串存字体，TQt3 readFontEntry 按
// │        QFont::toString 逗号格式解析后得到乱码族（如 "`@"）；直接
// │        setFont 会走 fontconfig 不可控行的回退，文字度量异常
// │  Who  : load_and_set_some_fonts（DateFont/DesktopButtonFont 两分支）
// │  When : 每次读取配置字体之后、setFont 之前
// │  Where: kpanel.C 本文件
// │  How  : QFontDatabase::families() 枚举全族，精确或忽略大小写匹配；
// │        命中→可用；未命中→调用方保持现有字体不动
static bool k1_font_family_usable(const QFont &f)
{
    QFontDatabase db;
    QStringList fams = db.families();
    QString fam = f.family();
    if (fam.isEmpty())
      return false;
    if (fams.contains(fam))
      return true;
    QString low = fam.lower();
    for (QStringList::Iterator it = fams.begin(); it != fams.end(); ++it)
      if ((*it).lower() == low)
	return true;
    return false;
}

void kPanel::load_and_set_some_fonts(){
  int i;
  QButton* tmp_button;

  KConfig *config = KApplication::getKApplication()->getConfig();

  config->setGroup("kpanel");

//   if (config->hasKey("MenuFont")){
//     QFont tmpfont;
//     tmpfont.setRawMode(true);
//     tmpfont.setFamily(config->readEntry("MenuFont"));
//     KApplication::setFont(tmpfont, True);
//   }

  if (config->hasKey("DateFont")){
    //QFont tmpfont;
    //tmpfont.setRawMode(true);
    //tmpfont.setFamily(config->readEntry("DateFont"));
    QFont tmpfont = config->readFontEntry( "DateFont" );
    // ┌─ [KDE1 Revival 2026] 配置字体族合法性校验
    // │  What : DateFont/DesktopButtonFont 读入后先验证字体族真实存在，
    // │         不存在则弃用配置字体、沿用当前字体
    // │  Why  : 历史 kpanelrc 里固着 1999 年 XLFD 串被 readFontEntry 拆出的
    // │        乱码族（实测 "`@"），fontconfig 回退行为不可控——时钟文字
    // │        度量异常、日期行挤压成一条黑线（用户真机报障 2026-09-20）
    // │  Who  : kpanel 时钟 label_date / desktopbar 桌面按钮
    // │  When : load_and_set_some_fonts 每次调用（构造期一次）
    // │  Where: 本函数下方 DesktopButtonFont 分支同规则
    // │  How  : QFontDatabase 枚举系统字体族，精确/忽略大小写命中才采纳
    if (k1_font_family_usable(tmpfont)) {
      label_date->setFont(tmpfont);
      label_date->adjustSize();
    }
  }

  if (config->hasKey("DesktopButtonFont")){
    //QFont tmpfont;
    //tmpfont.setRawMode(true);
    //tmpfont.setFamily(config->readEntry("DesktopButtonFont"));
	QFont tmpfont = config->readFontEntry( "DesktopButtonFont" );
    if (k1_font_family_usable(tmpfont)) {
      for (i=0; (tmp_button = desktopbar->find(i)); i++){
        tmp_button->setFont(tmpfont);
      }
    }
  }

  taskbar_height = taskbar->fontMetrics().height()+10;

}

void kPanel::slotUpdateClock() {
  set_label_date();

  // if this is the first time this function is called, install a timer
  if(clock_timer_id == 0) {
    clock_timer = new QTimer(this);
    connect(clock_timer, SIGNAL(timeout()),
	    this, SLOT(slotUpdateClock()));

    clock_timer_id = clock_timer->start((clockBeats ? 86400 : 60000));
  }
  else {
  // Adjust time intervall in case QTimer is not accurate enough or
  // time changes (i.e. by ntpdate) on a regular base

    QTime cur_time = QTime::currentTime();
    
    if(clockBeats) {
      struct tm* loctime;
      time_t curtime = time(0);
      loctime = gmtime(&curtime);
      long next_break = 86400-((((loctime->tm_hour*3600 + loctime->tm_min*60 +
                                  loctime->tm_sec)+3600)*1000)%86400);
      clock_timer->changeInterval(next_break);
    } else
      clock_timer->changeInterval((60 - cur_time.second()) * 1000 - cur_time.msec());
  }

}

