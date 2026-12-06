//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef TAR_H
#define TAR_H

#include "arch.h"
#include <unistd.h>
#include "arkprocess.h"

/* [KDE1 Revival 2026-12] 归档扩展名对应的压缩程序与参数（表在 tar.cc） */
struct TarCompressor {
	const char *ext;		/* 扩展名（小写、带点） */
	const char *pack;		/* 压紧时运行的程序；0 = 纯 tar，不走压缩程序 */
	const char *unpack;		/* 解开时运行的程序 */
	const char *packArgs;		/* 直接调用它压紧时给的参数（后面跟输入文件，输出到标准输出） */
	const char *unpackArgs;		/* 直接调用它解开时给的参数 */
};

class TarArch : public Arch {

public:
	TarArch( QString );
	virtual ~TarArch();
	virtual unsigned char setOptions( bool p, bool l, bool o );
	virtual bool openArch( QString );
	virtual void createArch( QString );
	virtual int addFile( QStrList *);
	virtual void extractTo( QString );
	virtual void onlyUpdate( bool );
	virtual void addPath( bool );
	virtual const QStrList *getListing();
	virtual QString unarchFile( int, QString );
	virtual void deleteFile( int );
	virtual const char *getHeaders() { return klocale->translate( "Permissions\tOwner/Group\tSize        \tTimeStamp\tName\t" ); };
	static const TarCompressor *compressorFor( const QString &archname );

private:
	bool storefullpath;
	bool onlyupdate;
	QStrList *listing;
	QString tmpfile;
	bool compressed;		/* 真 = 归档文件是最新的，没有待写回的改动 */
	bool tmpready;		/* 真 = tmpfile 里已经是解开后的归档，可以直接在上面修改 */
	ArkProcess archProcess;
	QString tar_exe;

	int updateArch();
	bool createTmp();
	bool ensureTmp();
	QString memberName( int index );
	void addCompressOption();
};

#endif /* TAR_H */
