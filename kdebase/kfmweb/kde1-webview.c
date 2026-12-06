/**********************************************************************
** kde1-webview.c
**
**   Written with GLM-5.3 (Z.ai) for the KDE1 Revival Project
**
**   kfm「新内核」视图：WebKit2GTK 经 XEMBED 嵌入 kfm 窗口
**
** ┌─ What : 以 GtkPlug 嵌入 kfm 提供的 XEmbed socket，承载 WebKitWebView
** │         渲染现代网页（完整 CSS/JS/HTTPS）；stdin 逐行接收导航命令
** │  Why  : kfm 1999 年的 KHTML 引擎无法打开现代网站（AGENTS.md §1
** │         目标 3「浏览器内核跟进」），WebKit2GTK 为新内核、原引擎保留
** │         旧内核，构成双内核；XEmbed 是 kfm(Qt1) 与 GTK 程序共存的
** │         唯一标准途径（最小原型已验证）
** │  Who  : 由 KfmGui::slotWebEngine fork/exec（参数：socket XID 与初始
** │         URL），stdin 管道与 kfm 通信
** │  When : 用户在 kfm「查看」菜单开启新内核时启动，关闭/退出 kfm 时随
** │         管道关闭而退出（stdin EOF 即 gtk_main_quit）
** │  Where: kdebase/kfmweb/，安装到 $KDE1_BINDIR
** │  How  : 伪代码：
** │         1. 解析 argv：socket XID、初始 URL
** │         2. GtkPlug(socket) 内放 WebKitWebView → 加载 URL → show
** │         3. stdin 监听（GUnixInputStream/GLib IO channel）：
** │            "URL <地址>" → 导航；其他行忽略
** │         4. stdin EOF → 退出（kfm 侧关闭管道或进程退出）
**********************************************************************/

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <gtk/gtk.h>
#include <gtk/gtkx.h>
#include <webkit2/webkit2.h>
#include <glib.h>
#include <X11/Xlib.h>		/* [KDE1 Revival 2026] XInitThreads/XID */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static WebKitWebView *g_web = NULL;
static Window g_socket_xid = None;	/* kfm 侧 socket 窗口，见 on_x_event */
static Window g_plug_xid = None;	/* 本进程 GtkPlug 窗口，见 on_x_event */

/* [KDE1 Revival 2026] stdin 管道关闭 = kfm 结束本视图：退出主循环。
   原先只 return FALSE 撤掉 watch，gtk_main() 仍继续跑——进程变成无窗口的孤儿，
   直到 socket 窗口被销毁才因 BadWindow 崩掉（Xvfb 隔离实测） */
static gboolean on_stdin(GIOChannel *src, GIOCondition cond, gpointer data)
{
    if (cond & (G_IO_HUP | G_IO_ERR)) {
        gtk_main_quit();
        return FALSE;
    }
    gchar *line = NULL;
    gsize len = 0;
    if (g_io_channel_read_line(src, &line, &len, NULL, NULL) == G_IO_STATUS_NORMAL) {
        if (g_web && line) {
            if (strncmp(line, "URL ", 4) == 0) {
                gchar *url = g_strstrip(line + 4);
                if (*url)
                    webkit_web_view_load_uri(g_web, url);
            }
        }
        g_free(line);
    }
    return TRUE;				/* 继续监听 */
}

/* [KDE1 Revival 2026] 嵌入方销毁 socket 时立即退出：
   XEmbed 规定客户端窗口归嵌入方（kfm）管理，kfm 关闭新内核会 XDestroyWindow(socket)，
   本进程的 plug 随之被服务器销毁。GDK 若自己处理这条 DestroyNotify，会走上
   「GdkWindow unexpectedly destroyed」→ 一串 critical → 对已销毁窗口发请求 BadWindow 崩溃。
   这里在 GDK 之前截下 socket/plug 的 DestroyNotify，直接 _exit(0)：窗口已不存在，
   没有任何需要清理的 X 资源，也不给 WebKit 的退出流程留下触碰死窗口的机会。 */
static GdkFilterReturn on_x_event(GdkXEvent *xevent, GdkEvent *event, gpointer data)
{
    XEvent *xe = (XEvent *)xevent;
    if (xe->type == DestroyNotify &&
        (xe->xdestroywindow.window == g_socket_xid || xe->xdestroywindow.window == g_plug_xid)) {
        gdk_window_remove_filter(NULL, on_x_event, NULL);
        _exit(0);
    }
    return GDK_FILTER_CONTINUE;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "用法: kde1-webview <socket-XID> [URL]\n");
        return 1;
    }
    /* [KDE1 Revival 2026] XCB 线程序列断言根治：本进程由 kfm(TQt3-mt)
     * fork+exec 而来，WebKit2GTK 的 UI 进程内存在多线程并发触碰 X 连接
     * （实测切换即 xcb_xlib_threads_sequence_lost 断言中止、WebKit 视图
     * 从未上屏）。gtk_init 之前显式 XInitThreads 让 libX11 进入线程安全
     * 模式（GTK 自身不代劳），并锁定 GDK 后端为 x11（避免 wayland 探测
     * 路径参与）；同时保持禁用合成模式。 */
    XInitThreads();
    g_setenv("GDK_BACKEND", "x11", TRUE);
    /* 无 DISPLAY 下的 XEMBED 子进程不抢主总线 */
    g_setenv("WEBKIT_DISABLE_COMPOSITING_MODE", "1", FALSE);
    gtk_init(&argc, &argv);

    g_socket_xid = (Window)atol(argv[1]);
    GtkWidget *plug = gtk_plug_new(g_socket_xid);
    g_web = WEBKIT_WEB_VIEW(webkit_web_view_new());
    gtk_container_add(GTK_CONTAINER(plug), GTK_WIDGET(g_web));
    gtk_widget_show_all(plug);
    /* 订阅 socket 的 StructureNotify：kfm 销毁它时本进程能收到 DestroyNotify（见 on_x_event） */
    {
        Display *dpy = GDK_DISPLAY_XDISPLAY(gdk_display_get_default());
        XSelectInput(dpy, g_socket_xid, StructureNotifyMask);
        gdk_display_flush(gdk_display_get_default());
        g_plug_xid = gdk_x11_window_get_xid(gtk_widget_get_window(plug));
        gdk_window_add_filter(NULL, on_x_event, NULL);
    }

    const char *url = argc > 2 ? argv[2] : "https://www.example.com";
    webkit_web_view_load_uri(g_web, url);

    GIOChannel *ch = g_io_channel_unix_new(STDIN_FILENO);
    g_io_add_watch(ch, G_IO_IN | G_IO_HUP | G_IO_ERR, on_stdin, NULL);
    g_io_channel_unref(ch);
    /* [2026-08-31] 移除 g_idle_add(quit_on_eof)：idle 回调在主循环第一次空闲即
       执行——曾导致 webview 一加载完就自杀退出（表现为新内核窗口闪退）。EOF
       退出语义由 IO watch 在收到 HUP 时 gtk_main_quit() 实现 */

    gtk_main();
    return 0;
}
