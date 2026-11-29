// kpanel. Part of the KDE project.
//
// Copyright (C) 1996,97 Matthias Ettrich
//

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "kpanel.h"
#include <qapp.h>
#include <qmsgbox.h>
#include <qbitmap.h>   /* [KDE1 Revival 2026] ptask_more_pixmap 的掩码位图 */
#include <stdio.h>
#include <unistd.h>

void kPanel::layoutTaskbar(){
   myTaskButton* button;
   int n,w,d,d2,x,y;
   n = taskbar_buttons.count();
   int nr = numberOfTaskbarRows();

   if (taskbar_position == taskbar_top_left){
     y = 0;
     for (d=1; d <= number_of_desktops; d++){
       d2 = 0;
       for (button = taskbar_buttons.first(); button; button = taskbar_buttons.next()){
	 if (button->virtual_desktop == d){
	   if (d>1 && d2 == 0)
	     y += 2;
	   d2++;
	   QRect geom(0,y,taskbar_frame->width(), taskbar_height);
	   button->setGeometry(geom);
	   geom.moveTopLeft(button->mapToGlobal(QPoint(0,0)));
	   if (taskbar_position == hidden)
	       KWM::setIconGeometry(button->win, QRect());
	   else
	       KWM::setIconGeometry(button->win, geom);
	   y += taskbar_height+1;
	   if (!button->isVisible())
	     button->show();
	 }
       }
     }
     taskbar_frame->resize(tbhs*taskbar_height, y);
     taskbar->resize(taskbar_frame->width(), taskbar_frame->height());
   }
   else {
     int r = 0;
     if (n>0) {
       w = (taskbar_frame->width()-((number_of_desktops-1)*4)) /
	 int((n/nr)+1);
       w--;
       if (w > tbhs*taskbar_height*3/2) w = tbhs*taskbar_height*3/2;
       x = 0;
       for (d=1; d <= number_of_desktops; d++){
	 d2 = 0;
	 for (button = taskbar_buttons.first(); button; button = taskbar_buttons.next()){
	   if (button->virtual_desktop == d){
	     if (d2 == 0 && d>1)
	       x += 4;
	     d2++;
	     QRect geom(x,taskbar_height * r, w, taskbar_height);
	     button->setGeometry(geom);
	     geom.moveTopLeft(button->mapToGlobal(QPoint(0,0)));
	     if (taskbar_position == hidden)
		 KWM::setIconGeometry(button->win, QRect());
	     else
		 KWM::setIconGeometry(button->win, geom);
	     n--;
	     x += w+1;
	     if (r<nr-1 && x > taskbar_frame->width() - (w+1)){
	       r++;
	       x = 0;
	     }
	     // aehem....
	     if (r < nr-1 && n == 1)
	       r++;
	     if (!button->isVisible())
	       button->show();
	   }
	 }
       }
     }
   }
   if (taskbar_buttons.isEmpty()) {
       taskbar->hide();
   } else {
       taskbar->show();
   }
}


int kPanel::numberOfTaskbarRows(){
  if (taskbar_position == taskbar_top_left)
    return 1;
  int n = taskbar_buttons.count();
  if (n == 0)
    return 1;
  if (taskbar_frame->width()-(number_of_desktops*4) < tbmhs*taskbar_height)
    return 1;

  int w = 0;
  int res = 0;
  do {
    res ++;
    w = (taskbar_frame->width()-(number_of_desktops*4)) / int((n/res)+1);
  } while (w < tbmhs*taskbar_height);
  return res;
}

