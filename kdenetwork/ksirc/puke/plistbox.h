//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef PLISTBOX_H
#define PLISTBOX_H

class PListBox;

#include <qlistbox.h>
#include "pmessage.h"
#include "pframe.h"
#include "controller.h"

// Init and setup code
extern "C" {
PObject *createWidget(CreateArgs &ca);
}

  /* [2026-11-29] 基类由 PTableView 改为 PFrame（KDE1 Revival，TQt3 适配）：TQt3 的 TQListBox 派生自
   * TQTableView 而非 port/ 的 Qt1 兼容类 TQtTableView，PTableView::widget() 的 TQtTableView* 与本类
   * 的 TQListBox* 不构成协变返回（编译失败），且 PTableView::setWidget 的 inherits("TQtTableView")
   * 检查对 TQListBox 必抛 errorInvalidSet。TQListBox 是 TQFrame，改挂 PFrame 后语义一致
   * （PTableView::messageHandler 本身只转发到 PFrame） */
class PListBox : public PFrame
{
  Q_OBJECT
 public:
  PListBox ( PObject * parent );
  virtual ~PListBox ();
  
  virtual void messageHandler(int fd, PukeMessage *pm);
  
  virtual void setWidget(QObject *_lb);
  virtual QListBox *widget();

  public slots:
    void highlighted(int);
    void selected(int);

  signals:
    void outputMessage(int fd, PukeMessage *pm);

protected:
  bool checkWidget();

private:
  QListBox *lb;
   
};

#endif
