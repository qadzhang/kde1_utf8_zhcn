/* xwithdraw.c — ICCCM 合成撤回通知探针（回归电池 kwm unmapNotify 测试的配套工具）
 * Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
 *
 * ┌─ What : xwithdraw early|iconic|late —— 创建一个洋红色（0xFF00FF）顶层窗口并映射，按模式调用
 * │        XWithdrawWindow，等待 500ms 后输出该窗口的映射状态、父窗口是否为根窗，以及根窗对应坐标
 * │        的像素值（判断是否仍有窗口画面残留），退出码 0（全正常）或 1（未撤回 / 残留画面）。
 * │ Why  : 回归电池要守护 kwm 的 Manager::unmapNotify 对 ICCCM §4.1.4 根窗合成 UnmapNotify 的处理：
 * │        ① early：刚发出 XMapWindow 尚未映射完成即 XWithdrawWindow，旧 kwm 会丢弃发往根窗的合成
 * │          通知，随后处理队列里的 MapRequest 反把窗口映射出来留在框架里；
 * │        ② iconic：最小化状态下 XWithdrawWindow，窗口本就未映射，不产生发往框架的真实 UnmapNotify，
 * │          旧 kwm 同样丢弃合成通知、窗口永久留在框架里；
 * │        ③ late：正常映射后 XWithdrawWindow 的基线对照。
 * │ Who  : tests/gui/regression.py 的 t_kwm_withdraw_synthetic（现场编译到 $K1T_ROOT/tools/xwithdraw）。
 * │ When : 回归电池运行期间。
 * │ Where: 虚拟屏 :95（DISPLAY 由调用方经 run.sh 提供，不碰其他显示）。
 * │ How  : 伪代码：
 * │        1. 建洋红色（0xFF00FF）顶层窗 (200,150 300×200)，设 USPosition|USSize，XMapWindow + XFlush
 * │        2. 按模式执行撤回：
 * │           - early ：不等待映射完成，立即 XWithdrawWindow + XSync
 * │           - iconic：等到 IsViewable 后 XIconifyWindow + 等 150ms，再 XWithdrawWindow + XSync
 * │           - late  ：等到 IsViewable 后稍等 5ms，再 XWithdrawWindow + XSync
 * │        3. 等待 500ms 让 kwm 与合成器处理完毕
 * │        4. XGetWindowAttributes 查 map_state、XQueryTree 查父窗是否为根窗、XGetImage 查根窗像素
 * │        5. 打印一行结果「mode=... mapped=0/1 parent_root=0/1 pixel=0x......」，清理窗口后返回状态码
 * └──────────────────────────────────────────────────────────────────────────── */

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    const char *mode = argc > 1 ? argv[1] : "early";
    Display *d = XOpenDisplay(NULL);
    if (!d) {
        fprintf(stderr, "xwithdraw: 无法打开显示（DISPLAY=%s）\n", getenv("DISPLAY") ? getenv("DISPLAY") : "(未设)");
        return 2;
    }
    int scr = DefaultScreen(d);
    Window root = DefaultRootWindow(d);
    int X = 200, Y = 150, W = 300, H = 200;
    XSetWindowAttributes a;
    a.background_pixel = 0xFF00FFUL;
    a.event_mask = StructureNotifyMask | ExposureMask;
    Window w = XCreateWindow(d, root, X, Y, (unsigned) W, (unsigned) H, 0,
                             CopyFromParent, InputOutput, CopyFromParent,
                             CWBackPixel | CWEventMask, &a);
    XStoreName(d, w, "k1xwithdraw");
    XClassHint *ch = XAllocClassHint();
    if (ch) {
        ch->res_name = (char *) "k1xwithdraw";
        ch->res_class = (char *) "K1XWithdraw";
        XSetClassHint(d, w, ch);
        XFree(ch);
    }
    XSizeHints sh;
    memset(&sh, 0, sizeof sh);
    sh.flags = USPosition | USSize;
    sh.x = X; sh.y = Y; sh.width = W; sh.height = H;
    XSetWMNormalHints(d, w, &sh);

    XMapWindow(d, w);
    XFlush(d);

    XWindowAttributes wa;
    if (strcmp(mode, "early") == 0) {
        XWithdrawWindow(d, w, scr);
        XSync(d, False);
    } else if (strcmp(mode, "iconic") == 0) {
        for (int i = 0; i < 400; i++) {
            XGetWindowAttributes(d, w, &wa);
            if (wa.map_state == IsViewable) break;
            usleep(2000);
        }
        usleep(80000);
        XIconifyWindow(d, w, scr);
        XSync(d, False);
        usleep(150000);
        XWithdrawWindow(d, w, scr);
        XSync(d, False);
    } else {
        for (int i = 0; i < 400; i++) {
            XGetWindowAttributes(d, w, &wa);
            if (wa.map_state == IsViewable) break;
            usleep(2000);
        }
        usleep(5000);
        XWithdrawWindow(d, w, scr);
        XSync(d, False);
    }

    usleep(500000);

    XGetWindowAttributes(d, w, &wa);
    Window rr = None, pr = None, *kids = NULL;
    unsigned nk = 0;
    XQueryTree(d, w, &rr, &pr, &kids, &nk);
    if (kids) XFree(kids);

    XWindowAttributes ra;
    XGetWindowAttributes(d, root, &ra);
    int px = 0, py = 0;
    XTranslateCoordinates(d, w, root, W / 2, H / 2, &px, &py, &rr);
    int sx = (px >= 0 && px < ra.width) ? px : (X + W / 2);
    int sy = (py >= 0 && py < ra.height) ? py : (Y + H / 2);
    XImage *im = XGetImage(d, root, sx, sy, 1, 1, AllPlanes, ZPixmap);
    unsigned long pix = im ? (XGetPixel(im, 0, 0) & 0xFFFFFFUL) : 0xDEADUL;
    if (im) XDestroyImage(im);

    int mapped = (wa.map_state != IsUnmapped) ? 1 : 0;
    int parent_root = (pr == root) ? 1 : 0;
    int residue = (pix == 0xFF00FFUL) ? 1 : 0;
    printf("mode=%s mapped=%d parent_root=%d residue=%d pixel=0x%06lx\n",
           mode, mapped, parent_root, residue, pix);

    XDestroyWindow(d, w);
    XSync(d, False);
    XCloseDisplay(d);
    return (!mapped && parent_root && !residue) ? 0 : 1;
}
