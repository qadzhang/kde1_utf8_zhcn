//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef ARCH_H
#define ARCH_H

#include <qstring.h>
#include <qstrlist.h>
#include <qobject.h>
#include <qdialog.h>
#include <qpushbt.h>
#include <klocale.h>
#include <kapp.h>
#include <kprogress.h>

class ArkProcess;

class Arch : public QObject {
	Q_OBJECT
	
public slots:
	void setProgress( long int );

public:
	Arch();
	virtual ~Arch();
	virtual unsigned char setOptions( bool p, bool l, bool o ) = 0;
	virtual bool openArch( QString ) = 0;	/* [2026-12] 返回 FALSE：列目录的命令没跑起来或以失败告终 */
	virtual void createArch( QString ) = 0;
	virtual int addFile( QStrList *) = 0;
	virtual void extractTo( QString ) = 0;
	virtual void onlyUpdate( bool ) = 0;
	virtual void addPath( bool ) = 0;
	virtual const QStrList *getListing() = 0;
	virtual QString unarchFile( int , QString ) = 0;
	virtual void deleteFile( int ) = 0;
	virtual void newProgressDialog( long int, long int );
	virtual int isCanceled();
	/* [2026-12] 运行 proc 里排好的命令并读它的输出（见 arch.cc 的说明） */
	int runWithProgress( ArkProcess &proc, long int max );
	int runToFile( ArkProcess &proc, const QString &dest );
	virtual const char *getHeaders() = 0;
	virtual const char *getName() { return archname; };

protected:
	QString archname;
	bool perms, tolower, overwrite;

private:
	bool canceled;
	int total;
	QDialog *pd;
	KProgress *kp;

private slots:
	void cancel();
};

#endif /* ARCH_H */
