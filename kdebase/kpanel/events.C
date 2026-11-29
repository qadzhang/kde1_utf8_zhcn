// kpanel. Part of the KDE project.
//
// Copyright (C) 1996,97 Matthias Ettrich
//

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   [2026-08-29] windowAdd() 过滤两类伪窗口：①kfm 为各虚拟桌面创建的
//   桌面管理窗口（KWM 装饰标记 desktopIcon）；②kpanel 自身的面板与
//   任务栏窗口——此前它们被任务栏当普通程序列出，任务栏充斥
//   "kfm <N>/kpanel <N>" 噪音条目（详见函数内注释）
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)

#include "kpanel.h"
#include "snitray.h" /* [KDE1 Revival 2026] SNI 图标参与 dock 区布局 */
extern SNITray *the_snitray; /* main.C 定义 */
#include <qapp.h>
#include <qmsgbox.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>     /* [KDE1 Revival 2026] windowAdd 写 _KDE1_PANEL_TASK 属性用的 strlen */
#include <sys/time.h> /* [KDE1 Revival 2026] embedTrayClient 的有界等待计时 */
#include <X11/Xatom.h>
#include <qkeycode.h>
#include <kfm.h>
#include <ksimpleconfig.h>
#include <qregexp.h>

bool in_animation = false;
void animateMove(QWidget*w, int xn, int yn, int step ){
    in_animation = true;
    int xi = w->x();
    int yi = w->y();
    for (; QABS(xi-xn)>QABS(step); xi+=step){
	qApp->syncX();
	qApp->processEvents();
	w->move(xi,yi);
    }
    for (; QABS(yi-yn)>QABS(step); yi+=step){
	qApp->syncX();
	qApp->processEvents();
	w->move(xi,yi);
    }
    w->move(xn, yn);
    in_animation = false;
}

myFrame::myFrame(bool _autoHide, unsigned int delay,
		 QWidget *parent, const char* name, WFlags f)
  :QFrame(parent, name, f){

  hideTimer = new QTimer(this);
  connect( hideTimer, SIGNAL(timeout()),
	   this, SLOT(hideTimerDone()) );
  autoHide = _autoHide;
  autoHidden = false;
  hide_delay = delay;//CT
  if (autoHide)
    hideTimer->start(delay, true);
}

void myFrame::enterEvent(QEvent *){
  hideTimer->start(hide_delay, true);
  if (!autoHidden)
    return;
  autoHidden = false;
  emit showMe();
}

void myFrame::drawContents( QPainter *p )
{
  p->fillRect(contentsRect(), colorGroup().background());
  QFrame::drawContents(p);
}

void myFrame::hideTimerDone(){
  if (!autoHide)
    return;
  bool do_hide = true;
  // check for popups
  if (!QApplication::activePopupWidget() &&
      !QApplication::widgetAt(QCursor::pos()) &&
      XGrabPointer(qt_xdisplay(), qt_xrootwin(), False,
		   ButtonPressMask | ButtonReleaseMask |
		   PointerMotionMask |
		   EnterWindowMask | LeaveWindowMask,
		   GrabModeAsync, GrabModeAsync, None,
		   None , CurrentTime) == GrabSuccess){
    XUngrabPointer(qt_xdisplay(), CurrentTime);
    XSync(qt_xdisplay(), false);
  }
  else
    do_hide = false;
  do_hide = do_hide && !in_animation;
  if (!do_hide)
    hideTimer->start(hide_delay, true);
  else {
    autoHidden = true;
    emit hideMe();
  }
}


void kPanel::showTaskbar(){
  if (in_animation)
      return;
  doGeometry(TRUE);
  animateMove(taskbar_frame,
	      taskbar_frame_geometry.x(),
	      taskbar_frame_geometry.y(),
	      taskbar_position == bottom?-autoHideTaskbarSpeed*2:
	                          autoHideTaskbarSpeed*2);
  doGeometry();
}

void kPanel::hideTaskbar(){
  if (in_animation)
      return;
  doGeometry(TRUE);
  animateMove(taskbar_frame,
	      taskbar_frame_geometry.x(),
	      taskbar_frame_geometry.y(),
	      taskbar_position == bottom?autoHideTaskbarSpeed:
	                          -autoHideTaskbarSpeed);
  doGeometry();
}


void kPanel::kwmInit(){
    if (taskbar_buttons.count()>0) {
	while (taskbar_buttons.first() ) {
	    myTaskButton* b = taskbar_buttons.first();
	    taskbar_buttons.removeRef(b);
	    taskbar->remove(b);
	    removePanelTask(b);   /* [KDE1 Revival 2026] 主面板里的镜像按钮一并清掉 */
	    delete b;
	}
	layoutTaskbar();
	layoutPanelTasks();
	doGeometry();
    }

    // tell kwm to keep the panel raised. This will move into libkdecore after KDE-1.1
    {
	XEvent ev;
	long mask;
	
	memset(&ev, 0, sizeof(ev));
	ev.xclient.type = ClientMessage;
	ev.xclient.window = qt_xrootwin();
	ev.xclient.message_type = XInternAtom(qt_xdisplay(), "KWM_KEEP_ON_TOP", False);
	ev.xclient.format = 32;
	ev.xclient.data.l[0] = (long)taskbar_frame->winId();
	ev.xclient.data.l[1] = CurrentTime;
	mask = SubstructureRedirectMask;
	XSendEvent(qt_xdisplay(), qt_xrootwin(), False, mask, &ev);
	ev.xclient.data.l[0] = (long)winId();
	XSendEvent(qt_xdisplay(), qt_xrootwin(), False, mask, &ev);
    }


}


static Window ignore_this_dialog = None;

