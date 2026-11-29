/* This file is part of the KDE libraries
    Copyright (C) 1997 Torben Weis (weis@kde.org)

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Library General Public
    License as published by the Free Software Foundation; either
    version 2 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Library General Public License for more details.

    You should have received a copy of the GNU Library General Public License
    along with this library; see the file COPYING.LIB.  If not, write to
    the Free Software Foundation, Inc., 59 Temple Place - Suite 330,
    Boston, MA 02111-1307, USA.
*/
/*
 * $Id: drag.cpp,v 1.24 1999/01/18 10:56:11 kulow Exp $
 * 
 * $Log: drag.cpp,v $
 * Revision 1.24  1999/01/18 10:56:11  kulow
 * .moc files are back in kdelibs. Built fine here using automake 1.3
 *
 * Revision 1.23  1999/01/15 09:30:29  kulow
 * it's official - kdelibs builds with srcdir != builddir. For this I
 * automocifized it, the generated rules are easier to maintain than
 * selfwritten rules. I have to fight with some bugs of this tool, but
 * generally it's better than keeping them updated by hand.
 *
 * Revision 1.22  1998/08/22 20:02:32  kulow
 * make kdecore have nicer output, when compiled with -Weffc++ :)
 *
 * Revision 1.21  1998/06/19 18:18:04  kalle
 * Cleaned up debugging messages
 *
 * This was my last change before KDE 1.0.
 *
 * Revision 1.20  1998/06/16 06:03:12  kalle
 * Implemented copy constructors and assignment operators or disabled them
 *
 * Revision 1.19  1998/03/09 20:21:52  kulow
 * just remove the dragZone from the dragZoneList, if kapp is still exist.
 * If this happens in the end of the application, big problems accour (the
 * reason, for many segfaults of applications at exit)
 *
 * Revision 1.18  1998/01/18 14:38:28  kulow
 * reverted the changes, Jacek commited.
 * Only the RCS comments were affected, but to keep them consistent, I
 * thought, it's better to revert them.
 * I checked twice, that only comments are affected ;)
 *
 * Revision 1.16  1997/11/04 11:00:30  kulow
 * fixed some free mismatch errors
 *
 * Revision 1.15  1997/10/21 20:44:40  kulow
 * removed all NULLs and replaced it with 0L or "".
 * There are some left in mediatool, but this is not C++
 *
 * Revision 1.14  1997/10/16 11:14:26  torben
 * Kalle: Copyright headers
 * kdoctoolbar removed
 *
 * Revision 1.13  1997/10/12 11:05:32  kulow
 * don't export debugWin. kmenuedit used the same name
 *
 * Revision 1.12  1997/10/04 14:51:31  kulow
 * added some prototypes in case the shape.h is not found. I'm not sure,
 * if this works, but it helps for compiling
 *
 * Revision 1.11  1997/09/18 12:47:15  kulow
 * uups. The error message is not valid for the cpp file
 *
 * Revision 1.10  1997/09/18 12:16:03  kulow
 * corrected some header dependencies. Removed most of them in drag.h and put
 * them in drag.cpp. Now it should compile even under SunOS 4.4.1 ;)
 *
 * Revision 1.9  1997/08/31 08:03:47  kdecvs
 * Heureka: Fritz fixed the dragging of icons on the root window (Kalle)
 *
 * Revision 1.8  1997/07/31 19:52:31  kalle
 * Root-drop bug hopefully fixed (courtesy of Fritz Elfert of ISDN4Linux fame)
 *
 * Revision 1.7  1997/05/09 15:10:10  kulow
 * Coolo: patched ltconfig for FreeBSD
 * removed some stupid warnings
 *
 * Revision 1.6  1997/05/09 08:23:40  kulow
 * Coolo: included X11 headers again in drag.cpp (my fault)
 *
 * Revision 1.5  1997/05/08 22:53:15  kalle
 * Kalle:
 * KPixmap gone for good
 * Eliminated static objects from KApplication and HTML-Widget
 *
 * Revision 1.4  1997/05/08 21:09:44  kulow
 * Coolo: I forgot to include Torben's changes
 *
 * Revision 1.4  1997/03/10 19:59:12  kalle
 * Merged changes from 0.6.3
 *
 * Revision 1.3  1997/01/15 20:01:58  kalle
 * merged changes from 0.52
 *
 * Revision 1.2  1996/12/07 22:21:18  kalle
 * RCS header, include kapp.h
 *
 *
 * Drag 'n Drop implementation, taken from kfm
 *
 * Author: Torben Weis
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "drag.h"

#include <stdio.h>

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <stdio.h>
#ifdef STDC_HEADERS
#include <stdlib.h>
#endif

#include <qlist.h>
#include <qcursor.h>
#include <qbitmap.h>

#if TIME_WITH_SYS_TIME
# include <sys/time.h>
# include <time.h>
#else
# if HAVE_SYS_TIME_H
#  include <sys/time.h>
# else
#  include <time.h>
# endif
#endif    

#include "kapp.h"
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/Xos.h>

#ifdef HAVE_X11_EXTENSTIONS_SHAPE_H
#include <X11/extensions/shape.h>
#else
extern "C" {
void XShapeCombineMask(Display*, Window, int, int, int, Pixmap, int);
#define ShapeBounding                   0 
#define ShapeSet                        0 
}
#endif

static Window debugWin = 0;

KDNDDropZone::KDNDDropZone( QWidget* _parent, int _accept ) : QObject()
{
  widget = _parent;
  acceptType = _accept;
  
  kapp->addDropZone( this );
}

QWidget* KDNDDropZone::getWidget()
{
  return widget;
}

QStrList & KDNDDropZone::getURLList()
{
    return urlList;
}

void KDNDDropZone::parseURLList()
{
    urlList.clear();

    if ( dndType != DndURL )
	return;

    QString s = dndData;

    int i;
    
    while ( ( i = s.find( "\n" ) ) != -1 )
    {
	QString t = s.left( i );
	urlList.append( t.data() );
	s = s.mid( i + 1, s.length() );
    }
    
    urlList.append( s.data() );
}

void KDNDDropZone::drop( char *_data, int _size, int _type, int _x, int _y )
{
  dndSize = _size;
  dndType = _type;
  dndData = _data;
  
  dndX = _x;
  dndY = _y;
  
  parseURLList();

  emit dropAction( this );
}

void KDNDDropZone::enter( char *_data, int _size, int _type, int _x, int _y )
{
  dndSize = _size;
  dndType = _type;
  dndData = _data;
  
  dndX = _x;
  dndY = _y;
  
  parseURLList();

  emit dropEnter( this );
}

void KDNDDropZone::leave()
{
  emit dropLeave( this );
}

KDNDDropZone::~KDNDDropZone()
{
  if (kapp)
     kapp->removeDropZone( this );
}


void KDNDWidget::startDrag( KDNDIcon *_icon, char *_data, int _size, int _type, int _dx, int _dy )
{
  if ( dndData != 0 )
     delete [] dndData ;
  
  drag = true;

  /* [KDE1 Revival 2026] 字节长度修正（拖放数据中文截断根治）
   * ┌─ What : 忽略调用方传入的 _size，按 NUL 结尾实测数据字节长度拷贝。
   * │  Why  : 调用方普遍传 QString::length()——TQt3 中它是 UTF-16
   * │        字符数而非 UTF-8 字节数；含中文的 URL 字节数 > 字符数，
   * │        按字符数 memcpy 字节流即在多字节序列中间截断（+bs 沙箱
   * │        拖放因此永远匹配不上桌面目录）。KDE1 DND 数据是 NUL
   * │        结尾的 URL 文本串，strlen 取真实字节长度安全。
   * │  Who  : 所有 startDrag 调用方（kfm 图标/视图拖放、kbgndwm 壁纸
   * │        拖放等，一处修复全覆盖）
   * │  When : 每次拖拽启动
   * │  Where: kdelibs/kdecore/drag.cpp
   * │  How  : n = strlen(_data)；new char[n+1]；memcpy n 字节；NUL 收尾 */
  int kbg_dnd_bytes = strlen( _data );
  dndData = new char[ kbg_dnd_bytes + 1 ];
  memcpy( dndData, _data, kbg_dnd_bytes );
  dndData[ kbg_dnd_bytes ] = 0;

  dndSize = kbg_dnd_bytes + 1;
  dndType = _type;
  dndIcon = _icon;
  dndOffsetX = _dx;
  dndOffsetY = _dy;
  
  dndIcon->raise();
  
  dndLastWindow = (Window)0;
  
  Window root = DefaultRootWindow( kapp->getDisplay() );
  XChangeProperty( kapp->getDisplay(), root, kapp->getDndSelectionAtom(), 
				   XA_STRING, 8,
				   PropModeReplace, (const unsigned char*)dndData, dndSize);
    
