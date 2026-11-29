//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#include <qpixmap.h>
#include <qstring.h>
#include <kapp.h>

#include "trys.h"


Trys::Trys( QWidget *parent, const char *name )
        : QWidget( parent, name )
{
  QString pixDir;
  pixDir = (KApplication::kde_datadir());
  pixDir.append("/ksnake/pics/");
  pixmap.load(pixDir + "samy.xpm");
  snakes = 2;
  repaint();
}

void Trys::paintEvent( QPaintEvent *)
{
  for ( int x = 0; x < snakes; x++)
      bitBlt(this, 30+ ( (pixmap.width()+16)*x), 2,
	     &pixmap, 0, 0, pixmap.width(), pixmap.height());
}

void Trys::set(int i)
{
  snakes = i;
  repaint();
}

#include "trys.moc"