/* ┌─ [KDE1 Revival 2026] 主面板任务条的排布
// │  What : 把 ptask_buttons 里的任务按钮排在主面板上：起点在启动器按钮（含桌面按钮组）之后，终点在右侧区段
// │        （托盘/时钟/手柄）之前；放不下的任务收进条末的「更多任务」按钮
// │  Why  : 用户要在主面板里直接看到运行中的任务（见 kpanel.h 成员处的说明）。按钮等宽：宽度 = 可用宽度/任务数，
// │        上限是按字体度量的自然宽度（标题完整显示），下限是只显示图标的宽度；任务多时先收窄到下限，仍放不下的
// │        进「更多」——不得静默丢失任务。右侧区段的几何不另写公式：直接读 layoutRightSection()/layoutDockArea()
// │        排好的 dock_area（可见时取其左缘/上缘，隐藏时取 trayEdgeRight / trayEdgeBottom 锚点）。竖直面板只显示图标。
// │  Who  : layoutDockArea 末尾（构造器、doGeometry、托盘增删都经它）、reposition 末尾（启动器增删移动）、
// │        windowAdd / windowRemove / windowChange、kwmInit
// │  When : 任何影响任务数、标题、面板几何、启动器位置、托盘宽度的时刻；开关关闭时 ptask_buttons 恒空，立即隐藏返回
// │  Where: 面板自身坐标系；按钮是面板的直接子窗口
// │  How  : 伪代码——
// │          1. 守卫：ptask_more 未建 → 返回；n = 任务数；n == 0 → More 隐藏、返回
// │          2. 主轴起点 start：面板隐藏手柄的末端；再对所有启动器按钮与桌面按钮组取 max(末端 + 2)
// │          3. 右侧区段边缘 edge：dock_area 未被显式隐藏 → dock_area->x()（竖直为 y()）；
// │             否则 trayEdgeRight（竖直 trayEdgeBottom）
// │          4. avail = edge - start；至少要放 1 个任务 + 「更多」（minCell + more + 1），不够则右对齐到 edge
// │             （起始端压到启动器上——启动器排满整条面板的极端配置下任务仍可达）
// │          5. 水平面板：natural = max(32 + 字体宽(标题) + 8)；w = (avail − (n−1)) / n——先扣掉 n−1 个
// │             1 像素间距再均分，于是 start + n·w + (n−1) ≤ start + avail = edge 恒成立：末按钮最后一像素
// │             严格在托盘左缘之左（旧式 w = avail / n 把间距也分进了宽度，任务挤满时末按钮压住托盘 1..n−1 像素）；
// │             w > natural → w = natural；w ≥ minCell(38) → 全部显示；否则 w = minCell，
// │             shown = (avail - more - 1) / (minCell + 1)，夹到 [1, n]（「更多」右缘同样 ≤ edge）
// │             每个按钮 x = start + i*(w+1)，y = margin，高 box_height；
// │             文字区放不下「两个字符 + 省略号」→ 只显示图标；「更多」按钮宽 minCell
// │          6. 竖直面板：cell = (avail − (n−1)) / n（同理，末按钮下缘 ≤ 托盘上缘），上限 box_height、
// │             下限 minCellV(24)；放不下同上收进「更多」（高 minCellV）；
// │             按钮 y = start + i*(cell+1)，x = margin，宽 box_width，恒只显示图标
// │          7. 前 shown 个 show()、其余 hide()；有收起的任务 → More show()，否则 hide()
// └──────────────────────────────────────────────────────────────────────────── */
void kPanel::layoutPanelTasks(){
  if (!ptask_more)
    return;
  int n = ptask_buttons.count();
  if (n == 0){
    ptask_more->hide();
    ptask_shown = 0;
    return;
  }
  bool horiz = (orientation == horizontal);

  /* 2. 主轴起点：启动器按钮与桌面按钮组的末端之后（水平看 x+宽，竖直看 y+高） */
  int start;
  int i;
  if (horiz){
    start = panel_button->x() + panel_button->width();
    for (i = 0; i < nbuttons; i++)
      if (entries[i].button && entries[i].button->x() + entries[i].button->width() + 2 > start)
        start = entries[i].button->x() + entries[i].button->width() + 2;
    if (control_group->x() + control_group->width() + 2 > start)
      start = control_group->x() + control_group->width() + 2;
  }
  else {
    start = panel_button->y() + panel_button->height();
    for (i = 0; i < nbuttons; i++)
      if (entries[i].button && entries[i].button->y() + entries[i].button->height() + 2 > start)
        start = entries[i].button->y() + entries[i].button->height() + 2;
    if (control_group->y() + control_group->height() + 2 > start)
      start = control_group->y() + control_group->height() + 2;
  }

  /* 3. 右侧区段边缘：沿用 layoutRightSection / layoutDockArea 排好的结果（isHidden 只看是否被显式隐藏，
        构造期面板尚未 show 时 isVisible 恒假，不能用） */
  int edge;
  if (horiz)
    edge = dock_area->isHidden() ? trayEdgeRight : dock_area->x();
  else
    edge = dock_area->isHidden() ? trayEdgeBottom : dock_area->y();

  /* 4. 可用长度与下限 */
  const int minCell = horiz ? 38 : 24;   /* 只显示图标的下限：水平 = 32 像素图标区 + 6；竖直 = 托盘小格同款 */
  const int more = minCell;              /* 「更多」按钮占一格 */
  int avail = edge - start;
  if (avail < minCell + more + 1){
    avail = minCell + more + 1;
    start = edge - avail;
  }

  int shown;
  if (horiz){
    /* 5. 自然宽度：标题完整显示所需（32 像素图标区 + 文字 + 8 像素右边距）；取各按钮最大值以保证等宽 */
    int natural = 0;
    for (myTaskButton* b = ptask_buttons.first(); b; b = ptask_buttons.next()){
      int nw = 32 + b->fontMetrics().width(b->k1_title()) + 8;
      if (nw > natural)
        natural = nw;
    }
    /* 先扣掉 n−1 个 1 像素间距再均分：末按钮右缘 = start + n·w + (n−1) ≤ start + avail = edge。
       原来的 avail / n 让每个按钮多分到 (n−1)/n 像素，任务挤满（w 未被 natural 封顶）时末按钮压在托盘上 1..n−1 像素 */
    int w = (avail - (n - 1)) / n;
    if (w > natural)
      w = natural;
    if (w >= minCell)
      shown = n;
    else {
      w = minCell;
      shown = (avail - more - 1) / (minCell + 1);
      if (shown < 1) shown = 1;
      if (shown > n) shown = n;
    }
    i = 0;
    for (myTaskButton* b = ptask_buttons.first(); b; b = ptask_buttons.next(), i++){
      if (i < shown){
        b->setGeometry(start + i * (w + 1), margin, w, box_height);
        /* 文字区放不下「两个字符 + 省略号」（再窄就只剩一串省略号，不如不画）→ 只显示图标（图标居中） */
        b->k1_icon_only = (w < 32 + b->fontMetrics().width("...") + b->fontMetrics().width("ab") + 8);
        b->show();
      }
      else
        b->hide();
    }
    ptask_more->setGeometry(start + shown * (w + 1), margin, more, box_height);
  }
  else {
    /* 6. 竖直面板：方格，只显示图标。同水平分支：先扣掉 n−1 个间距再均分，末按钮下缘 ≤ 托盘上缘 */
    int cell = (avail - (n - 1)) / n;
    if (cell > box_height)
      cell = box_height;
    if (cell >= minCell)
      shown = n;
    else {
      cell = minCell;
      shown = (avail - more - 1) / (minCell + 1);
      if (shown < 1) shown = 1;
      if (shown > n) shown = n;
    }
    i = 0;
    for (myTaskButton* b = ptask_buttons.first(); b; b = ptask_buttons.next(), i++){
      if (i < shown){
        b->setGeometry(margin, start + i * (cell + 1), box_width, cell);
        b->k1_icon_only = true;
        b->show();
      }
      else
        b->hide();
    }
    ptask_more->setGeometry(margin, start + shown * (cell + 1), box_width, more);
  }

  /* 7. */
  ptask_shown = shown;
  if (shown < n)
    ptask_more->show();
  else
    ptask_more->hide();
}

