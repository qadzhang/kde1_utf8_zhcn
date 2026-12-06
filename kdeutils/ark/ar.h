//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef ARARCH_H
#define ARARCH_H

#include <qstring.h>
#include <qstrlist.h>
#include <qobject.h>
#include "arch.h"
#include "arkprocess.h"

class ArArch : public Arch {

public:
	ArArch();
	virtual ~ArArch();
	virtual unsigned char setOptions( bool p, bool l, bool o );
	virtual bool openArch( QString );
	virtual void createArch( QString );
	virtual int addFile( QStrList *);
	virtual void extractTo( QString );
	virtual void onlyUpdate( bool );
	virtual void addPath( bool );
	virtual const QStrList *getListing();
	virtual QString unarchFile( int , QString );
	virtual void deleteFile( int );
	virtual const char *getHeaders() { return klocale->translate( "Permissions\tOwner/Group\tSize      \tTimeStamp         \tName\t"); };
private:
	ArkProcess archProcess;
	QStrList *listing;
	bool onlyupdate;
	bool storefullpath;
	QString memberName( int pos );
};

#endif /* AARCH_H */
