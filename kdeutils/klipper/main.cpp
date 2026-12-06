/* -------------------------------------------------------------

   Klipper - Cut & paste history for KDE

   (C) by Andrew Stanley-Jones

   Generated with the KDE Application Generator

 ------------------------------------------------------------- */


//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "mykapp.h"
#include <ktopwidget.h>
#include <kwm.h>
#include <qwidcoll.h>   /* TQWidgetList：会话恢复时枚举顶层窗口用 */

#include "toplevel.h"


int main(int argc, char *argv[])
{
  MyKApplication app(argc, argv, "klipper");

  TopLevel *toplevel=0;

  if (app.isRestored())
      RESTORE(TopLevel)
  else {
      // no session management: just create one window
      toplevel = new TopLevel();
  }

  /* ┌─ [KDE1 Revival 2026-12] 会话恢复时 toplevel 仍为 0
  // │  What : 带会话恢复启动（klipper -session …）时从已恢复的顶层窗口里找回第一个 TopLevel
  // │  Why  : RESTORE 宏自己 new TopLevel() 并 restore(n)，不经由局部变量 toplevel——
  // │        原实现紧接着取 toplevel->globalKeys，对空指针解引用，恢复会话时一启动就段错误
  // │  When : 仅会话恢复路径；非恢复路径行为不变
  // │  How  : 伪代码：toplevel 为空 → 遍历顶层窗口，类名是 TopLevel 的第一个即取用；
  // │        仍为空（恢复失败）→ 跳过接线的几步，不再解引用 */
  if (!toplevel) {
      TQWidgetList *widgets = app.topLevelWidgets();
      for ( TQWidget *w = widgets->first(); w; w = widgets->next() )
        if ( w->inherits( "TopLevel" ) ) { toplevel = (TopLevel *)w; break; }
      delete widgets;
  }

  if (toplevel) {
    // the widget handling the global keys
    app.setGlobalKeys( toplevel->globalKeys );

    KWM::setDockWindow(toplevel->winId());
    toplevel->show();
  }

  app.enableSessionManagement( TRUE );
  app.setTopWidget(new QWidget);

  return app.exec();
}
