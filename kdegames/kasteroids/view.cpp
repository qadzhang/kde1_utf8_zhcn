

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <stdlib.h>
#include <math.h>
#include <kapp.h>
#include <qkeycode.h>
#include "view.h"

#include "view.moc"

#define IMG_BACKGROUND "sprites/bg.ppm"
#define WIDTH 640
#define HEIGHT 480
#define SPRITES_PREFIX kapp->kde_datadir() + "/kasteroids/"

#define ROCK1_IMAGE    "sprites/rock1/rock1-%d.ppm"
#define ROCK1_MASK     "sprites/rock1/rock1-%d.pbm"
#define ROCK1_FRAMES   32

#define ROCK2_IMAGE    "sprites/rock2/rock2-%d.ppm"
#define ROCK2_MASK     "sprites/rock2/rock2-%d.pbm"
#define ROCK2_FRAMES   32

#define ROCK3_IMAGE    "sprites/rock3/rock3-%d.ppm"
#define ROCK3_MASK     "sprites/rock3/rock3-%d.pbm"
#define ROCK3_FRAMES   32

#define SHIP_IMAGE     "sprites/ship/ship%d.ppm"
#define SHIP_MASK      "sprites/ship/ship%d.pbm"
#define SHIP_FRAMES    32

#define MISSILE_IMAGE  "sprites/missile/missile%d.ppm"
#define MISSILE_MASK   "sprites/missile/missile%d.pbm"
#define MISSILE_FRAMES 1

#define BITS_IMAGE     "sprites/bits/bits%d.ppm"
#define BITS_MASK      "sprites/bits/bits%d.pbm"
#define BITS_FRAMES    8

#define REFRESH_DELAY  33
#define SHIP_SPEED     0.2
#define MISSILE_SPEED  10.0
#define SHIP_STEPS     64

#define MAX_ROCK_SPEED 2.5

#define TEXT_SPEED     2

#define PI_X_2         6.283185307

KAsteroidsView::KAsteroidsView( QWidget *parent, const char *name )
    : QWidget( parent, name ), field((const char*)(SPRITES_PREFIX + IMG_BACKGROUND).ascii(),WIDTH,HEIGHT)  /* TQt3 迁移 */,
      view(&field,this)
{
    rocks.setAutoDelete( true );
    missiles.setAutoDelete( true );
    bits.setAutoDelete( true );

    textSprite = new QwTextSprite;

    readSprites();
}

KAsteroidsView::~KAsteroidsView()
{
}

void KAsteroidsView::reset()
{
    rocks.clear();
    missiles.clear();
    bits.clear();

    rotateL    = false;
    rotateR    = false;
    thrustShip = false;
    shootShip  = false;
    shootDelay = 0;

    shipAngle = 0;
    shipDx = 0.0;
    shipDy = 0.0;

    rockSpeed = 1.0;

    rotateSlow = 0;
}

void KAsteroidsView::newGame()
{
    reset();
    startTimer( REFRESH_DELAY );
}

void KAsteroidsView::endGame()
{
    killTimers();
}

void KAsteroidsView::newShip()
{
    ship->moveTo( width()/2, height()/2, 0 );
    ship->setVelocity( 0.0, 0.0 );
    shipDx = 0;
    shipDy = 0;
    shipAngle = 0;
    rotateL = false;
    rotateR = false;
    thrustShip = false;
    shootShip = false;
    shootDelay = 0;

    ship->show();
}

