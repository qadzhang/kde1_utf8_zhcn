//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef IOCONTROL_H
#define IOCONTROL_H

#include <qobject.h>
#include <qwidget.h>
#include <qsocketnotifier.h>  
#include <qdict.h>

#include <kapp.h>
#include <kprocess.h>

class KSircIOController;

#include "messageReceiver.h"
#include "ksircprocess.h"

class KSircIOController : public QObject
{

  Q_OBJECT
  friend class KSircProcess;
public:
  KSircIOController(KProcess *, KSircProcess *);
  virtual ~KSircIOController();


public slots:
  virtual void stdout_read(KProcess *proc, char *_buffer, int buflen);
  virtual void stderr_read(KProcess *proc, char *_buffer, int buflen);

  virtual void stdin_write(QString);

  virtual void sircDied(KProcess *);


protected slots:
  virtual void timerEvent ( QTimerEvent * );
  virtual void procCTS(KProcess *);

private:
  /* [2026-11-29] holder 改存「原始字节」：dsirc 输出按行重组必须在解码之前完成，
   * 否则跨 4K 读块边界的多字节 UTF-8 字符会在两块里各变成一个替换符（见 stdout_read） */
  TQCString holder;
  bool proc_CTS;
  KProcess *proc;
  KSircProcess *ksircproc;
  char *send_buf;

  QString buffer;

  QSocketNotifier *stdout_notif;   

  static int counter;

};

#endif