/* [KDE1 Revival 2026] 删除 b 在主面板里的镜像按钮：先断回指（~myTaskButton 不再回头动 b），再从清单摘除、删除 */
void kPanel::removePanelTask(myTaskButton* b){
  myTaskButton* pb = b->k1_peer;
  if (!pb)
    return;
  b->k1_peer = 0;
  ptask_buttons.removeRef(pb);
  delete pb;
}

/* ┌─ [KDE1 Revival 2026] 「更多任务」按钮上的箭头像素图
// │  What : 16×16 带掩码的像素图，画两个 V 形（»）指向弹出列表的方向：底部面板朝上、顶部朝下、左侧竖直面板朝右、右侧朝左
// │  Why  : 与托盘溢出按钮同一视觉语言（箭头指向内容展开的方向）；myPushButton 只画像素图不画文字
// │  When : 构造期建按钮时；调色板变化后由 kdisplayPaletteChanged 重设（颜色取自 colorGroup）
// │  How  : 伪代码：像素图与掩码各一支画笔 → 按朝向算两个 V 形的顶点 → 同时画在像素图与掩码上（掩码决定透明） */
QPixmap kPanel::ptask_more_pixmap(){
  const int size = 16;
  QPixmap pm(size, size);
  QBitmap bm(size, size);
  bm.fill(color0);
  pm.fill(backgroundColor());
  pm.setMask(bm);
  QPainter p, m;
  p.begin(&pm);
  m.begin(&bm);
  p.setPen(colorGroup().text());
  m.setPen(color1);
  int cx = size / 2, cy = size / 2, r = 4;
  int dir;                                 /* 0=上 1=下 2=右 3=左 */
  if (orientation == horizontal)
    dir = (position == top_left) ? 1 : 0;
  else
    dir = (position == top_left) ? 2 : 3;
  for (int k = 0; k < 2; k++){
    int off = k * 4;                       /* 第二个 V 形沿指向方向退后 4 像素 */
    QPoint a, b, c;
    switch (dir){
    case 0: a = QPoint(cx - r, cy + 1 + off); b = QPoint(cx, cy - 3 + off); c = QPoint(cx + r, cy + 1 + off); break;
    case 1: a = QPoint(cx - r, cy - 1 - off); b = QPoint(cx, cy + 3 - off); c = QPoint(cx + r, cy - 1 - off); break;
    case 2: a = QPoint(cx - 1 - off, cy - r); b = QPoint(cx + 3 - off, cy);     c = QPoint(cx - 1 - off, cy + r); break;
    default: a = QPoint(cx + 1 + off, cy - r); b = QPoint(cx - 3 + off, cy);   c = QPoint(cx + 1 + off, cy + r); break;
    }
    p.drawLine(a, b); p.drawLine(b, c);
    m.drawLine(a, b); m.drawLine(b, c);
  }
  p.end();
  m.end();
  return pm;
}