/* I commented this out, like mentioned by Paul Kendal (coolo)
  // Commenting this out will only work with click on focus window managers
  // grabMouse();
  XGrabPointer(kapp->getDisplay(),root,False,
			   ButtonMotionMask|ButtonPressMask|ButtonReleaseMask,
			   GrabModeSync,GrabModeAsync,root,
			   None,
			   CurrentTime);
*/

  // KDNDApplication::setOverrideCursor( waitCursor );
}

Window KDNDWidget::findRootWindow( QPoint & p )
{
    int x,y;
    Window root = DefaultRootWindow( kapp->getDisplay() );
    Window win;
    XTranslateCoordinates( kapp->getDisplay(), root, root, p.x(), p.y(), &x, &y, &win );

    /* [KDE1 Revival 2026] 拖拽窗自命中排除（图标拖放"松手即丢"根治）
     * ┌─ What : 指针下的子窗若是本拖拽的幽灵图标窗（KDNDIcon，跟随
     * │        光标的顶层窗）则视为"命中裸根窗"，返回 None。
     * │  Why  : 幽灵窗永远盖在指针正下方，XTranslateCoordinates 每次
     * │        都命中它 → mouseReleaseEvent 误判为"找到目标窗"，把
     * │        drop 发给 dndLastWindow——该变量的跟踪赋值代码早在
     * │        1999 年就被注释（coolo），值恒为 0，XSendEvent(0) 报
     * │        BadWindow 且被本文件友好错误处理器静默吞掉 → 拖放到
     * │        桌面的操作凭空丢失（图标永远拖不动，真机/VNC 实测）。
     * │        1999 年原始的 XQueryTree 版查找逻辑（同样被注释）本就
     * │        显式排除 dndIcon->winId()，此处以最小方式恢复该语义。
     * │  Who  : KDNDWidget::mouseReleaseEvent（全部拖放源：kfm 桌面
     * │        图标、kfm 文件视图、kbgndwm 壁纸拖放等）
     * │  When : 每次拖拽松手时一次
     * │  Where: kdelibs/kdecore/drag.cpp
     * │  How  : 命中窗 == dndIcon->winId()（且拖拽在场）→ 返回 None，
     * │        让上层走 rootDropEvent 广播（桌面图标移动正是经根窗
     * │        广播被 KRootWidget 的 drop zone 接住的）。
     * └────────────────────────────────────────────────────────────── */
    if ( win != None && dndIcon != 0L && win == dndIcon->winId() )
        return None;

    /* [KDE1 Revival 2026] 拖放目标甄别（图标拖放"松手即丢"根治，续）
     * ┌─ What : 命中的根窗子窗若不是真实应用客户端窗口，则向其子窗
     * │        下钻一层找客户端窗；找不到客户端窗则返回 None。
     * │  Why  : XTranslateCoordinates 是纯几何命中且只返回根窗直接
     * │        子窗——那是窗口管理器的"框架窗"，不是应用窗。真机上
     * │        桌面区域几何覆盖着 kwm 的残留空框架（客户端已销毁、
     * │        把 drop 消息发给它们等于石沉大海。ICCCM 规定客户端
     * │        顶级窗必有 WM_STATE 属性、WM 框架窗没有——以此甄别：
     * │        命中窗有 WM_STATE → 本身即客户端窗（无框/特殊装饰）；
     * │        没有 → 框架窗，下钻一层取其映射的客户端子窗；两者皆无
     * │        → 空框架/内部窗 → None，上层转走 rootDropEvent 根窗
     * │        广播（桌面图标移动正是被根窗广播送达 KRootWidget 的
     * │        drop zone 的）。
     * │  Who  : KDNDWidget::mouseReleaseEvent 的全部拖放（图标移动、
     * │        拖文件进 kfm 窗口、壁纸拖放等）
     * │  When : 每次拖拽松手时一次
     * │  Where: kdelibs/kdecore/drag.cpp findRootWindow
     * │  How  : 伪代码：
     * │          1. 排除拖拽幽灵窗自命中（前段已完成）
     * │          2. 取属性：取不到或未映射 → None
     * │          3. 有 WM_STATE → 返回之
     * │          4. XQueryTree 取子窗，自顶向下找第一个映射且带
     * │             WM_STATE 的子窗 → 返回之（正常框架→客户端一层）
     * │          5. 否则 None
     * └────────────────────────────────────────────────────────────── */
    if ( win != None ) {
	XWindowAttributes wa;
	if ( !XGetWindowAttributes( kapp->getDisplay(), win, &wa )
	     || wa.map_state == IsUnmapped )
	    return None;

	/* [KDE1 Revival 2026] 桌面壳进程窗口排除（拖放被隐形窗口吞吃根治）
	 * ┌─ What : 命中窗若属桌面壳进程（kpanel/kwm/krootwm/kbgndwm/
	 * │        kaudioserver/kwmsound/kcminit，按 WM_CLASS 判别）则视同
	 * │        命中裸桌面返回 None。
	 * │  Why  : kpanel 会持有大量隐形工作窗（实测数十个 960x390 几何
	 * │        覆盖桌面中部、有 WM_STATE 的映射窗），几何命中后 drop
	 * │        消息发给它们即石沉大海——桌面图标拖放大面积失灵
	 * │        （真机与复刻环境均复现）。壳进程窗永远不是拖放目标；
	 * │        图标窗与 kfm 文件窗类名为 kfm，不受排除影响。
	 * │  Who  : 全部 KDE1 DND 拖放源
	 * │  When : findRootWindow 命中判定时
	 * │  Where: kdelibs/kdecore/drag.cpp
	 * │  How  : XGetClassHint 读 WM_CLASS，res_name 命中壳进程名表
	 * │        → 返回 None 走根窗广播（KRootWidget 的 drop zone 接收）。
	 * └────────────────────────────────────────────────────────────── */
	static const char *k1_shell_procs[] = { "kpanel", "kwm", "krootwm",
	    "kbgndwm", "kaudioserver", "kwmsound", "kcminit", 0 };
	/* [KDE1 Revival 2026] 壳排除移至客户端甄别之后：kwm 框架窗的
	 * WM_CLASS 也是 "kwm"（所有被管理窗都 reparent 进框架）——
	 * 原先在 WM_STATE 判定/下钻之前就按类名排除，拖放到任何
	 * 已装框窗口（桌面图标、kfm 文件窗等）都会命中框架被当壳
	 * 丢弃、退回根窗广播，图标间拖放/拖文件进窗口全部退化为
	 * 桌面重定位（实测 T08：拖 ss 到主文件夹图标只重排不移动）。
	 * 现在先完成"有 WM_STATE 即客户端 / 否则下钻一层找客户端"，
	 * 壳排除只施于最终候选窗（kpanel 的隐形工作窗是带 WM_STATE
	 * 的真实客户端，仍会被正确排除；框架下钻出的应用客户端窗
	 * 类名非壳表成员，不受影响）。 */
	static Atom wm_state_atom = None;
	if ( wm_state_atom == None )
	    wm_state_atom = XInternAtom( kapp->getDisplay(), "WM_STATE", False );
	Atom rtype; int rfmt; unsigned long rn, rleft;
	unsigned char *rdata = 0;
	bool is_client = false;
	if ( XGetWindowProperty( kapp->getDisplay(), win, wm_state_atom,
				 0, 2, False, AnyPropertyType,
				 &rtype, &rfmt, &rn, &rleft, &rdata ) == Success ) {
	    if ( rdata ) { XFree( rdata ); is_client = ( rn > 0 ); }
	}

	Window k1_candidate = None;
	if ( is_client )
	    k1_candidate = win;
	else {
	    /* 框架窗：下钻一层取映射的客户端子窗（XQueryTree 子列表自底向
	     * 上堆叠，倒序遍历即自顶向下） */
	    Window rret, pret, *kids = 0;
	    unsigned int nkids = 0;
	    if ( XQueryTree( kapp->getDisplay(), win, &rret, &pret,
			     &kids, &nkids ) && kids ) {
		for ( int i = (int)nkids - 1; i >= 0; i-- ) {
		    XWindowAttributes cwa;
		    if ( !XGetWindowAttributes( kapp->getDisplay(), kids[i], &cwa ) )
			continue;
		    if ( cwa.map_state == IsUnmapped || cwa.c_class != InputOutput )
			continue;
		    unsigned char *cdata = 0;
		    if ( XGetWindowProperty( kapp->getDisplay(), kids[i],
					     wm_state_atom, 0, 2, False,
					     AnyPropertyType, &rtype, &rfmt,
					     &rn, &rleft, &cdata ) == Success ) {
			if ( cdata ) {
			    XFree( cdata );
			    if ( rn > 0 ) {
				k1_candidate = kids[i];
				break;
			    }
			}
		    }
		}
		XFree( (void *) kids );
	    }
	}

	if ( k1_candidate == None )
	    return None;

	/* 壳进程排除（对最终候选窗判定） */
	XClassHint k1ch;
	if ( XGetClassHint( kapp->getDisplay(), k1_candidate, &k1ch ) ) {
	    bool k1_is_shell = false;
	    for ( int i = 0; k1_shell_procs[i]; i++ )
		if ( k1ch.res_name
		     && strcmp( k1ch.res_name, k1_shell_procs[i] ) == 0 )
		    k1_is_shell = true;
	    if ( k1ch.res_name ) XFree( k1ch.res_name );
	    if ( k1ch.res_class ) XFree( k1ch.res_class );
	    if ( k1_is_shell )
		return None;
	}

	return k1_candidate;
}

    return win;
}