void KAsteroidsView::readSprites()
{
    largeRockImg = new QwSpritePixmapSequence(
	SPRITES_PREFIX + ROCK1_IMAGE,
	SPRITES_PREFIX + ROCK1_MASK, ROCK1_FRAMES );

    mediumRockImg = new QwSpritePixmapSequence(
	SPRITES_PREFIX + ROCK2_IMAGE,
	SPRITES_PREFIX + ROCK2_MASK, ROCK2_FRAMES );

    smallRockImg = new QwSpritePixmapSequence(
	SPRITES_PREFIX + ROCK3_IMAGE,
	SPRITES_PREFIX + ROCK3_MASK, ROCK3_FRAMES );

    bitImg = new QwSpritePixmapSequence(
	SPRITES_PREFIX + BITS_IMAGE,
	SPRITES_PREFIX + BITS_MASK, BITS_FRAMES );

    QwSpritePixmapSequence *images = new QwSpritePixmapSequence(
	SPRITES_PREFIX + SHIP_IMAGE,
	SPRITES_PREFIX + SHIP_MASK, SHIP_FRAMES );

    ship = new QwRealMobileSprite( images );
    ship->setBoundsAction( QwRealMobileSprite::Wrap );
    ship->hide();

    missileImg = new QwSpritePixmapSequence( SPRITES_PREFIX + MISSILE_IMAGE,
	SPRITES_PREFIX + MISSILE_MASK, MISSILE_FRAMES );
}

void KAsteroidsView::addRocks( int num )
{
    int i;

    for ( i = 0; i < num; i++ )
    {
	KLargeRock *rock = new KLargeRock( largeRockImg );
	rock->setBoundsAction( QwRealMobileSprite::Wrap );
	rock->setVelocity( 2.0 - (double)(random()%256)/64.0,
			    2.0 - (double)(random()%256)/64.0 );
	switch ( random()%4 )
	{
	    case 0:
		rock->moveTo( 0, 0, 0 );
		break;

	    case 1:
		rock->moveTo( 639, 0, 0 );
		break;

	    case 2:
		rock->moveTo( 639, 479, 0 );
		break;

	    default:
		rock->moveTo( 0, 479, 0 );
		break;
	}

	rocks.append( rock );
    }
}

void KAsteroidsView::showText( const char *text, const QColor &color )
{
    textSprite->setText( text );
    textSprite->setColor( color );

    textDy = TEXT_SPEED;

    textSprite->moveTo( (width()-textSprite->boundingRect().width()) / 2, -5 );

    textSprite->show();
}

void KAsteroidsView::hideText()
{
    textDy = -TEXT_SPEED;
}

void KAsteroidsView::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    view.resize(width(),height());
    field.resize(width(),height());

    QwRealMobileSprite *rock;

    for ( rock = rocks.first(); rock; rock = rocks.next() )
    {
	rock->adoptSpritefieldBounds();
    }

    QwRealMobileSprite *missile;

    for ( missile = missiles.first(); missile; missile = missiles.next() )
    {
	missile->adoptSpritefieldBounds();
    }

    ship->adoptSpritefieldBounds();
}

void KAsteroidsView::timerEvent( QTimerEvent * )
{
    killTimers();
    startTimer(REFRESH_DELAY);

    QwRealMobileSprite *rock;

    // move rocks forward
    for ( rock = rocks.first(); rock; rock = rocks.next() )
    {
	rock->forward( rockSpeed );
	switch ( rock->rtti() )
	{
	    case LARGE_ROCK:
		rock->frame( ( rock->frame()+1 ) % ROCK1_FRAMES );
		break;

	    case MEDIUM_ROCK:
		rock->frame( ( rock->frame()+1 ) % ROCK2_FRAMES );
		break;

	    case SMALL_ROCK:
		rock->frame( ( rock->frame()+1 ) % ROCK3_FRAMES );
		break;
	}
    }

    // move missiles and check for collision with rocks.
    processMissiles();

    // these are generated when a ship explodes
    for ( KBit *bit = bits.first(); bit; bit = bits.next() )
    {
	if ( bit->expired() )
	{
	    bit->hide();
	    bits.remove();
	}
	else
	{
	    bit->forward( 2.0 );
	    bit->growOlder();
	    bit->frame( ( bit->frame()+1 ) % BITS_FRAMES );
	}
    }

    // move / rotate ship.
    // check for collision with a rock.
    processShip();

    if ( textSprite->visible() )
    {
	if ( textDy < 0 && textSprite->boundingRect().y() <= -5 )
	    textSprite->hide();
	else
	{
	    textSprite->moveBy( 0, textDy );
	}
	if ( textSprite->boundingRect().y() > height()/3 )
	    textDy = 0;
    }

    field.update();
}