void kPanel::dialogWindowAdd(Window w) {
    ignore_this_dialog = w;
}
void kPanel::windowAdd(Window w){

    // ┌─ [KDE1 Revival 2026] 任务栏伪窗口过滤
    // │  What : 不把以下窗口加入任务栏——①kpanel 自身的面板窗口与
    // │        任务栏窗口；②kfm 为每个虚拟桌面创建的桌面管理窗口
    // │        （全屏无边框、装饰标记 KWM::desktopIcon）
    // │  Why  : 桌面图标由 kfm 的每桌面窗口承载，kpanel 自己也有两个
    // │        顶层窗口——它们并非用户打开的程序，列进任务栏后用户
    // │        看到 "kfm <2>…<9>/kpanel <2>" 一堆无法操作的条目
    // │        （沙箱实测仅开 3 个程序任务栏却有 10+ 项）
    // │  How  : ①与自身 winId()/任务栏窗口 id 比对；②查 KWM_WIN_
    // │        DECORATION 原子等于 desktopIcon（kfm root.cpp 建桌面
    // │        窗口时即打此标记）。getDecoration 对未标记窗口会写回
    // │        normalDecoration 默认值，不影响已管理窗口的装饰
    if (w == winId() || (taskbar_frame && w == taskbar_frame->winId()))
	return;
    /* ② kfm 桌面图标窗口：kfm 侧已在 show() 前写 desktopIcon|noFocus 装饰
     *    属性，kwm 据此主动对模块隐藏（hidden_for_modules）——此处按
     *    desktopIcon 位再拦一道，纯防御（活体实验：kwm 机制已足够） */
    if (KWM::getDecoration(w) & KWM::desktopIcon)
	return;

    if (w == ignore_this_dialog ) {
	ignore_this_dialog = None;
	return;
    }
    else {
	//compatibility: ignore transient windows
	Window trans = None;
	if (XGetTransientForHint(qt_xdisplay(), w, &trans)){
	    if (trans != None && trans != qt_xrootwin())
		return;
	}
    }

//     // ignore dialog windows
//     XWMHints *hints = XGetWMHints(qt_xdisplay(), w);
//     if (hints && (hints->flags & WindowGroupHint) ) {
// 	if (hints->window_group != None && hints->window_group != w)
// 	    return;
//     }
//   }

  int nr = numberOfTaskbarRows();

  myTaskButton* b = new myTaskButton(taskbar);
  b->win = w;
  taskbar_buttons.append(b);

  // calculate a *unique* id.
  int id = 1;
  while (taskbar->find(id))
    id++;
  taskbar->insert(b, id);

  QPixmap pm = KWM::miniIcon(w, 16, 16);
  if (!pm.isNull())
    b->setPixmap(pm);
  else
     b->setPixmap(defaultPixmap);

  QString t = KWM::titleWithState(w);
  b->setText(t);

  // swallowing?
  int i,bi;
  bool found = false;
  QRegExp r;
  for (bi=0; bi<nbuttons && !found; bi++){
    if (!entries[bi].swallow.isEmpty()  && !entries[bi].swallowed){
      r = entries[bi].swallow;
      found = r.match(t) != -1;
    }
  }
  if (found){
    bi--;
    for (i=0; i<nbuttons && entries[i].swallowed != w;i++);
    if (i == nbuttons){
      entries[bi].button->setText("");
      entries[bi].swallowed = w;
      KWM::prepareForSwallowing(w);
      XSetWindowBackground(qt_xdisplay(),
			   w,
			   entries[bi].button->backgroundColor().pixel());
      XReparentWindow(qt_xdisplay(), w,
 		      entries[bi].button->winId(), 3, 3);
      XSelectInput(qt_xdisplay(), w, EnterWindowMask | LeaveWindowMask);
      XResizeWindow(qt_xdisplay(), w,
		    entries[bi].button->width()-6,
		    entries[bi].button->height()-6);
      XMapWindow(qt_xdisplay(),w);


      // install a passive grab on this button to ensure that
      // kpanel recieves the button events.

      // Exception: do not install a passive grab for the left mouse
      // button if there is no Exec property in the kdelnk file.
      KSimpleConfig pConfig(entries[bi].pmi->getFullPathName(),true);
      pConfig.setGroup("KDE Desktop Entry");
      QString aString = pConfig.readEntry("Exec", "");
      if (aString.isEmpty()){
	printf("passive grab ohne LMB!\n");
	XGrabButton(qt_xdisplay(),
		    Button2,
		    AnyModifier, w, True,
		    ButtonPressMask,
		    GrabModeSync, GrabModeAsync, None, None);
	XGrabButton(qt_xdisplay(),
		    Button3,
		    AnyModifier, w, True,
		    ButtonPressMask,
		    GrabModeSync, GrabModeAsync, None, None);
      }
      else
	XGrabButton(qt_xdisplay(), AnyButton, AnyModifier, w, True,
		    ButtonPressMask,
		    GrabModeSync, GrabModeAsync, None, None);

      entries[bi].button->swallowed_window = w;
    }
  }

  b->virtual_desktop = KWM::desktop(w);

  /* ┌─ [KDE1 Revival 2026] 主面板任务条：同一个窗口在主面板里再建一个镜像按钮
  // │  What : 开关 ShowTasksInPanel 打开时，新建 myTaskButton 挂在主面板（this）上，与独立任务栏的 b 互指为
  // │        k1_peer；图标、标题、所属桌面与 b 相同；左键/右键行为经 ptaskClicked/ptaskPressed 走同一套处理
  // │  Why  : 用户要在主面板里直接看到运行中的任务（见 kpanel.h 成员处的说明）；按钮直连信号而不经
  // │        QButtonGroup——QButtonGroup 在 TQt3 里是可见的 QFrame，做一个覆盖面板一段的容器会挡住
  // │        面板的拖放区与子窗口叠放；直连后槽里用 sender() 取按钮即可
  // │  When : windowAdd（kwm 的 windowAdd 信号 / 启动期扫描），仅当开关打开
  // │  How  : 伪代码：pb = new myTaskButton(this) → win/桌面/图标/标题 同 b → 互指 k1_peer → 直连 clicked/pressed
  // │        → 追加进 ptask_buttons → 挂 _KDE1_PANEL_TASK 属性（值 = 任务窗口 id，供测试经 xprop 定位）
  // │        → 排布在下方 layoutTaskbar 之后的 layoutPanelTasks 里做 */
  if (ptasks_enabled){
    myTaskButton* pb = new myTaskButton(this);
    pb->win = w;
    pb->virtual_desktop = b->virtual_desktop;
    if (b->pixmap())
      pb->setPixmap(*(b->pixmap()));
    pb->setText(t);
    b->k1_peer = pb;
    pb->k1_peer = b;
    connect(pb, SIGNAL(clicked()), this, SLOT(ptaskClicked()));
    connect(pb, SIGNAL(pressed()), this, SLOT(ptaskPressed()));
    ptask_buttons.append(pb);
    {
      Atom k1_task_atom = XInternAtom(tqt_xdisplay(), "_KDE1_PANEL_TASK", False);
      char k1_buf[32];
      snprintf(k1_buf, sizeof k1_buf, "%lu", (unsigned long) w);
      XChangeProperty(tqt_xdisplay(), pb->winId(), k1_task_atom, XA_STRING, 8, PropModeReplace,
                      (const unsigned char *) k1_buf, strlen(k1_buf));
    }
  }

  layoutTaskbar();
  layoutPanelTasks();   /* [KDE1 Revival 2026] */
  if (nr != numberOfTaskbarRows()) {
    doGeometry();
    syncWindowRegions();
  }
}

void kPanel::windowRemove(Window w){
  int nr = numberOfTaskbarRows();
  myTaskButton* b = taskButtonFromWindow(w);
  if (!b)
    return;
  taskbar_buttons.removeRef(b);
  taskbar->remove(b);
  removePanelTask(b);    /* [KDE1 Revival 2026] 主面板里的镜像按钮同步消失 */
  delete b;
  layoutTaskbar();
  layoutPanelTasks();    /* [KDE1 Revival 2026] */
  if (nr != numberOfTaskbarRows()) {
    doGeometry();
    syncWindowRegions();
  }
}
void kPanel::windowChange(Window w){
  myTaskButton* b = taskButtonFromWindow(w);
  if (!b)
    return;
  b->setText(KWM::titleWithState(w));
  int d = KWM::desktop(w);
  if (d != b->virtual_desktop){
    b->virtual_desktop = d;
    layoutTaskbar();
  }
  /* [KDE1 Revival 2026] 主面板里的镜像按钮同步标题/桌面；标题变了自然宽度也变，重排 */
  if (b->k1_peer){
    b->k1_peer->setText(KWM::titleWithState(w));
    b->k1_peer->virtual_desktop = d;
  }
  layoutPanelTasks();
}
void kPanel::windowActivate(Window w){
  myTaskButton* b = taskButtonFromWindow(w);
  if (!b) {
      myTaskButton::setNoActive();   /* [KDE1 Revival 2026] 连带主面板里的镜像一起退出活动态（见 myTaskButton::setActive） */
    return;
  }
  b->setActive();
}