/* ┌─ [KDE1 Revival 2026] 「更多任务」的弹出列表与激活
// │  What : 列表只列本次被收起的任务（ptask_buttons 里下标 ≥ ptask_shown 的）：图标 + 标题，活动窗口打勾；
// │        选中一项 → KWM::activate 该窗口。各项记下任务窗口 id（ptask_hidden_wins），菜单开着时窗口增删不会错位
// │  Why  : 任务多到放不下时，其余任务从这里可达——不得静默丢失任务。样式沿用 generateWindowlist 的条目（图标 + 缩进标题）
// │  When : 点「更多任务」按钮（先填列表再 exec）；菜单项被选中
// │  How  : 伪代码：清空菜单与窗口表 → 对每个收起的任务：追加窗口 id、insertItem(图标, "   "+标题, 下标)，活动的打勾
// │        → show_popup（非任务按钮分支：按面板朝向弹出） */
void kPanel::fillPanelTaskOverflowMenu(QPopupMenu* p){
  p->clear();
  ptask_hidden_wins.clear();
  int i = 0;
  for (myTaskButton* b = ptask_buttons.first(); b; b = ptask_buttons.next(), i++){
    if (i < ptask_shown)
      continue;
    Window* pw = new Window;
    *pw = b->win;
    ptask_hidden_wins.append(pw);
    int id = ptask_hidden_wins.count() - 1;
    QPixmap pm = b->pixmap() ? *(b->pixmap()) : QPixmap();
    p->insertItem(pm.isNull() ? defaultPixmap : pm,
                  QString("   ") + KWM::titleWithState(b->win), id);
    if (b->isActive())
      p->setItemChecked(id, true);
  }
}

