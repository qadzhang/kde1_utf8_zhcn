//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11-28] inherits/isA/queryList/child 所用的类名字符串补上 TQ 前缀：TQt3 的元对象
//   类名已全部改为 TQ 前缀，不带前缀的 "Q…" 永远匹配不上——这段按类名找对象/判类型的
//   代码自迁移以来一直静默失效（实测 TQt3 的 inherits("QLineEdit") 返回 0）
#include "ptablevw.h"

PObject *createWidget(CreateArgs &ca)
{
  tqWarning("Table View is abstract class, cannot create an object from it!!!");
  PTableView *pt = new  PTableView(ca.parent);
  pt->setWidget(0);
  pt->setWidgetId(ca.pwI);
  return pt;
}


PTableView::PTableView(PObject *parent)
  : PFrame(parent)
{
  //  tqDebug("PTableView PTableView called");
  tbl = 0;  /* TQt3 迁移 */
  setWidget(tbl);
}

PTableView::~PTableView()
{
  // don't delete the widget since none acutally exists.
  // delete widget();     // Delete the frame
  //  tbl=0;          // Set it to 0
//  setWidget(tbl); // Now set all widget() calls to 0.
}

void PTableView::messageHandler(int fd, PukeMessage *pm)
{
//  PukeMessage pmRet;
  switch(pm->iCommand){
      /*
       case PUKE_LINED_SET_MAXLENGTH:
       if(widget() == 0){
       tqDebug("PTableView: No Widget set");
       return;
       }
       widget()->setMaxLength(pm->iArg);
       pmRet.iCommand = - pm->iCommand;
       pmRet.iWinId = - pm->iWinId;
       pmRet.iArg = widget()->maxLength();
       emit outputMessage(fd, &pmRet);
       break;
       */
  default:
    PFrame::messageHandler(fd, pm);
  }
}

void PTableView::setWidget(QObject *_tbv)
{
  if(_tbv != 0 && _tbv->inherits("TQtTableView") == FALSE)  /* TQt3 迁移：类名字符串须与元对象类名一致；QTableView 经 port/ 映射为 TQtTableView（移植自 r14.0.0 attic 的 TQTableView），故是 "TQtTableView" */
    throw(errorInvalidSet(_tbv, className()));

  tbl = (QTableView *) _tbv;
  if(tbl != 0){
  }
  PFrame::setWidget(_tbv);

}


QTableView *PTableView::widget()
{
  return tbl;
}


#include "ptablevw.moc"