void kPanel::windowIconChanged(Window w){
  myTaskButton* b = taskButtonFromWindow(w);
  if (!b)
    return;
  QPixmap pm = KWM::miniIcon(w, 16, 16);
  if (!pm.isNull()){
    b->setPixmap(pm);
    if (b->k1_peer)          /* [KDE1 Revival 2026] 镜像按钮同步图标 */
      b->k1_peer->setPixmap(pm);
  }
}

void kPanel::windowRaise(Window /* w */){
  if (panel_button_frame_standalone->isVisible())
    panel_button_frame_standalone->raise();
  if (panel_button_frame_standalone2->isVisible())
    panel_button_frame_standalone2->raise();


//   Window* new_stack = new Window[2];
//   new_stack[0] = winId();
//   new_stack[1] = taskbar_frame->winId();
//   XRaiseWindow(qt_xdisplay(), new_stack[0]);
//   XRestackWindows(qt_xdisplay(), new_stack, 2);
//   delete [] new_stack;
}


/* ┌─ What : 面板右侧区段（隐藏手柄 / 时钟 / 托盘）的唯一布局公式
// │  Why  : 原先这三件的几何写死在构造器里（托盘宽 2*box_width-6 ≈ 84 像素，只放得下 3 个图标），
// │        doGeometry 从不重算，分辨率热变更后右侧区段停在旧位置；两处公式迟早漂移。
// │        现在收敛成一个函数，构造器与 doGeometry 都调它。
// │  Who  : kPanel 构造器、kPanel::doGeometry
// │  When : 构造期一次；之后每次 doGeometry（show、桌面切换、调色板变化、分辨率变化…）
// │  Where: 面板自身坐标系；锚点存进 trayEdgeRight、trayEdgeBottom、trayX、trayY、trayCross、trayMaxExtent 供 layoutDockArea 用
// │  How  : 伪代码——
// │          屏幕真值 w,h（XGetGeometry，不用 desktop() 缓存）
// │          水平：手柄贴右上角；时钟贴手柄左侧 5px（DateVisible=false 则挪出屏外、宽 1）；
// │                托盘右缘 = 时钟左缘 - 4（无时钟则手柄左缘 - 4）
// │          竖直：手柄贴左下角；时钟贴手柄上方；托盘下缘 = 时钟上缘 - 4
// │          托盘主轴上限 = 面板主轴 × 40%
// │          告知 SNITray 面板朝向（标签文字方向 / 溢出面板弹出方向）→ layoutDockArea */
void kPanel::layoutRightSection(){
  int w, h;
  kpanel_screen_size( &w, &h );
  trayMaxExtent = (orientation == horizontal ? w : h) * 40 / 100;
  if (orientation == horizontal){
    panel_button2->setGeometry(w - 12, 0, 12, box_height + 2*margin);
    if (dateVisible)
      label_date->setGeometry(w - margin - label_date->width() - 5 - panel_button2->width(),
                              3,
                              label_date->width(),
                              box_height + 2*margin - 6);
    else
      label_date->setGeometry(w, 3, 1, box_height + 2*margin - 6);
    label_date->setAlignment( AlignRight | AlignVCenter );
    trayEdgeRight = dateVisible ? label_date->x() - 4 : panel_button2->x() - 4;
    trayX = trayEdgeRight;      /* 水平面板不用 x 起点，右缘定位 */
    trayY = 3;
    trayCross = box_height + 2*margin - 6;
  } else {
    panel_button2->setGeometry(0, h - 12, box_width + 2*margin, 12);
    if (dateVisible)
      label_date->setGeometry(3,
                              h - margin - 2*label_date->height() - 5 - panel_button2->height(),
                              box_width + 2*margin - 6,
                              2*label_date->height());
    else
      label_date->setGeometry(3, h, box_width + 2*margin - 6, 1);
    label_date->setAlignment( AlignHCenter | AlignBottom );
    trayEdgeBottom = dateVisible ? label_date->y() - 4 : panel_button2->y() - 4;
    trayX = 3;
    trayCross = box_width + 2*margin - 6;
  }
  if (the_snitray)
    the_snitray->setPanelLayout(orientation == horizontal, position == bottom_right);
  layoutDockArea();
}

/* 已停靠的托盘客户（XEmbed / KWM_DOCKWINDOW）？DestroyNotify 回收时用，避免无关窗口销毁触发重排 */
bool kPanel::isTrayClient(Window w){
  if (w == None) return false;
  for (Window *pw = kwmmapp->dock_windows.first(); pw; pw = kwmmapp->dock_windows.next())
    if (*pw == w) return true;
  for (Window *pw = dock_windows.first(); pw; pw = dock_windows.next())
    if (*pw == w) return true;
  return false;
}

