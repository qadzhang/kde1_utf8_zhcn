/* kcomposite.cpp — 会话合成器协作接口实现
 * Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
 * 接口语义见 kcomposite.h 头注释。 */

#include "kcomposite.h"
#include "kapp.h"
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <stdio.h>
#include <string.h>

/* noteRootDraw 累计的包围盒；k_have=0 表示尚无记录 */
static int k_have = 0;
static int k_x0, k_y0, k_x1, k_y1;

/* ┌─ What : 取（并缓存）一个 X 原子
 * │ Why  : XInternAtom 每次都是一次服务器往返；这些原子进程内恒定，缓存之。
 * │ How  : 静态缓存首次 interned；若为 None（显示尚未就绪等）下次重试。 */
static Atom kcomposite_atom( const char *name, Atom *cache )
{
  if ( *cache == None && qt_xdisplay() )
    *cache = XInternAtom( qt_xdisplay(), name, False );
  return *cache;
}

/* ┌─ What : 判断本屏是否运行着合成管理器
 * │ How  : 伪代码：无显示 → false；拼出本屏的选择权名 _NET_WM_CM_S<screen>；
 * │        查询属主，非 None 即有合成器。 */
bool KComposite::active()
{
  Display *dpy = qt_xdisplay();
  char name[40];

  if ( !dpy )
    return false;
  sprintf( name, "_NET_WM_CM_S%d", DefaultScreen( dpy ) );
  Atom a = XInternAtom( dpy, name, False );
  return a != None && XGetSelectionOwner( dpy, a ) != None;
}

/* ┌─ What : 请合成器重绘根窗的这块屏幕区域
 * │ When : XOR 交互收笔后；经典模式下直接返回（根窗 XOR 自洽，无需修复）
 * │ How  : 伪代码：
 *   1. 无合成器 → 返回
 *   2. 组 ClientMessage（类型 _KDE1_COMPOSITOR_REPAIR，32 位格式，l[0..3]=x,y,w,h）
 *   3. 发往根窗，事件掩码 SubstructureNotifyMask——合成器与 kwm 一样订阅了根窗的
 *      子结构事件，故能收到；kwm 对该消息类型不识别，自然忽略
 *   4. XFlush 立即送出 */
void KComposite::repairRoot( int x, int y, int w, int h )
{
  Display *dpy = qt_xdisplay();
  static Atom repair = None;
  XEvent ev;

  if ( !dpy || !active() )
    return;
  memset( &ev, 0, sizeof(ev) );
  ev.xclient.type = ClientMessage;
  ev.xclient.window = qt_xrootwin();
  ev.xclient.message_type = kcomposite_atom( "_KDE1_COMPOSITOR_REPAIR", &repair );
  ev.xclient.format = 32;
  ev.xclient.data.l[0] = x;
  ev.xclient.data.l[1] = y;
  ev.xclient.data.l[2] = w;
  ev.xclient.data.l[3] = h;
  XSendEvent( dpy, qt_xrootwin(), False, SubstructureNotifyMask, &ev );
  XFlush( dpy );
}

/* ┌─ What : 记录一块"刚在根窗上画过 XOR 线"的屏幕矩形
 * │ How  : 纯内存的包围盒累加，零 X 调用——拖动的每一步都调得起。 */
void KComposite::noteRootDraw( int x, int y, int w, int h )
{
  if ( w <= 0 || h <= 0 )
    return;
  if ( !k_have ) {
    k_x0 = x; k_y0 = y; k_x1 = x + w; k_y1 = y + h;
    k_have = 1;
    return;
  }
  if ( x < k_x0 ) k_x0 = x;
  if ( y < k_y0 ) k_y0 = y;
  if ( x + w > k_x1 ) k_x1 = x + w;
  if ( y + h > k_y1 ) k_y1 = y + h;
}

/* ┌─ What : 把累计包围盒交给合成器重绘并清空
 * │ How  : 伪代码：无记录或无合成器 → 清空返回；否则 repairRoot(包围盒外扩 4px)
 * │        （外扩容纳 XOR 线宽与抖动）；清空累计。 */
void KComposite::repairNotedRoot()
{
  int have = k_have, x0 = k_x0, y0 = k_y0, x1 = k_x1, y1 = k_y1;
  k_have = 0;
  if ( !have || !active() )
    return;
  repairRoot( x0 - 4, y0 - 4, ( x1 - x0 ) + 8, ( y1 - y0 ) + 8 );
}