void KAsteroidsView::processMissiles()
{
    QwSpriteFieldGraphic *hit;
    KMissile *missile;

    // move missiles forward
    for ( missile = missiles.first(); missile; missile = missiles.next() )
	missile->forward( MISSILE_SPEED );

    // if a missile has hit a rock, remove missile and break rock into smaller
    // rocks or remove completely.
    QListIterator<KMissile> it(missiles);

    for ( ; it.current(); ++it )
    {
	missile = it.current();
	missile->growOlder();

	if ( missile->expired() )
	{
	    missile->hide();
	    missiles.removeRef( missile );
	    continue;
	}

	Pix p;
	p = missile->neighbourhood( missile->frame() );

	hit = missile->at( p );
	while ( hit && ( hit == ship || !missile->exact( p ) ) )
	{
	    missile->next( p );
	    hit = missile->at( p );
	}

	missile->end( p );

	if ( hit && hit != ship )
	{
	    hit->hide();
	    if ( hit->rtti() == LARGE_ROCK || hit->rtti() == MEDIUM_ROCK )
	    {
		// break into smaller rocks
		double addx[4] = { 1.0, 1.0, -1.0, -1.0 };
		double addy[4] = { -1.0, 1.0, -1.0, 1.0 };

		QwRealMobileSprite *rHit = (QwRealMobileSprite *) hit;
		double dx = rHit->dX();
		double dy = rHit->dY();

		if ( dx > MAX_ROCK_SPEED )
		    dx = MAX_ROCK_SPEED;
		else if ( dx < -MAX_ROCK_SPEED )
		    dx = -MAX_ROCK_SPEED;
		if ( dy > MAX_ROCK_SPEED )
		    dy = MAX_ROCK_SPEED;
		else if ( dy < -MAX_ROCK_SPEED )
		    dy = -MAX_ROCK_SPEED;

		QwRealMobileSprite *nrock;

		for ( int i = 0; i < 4; i++ )
		{
		    double r = (double)(random()%10)/15;
		    if ( hit->rtti() == LARGE_ROCK )
		    {
			nrock = new KMediumRock( mediumRockImg );
			emit rockHit( 0 );
		    }
		    else
		    {
			nrock = new KSmallRock( smallRockImg );
			emit rockHit( 1 );
		    }

		    nrock->setBoundsAction( QwRealMobileSprite::Wrap );
		    nrock->moveTo( rHit->x(), rHit->y(), 0 );
		    nrock->setVelocity( dx+addx[i]+r, dy+addy[i]+r );
		    rocks.append( nrock );
		}
	    }
	    else if ( hit->rtti() == SMALL_ROCK )
		emit rockHit( 2 );
	    /* ┌─ What : 被击中的若是另一发子弹，把它从弹链表移除（autoDelete 即销毁）
	       │  Why  : 原代码对任何命中目标只做 hide()，不是石头的目标（子弹、爆炸碎片、提示文字）就留在
	       │         各自的链表里。留在链表里的隐形子弹每拍仍做碰撞查询——看得见的效果是"没有子弹却把
	       │         石头打爆了"的幽灵子弹（最多再飞 60 拍）；它已不在任何块里，查询遍历到空块时还会
	       │         触发 QwSpriteField 库里对空链表头排序的崩溃（见 QwPublicList.cpp 的说明）。
	       │         碎片与提示文字不做碰撞查询，隐形后只是不再显示，无害，保持原样
	       │  Who  : KAsteroidsView::processMissiles（每拍的子弹处理）
	       │  When : 两发子弹的碰撞掩码重叠时——相向而行交叉（掉头朝自己刚发的方向再打一发），
	       │         或推进速度恰好约等于弹速时同向连发的前后两发
	       │  Where: 本函数的命中分支
	       │  How  : 伪代码——命中目标的 rtti 是子弹 → 从弹链表 removeRef（TQPtrList 删别的节点时会
	       │         通知受影响的迭代器，这里的迭代器指向攻击方子弹的节点，不受影响）→ 其后照旧
	       │         移除攻击方子弹
	      */
	    else if ( hit->rtti() == RTTI_MISSILE )
		missiles.removeRef( (KMissile *)hit );
	    rocks.removeRef( (const QwRealMobileSprite *)hit );
	    if ( rocks.count() == 0 )
		emit rocksRemoved();
	    missile->hide();
	    missiles.removeRef( missile );
	}
    }
}