/**
 * @oldErrorHandler stores the original error handler.
 */
static
int (* oldErrorHandler)(Display *, XErrorEvent *) = 0L;

/**
 * Errorhandler to be used during DND
 */
static
int myErrorHandler(Display *d, XErrorEvent *e)
{
	char msg[80];
	XGetErrorText(d, e->error_code, msg, 80);
	//	fprintf(stderr, "Ignored Error: %s\n", msg);
	//	fprintf(stderr, "Request: Maj=%d Min=%di, Serial=%08lx\n",
	//		e->request_code, e->minor_code, e->serial);
	return 0;
}

void KDNDWidget::mouseReleaseEvent( QMouseEvent * _mouse )
{
  if ( !drag )
    {
	  dndMouseReleaseEvent( _mouse );
	  return;
    }
    
  // KDNDApplication::restoreOverrideCursor();

  dndIcon->move( -200, -200 );
  
//   printf("************************************************************\n");
//   printf("*** id = %i ****\n", dndIcon->winId());
//   printf("************************************************************\n");
  debugWin = dndIcon->winId();
  
  QPoint p = mapToGlobal( _mouse->pos() );
  
  Window root;
  root = DefaultRootWindow( kapp->getDisplay() );
  
  Window win = findRootWindow( p );
//   printf("*** win = %ld **** dndLastWindow = %ld ****\n", win, dndLastWindow );
//   printf("************************************************************\n");
  
  drag = false;
/* I commented this out, since it works without (coolo)
  // Commenting this out will only work with click on focus window managers
  // releaseMouse();
  XUngrabPointer(kapp->getDisplay(),CurrentTime);
*/

//   printf("Ungarbbed\n");
  
  // If we found a destination for the drop
   if ( win != 0 )
  // if ( dndLastWindow != 0 )
    {	
          XWindowAttributes Wattr;

          XGetWindowAttributes(kapp->getDisplay(), win, &Wattr);
          if (Wattr.map_state != IsUnmapped)
          { 
// 	printf("Sending event\n");
	
	      XEvent Event;

	      Event.xclient.type              = ClientMessage;
	      Event.xclient.display           = kapp->getDisplay();
	      Event.xclient.message_type      = kapp->getDndProtocolAtom();
	      Event.xclient.format            = 32;
	      /* [KDE1 Revival 2026] 投递目标改用本次查找结果 win：原发
	       * dndLastWindow，其跟踪赋值代码 1999 年即被注释、恒为 0，
	       * XSendEvent(0) 静默失败——拖放进 kfm 窗口等目标拖放全部
	       * 丢失。win 即松手瞬间指针下的真实顶层窗（findRootWindow
	       * 已排除拖拽幽灵窗自命中），语义即"放哪投哪"。 */
	      Event.xclient.window            = win;
	      Event.xclient.data.l[0]         = dndType;
	      Event.xclient.data.l[1]         = 0;
	      Event.xclient.data.l[2]         = 0;
	      Event.xclient.data.l[3]         = p.x();
	      Event.xclient.data.l[4]         = p.y();

              // Switch to "friendly" error handler.
              if (oldErrorHandler == 0L)
	          oldErrorHandler = XSetErrorHandler(myErrorHandler);
	      XSendEvent( kapp->getDisplay(), win, True, NoEventMask, &Event );
	      XSync( kapp->getDisplay(), FALSE );
	      (void) XSetErrorHandler(oldErrorHandler);
              oldErrorHandler = 0L;
          }

	  delete [] dndData;
	  dndData = 0L;
    }
   else
   {
       rootDropEvent( p.x(), p.y() );
   }

  delete dndIcon;
  dndIcon = 0L;
   
  dragEndEvent();
}