void kPanel::ptaskMoreClicked(){
  fillPanelTaskOverflowMenu(ptask_more_menu);
  if (ptask_more_menu->count() == 0)
    return;
  show_popup(ptask_more_menu, ptask_more);
}

void kPanel::ptaskMoreActivated(int id){
  Window* pw = ptask_hidden_wins.at(id);
  if (pw && *pw != None)
    KWM::activate(*pw);
}

void kPanel::reposition(int l){
  int i,i2,d;

  // brain dead. Don't ask me why I don't use a list, please....

  DesktopEntry tmp;

  /*

    i = 1;
    while ( i < nbuttons ) {

    if ( (orientation == vertical && entries[i-1].button->y() > entries[i].button->y()) ||
    (orientation == horizontal && entries[i-1].button->x() > entries[i].button->x())) {

    tmp = entries[i-1];
    entries[i-1] = entries[i];
    entries[i] = tmp;
    }
    i++;
    }
    */
  bool changed;
  do {
    changed = false;
    for (i = 0; i < (nbuttons - 1); i++) {

      if ( (orientation == vertical && entries[i].button->y() > entries[i+1].button->y()) ||
	   (orientation == horizontal && entries[i].button->x() > entries[i+1].button->x())) {
	tmp = entries[i];
	entries[i] = entries[i+1];
	entries[i+1] = tmp;
	changed = true;
      }
    }
  } while (changed);


  if (orientation == vertical){
    for (i=0; i<nbuttons-1; i++){
      if (entries[i].button->y()<panel_button->y()+panel_button->height())
	entries[i].button->move(entries[i].button->x(),
				panel_button->y()+panel_button->height());
    }
    for (i=0; i<nbuttons-1; i++){
      d = entries[i].button->y() + entries[i].button->height() - entries[i+1].button->y();
      if (d>0){
	for (i2=i+1;
	     i2<nbuttons &&
	       entries[i2].button->y() < entries[i2-1].button->y() +entries[i2-1].button->height();
	     i2++){
	  entries[i2].button->move(entries[i2].button->x(), entries[i2].button->y() + d);
	  if (entries[i2].button->y() > bound_top_left - entries[i2].button->height()&&
	      entries[i2].button->y() < bound_bottom_right
	      && height() - bound_bottom_right > entries[i2].button->height()
	      )
	    entries[i2].button->move(entries[i2].button->x(), bound_bottom_right);
	}
      }
    }

    d = entries[nbuttons-1].button->y() + entries[nbuttons-1].button->height() - height();
    if (entries[nbuttons-1].button->y() < bound_bottom_right &&
	entries[nbuttons-1].button->y() + entries[nbuttons-1].button->height() > bound_top_left)
      d = entries[nbuttons-1].button->y() + entries[nbuttons-1].button->height() - bound_top_left;
    if ( d > 0) {
      entries[nbuttons-1].button->move(entries[nbuttons-1].button->x(),
				entries[nbuttons-1].button->y() - d);
      for (i=nbuttons-2;
	   i>=0 &&
	     entries[i].button->y() + entries[i].button->height() > entries[i+1].button->y();
	   i--){
	entries[i].button->move(entries[i].button->x(), entries[i].button->y() - d);
	if (entries[i].button->y() > bound_top_left - entries[i].button->height()&&
	    entries[i].button->y() < bound_bottom_right)
	  entries[i].button->move(entries[i].button->x(), bound_top_left - entries[i].button->height());
      }
      if (l>nbuttons&&nbuttons>1) {
	if (entries[nbuttons-1].button == kde_button){
	  entries[nbuttons-1].button = entries[nbuttons-2].button;
	  entries[nbuttons-2].button = kde_button;
	  kde_button->setGeometry(entries[nbuttons-1].button->geometry());
	}
	delete_button(entries[nbuttons-1].button);
	l=0;
      }
      reposition(l+1);
    }
  }
  else { // orientation == horizontal

    for (i=0; i<nbuttons-1; i++){
      if (entries[i].button->x()<panel_button->x()+panel_button->width())
	entries[i].button->move(panel_button->x()+panel_button->width(),
				entries[i].button->y());
    }
    for (i=0; i<nbuttons-1; i++){
      d = entries[i].button->x() + entries[i].button->width() - entries[i+1].button->x();
      if (d>0){
	for (i2=i+1;
	     i2<nbuttons &&
	       entries[i2].button->x() < entries[i2-1].button->x() +entries[i2-1].button->width();
	     i2++){
	  entries[i2].button->move(entries[i2].button->x() + d, entries[i2].button->y());
	  if (entries[i2].button->x() > bound_top_left - entries[i2].button->width()&&
	      entries[i2].button->x() < bound_bottom_right
	      && width() - bound_bottom_right > entries[i2].button->width()
	      )
	    entries[i2].button->move(bound_bottom_right, entries[i2].button->y());
	}
      }
    }

    d = entries[nbuttons-1].button->x() + entries[nbuttons-1].button->width() - width();
    if (entries[nbuttons-1].button->x() < bound_bottom_right &&
	entries[nbuttons-1].button->x() + entries[nbuttons-1].button->width() > bound_top_left)
      d = entries[nbuttons-1].button->x() + entries[nbuttons-1].button->width() - bound_top_left;
    if ( d > 0) {
      entries[nbuttons-1].button->move(entries[nbuttons-1].button->x() - d,
				entries[nbuttons-1].button->y());
      for (i=nbuttons-2;
	   i>=0 &&
	     entries[i].button->x() + entries[i].button->width() > entries[i+1].button->x();
	   i--){
	entries[i].button->move(entries[i].button->x() - d, entries[i].button->y());
	if (entries[i].button->x() > bound_top_left - entries[i].button->width()&&
	    entries[i].button->x() < bound_bottom_right)
	  entries[i].button->move(bound_top_left - entries[i].button->width(), entries[i].button->y());
      }
      if (l>nbuttons&&nbuttons>1) {
	if (entries[nbuttons-1].button == kde_button){
	  entries[nbuttons-1].button = entries[nbuttons-2].button;
	  entries[nbuttons-2].button = kde_button;
	  kde_button->setGeometry(entries[nbuttons-1].button->geometry());
	}
	delete_button(entries[nbuttons-1].button);
	l=0;
      }
      reposition(l+1);
    }
  }

  /* [KDE1 Revival 2026] 启动器位置变了（增删、拖动、读配置），主面板任务条的起点要跟着重算 */
  layoutPanelTasks();
}

