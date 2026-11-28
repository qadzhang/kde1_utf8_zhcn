#ifndef KCOMPOSITE_H
#define KCOMPOSITE_H

/* kcomposite.h — 会话合成器（kcompmgr）协作接口
 * Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
 *
 * ┌─ What : KDE1 进程与会话合成器之间的最小协作点：查询合成器是否在运行、
 * │        以及"根窗 XOR 画线"收笔后请合成器把扫过的区域重画一遍。
 * │ Why  : KDE1 的合成器把窗口画面保存在离屏像素图里统一合成，KDE1 各程序无需
 * │        感知合成过程；唯一的交界是 1999 年遗留下来的三处"根窗 XOR 画线"
 * │        （kwm 透明拖动轮廓、krootwm 桌面橡皮筋框选、KToolBoxManager 工具条
 * │        拖拽轮廓）。覆盖窗与根窗共用屏幕像素存储，这些线条照常即时可见、
 * │        XOR 自擦除也成立；但若拖动期间合成器恰好重绘了线条所在区域，线条被
 * │        按壁纸重铺掉，随后的 XOR"擦除"反而留下反色残余。收笔后调用
 * │        repairNotedRoot() 请合成器把整块扫过的区域重画一遍即可清除。
 * │ Who  : kwm（drag.C）、krootwm（select_rectangle）、KToolBoxManager
 * │ When : 每次根窗 XOR 画线时 noteRootDraw()；交互结束、最后一次异或画线之后
 * │        repairNotedRoot()。经典模式（无合成器）下两者均为零开销空操作
 * │ Where: kdelibs/kdecore，编入 libkdecore
 * └────────────────────────────────────────────────────────────────────────── */

class KComposite {
public:
  /** 本屏是否已有合成管理器在运行（EWMH 选择权 _NET_WM_CM_S<n> 有属主）。 */
  static bool active();

  /** 请求合成器重新合成根窗的这块屏幕矩形（屏幕像素坐标）。无合成器时直接返回。 */
  static void repairRoot( int x, int y, int w, int h );

  /**
   * 记录一块"刚在根窗上画过 XOR 线"的屏幕矩形。只累加包围盒，不做任何 X 调用，
   * 可在拖动的每一步调用。
   */
  static void noteRootDraw( int x, int y, int w, int h );

  /**
   * 把 noteRootDraw() 累计的包围盒交给合成器重绘，然后清空累计。
   * 在一轮 XOR 交互彻底结束（最后一次擦除画线并 XFlush 之后）调用。
   */
  static void repairNotedRoot();
};

#endif