void KAsteroidsView::processShip()
{
    QwSpriteFieldGraphic *hit;
    Pix sp;
    int i;

    if ( ship->visible() )
    {
	sp = ship->neighbourhood( ship->frame() );
	hit = ship->at( sp );

	while ( hit )
	{
	    if ( hit->rtti() >= LARGE_ROCK && hit->rtti() <= SMALL_ROCK )
	    {
		if ( ship->exact( sp ) )
		{
		    KBit *bit;
		    for ( i = 0; i < 12; i++ )
		    {
			bit = new KBit( bitImg );
			bit->setBoundsAction( QwRealMobileSprite::Wrap );
			bit->moveTo( ship->exact_x(), ship->exact_y(), 
				    random()%BITS_FRAMES );
			bit->setVelocity( 0.5-(double)(random()%20)/20.0,
					0.5-(double)(random()%20)/20.0 );
			bit->setDeath( 60 + ( random() % 60 ) );
			bits.append( bit );
		    }
		    ship->hide();
		    emit shipKilled();
		    break;
		}
	    }
	    ship->next( sp );
	    hit = ship->at( sp );
	}
	/* ┌─ What : 回收上面碰撞遍历用的迭代器（Pix）
	   │  Why  : QwVirtualSprite::next() 走到末尾时迭代器自行销毁，但撞毁飞船走的是 break——
	   │         此时 sp 仍是活着的迭代器，原代码没有 end()，每损毁一艘飞船泄漏一个
	   │         QwSpriteFieldIterator 对象（一局五艘、局局累积；不崩，但属确定的泄漏）
	   │  Who  : KAsteroidsView::processShip（每拍调用）
	   │  When : 遍历循环结束之后：正常走完时 sp 已为 0，break 时为有效迭代器
	   │  Where: 本函数；How  : 伪代码——sp 非空则删除并置 0（end 对 0 无操作）
	  */
	ship->end( sp );

	if ( rotateSlow )
	    rotateSlow--;

	if ( rotateL )
	{
	    shipAngle -= rotateSlow ? 1 : 2;
	    if ( shipAngle < 0 )
		shipAngle += SHIP_STEPS;
	}
	if ( rotateR )
	{
	    shipAngle += rotateSlow ? 1 : 2;
	    if ( shipAngle >= SHIP_STEPS )
		shipAngle -= SHIP_STEPS;
	}

	double angle = shipAngle * PI_X_2 / SHIP_STEPS;
	double cosangle = cos( angle );
	double sinangle = sin( angle );

	if ( thrustShip )
	{
	    shipDx += cosangle;
	    shipDy += sinangle;
	    ship->setVelocity( shipDx, shipDy );
	}

	int frame = shipAngle >> 1;
	ship->frame( frame );
	ship->forward( SHIP_SPEED );

	if ( shootShip )
	{
	    if ( !shootDelay && missiles.count() < 5 )
	    {
		KMissile *missile = new KMissile( missileImg );
		missile->setBoundsAction( QwRealMobileSprite::Wrap );
		missile->moveTo( ship->exact_x()+cosangle*24,
				ship->exact_y()+sinangle*24, 0 );
		missile->setVelocity( cosangle, sinangle );
		missiles.append( missile );

		shootDelay = 5;
	    }

	    if ( shootDelay )
		shootDelay--;
	}
    }
}
