
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include<stdlib.h>

#include<qstring.h>
#include<qtooltip.h>
#include<qpainter.h>
#include<qcolor.h>
#include<qapp.h>
#include<kprocess.h> /* [2026-11-29] runDetached：以 KProcess 取代 system() */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

//#include"qaudio.h"

#include"kornbutt.h"
#include"kmailbox.h"
#include"kornset.h"

#include"X11/Xlib.h"

/* [2026-11-29] 后台执行用户配置的 shell 命令（KDE1 Revival 流畅性修复）
 * What : 以 /bin/sh -c <cmd> 启动子进程且不等待其结束
 * Why  : 原 system() 同步等待——新邮件提示音播放/邮件阅读器运行期间 korn 界面冻结、
 *        轮询停止；命令是用户在 korn 设置里填的（可含 shell 语法与管道），故保留经 sh
 *        解释的语义，只去掉「等待」
 * How  : KProcess 栈对象，DontCare 模式（析构不发 SIGKILL，子进程自成进程组） */
static void runDetached(const QString &cmd)
{
	KProcess proc;
	proc.setExecutable("/bin/sh");
	proc << "-c" << cmd.data();
	proc.start(KProcess::DontCare);
}

KornButton::KornButton(QWidget *parent, KornSettings *settings)
	: KButton(parent, "kornbutton")
{
	_box= new KMailBox(settings->file(), settings->pollTime() );

	_audio= new QString( settings->audioCmd() );
	_cmd= new QString( settings->clickCmd() );
	
	if( settings->soundFile() != NULL )
		_sound = new QString( settings->soundFile() );	
	else
		_sound = 0;  /* TQt3 迁移 */


	_lastNum = 0;  /* TQt3 迁移 */
	_reversed = false;
	
	QToolTip::add( this, settings->caption() );

	connect(_box, SIGNAL( changed( int ) ), this, SLOT( setNumber( int )));
	connect(this, SIGNAL( leftClick() ), this, SLOT( runIfUnread() ));
	connect(this, SIGNAL( doubleClick() ), SLOT( runCommand() ));
//	connect(this, SIGNAL( rightClick() ), SLOT( runCommand() ));

	_box->start();

	if( settings->noMouse() ) {
		XSelectInput( x11Display(), handle(), ExposureMask 
				| StructureNotifyMask );
	}
}

KornButton::~KornButton()
{
	delete _audio;
	delete _cmd;
	delete _box;

	if( _sound != 0 )
		delete _sound;
}

void KornButton::setNumber(int num)
{
//	tqDebug("setNumber called with %d", num);

	if( num == _lastNum ) 
		return;

	if( (num && !_lastNum) || (!num && _lastNum) ) {
		_reversed = ! _reversed;	
//		tqDebug("reversed now %d", _reversed);

#if 0
		if( _reversed ){
			setPalette( QPalette( QColor(80,80,80) ) );
		} 
		else 
			setPalette( *(QApplication::palette()) );
#endif
	}

#if 0
	if( _sound != NULL )
		QAudio::play(_sound->data(), 50 );
#endif
	
	if(num > _lastNum && !_audio->isEmpty() )
		runDetached( *_audio );  /* [2026-11-29] 原 system()，见 runDetached 注释 */
		
	_lastNum = num;

	adjustSize();
	repaint();

}

#if 0
void KornButton::drawButton( QPainter *painter )
{
	tqDebug("drawButton called");
}
#endif

void KornButton::drawButton( QPainter *painter )
{
	QString *str= new QString;

	str->setNum(_lastNum);

//	tqDebug( "drawButtonLabel called (lastNum = %s)", str->data() );

	if( _reversed ){

		painter->fillRect(1, 1, width()-1, height()-1,
			colorGroup().foreground() );

		painter->setPen( colorGroup().background() );
	}
	else {
		painter->setPen( colorGroup().foreground() );
	}

	painter->drawText(0, 0, width(), height(), AlignCenter, 
		str->data() );

	delete str;

	KButton::drawButton ( painter );
}

void KornButton::runCommand()
{
	if(!_cmd->isEmpty() )
		runDetached( *_cmd );  /* [2026-11-29] 原 system()，见 runDetached 注释 */
}

void KornButton::mouseDoubleClickEvent( QMouseEvent * )
{
	emit doubleClick();
}

void KornButton::mouseReleaseEvent( QMouseEvent *event )
{
	KButton::mouseReleaseEvent( event );
	KButton::leaveEvent( event );

	switch ( event->button() ) {
		case LeftButton:	
			emit leftClick();
			break;

		case RightButton:
			emit rightClick();
			break;
	}
}

void KornButton::runIfUnread()
{
	_box->reread();

	if( _box->unreadMessages() != 0 )
		runCommand();
}

#include "kornbutt.moc"