/* ┌─ What : 托盘区（dock_area）的尺寸与条目摆放：宽度随图标数量变化，放不下先进溢出按钮
// │  Why  : 任务要求「托盘可显示的图标数量不再受固定宽度限制」且「任何图标都不得静默丢失」；
// │        原实现 dock_area 宽度写死 2*box_width-6（≈84 像素，只放得下 3 个图标），SNI 窗口
// │        从不参与 XMoveResizeWindow 全部堆在 (0,0)
// │  Who  : layoutRightSection（构造器/doGeometry）、dockClientsChanged、dockWindowAdd/Remove、embedTrayClient
// │  When : 任何影响托盘内容或面板几何的时刻
// │  Where: dock_area（QFrame，XEmbed 客户窗口 reparent 进它，SNI 条目是它的 TQt 子控件）
// │  How  : 伪代码——
// │          1. 合并两套客户：① kwmmapp->dock_windows（XEmbed/KWM_DOCKWINDOW 的 X 窗口，始终可见、
// │             排在前面）② the_snitray 里非 Passive 的条目（按注册顺序，排在后面）
// │          2. 没有客户 → 整块 hide
// │          3. 格子 24 像素：总长（含 2 像素边）超过 40% 上限 → 格子缩到 16 再算
// │          4. 仍超 → 贪心：按顺序放 SNI 条目，直到再放一个（连同溢出按钮）就超出；
// │             剩余条目标记 overflowed（进溢出按钮），溢出按钮占一格排在末尾
// │          5. dock_area 右缘（竖面板为下缘）锚在 trayEdge*，格子沿主轴从 1 像素起依次排开，
// │             cross 轴居中；XEmbed 窗口 XMoveResizeWindow，SNI 控件 setGeometry+show */
void kPanel::layoutDockArea(){
  if (the_snitray)
    the_snitray->closeOverflow();   /* 内容变了，开着的溢出面板作废 */

  int xemb = kwmmapp->dock_windows.count();
  int sniShown = 0;
  if (the_snitray)
    for (SNIClient *c = the_snitray->clients.first(); c; c = the_snitray->clients.next())
      if (the_snitray->itemShown(c)) sniShown++;

  /* 先把 SNI 控件全部藏起来，下面按新布局重新 show（hide 不会触发 DBus） */
  if (the_snitray)
    for (SNIClient *c = the_snitray->clients.first(); c; c = the_snitray->clients.next()){
      c->overflowed = false;
      if (c->widget) c->widget->hide();
    }

  if (xemb + sniShown == 0){
    dock_area->hide();
    if (the_snitray) the_snitray->overflowButton()->hide();
    layoutPanelTasks();   /* [KDE1 Revival 2026] 右侧区段变了，主面板任务条跟着重排（它的右缘锚在托盘左缘） */
    return;
  }

  /* 给定格子尺寸时全部客户的主轴总长（含 2 像素边） */
  struct SNIExtentSum {
    static int sni(SNITray *t, int cell){
      int s = 0;
      for (SNIClient *c = t->clients.first(); c; c = t->clients.next())
        if (t->itemShown(c)) s += t->itemExtent(c, cell);
      return s;
    }
  };
  int cell = 24;
  int need = 2 + xemb * cell + (the_snitray ? SNIExtentSum::sni(the_snitray, cell) : 0);
  if (need > trayMaxExtent){
    cell = 16;
    need = 2 + xemb * cell + (the_snitray ? SNIExtentSum::sni(the_snitray, cell) : 0);
  }
  if (the_snitray)
    the_snitray->setCellSize(cell);

  int visibleSni = sniShown;
  bool overflow = false;
  if (need > trayMaxExtent && the_snitray){
    /* 贪心装填：溢出按钮自己也要占一格 */
    int acc = 2 + xemb * cell;
    int i = 0;
    visibleSni = 0;
    for (SNIClient *c = the_snitray->clients.first(); c; c = the_snitray->clients.next()){
      if (!the_snitray->itemShown(c)) continue;
      int ext = the_snitray->itemExtent(c, cell);
      bool more = (i + 1 < sniShown);
      if (acc + ext + (more ? cell : 0) > trayMaxExtent) break;
      acc += ext;
      visibleSni++;
      i++;
    }
    if (visibleSni == 0 && xemb == 0 && sniShown > 0){
      /* 极窄屏：至少显示一个，其余全进溢出 */
      for (SNIClient *c = the_snitray->clients.first(); c; c = the_snitray->clients.next())
        if (the_snitray->itemShown(c)) { acc += the_snitray->itemExtent(c, cell); break; }
      visibleSni = 1;
    }
    overflow = (visibleSni < sniShown);
    need = acc + (overflow ? cell : 0);
  }

  bool horiz = (orientation == horizontal);
  int frameW, frameH;
  if (horiz){
    frameW = need;
    frameH = trayCross;
    dock_area->setGeometry(trayEdgeRight - frameW, trayY, frameW, frameH);
  } else {
    frameW = trayCross;
    frameH = need;
    dock_area->setGeometry(trayX, trayEdgeBottom - frameH, frameW, frameH);
  }

  int pos = 1;
  for (Window *w = kwmmapp->dock_windows.first(); w; w = kwmmapp->dock_windows.next()){
    if (horiz) XMoveResizeWindow(qt_xdisplay(), *w, pos, (frameH - cell)/2, cell, cell);
    else       XMoveResizeWindow(qt_xdisplay(), *w, (frameW - cell)/2, pos, cell, cell);
    pos += cell;
  }
  if (the_snitray){
    int k = 0;
    for (SNIClient *c = the_snitray->clients.first(); c; c = the_snitray->clients.next()){
      if (!c->widget || !the_snitray->itemShown(c)) continue;   /* Passive：隐藏、不占位 */
      if (k < visibleSni){
        int ext = the_snitray->itemExtent(c, cell);
        if (horiz) c->widget->setGeometry(pos, (frameH - cell)/2, ext, cell);
        else       c->widget->setGeometry((frameW - cell)/2, pos, cell, cell);
        c->widget->show();
        pos += ext;
      } else {
        c->overflowed = true;
      }
      k++;
    }
    TQWidget *ob = the_snitray->overflowButton();
    if (overflow){
      if (horiz) ob->setGeometry(pos, (frameH - cell)/2, cell, cell);
      else       ob->setGeometry((frameW - cell)/2, pos, cell, cell);
      ob->show();
    } else {
      ob->hide();
    }
  }
  dock_area->show();
  /* [KDE1 Revival 2026] 托盘几何已定：主面板任务条的右缘锚在托盘左缘（无托盘则锚在时钟/手柄），
     所以凡是托盘重排（layoutRightSection / 停靠增删 / SNI 条目变化）之后都要重排任务条 */
  layoutPanelTasks();
}

void kPanel::dockWindowAdd(Window w){
  /* [KDE1 Revival 2026] 幂等守卫：kwm 对已嵌入的 XEmbed 客户会随其
     mapRequest 反复广播 dockwin_add——再次 reparent/map 会与 kwm 的
     withdraw 形成嵌入↔撤管死循环（实测 Reparent/Map/Unmap 无限交替）。
     清单里已有则只重排布局。 */
  for (Window *pw = dock_windows.first(); pw; pw = dock_windows.next())
    if (*pw == w) { layoutDockArea(); return; }

  /* 同时 select ButtonPress：kpanel 得到 dock 图标上右键的副本事件
     （原窗口应用照常收到），用于提供“退出应用”菜单 */
  Window *dw = new Window;
  *dw = w;
  dock_windows.append(dw);
  XSelectInput(qt_xdisplay(), w, ButtonPressMask | ButtonReleaseMask |
                               StructureNotifyMask);
  XReparentWindow(qt_xdisplay(), w, dock_area->winId(), 0, 0);
  XMapWindow(qt_xdisplay(), w);
  layoutDockArea();
}
void kPanel::dockWindowRemove(Window w){
  /* [KDE1 Revival 2026] 从两份清单摘除（w==None 表示全清） */
  if (w == None) {
    dock_windows.clear();
    kwmmapp->dock_windows.clear();
  } else {
    for (Window *pw = dock_windows.first(); pw; pw = dock_windows.next())
      if (*pw == w) { dock_windows.remove(); break; }
    for (Window *pw = kwmmapp->dock_windows.first(); pw; pw = kwmmapp->dock_windows.next())
      if (*pw == w) { kwmmapp->dock_windows.remove(); break; }
  }
  layoutDockArea();
}

// 定位全局坐标命中的 dock 窗口（None = 未命中）
Window kPanel::dockWindowAt(const QPoint &globalPos){
  for (Window *pw = dock_windows.first(); pw; pw = dock_windows.next()){
    XWindowAttributes attr;
    if (XGetWindowAttributes(qt_xdisplay(), *pw, &attr) == 0)
      continue;
    if (attr.map_state != IsViewable)
      continue;
    int wx = attr.x + attr.border_width, wy = attr.y + attr.border_width;
    // attr.x/y 是相对父窗（dock_area）的；dock_area 自身在屏幕上的原点：
    Window root, parent, *children = 0;
    unsigned int nchild;
    if (XQueryTree(qt_xdisplay(), *pw, &root, &parent, &children, &nchild)) {
      Window pp = parent;
      XWindowAttributes pattr;
      /* 沿父链只上溯一层（dock_area 直挂面板），用 dock_area 的 mapToGlobal */
      if (XGetWindowAttributes(qt_xdisplay(), pp, &pattr) && pp == dock_area->winId()){
        QPoint gp = dock_area->mapToGlobal(QPoint(wx, wy));
        if (children) XFree(children);
        if (globalPos.x() >= gp.x() && globalPos.x() < gp.x() + attr.width &&
            globalPos.y() >= gp.y() && globalPos.y() < gp.y() + attr.height)
          return *pw;
        continue;
      }
      if (children) XFree(children);
    }
  }
  return None;
}

