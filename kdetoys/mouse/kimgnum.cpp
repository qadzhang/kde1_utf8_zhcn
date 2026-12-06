//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <stdio.h>

#include "kimgnum.h"

#include <qpixmap.h>

KImageNumber::KImageNumber(QString font,QWidget* parent,const char* name) :
    QFrame(parent,name)
{
    val=0.0;
    fontFile=font;
    fontPix=NULL;
    numDigits=-1;
    precision=-1;
    shown=FALSE;

    fontPix=new QPixmap(fontFile,"GIF",0);
}

KImageNumber::KImageNumber(QString font,			   
			   unsigned int num,
			   unsigned int prec,
			   QWidget* parent,const char* name) :
    QFrame(parent,name)
{
    val=0.0;
    fontFile=font;
    fontPix=NULL;
    precision=prec;
    numDigits=num;
    shown=FALSE;

    fontPix=new QPixmap(fontFile,"GIF",0);
}


KImageNumber::~KImageNumber()
{
    if(fontPix)
	delete fontPix;
}



void KImageNumber::paintEvent(QPaintEvent*)
{
    if(fontPix==NULL)
	fontPix=new QPixmap(fontFile,"GIF",0);

    int w=fontPix->width();
    int each=w/11;

    QString data;
    data.sprintf("%06.1f",val);

    // 记下这次真正画上屏的数字串，供 setValue() 去重
    shownText = data;
    shown = TRUE;

    const char* l=data;

    for(unsigned int i=0;i<strlen(l);i++) {

	int wl=l[i]-'0';
	if(l[i]=='.')
	    wl=10;
	
	int x=each*wl;
	
	bitBlt(this,i*each,0,fontPix,x,0,each,fontPix->height()); 
    }
}    

/*
 * ┌─ What : 只在「上屏用的数字串」变化时才重画
 * │  Why  : kodo 每次轮询到指针移动就把总里程、单程里程两个标签各设一次值，而调用方按 0.01 的
 * │         粒度判「变了」，屏幕只显示到 0.1——十次里有九次画面一个像素都没变却整幅重画。
 * │         原先每 10ms 轮询一次，指针一动就是每秒上百次 bitBlt。
 * │  Who  : Kodometer::refresh()（唯一调用方）
 * │  When : 每次 setValue()；缓存由 paintEvent() 在真正上屏时更新（暴露重画不经 setValue）
 * │  Where: kdetoys/mouse/kimgnum.cpp
 * │  How  : 伪代码——
 * │         1. 按上屏格式（%06.1f）格式化新值
 * │         2. 已上屏过且新串与上次上屏的串相同 → 只更新 val，不重画，返回
 * │         3. 否则更新 val 并重画；paintEvent 会把实际画出来的串记为「上次上屏」
 * │         部件隐藏期间的重画会被 Qt 丢弃，缓存不更新，下次设值仍会走第 3 步，重新显示时
 * │         由 Qt 自己整幅重画，内容不会陈旧。
 */
void KImageNumber::setValue(double v)
{
    QString data;
    data.sprintf("%06.1f",v);

    val=v;
    if (shown && data == shownText)
	return;

    repaint(false);
}

QSize KImageNumber::sizeHint() const
{
    if(!fontPix)
	return QSize(150,40);
    
    int w=fontPix->width();
    int each=w/11;

    QString data;
    data.sprintf("%06.1f",val);
    
    return QSize(strlen(data)*each,fontPix->height());
}

#include "kimgnum.moc"