void KDNDWidget::mouseMoveEvent( QMouseEvent * _mouse )
{
  if ( !drag )
    {
	  dndMouseMoveEvent( _mouse );
	  return;
    }

    
  // dndIcon->hide();
  
  // QPoint p = mapToGlobal( _mouse->pos() );
  QPoint p = QCursor::pos();

  /* Window root;
  root = DefaultRootWindow( kapp->getDisplay() );  
  Window win = findRootWindow( p );
  printf("Window = '%x'  %i %i\n",win,dndOffsetX,dndOffsetY);
  printf("x=%i y=%i\n",p.x(),p.y()); */

  QPoint p2( p.x(), p.y() );
  p2.setX( p2.x() + dndOffsetX );
  p2.setY( p2.y() + dndOffsetY );
  dndIcon->move( p2 );
  // dndIcon->show();
}

void KDNDWidget::rootDropEvent( int _x, int _y )
{
  Window root;
  Window parent;
  Window *children = 0L; /* [KDE1 Revival 2026] 供下方 XFree(children) 判空：XQueryTree 失败时不被误释放 */
  unsigned int cchildren = 0;
    
//   printf("Root Window\n");
  root = DefaultRootWindow( kapp->getDisplay() );
//   printf("Query root tree\n");

  // Switch to "friendly" error handler.
  if (oldErrorHandler == 0L)
      oldErrorHandler = XSetErrorHandler(myErrorHandler);
  XQueryTree( kapp->getDisplay(), root, &root, &parent, &children, &cchildren );
    
  for ( uint i = 0; i < cchildren; i++ )
  {
	if ( children[i] == debugWin ) {}
// 	  printf("******************** root id = %ld *********************\n",children[i] );
      else
      {
	  XEvent Event;

	  /* [KDE1 Revival 2026] 不再跳过未映射窗（桌面拖放失灵根治）：
	   * 1999 年原逻辑只向"已映射"的根子窗广播 DndRootProtocol——但
	   * 接收方 KRootWidget 的宿主窗是永不映射的隐藏窗（drop zone 挂
	   * 其上，经 kapp 的 x11EventFilter 路由），广播永远送不到；历史
	   * 会话"偶尔能拖动"纯系图标窗恰未被 WM 装框而成为根子窗顶替
	   * 接收的偶然（复刻环境探针实锤：广播发出、slotDropEvent 零触
	   * 发）。XSendEvent 对未映射窗合法送达其客户端，无 DND 处理器
	   * 的进程（kpanel 等）收下即弃，无副作用。 */
	  Event.xclient.type              = ClientMessage;
	  Event.xclient.display           = kapp->getDisplay();
	  Event.xclient.message_type      = kapp->getDndRootProtocolAtom();
	  Event.xclient.format            = 32;
	  Event.xclient.window            = children[ i ];
	  Event.xclient.data.l[0]         = dndType;
	  Event.xclient.data.l[1]         = (long) time( 0L );
	  Event.xclient.data.l[2]         = 0;
	  Event.xclient.data.l[3]         = _x;
	  Event.xclient.data.l[4]         = _y;
	  XSendEvent( kapp->getDisplay(), children[ i ], True, NoEventMask, &Event);
	  /* [KDE1 Revival 2026] XSync 移出循环：原先每向一个根子窗投递一次就同步一次（每次一个
	   * 服务器往返），根子窗上百时一次松手要等数十至上百毫秒；XSendEvent 的 BadWindow 错误
	   * 会在循环后的这一次 XSync 统一送交上面的友好错误处理器，语义不变 */
	  }
  }
  XSync( kapp->getDisplay(), FALSE );	
  if (children)
    XFree(children); /* [KDE1 Revival 2026] XQueryTree 返回的子窗列表原从不释放，每次桌面拖放泄漏一份 */
  (void)XSetErrorHandler(oldErrorHandler);
  oldErrorHandler = 0L;
//   printf("Done\n");
  
  // Clean up.
  rootDropEvent();
}