// dock 图标右键菜单：退出应用（XKillClient 终止其 X 连接 = 退出进程）
void kPanel::dockAppContextMenu(Window w){
  QPopupMenu *p = new QPopupMenu();
  p->insertItem(klocale->translate("Quit application"), w);
  int id = p->exec(QCursor::pos());
  if (id != -1)
    XKillClient(qt_xdisplay(), (XID) id);
  delete p;
}

// [KDE1 Revival 2026] SNI 客户数量变化 → 与 XEmbed 路径共用布局
void kPanel::dockClientsChanged(){
  layoutDockArea();
}

// QTimer::singleShot(0) 转移入口：X 事件过滤器不能直接弹 Qt 菜单
void kPanel::dockAppContextMenuSlot(){
  if (pendingDockContextWindow != None)
    dockAppContextMenu(pendingDockContextWindow);
}

// ┌─ [KDE1 Revival 2026] XEmbed 系统托盘 manager ─────────────────────
// │  What : 实现 freedesktop 系统托盘协议的 manager 角色
// │  Why  : fcitx5/钉钉等现代程序以 _NET_SYSTEM_TRAY 协议找指示栏；
// │         1999 kpanel 只支持自家 KWM_DOCKWINDOW 原子，现代图标无处
// │         停靠（指示栏为空）
// │  How  : ① dock_area 的 winId 作 selection owner 窗，acquire
// │        _NET_SYSTEM_TRAY_S<screen>，并向 root 广播 ICCCM MANAGER
// │        消息宣布 manager 上线；② 客户端回发 SYSTEM_TRAY_REQUEST_DOCK
// │        （由 MyApp::x11EventFilter 转 embedTrayClient）；③ 嵌入即
// │        reparent 到 dock_area + 发 XEMBED_EMBEDDED_NOTIFY；④ 客户端
// │        退出经 DestroyNotify 由 dockWindowRemove 回收。
void kPanel::setupSystemTray(){
  char selname[64];
  snprintf(selname, sizeof(selname), "_NET_SYSTEM_TRAY_S%d",
           qt_xscreen());
  Atom sel = XInternAtom(qt_xdisplay(), selname, False);
  tray_opcode_atom = XInternAtom(qt_xdisplay(), "_NET_SYSTEM_TRAY_OPCODE", False);
  xembed_atom      = XInternAtom(qt_xdisplay(), "_XEMBED", False);
  manager_atom     = XInternAtom(qt_xdisplay(), "MANAGER", False);

  tray_manager_window = dock_area->winId();
  XSetSelectionOwner(qt_xdisplay(), sel, tray_manager_window, CurrentTime);
  if (XGetSelectionOwner(qt_xdisplay(), sel) != tray_manager_window){
      tqWarning("kpanel: acquire system tray selection failed");
      return;
  }

  /* 广播 MANAGER（ICCCM 2.8）：告知全 X 客户端 manager 就绪 */
  XEvent ev;
  memset(&ev, 0, sizeof(ev));
  ev.xclient.type = ClientMessage;
  ev.xclient.window = qt_xrootwin();
  ev.xclient.message_type = manager_atom;
  ev.xclient.format = 32;
  ev.xclient.data.l[0] = CurrentTime;
  ev.xclient.data.l[1] = sel;
  ev.xclient.data.l[2] = tray_manager_window;
  XSendEvent(qt_xdisplay(), qt_xrootwin(), False,
             StructureNotifyMask | SubstructureRedirectMask, &ev);
  XSelectInput(qt_xdisplay(), dock_area->winId(),
               SubstructureNotifyMask); /* 客户端退出回收 */

  /* 监听 opcode 原子的 ClientMessage：KWMModuleApplication 的
     x11EventFilter 只分发 KWM 原子，这里由 MyApp 前置转发 */

  tqWarning("kpanel: system tray manager online (%s)", selname);
}

// 客户端停靠申请落地：reparent 到 dock_area + XEMBED_EMBEDDED_NOTIFY
void kPanel::embedTrayClient(Window client){
  /* [KDE1 Revival 2026] 幂等守卫：重复的停靠申请只处理一次（实测同一
     窗口的申请会反复到达，重复 embed 会与 kwm 的管理形成循环） */
  for (Window *pw = dock_windows.first(); pw; pw = dock_windows.next())
    if (*pw == client) { layoutDockArea(); return; }
  /* 同时登记进 kwmmapp 的老协议清单：layoutDockArea 数的是那份 */
  Window *dw0 = new Window;
  *dw0 = client;
  kwmmapp->dock_windows.append(dw0);
  /* [KDE1 Revival 2026] 嵌入记录进 dock 清单（右键退出/布局共用；
     上方 kwmmapp 老协议清单已登记，两清单在 dockWindowRemove 成对摘除） */
  Window *dw = new Window;
  *dw = client;
  dock_windows.append(dw);
  XSelectInput(qt_xdisplay(), client, ButtonPressMask | ButtonReleaseMask |
                               StructureNotifyMask | PropertyChangeMask);

  /* [KDE1 Revival 2026] 关键时序：客户端多在 root 上自行 map，kwm 会先
     按普通窗口加框管理；再 reparent 进面板后 kwm 的重配置又把它抢回
     框架（实测窗口落在 BORDER=4/TITLEBAR=24 的 kwm 框架内）。设
     KWM_DOCKWINDOW 属性后 kwm 的 mapRequest 对此窗口直接放行不管理；
     已被管理的先 unmap 触发 kwm 放弃，再进面板。 */
  /* [KDE1 Revival 2026] 走 kwm 的标准吞窗流程：先声明 dock 属性（kwm 从此
     不再管理此窗的 mapRequest），再 XWithdrawWindow 触发 kwm 的干净移除
     （与 kcontrol/KSwallowWidget 同款，KWM::prepareForSwallowing 内部等待
     WithdrawnState）。不可用 XUnmapWindow——synthetic Unmap 会喂进 kwm 的
     withdraw→hide→再管理循环（实测 Reparent/Map/Unmap 无限交替）。 */
  /* [KDE1 Revival 2026] 更正：下方不再调用 KWM::prepareForSwallowing，改为本地有界等待
     （同一语义：XWithdrawWindow 后等 WithdrawnState，但至多 500ms），理由见该处注释 */
  KWM::setDockWindow(client);
  /* [KDE1 Revival 2026] 原来直接调 KWM::prepareForSwallowing——它是无界忙等
     （while (getWindowState(w) != WithdrawnState)，每轮一次 X 往返），本函数又跑在
     x11EventFilter 栈内：kwm 一旦迟迟不处理 withdraw，kpanel 整个界面线程就卡死在这里。
     现改为同一语义的有界等待：XWithdrawWindow 后至多等 500ms（1ms 一轮），超时记警告、
     照常嵌入——后面的 reparent 本来就会把窗口从 kwm 手里拿走。非 kwm 管理的窗口没有
     WM_STATE，getWindowState 直接返回 WithdrawnState，一轮即过。 */
  {
    XWithdrawWindow(qt_xdisplay(), client, qt_xscreen());
    struct timeval tv0;
    gettimeofday(&tv0, 0);
    while (KWM::getWindowState(client) != WithdrawnState){
      struct timeval tv;
      gettimeofday(&tv, 0);
      long ms = (tv.tv_sec - tv0.tv_sec) * 1000 + (tv.tv_usec - tv0.tv_usec) / 1000;
      if (ms >= 500){
        tqWarning("kpanel: tray client 0x%lx did not reach WithdrawnState within 500ms; embedding anyway",
                 (unsigned long) client);
        break;
      }
      usleep(1000);
    }
  }
  XReparentWindow(qt_xdisplay(), client, dock_area->winId(), 0, 0);
  XResizeWindow(qt_xdisplay(), client, 24, 24);
  XMapRaised(qt_xdisplay(), client);

  /* XEmbed 规范：宿主 map 客户端时须置位其 _XEMBED_INFO 属性的
     XEMBED_MAPPED 标志（位 0），客户端据此确认已被宿主接管 */
  {
      Atom xembed_info = XInternAtom(qt_xdisplay(), "_XEMBED_INFO", False);
      Atom rtype;
      int rfmt;
      unsigned long n, extra;
      unsigned char *prop = 0;
      if (XGetWindowProperty(qt_xdisplay(), client, xembed_info, 0, 2, False,
                             AnyPropertyType, &rtype, &rfmt, &n, &extra, &prop) == Success
          && prop && n >= 2){
          unsigned long info[2];
          info[0] = ((unsigned long *) prop)[0]; /* version */
          info[1] = ((unsigned long *) prop)[1] | 1; /* flags |= XEMBED_MAPPED */
          /* [KDE1 Revival 2026] 读请求改 AnyPropertyType（GTK/Electron 把
           * 属性类型写成 _XEMBED_INFO 原子而非 XA_CARDINAL，按 CARDINAL
           * 请求恒读空）；写回沿用原子类型，与规范一致 */
          XChangeProperty(qt_xdisplay(), client, xembed_info, xembed_info, 32,
                          PropModeReplace, (unsigned char *) info, 2);
          XFree(prop);
      } else if (prop)
          XFree(prop);
  }

  /* XEmbed 协议握手：告知客户端新宿主 */
  XEvent ev;
  memset(&ev, 0, sizeof(ev));
  ev.xclient.type = ClientMessage;
  ev.xclient.window = client;
  ev.xclient.message_type = xembed_atom;
  ev.xclient.format = 32;
  ev.xclient.data.l[0] = CurrentTime;
  ev.xclient.data.l[1] = 0; /* XEMBED_EMBEDDED_NOTIFY */
  ev.xclient.data.l[2] = dock_area->winId();
  ev.xclient.data.l[3] = 0; /* protocol version */
  XSendEvent(qt_xdisplay(), client, False, NoEventMask, &ev);

  layoutDockArea();
  tqWarning("kpanel: tray client 0x%lx embedded", (unsigned long) client);
}

