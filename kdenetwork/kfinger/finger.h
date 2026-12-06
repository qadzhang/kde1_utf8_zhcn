//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef __PROTOCOL
#define __PROTOCOL
#include <qstring.h>
#include <qsocketnotifier.h>
#include <qobject.h>
#include <ksock.h>
class FingerProtocol : public QObject {
Q_OBJECT
	public:
                /* [2026-11-29] 构造多带缓冲容量：readBuff 追加输出时据此封顶（KDE1 Revival 稳定性修复） */
                FingerProtocol(char * buff, unsigned int size);
		~FingerProtocol();
                int  writeString(QString st);
		bool stopFlag;
		bool connection(  const char * host,int port);

	protected:
                QSocketNotifier *sockNotif;
		char *s;
		char *buf;             // [2026-11-29] 缓冲区基址（s 的起点），用于计算剩余容量
		unsigned int bufSize;  // buff 的总容量（字节），s 不得越过 buf+bufSize-1
		int  sock;
	signals:
	  void update();
          void finish();
        public slots:
          void readBuff( int);
      };

#endif