void kPanel::find_a_free_place(){
  int i;
  if (orientation == vertical)
    entries[nbuttons-1].button->setGeometry(margin,
					    entries[nbuttons-2].button->y()
					    +entries[nbuttons-2].button->height(),
					    box_width, box_height);
  else
    entries[nbuttons-1].button->setGeometry(
					    entries[nbuttons-2].button->x()
					    +entries[nbuttons-2].button->width(),
					    margin,
					    box_width, box_height);

  // find a free place.
  for (i=1; i<nbuttons-1; i++){
    if (orientation == vertical){
      if (entries[i-1].button->y()+box_height <= entries[i].button->y()-box_height){
	entries[nbuttons-1].button->setGeometry(margin,
						entries[i-1].button->y()+box_height,
						box_width, box_height);
	return;
      }
    }
    else{   // orientation == horizontal
      if (entries[i-1].button->x()+box_width <= entries[i].button->x()-box_width){
	entries[nbuttons-1].button->setGeometry(entries[i-1].button->x()+box_width,
						margin,
						box_width, box_height);
	return;
      }
    }
  }
}

void kPanel::check_button_bounds(QWidget* button){
  if (orientation == vertical){
    if (button->y() > bound_top_left - button->height()&&
	button->y() < bound_bottom_right)
      if ((2 * button->y() + button->height()
	  < bound_top_left + bound_bottom_right
	   && bound_top_left - panel_button->y() - panel_button->height()
	   > button->height())
	  || bound_bottom_right > height() - button->height())	
	button->move(button->x(), bound_top_left - button->height());
      else
	button->move(button->x(), bound_bottom_right);
  }
  else {
    if (button->x() > bound_top_left - button->width()&&
	button->x() < bound_bottom_right)
      if ((2 * button->x() + button->width()
	   < bound_top_left + bound_bottom_right
	   && bound_top_left - panel_button->x() - panel_button->width()
	   > button->width())
	  || bound_bottom_right > width() - button->width())
	button->move(bound_top_left - button->width(), button->y());
      else
	button->move(bound_bottom_right, button->y());
  }
}

