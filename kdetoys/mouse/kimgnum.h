//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef __KIMAGELABEL__
#define __KIMAGELABEL__

#include <qframe.h>

class KImageNumber : public QFrame
{
    Q_OBJECT
public:
    
    KImageNumber(QString font,QWidget * parent=0, const char * name=0);
    
    KImageNumber(QString font, unsigned int num,unsigned int precision,
		 QWidget * parent=0,const char * name=0);
    
    virtual ~KImageNumber();
	
    void paintEvent(QPaintEvent*);
    virtual QSize sizeHint() const;

    
public slots:

    void setValue(double);

protected:

    double val;
    int precision;
    int numDigits;
    QString fontFile;
    QPixmap* fontPix;

    // 最近一次真正画上屏的数字串（与 paintEvent 的 %06.1f 格式一致）；
    // shown 为 FALSE 表示还没有上屏过。供 setValue() 判断「显示内容没变就不重画」
    QString shownText;
    bool shown;
};

#endif
