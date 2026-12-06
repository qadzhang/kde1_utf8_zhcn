//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef PPOPMENU_H
#define PPOPMENU_H

class PPopupMenu;

#include "qpopmenu.h"
#include "pobject.h"
#include "pmessage.h"

#include "pframe.h"
#include "pmenudta.h"

extern "C" {
  // Init and setup code
  PObject *createWidget(CreateArgs &ca);
}

  /* [2026-11-29] 基类由 PTableView 改为 PFrame（KDE1 Revival，TQt3 适配）：TQt3 的 TQListBox 派生自
   * TQTableView 而非 port/ 的 Qt1 兼容类 TQtTableView，PTableView::widget() 的 TQtTableView* 与本类
   * 的 TQPopupMenu* 不构成协变返回（编译失败），且 PTableView::setWidget 的 inherits("TQtTableView")
   * 检查对 TQPopupMenu 必抛 errorInvalidSet。TQPopupMenu 是 TQFrame，改挂 PFrame 后语义一致
   * （PTableView::messageHandler 本身只转发到 PFrame） */
class PPopupMenu : public PFrame
{
  Q_OBJECT
public:
  PPopupMenu(PObject *child);
  virtual ~PPopupMenu();

  virtual void messageHandler(int fd, PukeMessage *pm);

  virtual void setWidget(QObject *_menu);
  virtual QPopupMenu *widget();


signals:
  void outputMessage(int fd, PukeMessage *pm);
  void widgetDestroyed(widgetId wI);

protected slots:
  void got_activated ( int itemId );

private:
  QPopupMenu *menu;
  PMenuData *pmd;

};

#endif