// void kPanel::playSound(QString e){
//   QDateTime d = QDateTime::currentDateTime();
//   printf("sound event: %s (%.2d:%.2d:%.2d)\n",
// 	 e.data(),
// 	 d.time().hour(),
// 	 d.time().minute(),
// 	 d.time().second()
// 	 );
// }



myTaskButton* kPanel::taskButtonFromWindow(Window w){
  myTaskButton* b;
  for (b=taskbar_buttons.first(); b; b = taskbar_buttons.next()){
    if (b->win == w)
      return b;
  }
  return 0;
}


void kPanel::kwmDesktopChange(int nd){
  int i;

  if ( edit_button != 0)
    restore_editbutton( False );

  currentDesktop = k1_desktop_slot(nd);	/* [KDE1 Revival 2026] 夹进 [1, K1_MAX_DESKTOPS]：下方按桌面号写 doGeometry_called[]，原 8+1 项的数组在桌面多于 8 个时会越界 */
  QPushButton* b;
  for (i=0; (b=(QPushButton*)desktopbar->find(i))!=0; i++){
    if ((i+1==currentDesktop && !b->isOn())
	||
	(i+1!=currentDesktop && b->isOn()))
      b->toggle();
  }

  if (panelHidden[currentDesktop]){
      if (panelHiddenLeft[currentDesktop])
	  hidePanelLeft();
      else
	  hidePanelRight();
  }
  else
    showPanel();

  if( !doGeometry_called[currentDesktop] )
  {
      doGeometry();
      doGeometry_called[currentDesktop]=true;
  }
}

void kPanel::kwmDesktopNameChange(int d, QString name){
  QPushButton* b = (QPushButton*)desktopbar->find(d-1);
  if (b){
    set_button_text(b, name);
  }
}

void kPanel::kwmDesktopNumberChange(int n){
  if (n != number_of_desktops)
    restart();
}

void kPanel::kwmCommandReceived(QString com){
  if (com == "kpanel:restart"){
    restart();
  }

  if (com == "kpanel:hide")
    hidePanelLeft ();
  if (com == "kpanel:show")
    showPanelFromLeft ();
  if (com == "kpanel:system") {
      if (!in_animation)
	  showSystem ();
  }

  if (com.left(11) == "kpanel:icon"){
    if (com.mid(12, 1) != ":")
      return;
    int in = 0;
    if (com.mid(11,1) == "2") in =  1;
    if (com.mid(11,1) == "3") in =  2;
    if (com.mid(11,1) == "4") in =  3;
    // search for the identity
    QString identity = com.right(com.length() - 13);
    int i;
    for (i=0; i<nbuttons;i++){
      if (entries[i].identity == identity){
	if (entries[i].icon[in])
	  entries[i].button->setPixmap(*(entries[i].icon[in]));
      }
    }
  }

  // Command from krootwm: open GO-menu, Syntax: "kpanel:goxxxxyyyy"
  if (com.length()== 17 && com.left(9) == "kpanel:go"){
    QPoint pos(com.mid( 9, 4).toInt(), com.mid(13, 4).toInt());
    if (kmenu){
      /* [KDE1 Revival 2026] 原 Qt1 hack（popup + 手动 XGrabPointer，
       * 注释自述绕过 qt-1.33 bug）在 TQt3 下菜单无法关闭：popup() 的
       * 抓取/关闭机制被外部 grab 干扰。改用 exec(QPoint) 正规模态
       * 弹窗（同 show_popup 的修复），外部点击/Escape 正常关闭。 */
      kmenu->exec( pos );
    }

  }

}