void kPanel::reflow_buttons(QWidget* moved_button){
// 06.01.1999 thomas.unger@mannheim-netz.de (tu)

    int my_pos;
    for(my_pos=0 ; my_pos<nbuttons && moved_button != entries[my_pos].button ; my_pos++);

    reposition(); // let existing code make life easier (check for control-panel ...)
    // ok ... now check if moving_button was really moved  to another pos ...
    if ( ((moving_button_oldpos.x() - moved_button->x() > 0) || (moving_button_oldpos.y() - moved_button->y() > 0))
         && (my_pos < nbuttons ) ) {

       // well, the panel is "visually divided" into two parts by the control-panel.
       // So I think we have to treat the buttons located on these parts separately.

       int tmp_nbuttons = nbuttons; // default: touch all buttons

       if (orientation == vertical){
          if (entries[my_pos].button->y() < bound_top_left){
             // determine which buttons are below control-panel
             for(tmp_nbuttons=my_pos ; tmp_nbuttons < nbuttons && entries[tmp_nbuttons].button->y()< bound_top_left ; tmp_nbuttons++);
          }
       }
       else {
          if ( entries[my_pos].button->x() < bound_top_left ){
             for(tmp_nbuttons=my_pos ; tmp_nbuttons < nbuttons && entries[tmp_nbuttons].button->x()< bound_top_left ; tmp_nbuttons++);
         }
      }

       my_pos++; // only buttons right/below moving_button are to be adjusted...

        // calculate delta between moving_button-oldpos and the next button to the right / below
       int mydelta_x =  moving_button_oldpos.x() + moved_button->width()
    	 - entries[my_pos-1].button->x() - entries[my_pos-1].button->width();

       int mydelta_y =  moving_button_oldpos.y() + moved_button->height()
    	 - entries[my_pos-1].button->y() - entries[my_pos-1].button->height();

        // now adjust buttons-pos right from moving_button
       for( ; my_pos < tmp_nbuttons  ; my_pos++){
            if (orientation == vertical){
                // will mydelta_? position the button on the control-panel ?
                if ((bound_top_left - entries[my_pos].button->height() < entries[my_pos].button->y()-mydelta_y)
                    && (bound_bottom_right > entries[my_pos].button->y()-mydelta_y)) {
                    // move right/below to control-panel
                    entries[my_pos].button->move( entries[my_pos].button->x(), bound_bottom_right) ;
                }
                else { // move with calculated delta
                    entries[my_pos].button->move(entries[my_pos].button->x(), entries[my_pos].button->y() - mydelta_y );
                }
            }
            else{
                if (( bound_top_left - entries[my_pos].button->width() < entries[my_pos].button->x()-mydelta_x)
                    && (bound_bottom_right > entries[my_pos].button->x()-mydelta_x)) {
                    // move right/below to control-panel
                    entries[my_pos].button->move(bound_bottom_right ,entries[my_pos].button->y() );
                }
                else { // move with calculated delta
                    entries[my_pos].button->move(entries[my_pos].button->x() - mydelta_x, entries[my_pos].button->y());
                }
            }
        }
    }
    // resetting moving_button_oldpos ...
    moving_button_oldpos = QPoint(0,0);
}