void KDNDWidget::rootDropEvent()
{
  if ( dndIcon != 0L )
	delete dndIcon;
  dndIcon = 0L;
  
  if ( dndData != 0L )
	delete [] dndData;
  dndData = 0L;
}

KDNDWidget::~KDNDWidget()
{
  if ( dndData != 0L )
     delete [] dndData;
}

KDNDIcon::KDNDIcon( QPixmap &_pixmap, int _x, int _y ) :
  QWidget( 0L, 0L, WStyle_Customize | WStyle_Tool | WStyle_NoBorder )
{
  pixmap = _pixmap;
  
  setGeometry( _x, _y, _pixmap.width(), _pixmap.height() );
  show();
}


KDNDIcon::KDNDIcon( const KDNDIcon& icon ) : QWidget()
{
  pixmap = icon.pixmap; // implicitly ref-counted
}


KDNDIcon& KDNDIcon::operator= ( const KDNDIcon& icon )
{
  if( this != &icon )
	pixmap = icon.pixmap;

  return *this;
}


void KDNDIcon::paintEvent( QPaintEvent * ) 
{
  bitBlt( this, 0,0, &pixmap );
}

void KDNDIcon::resizeEvent( QResizeEvent * )
{
  if ( pixmap.mask() != 0L )
	XShapeCombineMask( x11Display(), winId(), ShapeBounding, 0, 0, 
					   pixmap.mask()->handle(), ShapeSet );
}

KDNDIcon::~KDNDIcon()
{
}

#include "drag.moc"

