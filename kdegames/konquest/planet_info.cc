//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <qlabel.h>
#include <qlayout.h>
#include <qcolor.h>
#include <qpalette.h>
#include <kapp.h>

#include <iostream>

#include "planet_info.h"
#include "planet_info.moc"

PlanetInfo::PlanetInfo( QWidget *parent, QPalette palette )
    : QFrame( parent  )
{
    setPalette( palette );

    name = new QLabel( this );
    name->setPalette( palette );

    owner = new QLabel( this );
    owner->setPalette( palette );

    ships = new QLabel( this );
    ships->setPalette( palette );

    production = new QLabel( this );
    production->setPalette( palette );

    kill_percent = new QLabel( this );
    kill_percent->setPalette( palette );

    clearDisplay();

    QVBoxLayout *layout = new QVBoxLayout( this );
    layout->addWidget( name );
    layout->addWidget( owner );
    layout->addWidget( ships );
    layout->addWidget( production );
    layout->addWidget( kill_percent );

    /* [KDE1 Revival 2026-12] 面板高度上限按五项信息的实际行高计算，不再是写死的 80 像素
       What : 激活布局后取它的高度提示作为面板的最大高度
       Why  : 80 像素是 1999 年 12 点位图字体的五行高度；现在的界面字体一行约 22 像素，五行要 110 像素，
              超出的部分被裁掉——「产量」「击杀率」两项完全看不见，「飞船」那行只剩上半截。
              面板右侧一列的高度远大于此（棋盘 450 像素高），放高不影响布局 */
    layout->activate();
    setMaximumSize( 32767, QMAX(80, layout->sizeHint().height()) );
}

PlanetInfo::~PlanetInfo()
{
    emptyPlanetInfoList();
}

void PlanetInfo::setPlanetList( PlanetList &newPlanets )
{
    emptyPlanetInfoList();

    PlanetListIterator itr( newPlanets );

    Planet *p;
    while( (p = itr()) ) {
        planet_info_buffer *stats = new planet_info_buffer;
        stats->planet = p;
        planet_stats.append( stats );
    }

    rescanPlanets();
}

void PlanetInfo::rescanPlanets( void )
{
    PlanetInfoListIterator itr( planet_stats );
    planet_info_buffer *p;

    while( (p = itr()) ) {
        p->production = p->planet->getProduction();
        p->ships = p->planet->getFleet().getShipCount();
        p->killRate = p->planet->getKillPercentage();
    }
}

void PlanetInfo::clearDisplay( void )
{
    QString temp;

    temp = i18n("Planet Name : ");
    name->setText( temp );

    temp = i18n("Owner : ");
    owner->setText( temp );

    temp = i18n("Ships : ");
    ships->setText( temp );

    temp = i18n("Production : ");
    production->setText( temp );

    temp = i18n("Kill Percent : ");
    kill_percent->setText( temp );

}

void PlanetInfo::emptyPlanetInfoList( void )
{
    planet_stats.first();
    
    planet_info_buffer *p;
    while( (p = planet_stats.take()) ) {
        delete p;
    }

}

void PlanetInfo::showPlanet( Planet *planet )
{
    if( planet->getPlayer()->isNeutral() ) {
        clearDisplay();
        
        QString temp;
        
        temp = i18n("Planet Name : ") + planet->getName();
        name->setText( temp );
        return;
    }
    
    /* [KDE1 Revival 2026-12] 飞船数、产量、杀伤率直接读行星的当前值，不再用回合开始时缓存的数字
       What : showPlanet 显示的是行星此刻的舰队数 / 产量 / 杀伤率
       Why  : planet_stats 里的三个数字只在开新一局与每次「结束回合」时重新扫描（rescanPlanets）。
              玩家刚从这颗星球派走一支舰队，把鼠标移回去看，飞船数还是派走之前的数目，要到下一个回合
              才更新——面板上写着的数字与实际不符。产量与杀伤率一局之内本就不变，一并直读 */
    QString nameToShow = planet->getName();

    PlanetInfoListIterator itr( planet_stats );
    planet_info_buffer *p;

    while( (p = itr()) ) {
        if( p->planet  == planet ) {

            QString temp;
            /* 中文说明：原为 p->ships / p->production / p->killRate（回合开始时的缓存），见上方说明 */
            int shipsNow = p->planet->getFleet().getShipCount();
            int productionNow = p->planet->getProduction();
            double killRateNow = p->planet->getKillPercentage();

            temp = i18n("Planet Name : ") + p->planet->getName();
            name->setText( temp );

            temp = i18n("Owner : ") + p->planet->getPlayer()->getName();
            owner->setText( temp );

            /* [2026-08-31] 翻译格式串走 kde_sprintf（TQString::sprintf 对格式串逐字节 Latin-1 升位，中文译文乱码） */
            temp = kde_sprintf( i18n("Ships : %d"),  shipsNow );
            ships->setText( temp );

            temp = kde_sprintf( i18n("Production : %d"), productionNow );
            production->setText( temp );

            temp = kde_sprintf( i18n("Kill Percent : %.3f"), killRateNow );
            kill_percent->setText( temp );
        }
    }
}


