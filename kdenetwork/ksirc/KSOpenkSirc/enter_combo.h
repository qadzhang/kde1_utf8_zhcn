//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11-28] inherits/isA/queryList/child 所用的类名字符串补上 TQ 前缀：TQt3 的元对象
//   类名已全部改为 TQ 前缀，不带前缀的 "Q…" 永远匹配不上——这段按类名找对象/判类型的
//   代码自迁移以来一直静默失效（实测 TQt3 的 inherits("QLineEdit") 返回 0）
#ifndef ENTER_COMBO_H
#define ENTER_COMBO_H

#include <qcombobox.h>
#include <qevent.h>
#include <qkeycode.h>
#include <qlineedit.h>

class EnterCombo : public QComboBox {
  Q_OBJECT
public:
  EnterCombo ( QWidget * parent=0, const char * name=0 )
    : QComboBox(TRUE, parent, name)
    {
    }
  EnterCombo ( bool rw, QWidget * parent=0, const char * name=0 )
      : QComboBox(rw, parent, name)
      {
        QKeyEvent ke(Event_KeyPress, SHIFT|Key_Home, 0, 0);
        keyPressEvent(&ke);
      }

  virtual void show(){
    QComboBox::show();
    QLineEdit *ce = (QLineEdit*)child("combo edit", "TQLineEdit");  /* TQt3 migration: CHILD macro gone, use child() */  /* TQt3 迁移：按类名查找对象/判断类型的字符串必须带 TQ 前缀，见文件头 */
    if(ce)
      ce->selectAll();
  }
 
signals:
  void enterPressed();
  
protected:
  virtual void keyPressEvent( QKeyEvent *e );
};

#endif