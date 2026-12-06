//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <qdir.h>
#include <qstring.h>
#include <qlist.h>
#include <qstrlist.h>
#include <qpixmap.h>
#include <qimage.h>
#include <qbitmap.h>

#include <kapp.h>

#include "levels.h"

Levels *leV = 0;

Levels::Levels()
{

    leV = this;

    QString levelDir;
    levelDir = (KApplication::kde_datadir());
    levelDir.append("/ksnake/levels/");

    QDir d(levelDir);
    d.setFilter( QDir::Files );
    d.setSorting( QDir::Name );

    QString *s = new QString("dummy");
    list.insert(0, s);

    for ( unsigned int i=0; i<d.count(); i++ ) {
	QString *s = new QString;
	s->sprintf("%s/%s",(const char*)d.absPath(),  (d[i]).utf8().data() );
	list.append(s);
    }

    d.cd (QDir::homeDirPath() );
    if ( d.cd(".kde/share/apps/ksnake") ) {
	for ( unsigned int i=0; i<d.count(); i++ ) {
	    QString *s = new QString;
	    s->sprintf("%s/%s",(const char*)d.absPath(),  (d[i]).utf8().data() );
	    list.append(s);
	}
    }

}

int Levels::max()
{
    return ( list.count() -1 );
}

/* ┌─ What: 按关卡号取关卡图；关卡号越界时返回空图
   │ Why  : list.at(at) 越界返回 0，原代码接着对它取 ->data() 就是空指针解引用。
   │         可达的越界来源：配置里的 StartingRoom 被手改（或存过自定义关卡的
   │         编号，之后文件被删），「开新局」走到 create(Room) 时崩溃，或打开
   │         「起始房间」对话框时崩溃；关卡目录为空时 list 里只有占位项
   │ Who  : Level::createRoom()（开局/换关）、StartRoom::loadPixmap()（对话框预览）
   │ When : 每次读取关卡图
   │ Where: ksnake/levels.cpp
   │ How  : 伪代码——at 不在 [0, count) → 返回空 QImage / QPixmap；否则照常加载 */
QImage Levels::getImage(int at)
{
    if (at < 0 || at >= (int)list.count())
	return QImage();
    QString *path = list.at(at);
    QBitmap bitmap(path->data());
    QImage image = bitmap.convertToImage();
    return image;
}

QPixmap Levels::getPixmap(int at)
{
    if (at < 0 || at >= (int)list.count())
	return QPixmap();
    QString *path = list.at(at);
    QPixmap pixmap(path->data());
    return pixmap;
}
