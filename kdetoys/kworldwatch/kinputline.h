//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef _KINPUTLINE_H_
#define _KINPUTLINE_H_


#include <qdialog.h>
#include <qlabel.h>
#include <qlined.h>
#include <qpushbt.h>


class KInputLine : public QDialog
{
  Q_OBJECT
  
public:

  KInputLine(QWidget *parent=0, QString text="", QString init="");
  ~KInputLine() {};

  /* ┌─ What : getText() 改为按值返回 QString（原来声明返回 const char*）
     │  Why  : TQt3 的 TQLineEdit::text() 按值返回 TQString，转成 const char* 得到的是那个临时
     │         对象内部缓冲区的地址；临时对象在 return 语句结束时析构，缓冲区随之释放——
     │         调用方 World::annotateFlag() 拿到的是悬空指针，再去构造 note 就是在读已释放的
     │         内存（文字开头被分配器的簿记数据覆盖成乱码）。Qt1 的 text() 直接返回内部指针，
     │         没有这个问题；按值返回 TQString 则拷贝一份，生命周期与调用方一致。
     │  Who  : World::annotateFlag()（唯一调用方）——`flags.at(i)->note = il.getText();`
     │  When : 对话框 exec() 返回 Accepted 之后
     │  Where: kdetoys/kworldwatch/kinputline.h
     │  How  : 伪代码——返回 lineedit->text()（TQString 按值拷贝） */
  QString getText() { return lineedit->text(); };
  
private:

  QLabel *label;
  QLineEdit *lineedit;
  QPushButton *ok, *cancel;          
};


#endif