bool kPanel::eventFilter(QObject *ob, QEvent *ev){
  // --sven: kdisknav button start --
  if (ob == kdisknav && ev->type() == Event_MouseButtonRelease) {
    bool doIt = false;

    if (miniPanelHidden) {
      for (int i=0 ; i<nbuttons && !doIt; i++)
	// is this our button?
	if (entries[i].popup == kdisknav &&
	    QApplication::widgetAt(((QMouseEvent *) ev)->globalPos(), true)
	    == entries[i].button)
	  doIt = true;;
    }
    else if (QApplication::widgetAt(((QMouseEvent *) ev)->globalPos(), true)
	    == miniDiskNav)
      doIt = true;

    if (doIt) {
      kdisknav->setActiveItem(0); // set first active
      return true;  // ignore release
    }
  }
  // --sven: kdisknav button end --

  switch (ev->type()){

  case Event_KeyPress:

    // people requested for this. I do not understand why (Matthias)
    tipSleepTimerDone();
    menu_tool_tips_disabled = true;

    // my preferred way:
//     if (info_label->isVisible())
//       info_label->hide();
//     tipTimer->stop();

    if ( edit_button != 0 && ((QKeyEvent*)ev)->key() == Key_Escape ) {
      restore_editbutton( false );
      return true;
    };
    if ( edit_button != 0 && (((QKeyEvent*)ev)->key() == Key_Return ||
				 ((QKeyEvent*)ev)->key() == Key_Enter)  ) {
      restore_editbutton( true );
      return true;
    };
    break;

  case Event_MouseButtonPress: case Event_MouseButtonDblClick: {


    if (info_label->isVisible())
      info_label->hide();
    tipTimer->stop();

    if ( ob == panel_button || QString("myTaskButton") == ob->className())
      break;
    QMouseEvent* mev = (QMouseEvent*)ev;

    if (ob == edit_button){
      if (!edit_button->rect().contains(mev->pos())){
	restore_editbutton(false);
	return true;
      }
      break;
    }



    if (ob->isWidgetType() && ((QWidget*)ob)->isPopup()){
      if (mev->button() == RightButton && ob != popup_item
	  && ob != windowlist
	  && ob != taskbarPopup){
	info_label_is_sleeping = false;
	tipTimer->start(0, true);
      }
      else {
	tipTimer->stop();
      }
      break;
    }

    if (mev->button()==MidButton){
      if (ob->isWidgetType() && !((QWidget*)ob)->isPopup()){
	moving_button = (QWidget*)ob;
	moving_button_offset = moving_button->mapToGlobal(mev->pos());
	if (moving_button->parentWidget() == desktopbar ||
	    moving_button->parentWidget() == control_group)
	  moving_button = control_group;
	if (moving_button == panel_button_standalone)
	  moving_button = panel_button_frame_standalone;
	if (moving_button == panel_button_standalone2)
	  moving_button = panel_button_frame_standalone2;
	
	position_of_new_item = moving_button->pos();
	moving_button_offset = moving_button->mapFromGlobal(moving_button_offset);
	// minipanel cannot be edited!
	if (moving_button->parentWidget() == miniPanel)
	  moving_button = 0;
      }


      if (moving_button){
	if (moving_button != control_group
	    && moving_button != panel_button_frame_standalone
	    && moving_button != panel_button_frame_standalone2){
 	  ((myPushButton*)moving_button)->flat = False;
 	  moving_button->repaint();
	}
	moving_button->raise();
	moving_button->setCursor(sizeAllCursor);
      }
    }
    if (mev->button() == RightButton && ob->isWidgetType()
	&& !((QWidget*)ob)->isPopup()
	&& QString("myPushButton")!=((QWidget*)ob)->className()){
      QWidget* tmp = (QWidget*)ob;
      moving_button_offset = tmp->mapToGlobal(mev->pos());
	if (tmp->parentWidget() == desktopbar ||
	    tmp->parentWidget() == control_group)
	  tmp = control_group;
	if (tmp == panel_button_standalone)
	  tmp = panel_button_frame_standalone;
	if (tmp == panel_button_standalone2)
	  tmp = panel_button_frame_standalone2;
	
	moving_button_offset = tmp->mapFromGlobal(moving_button_offset);
	// minipanel cannot be edited!
	if (tmp->parentWidget() == miniPanel)
	  tmp = 0;
	if (tmp){
	  popup_item->setItemEnabled(0, true);
	  popup_item->setItemEnabled(1, false);
	  popup_item->setItemEnabled(3, false);
	  if (show_popup(popup_item, tmp) == 0){
	    moving_button = tmp;
	    moving_button->raise();
	    moving_button->setCursor(sizeAllCursor);
	    // the next line _IS_ necessary!
	    XGrabPointer( qt_xdisplay(), moving_button->winId(), false,
			  ButtonPressMask | ButtonReleaseMask |
			  PointerMotionMask | EnterWindowMask | LeaveWindowMask,
			  GrabModeAsync, GrabModeAsync,
			  None, None, CurrentTime );
	  }
	}
    }
  }
  break;


  case Event_MouseButtonRelease: {
    QMouseEvent* mev = (QMouseEvent*)ev;
    tipSleepTimerDone();

    if ( ob == panel_button)
      break;

    // ignore the right button on popups
    // since we use it for tooltips
    if (ob->isWidgetType() && ((QWidget*)ob)->isPopup()
	&& ob != popup_item && ob != windowlist
	&& ob != taskbarPopup
	&& mev->button() == RightButton)
      return true;

    if (moving_button){
      if (moving_button != control_group
	  && moving_button != panel_button_frame_standalone
	  && moving_button != panel_button_frame_standalone2){
 	((myPushButton*)moving_button)->flat = True;
 	moving_button->repaint();
      }
      moving_button->setCursor(arrowCursor);
      XUngrabPointer( qt_xdisplay(),0 );
      // moving_button->releaseMouse();

      if (moving_button != control_group
	  && moving_button != panel_button_frame_standalone
	  && moving_button != panel_button_frame_standalone2)
	check_button_bounds(moving_button);
      else {
	if (orientation == horizontal){
	  bound_top_left = control_group->x();
	  bound_bottom_right = control_group->x() + control_group->width();
	}
	else {
	  bound_top_left = control_group->y();
	  bound_bottom_right = control_group->y() + control_group->height();
	}
	int i;
	for (i=0; i<nbuttons; i++){
	  check_button_bounds(entries[i].button);
	}
      }
      if (moving_button != panel_button_frame_standalone &&
	  moving_button != panel_button_frame_standalone2){
   reflow_buttons(moving_button);
	moving_button = 0;
	reposition();
	writeOutConfiguration();
      }
      else {
	moving_button = 0;
      }
    }
  }
  break;

  case Event_MouseMove:{
    menu_tool_tips_disabled = false;
    QMouseEvent* mev = (QMouseEvent*)ev;

    if (info_label->isVisible()){
      if (info_label->rect().contains(info_label->mapFromGlobal(QCursor::pos()))){
	info_label->hide();
	tipTimer->stop();
      }
    }



    if (ob->isWidgetType() && ((QWidget*)ob)->isPopup()){
      if ((mev->state() & RightButton) == RightButton  && ob != popup_item
	  && ob != windowlist){
	info_label_is_sleeping = false;
      }
    }

    if (moving_button){
      if (moving_button_oldpos == QPoint(0,0)) moving_button_oldpos = QPoint(moving_button->x(),moving_button->y());
      if (moving_button == panel_button_frame_standalone
	  || moving_button == panel_button_frame_standalone2){
	moving_button->move(QCursor::pos() - moving_button_offset);
      }
      else {
	int x = mapFromGlobal(QCursor::pos()).x()
	  - moving_button_offset.x();
	int y = mapFromGlobal(QCursor::pos()).y()
	  - moving_button_offset.y();
	if (orientation == horizontal){
	  if (x<panel_button->x() + panel_button->width())
	    x=panel_button->x() + panel_button->width();
	  if (x + moving_button->width() > width())
	    x = width() - moving_button->width ();
	  y = moving_button->y();
	}
	else {
	  if (y<panel_button->y() + panel_button->height())
	    y=panel_button->y() + panel_button->height();
	  if (y + moving_button->height() > height())
	    y = height() - moving_button->height ();
	  x = moving_button->x();
	}
	moving_button->move(x, y);
      }
    }
  }
  break;
  case Event_Close:
    // this never occurs ?!
    break;
  };
  return false;
}



