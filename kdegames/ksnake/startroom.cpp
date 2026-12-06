//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <stdlib.h>

#include <qpushbt.h>
#include <qlabel.h>
#include <qframe.h>
#include <qpixmap.h>
#include <qwmatrix.h>
#include <qdstream.h>
#include <qfile.h>
#include <qstring.h>

#include <kapp.h>

#include "levels.h"
#include "startroom.h"
#include "lcdrange.h"


StartRoom::StartRoom( int init, int *newRoom, QWidget *parent, const char *name)
    : QDialog( parent, name, TRUE )
{

    setCaption(klocale->translate("Snake Race Starting Room"));

    nr = newRoom;

    QPushButton *okButton  = new QPushButton(this);
    okButton->setText(klocale->translate("OK"));
    okButton->setFixedSize(okButton->size());
    okButton->setGeometry(60,170, 100, 100);
    connect( okButton, SIGNAL(clicked()), SLOT(ok()) );

    QPushButton *cancelButton  = new QPushButton(this);
    cancelButton->setText(klocale->translate("Cancel"));
    connect( cancelButton, SIGNAL(clicked()), SLOT(accept()) );
    cancelButton->setFixedSize(cancelButton->size());
    cancelButton->setGeometry(180,170, 100, 100);

    roomRange = new LCDRange(this);
    roomRange->setRange(1, leV->max());
    roomRange->setText(klocale->translate("Starting Room"));
    roomRange->setFixedSize(100, 100);
    roomRange->setGeometry(60,30, 115, 125);

    picture = new QLabel(this);
    picture->setFrameStyle( QFrame::Panel | QFrame::Raised );
    picture->setGeometry(180,10, 115, 115);

    QFrame *separator = new QFrame(this);
    separator->setFrameStyle( QFrame::HLine | QFrame::Sunken );
    separator->setGeometry( 20, 150, 300, 4 );

    connect( roomRange, SIGNAL(valueChanged(int)), SLOT(loadPixmap(int)));

    /* [KDE1 Revival 2026-12] 原写作 loadPixmap( init )：init 是配置里的起始房间号，
       没有经过滚动条范围的夹取；它越界（被手改、或存过的自定义关卡已删）时
       Levels::getPixmap 拿不到路径。改用滚动条夹过的当前值 */
    roomRange->setValue( init );
    loadPixmap( roomRange->value() );
    setFixedSize(340, 220);
}

void StartRoom::ok()
{
    *nr = roomRange->value();
    accept();
}

void StartRoom::loadPixmap(int i)
{
    QPixmap pixmap = leV->getPixmap(i);
    QWMatrix m;
    m.scale( (double)3, (double)3 );
    pixmap = pixmap.xForm( m );
    picture->setPixmap(pixmap);
}

#include "startroom.moc"