void kPanel::resizeEvent( QResizeEvent * ){
  //  setGeometry(0,0,QApplication::desktop()->width(), menu->height());

}

void kPanel::enterEvent( QEvent *){
  if (in_animation)
      return;
  hideTimer->start(autoHideDelay, true);

  if (
      (orientation == horizontal && position == top_left &&
      taskbar_frame->autoHidden && taskbar_position == top)
      ||
      (orientation == horizontal && position == bottom_right &&
      taskbar_frame->autoHidden && taskbar_position == bottom)
      ){
    QEvent ev(Event_Enter);
    QApplication::sendEvent(taskbar_frame, &ev);
  }
  if (!autoHidden)
    return;
  /* [KDE1 Revival 2026] 自动隐藏/复位的动画目标坐标改用屏幕真值
     （XGetGeometry，见 kpanel.h kpanel_screen_size）——desktop() 缓存
     在热改分辨率后永不过期，会把面板动画到旧屏幕边缘之外 */
  int anim_screen_w, anim_screen_h;
  kpanel_screen_size( &anim_screen_w, &anim_screen_h );
  if (orientation == horizontal){
    if (position == top_left)
      animateMove (this, 0,0,4*autoHideSpeed);
    else
      animateMove(this, 0, anim_screen_h-height(), -4*autoHideSpeed);
  }
  else {
    if (position == top_left)
      animateMove (this, 0,0, 4*autoHideSpeed);
    else
      animateMove (this, anim_screen_w-width(),0, -4*autoHideSpeed);

  }
  autoHidden = false;
  doGeometry();
  layoutTaskbar();
}
void kPanel::leaveEvent( QEvent * ){
}


void kPanel::hideTimerDone(){
  int bi;
  bool do_hide = true;
  if (!autoHide)
    return;


  // check for popups
  if (!QApplication::activePopupWidget() &&
      !QApplication::widgetAt(QCursor::pos()) &&
      XGrabPointer(qt_xdisplay(), qt_xrootwin(), False,
		   ButtonPressMask | ButtonReleaseMask |
		   PointerMotionMask |
		   EnterWindowMask | LeaveWindowMask,
		   GrabModeAsync, GrabModeAsync, None,
		   None , CurrentTime) == GrabSuccess){
    XUngrabPointer(qt_xdisplay(), CurrentTime);
    XSync(qt_xdisplay(), false);
  }
  else
    do_hide = false;

  do_hide = do_hide && !in_animation;

  for (bi=0; bi<nbuttons; bi++){
    do_hide = do_hide && (entries[bi].button->flat &&
			  !entries[bi].button->isDown());
  }
  do_hide = do_hide && !geometry().contains(QCursor::pos());
  if (!do_hide){
    hideTimer->start(autoHideDelay, true);
  }
  else {
    if (orientation == horizontal){
	if (position == top_left)
	    animateMove (this, x(), y()-height()+4, -autoHideSpeed);
	else
	    animateMove (this, x(), y()+height()-4, autoHideSpeed);
    }
    else {
	if (position == top_left)
	    animateMove (this, x()-width()+4, y(), -autoHideSpeed);
	else
	    animateMove (this, x()+width()-4, y(), autoHideSpeed);
	
    }
    autoHidden = true;
    doGeometry();
    layoutTaskbar();
  }
}

void kPanel::standalonePanelButtonClicked(){
  enterEvent(0);
  showPanelFromLeft();
}

void kPanel::standalonePanelButton2Clicked(){
  enterEvent(0);
  showPanelFromRight();
}

void kPanel::mousePressEvent( QMouseEvent*  ev  ){
  if (ev->button() == RightButton){
    QPopupMenu* p = new QPopupMenu();
    p->insertItem(klocale->translate("Configure"),
		  this, SLOT(configurePanel()));
    p->insertItem(klocale->translate("Restart"),
		  this, SLOT(restart()));
    p->popup(mapToGlobal(ev->pos()));
  }
}


void kPanel::slotDropEvent( KDNDDropZone *_zone ){
  if (_zone == drop_zone){
    KURL u ( _zone->getData() );
    // TODO kde link auf den button legen!!!
    // Which means, in English ?
    if (u.isLocalFile()) {
      QString a = u.path(); // decodes the URL if necessary
      if (a.right(1) == "/")
	a.truncate(a.length()-1);

      QPoint p = mapFromGlobal(QPoint(drop_zone->getMouseX(), drop_zone->getMouseY()));
      if( QRect(kde_button->x(), kde_button->y(), kde_button->width(),
		kde_button->height()).contains(p) ){
	// file was dropped onto the K-Button
	if( personal_menu->addFromDrop(a) ){
	  if( global_menu != 0 ) {
	    global_menu->insert( new PMenuItem((EntryType) separator), global_menu->count()-5 );
	    global_menu->insert( personal_pmi, global_menu->count()-5 );
	    global_menu->clearSubmenus();
	    global_menu->createMenu(global_menu->getQPopupMenu(), this);
	    global_menu = 0;
	  }
	  return;
	}
      }
      else {
	PMenuItem* pmi = pmenu->searchItem(a);

	if (pmi){
	  int x = margin;
	  int y = margin;
	  if (orientation == vertical){
	    y = drop_zone->getMouseY()-box_height/2;
	    if (y<margin) y=margin;
	  }
	  else{
	    x = drop_zone->getMouseX()-box_width/2;
	    if (x<margin) x=margin;
	  }
	  addButtonInternal(pmi, x, y);
	  writeOutConfiguration();
	  return;
	}
      }
    }

    QMessageBox::warning( 0, "Panel",
			  klocale->translate("Cannot put this as button onto the panel!"),
			  klocale->translate("Oops!"));
    return;
  }


  int i;
  for (i=0;i<nbuttons&&entries[i].drop_zone != _zone;i++);
  if (i<nbuttons && entries[i].pmi){
    KFM* kfm = new KFM;
    QString com = entries[i].pmi->getFullPathName();
    com.prepend("file:");
    kfm->exec(com.data(),_zone->getData());
    delete kfm;
    return;
  }
}

void kPanel::kdisplayPaletteChanged(){
  int i;
  QButton* tmp_button;
  load_and_set_some_fonts();
  doGeometry();
  /* [KDE1 Revival 2026] 托盘图标的缓存是按旧调色板底色合成的，调色板变了得重绘 */
  if (the_snitray)
    the_snitray->clearIconCache();
  layoutTaskbar();
  if (ptask_more)          /* [KDE1 Revival 2026] 「更多任务」按钮的箭头颜色取自调色板，重画一张 */
    ptask_more->setPixmap(ptask_more_pixmap());
  for (i=0; (tmp_button = desktopbar->find(i)); i++){
    set_button_text(tmp_button,
 		    KWM::getDesktopName(i+1));
   }
}

QWidget* kPanel::parentOfSwallowed(Window w){
  int bi;
  for (bi=0; bi<nbuttons && entries[bi].swallowed != w; bi++);
  if (bi<nbuttons)
    return entries[bi].button;
  return 0;
}
