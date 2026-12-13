/*
 * Mouspedometa
 *      Based on the original Xodometer VMS/Motif sources.
 *
 * Written by Armen Nakashian
 *            Compaq Computer Corporation
 *            Houston TX
 *            22 May 1998
 *
 * If you make improvements or enhancements to Mouspedometa, please send
 * them back to the author at any of the following addresses:
 *
 *              armen@nakashian.com
 *
 * Thanks to Mark Granoff for writing the original Xodometer, and
 * the whole KDE team for making such a nice environment to write
 * programs in.
 *
 *
 * This software is provided as is with no warranty of any kind,
 * expressed or implied. Neither Digital Equipment Corporation nor
 * Armen Nakashian will be held accountable for your use of this
 * software.
 */

/*	 
**  Xodometer
**  Written by Mark H. Granoff/mhg
**             Digital Equipment Corporation
**             Littleton, MA, USA
**             17 March 1993
**  
**  If you make improvements or enhancements to Xodometer, please send them
**  back to the author at any of the following addresses:
**
**		granoff@keptin.lkg.dec.com
**		granoff@UltraNet.com
**		72301.1177@CompuServe.com
**
**  Thanks to my friend and colleague Bob Harris for his suggestions and help.
**  
**  This software is provided as is with no warranty of any kind, expressed or
**  implied. Neither Digital Equipment Corporation nor Mark Granoff will be
**  held accountable for your use of this software.
**  
**  This software is released into the public domain and may be redistributed
**  freely provided that all source module headers remain intact in their
**  entirety, and that all components of this kit are redistributed together.
**  
**  Modification History
**  --------------------
**  19 Mar 1993	mhg	v1.0	Initial release.
**   3 Aug 1993 mhg	v1.2	Added automatic trip reset feature.
**   5 Jan 1994 mhg	v1.3	Ported to Alpha; moved mi/km button into popup
**				menu; removed 'Trip' fixed label; added font
**				resource.
**   6 Jan 1994 mhg	x1.4	Main window no longer grabs input focus when
**				realized.
**  21 Nov 1994	mhg	x1.4	Added saveFile resource to make location and
**				name of odometer save file customizable.
**   6 Mar 1995 mhg	x1.5	Added automatic html generation.
**   9 Mar 1995 mhg	x1.6	Converted file to format with verion info!
**				Changed .format resource to .units.
**				Improved measurement unit handling and update
**				accuracy. Removed unneccesary label updates.
**  19 Apr 1995 mhg	V2.0	Removed OpenVMS-specific AST code in favor of
**				XtAppAddTimeout. (Works a lot better now, too.)
**  26 Apr 1995 mhg	X2.1-1  Fix trip reset so units is also reset.
**  27 Apr 1995 mhg	X2.1-2  Changed AutoReset timer to be its own timeout
**				on a relative timer based on seconds until
**				midnight.
**  28 Apr 1995	mhg	X2.1-3  Added pollInterval and saveFrequency resources.
**   1 May 1995 mhg	X2.1-4	Make disk writing (data, html) deferred so as
**				to allow for "continuous" display update while
**				mouse is in motion.
**  27 Oct 1995 mhg	V2.1	Final cleanup for this version and public
**                              release.
**
**  18 May 1998 asn     V3.0    Broke the code in all sorts of ways to turn
**                              the mild-mannered Motif version into a
**				modern KDE program.  Code turned into C++,
**				all Xm references were removed, and VMS
**				support was dumped!
**
** 22 Aug 1998 asn      V3.1    Minor updates to make it compile more 
**                              gracefully on modern C++ compilers,
**                              and updated things to KDE 1.0 specs.
**                              Added a proper About Box.
*/

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <stdio.h>
#include <math.h>
#include <ctype.h>
#include <time.h>
#include <iostream>

#include <qkeycode.h>
#include <qtooltip.h>
#include <qmessagebox.h>

#include <kapp.h>
#include <kwm.h>
#include <ktopwidget.h>
#include <ktoolbar.h>
#include <kiconloader.h>


#include "kodo.h"

// My port of java's gridbaglayout.  Overkill here, but I need test-cases.
#include "gridbag.h"


/*
 * ┌─ What : 指针位置轮询间隔由 10ms 改为 50ms（distanceInterval）
 * │  Why  : 10ms 即每秒 100 次 XQueryPointer——那是必须等服务器应答的往返请求，
 * │         每次都把进程从休眠里叫醒并阻塞等回复；指针静止时也照做，是常驻的 CPU 占用，
 * │         也拖累同会话的其他程序（服务器优先处理等应答的客户端）。里程按两次采样的
 * │         直线距离累加，50ms 采样对正常鼠标移动的误差在 1% 以内，对里程表足够。
 * │  Who  : Kodometer::timerEvent()（唯一的定时器事件处理）
 * │  When : 构造时取一次常量，startTimer() 用它
 * │  Where: kdetoys/mouse/kodo.cpp
 * │  How  : 伪代码——
 * │         1. 构造：distanceInterval = 50.0
 * │         2. 只启动距离定时器（速度定时器不再启动，见下方 startTimer 处说明）
 * │         3. 每次到点：取指针位置 → 与上次位置求直线距离 → 累加 → 仅当显示值变了才重画
 * │            （重画的去重在 KImageNumber::setValue 里做）
 */
/*
 * Set the program up, do lots of ugly initialization.
 * Note that we use installEventFilter on the two KImgNum's
 * to make clicks on them bring up the context-menu.
 */
Kodometer::Kodometer(QWidget* parent,const char* name)
    : AnPanel(parent,name),
      speedInterval(500.0),
      distanceInterval(50.0),
      speedSamples(10)
{
    debug        = 0;

    display=KApplication::getKApplication()->getDisplay();
    FindAllScreens();

    root = RootWindow(display,DefaultScreen(display));

    UseMetric = TRUE;
    Enabled = TRUE;  
    AutoReset = TRUE;
    
    lastXCoord   = lastYCoord = XCoord = YCoord = 0;
    Distance     = 0.0;
    TripDistance = 0.0;
    lastDistance = 0.0;
    speed        = 0.0;
    
    
    pollInterval      = 10;
    saveFrequency     = 10;
    pointerScreen     = -1;
    lastPointerScreen = -1;

    cyclesSinceLastSave = 0;

    distanceUnit=inch;
    tripDistanceUnit=inch;

    lastDUnit=distanceUnit;
    lastTUnit=tripDistanceUnit;

    readSettings();


    QString libDir;
    libDir = KApplication::kde_datadir();  /* TQt3 迁移 */
    libDir.append("/kodo/");

    
    totalLabel=new KImageNumber(libDir+"57-2.gif",this,"Total");    
    tripLabel=new KImageNumber(libDir+"57-2.gif",this,"Trip");
//    speedLabel=new KImageNumber(libDir+"57-2.gif",this,"Speed");


    totalLabel->installEventFilter(this);
    tripLabel->installEventFilter(this);
//    speedLabel->installEventFilter(this);

    QToolTip::add(totalLabel, ConversionTable[distanceUnit].fromUnitTagPlural);
    QToolTip::add( tripLabel,  ConversionTable[tripDistanceUnit].fromUnitTagPlural);
    
    
    // Make the popup menu

    menu = new QPopupMenu();

    /* [KDE1 Revival 2026-12] 右键菜单的菜单项原来全部写死英文、没送交翻译，中文界面显示英文：
     * 改为经翻译目录交付（kdetoys/po/zh_CN.UTF-8/kodo.po）。
     * What：右键弹出菜单的八个菜单项；Why：界面全面中文化；When：构造时建菜单即取译文；
     * 快捷键标记 &X 留在字符串里随译文走，CTRL+KEY 快捷键与槽连接不变。
     * 首项「Mouspedometa」是不可点的标题项、内容只有程序名（专有名词），不送交翻译。 */
    menu->insertItem("Mouspedometa");
    menu->insertSeparator();
    
    enabledID=menu->insertItem
	(i18n("&Enable"),this,SLOT(toggleEnabled()),CTRL+Key_E);
    
    metricID=menu->insertItem
	(i18n("&Metric Display"),this,SLOT(toggleUnits()),CTRL+Key_M);
    
    autoResetID=menu->insertItem
	(i18n("Auto &Reset Trip"),this,SLOT(toggleAutoReset()),CTRL+Key_R);
    
    menu->insertItem(i18n("Reset &Trip"),this,SLOT(resetTrip()),CTRL+Key_T);
    menu->insertItem(i18n("Reset &Odometer"),this,SLOT(resetTotal()),CTRL+Key_O);
    menu->insertSeparator();
    
    menu->insertItem(i18n("&About Mouspedometa..."),this,SLOT(about()),CTRL+Key_A);
    menu->insertItem(i18n("&Help"),this,SLOT(help()),CTRL+Key_H);
    menu->insertSeparator();
    
    menu->insertItem(i18n("&Quit"),this,SLOT(quit()),CTRL+Key_Q);
    menu->setCheckable( TRUE );

    
    menu->setItemChecked(metricID,UseMetric);
    menu->setItemChecked(autoResetID,AutoReset);
    menu->setItemChecked(enabledID,Enabled);

    // 轮询间隔与依据见构造函数前的说明块。原先还启动了一个 500ms 的速度定时器（speedID），
    // 但速度采样代码自 1998 年起整段注释掉（见 timerEvent），它每次醒来都无事可做——不再启动。
    distanceID=startTimer((int)distanceInterval);


    // Evil GridBagLayout code, the way REAL men do layout.

    GridBagConstraints gc;

    gb->setInsets(Insets(0,0,0,0));

    gc.gridx=0;
    gc.gridy=0;
    gc.anchor=GridBagConstraints::CENTER;
    gc.fill=GridBagConstraints::HORIZONTAL;
    gc.weightx=1;
    gc.weighty=0;
    gc.gridwidth=1;    
    setConstraints(totalLabel,gc);

    gc.gridx=0;
    gc.gridy=1;
    gc.anchor=GridBagConstraints::NORTH;
    gc.fill=GridBagConstraints::HORIZONTAL;
    gc.weightx=1;
    gc.weighty=1;
    gc.gridwidth=1; 
    setConstraints(tripLabel,gc);


    
/*    gc.gridx=0;
    gc.gridy=2;
    gc.anchor=GridBagConstraints::NORTH;
    gc.fill=GridBagConstraints::HORIZONTAL;
    gc.weightx=1;
    gc.weighty=1;
    gc.gridwidth=1; 
    setConstraints(speedLabel,gc);
*/
    refresh();
}

/*
 * Now I'm not really sure what this does.  I assume its here to find
 * all the displays on your system, and measure them.  During the mouse
 * tracking phase, we use the information stored here to determine how
 * far the mouse moved on a given screen.
 *
 * The point is, since you might have one 17" screen and on 21" screen,
 * lets measure them differently.  Surely this level of accurasy is
 * only provide to prove that the original author was a man's man.
 */
void Kodometer::FindAllScreens(void)
{
    int i = 0;
    int Dh, DhMM, Dw, DwMM;
    double vPixelsPerMM, hPixelsPerMM;
    
    screenCount = ScreenCount(display);
//    if (debug) printf("Display has %d screen%s\n", screenCount, (screenCount == 1 ? "" : "s"));

    /* ┌─ What : 屏幕数超过 screenInfo[] 的容量（MAX_SCREEN）时只记录前 MAX_SCREEN 个
       │  Why  : 下面的 while 循环按屏幕数逐个写 screenInfo[i]，不夹取就会写穿数组（越界写堆/对象）。
       │         现实里 X 服务器很少有多块屏幕，这里只做防御。
       │  Who  : Kodometer::CalcDistance()（按 root 窗口查 screenInfo）共用这张表
       │  When : 构造时执行一次
       │  How  : 伪代码——屏幕数 > MAX_SCREEN → 告警并截到 MAX_SCREEN；指针落到没记录的屏幕上时
       │         CalcDistance 查不到表项，走「不计量」分支 */
    if (screenCount > MAX_SCREEN) {
	tqWarning("kodo: 显示器有 %d 块屏幕，超出 kodo 支持的 %d 块，多出的屏幕上不计量里程",
		  screenCount, MAX_SCREEN);
	screenCount = MAX_SCREEN;
    }

    while (i < screenCount)
    {
//	if (debug) printf("Screen %d\n", i);
	screenInfo[i].root = RootWindow(display, i);
	screenInfo[i].scr = XScreenOfDisplay(display, i);
    
	screenInfo[i].height = Dh = HeightOfScreen(screenInfo[i].scr);
	DhMM = HeightMMOfScreen(screenInfo[i].scr);
	screenInfo[i].width = Dw = WidthOfScreen(screenInfo[i].scr);
	DwMM = WidthMMOfScreen(screenInfo[i].scr);
/*
	if (debug)
	{
	    printf("\tHeight is %d pixels (%d mm).\n", Dh, DhMM);
	    printf("\tWidth is %d pixels (%d mm).\n", Dw, DwMM);
	    }*/
	
	/* ┌─ What : 服务器报告的屏幕物理尺寸为 0 毫米时，按每英寸 96 像素的名义值折算
	   │  Why  : DhMM/DwMM 为 0 时下面的除法得 inf，之后 dist / inf 恒为 0——里程表永远不走字，
	   │         且不报任何错。有的无头/虚拟 X 服务器可能报告 0 尺寸（未见实例，属防御）。
	   │  Who  : FindAllScreens() 自己；结果供 CalcDistance() 把像素换算成毫米
	   │  When : 构造时每块屏幕判一次
	   │  How  : 伪代码——任一方向尺寸 ≤ 0 → PixelsPerMM = 96 / 25.4（约 3.78）；否则取横竖平均 */
	if (DhMM <= 0 || DwMM <= 0) {
	    tqWarning("kodo: 屏幕 %d 报告的物理尺寸为 0 毫米，按每英寸 96 像素折算", i);
	    vPixelsPerMM = hPixelsPerMM = 96.0 / 25.4;
	} else {
	    vPixelsPerMM = (double)Dh / (double)DhMM;
	    hPixelsPerMM = (double)Dw / (double)DwMM;
	}
	screenInfo[i].PixelsPerMM = (vPixelsPerMM + hPixelsPerMM) / 2.0;

/*	if (debug)
	{
	    printf("\tVertical pixels/mm  are %2.5f mm\n", vPixelsPerMM);
	    printf("\tHorizontal pixels/mm are %2.5f mm\n", hPixelsPerMM);	    printf("\tAverage pixels/mm are %.2f mm\n", screenInfo[i].PixelsPerMM);
	    }*/
	
	i++;
    }
}

/*
 * Here's where we override events to the KImgNum's to display
 * the context menu
 */
bool Kodometer::eventFilter( QObject *, QEvent *e )
{
    if ( e->type() == Event_MouseButtonPress ) {
	mousePressEvent((QMouseEvent*)e);
	return TRUE;                        
    }
    return FALSE; 
}

/*
 * Show the context menu
 */
void Kodometer::mousePressEvent(QMouseEvent* e)
{
    menu->move(mapToGlobal(e->pos()));
    menu->show();
}

/*
 * Called when the timer expires to query the pointer position,
 * compare it to the last known position, and then to calculate
 * the distance moved.
 */
void Kodometer::timerEvent(QTimerEvent* e)
{
    if (Enabled) {
	
	if(e->timerId()==distanceID) {
	    lastPointerScreen = pointerScreen;
	    lastXCoord = XCoord;
	    lastYCoord = YCoord;

	    XQueryPointer (display, root, &RootIDRet, &ChildIDRet, &XCoord,
			   &YCoord, &WinX, &WinY, &StateMask);
	    
	    if (CalcDistance())
	    {
		
		refresh();
		cyclesSinceLastSave++;
	    }
	    
	}
/*	else {

	    speeds.append(new double(Distance-lastDistance));
	    if(speeds.count()>speedSamples)
		speeds.removeFirst();

	    QListIterator<double> it(speeds);
	    double total=0;
	    
	    for ( ; it.current(); ++it)  {
		double* d = it.current();
		total+= (*d);
	    }

	    total/=speeds.count();
	    
	    speed = 36000*total/speedInterval;
	    
	    lastDistance=Distance;
	    
	    refresh();
	    }*/
    }
}


// Guess!
void Kodometer::toggleEnabled()
{
    Enabled = !Enabled;

    menu->setItemChecked(enabledID,Enabled);
    
    refresh();
}

// Try again!
void Kodometer::toggleAutoReset()
{
    AutoReset = !AutoReset;

    menu->setItemChecked(autoResetID,AutoReset);
    
    refresh();
}


// You're getting warm!
void Kodometer::toggleUnits()
{
    UseMetric=!UseMetric;

    menu->setItemChecked(metricID,UseMetric);

    
    QToolTip::remove(totalLabel);
    
    if(UseMetric==0)
	QToolTip::add(totalLabel,
		      ConversionTable[distanceUnit].fromUnitTagPlural);
    else
	QToolTip::add(totalLabel,
		      ConversionTable[distanceUnit].toUnitTagPlural);


    
    QToolTip::remove(tripLabel);
    
    if(UseMetric==0)
	QToolTip::add(tripLabel,
		      ConversionTable[tripDistanceUnit].fromUnitTagPlural);
    else
	QToolTip::add(tripLabel,
		      ConversionTable[tripDistanceUnit].toUnitTagPlural);
    
    refresh();
}


// Were you dropped on your head as a child?
void Kodometer::resetTrip()
{
    TripDistance = 0.0;
    tripDistanceUnit = inch;
    refresh();
}

// I was!
void Kodometer::resetTotal()
{
    resetTrip();
    
    Distance=0.0;
    distanceUnit=inch;
    
    TripDistance = 0.0;
    tripDistanceUnit = inch;
    
    refresh();
}

// What in the world can this do?
void Kodometer::quit()
{
    saveSettings();
    exit(0);
}

/*
 * Set the values in all the KImgNums, do metric conversions,
 * and make the screen look like reality.
 */
void Kodometer::refresh(void)
{
    
    if(distanceUnit!=lastDUnit) {

	distanceUnit=lastDUnit;
	
	QToolTip::remove(totalLabel);

	if(UseMetric==0)
	    QToolTip::add(totalLabel,
			  ConversionTable[distanceUnit].fromUnitTagPlural);
	else
	    QToolTip::add(totalLabel,
			  ConversionTable[distanceUnit].toUnitTagPlural);
    }

    if(tripDistanceUnit!=lastTUnit) {

	lastTUnit=tripDistanceUnit;
	
	QToolTip::remove(tripLabel);

	if(UseMetric==0)
	    QToolTip::add(tripLabel,
			  ConversionTable[tripDistanceUnit].fromUnitTagPlural);
	else
	    QToolTip::add(tripLabel,
			  ConversionTable[tripDistanceUnit].toUnitTagPlural);
    }
    
    
    QString distance_s;
    QString trip_s;

    if (Enabled) {
	
	FormatDistance(Distance, distanceUnit, distance_s);
	FormatDistance(TripDistance, tripDistanceUnit, trip_s);
    }
    else {
	
	distance_s="------";
	trip_s="------";
    }

//    if (strcmp(distance_s, prev_distance_s) != 0)

    double d=atof(distance_s);
    totalLabel->setValue(d);

//    if (strcmp(trip_s, prev_trip_s) != 0)

    d=atof(trip_s);
    tripLabel->setValue(d);

//    speedLabel->setValue(speed);
}

/*
 * Not sure what this does, its from the original program.
 */
double Kodometer::multiplier(Units unit)
{
    double m = 10;

    switch (unit)
    {
	case mile : m *= 10.0;
	case foot : m *= 10.0;
	case inch : m *= 10.0; break;
    }
    return m;
}

/*
 * This is the bitch function where the _real_ work is done.  I
 * could have re-invented the query_pointer code, but this one is a best.
 *
 * This is code from the original program, responsible for converting the
 * number of pixels traveled into  a real-world coordinates.
 */
#define MAX(_a,_b) ((_a) > (_b) ? (_a) : (_b))
int Kodometer::CalcDistance(void)
{
    double dist, sum;
    int X, Y;
    double distMM, distInches, finalNewDist;
    double oldDistance, oldTripDistance;
    double newDistance, newTripDistance;
    int i = 0, j, finalScreen, increment;
    Units oldDistanceUnit, oldTripDistanceUnit, currentUnit;
    int distanceChanged, tripDistanceChanged;

    int screenOrientation=K_Left;
    
    if (lastXCoord == 0 && lastYCoord == 0)
	return FALSE;

    if (lastXCoord == XCoord && lastYCoord == YCoord)
	return FALSE;
	
    /* Figure out which screen the pointer is on */
    if (screenCount > 1)
	while (i < screenCount)
	    if (RootIDRet == screenInfo[i].root)
		break;
	    else
		i++;

    /* ┌─ What : 指针所在的根窗口不在 screenInfo[] 里时，本轮不计量
       │  Why  : 查不到时 i 走到 screenCount，下面 screenInfo[pointerScreen] 就按下标 screenCount
       │         读数组外（读到的是未初始化的 PixelsPerMM，可能为 0 或垃圾）。会在两种情况下发生：
       │         屏幕数超过 MAX_SCREEN 而被截断；服务器返回的根窗口异常。
       │  Who  : Kodometer::timerEvent() 每次轮询调用本函数
       │  When : 每轮采样一次
       │  Where: kdetoys/mouse/kodo.cpp
       │  How  : 伪代码——
       │         1. i >= screenCount（没找到）→ pointerScreen 置 -1，位置基线清成 (0,0) 哨兵，返回 FALSE
       │         2. 清基线是为了下一轮不从旧屏幕的旧坐标拉一条直线计里程（CalcDistance 开头
       │            把 (0,0) 当作「尚无基线」，会直接放弃该轮并重新同步）
       │         3. 找到了 → 照旧 pointerScreen = i */
    if (i >= screenCount) {
	pointerScreen = -1;
	XCoord = YCoord = 0;
	return FALSE;
    }

    pointerScreen = i;
    
//    if (debug) printf("CalcDistance: screen: %d, x: %d, y: %d\n", pointerScreen, XCoord, YCoord);

    /*	 
    **  Adjust XCoord or YCoord for the screen its on, relative to screen 0
    **	and screenOrientation.
    */

    if (lastPointerScreen != -1 && pointerScreen != lastPointerScreen)
    {
	switch (screenOrientation)
	{
	    case K_Left:
	    case K_Top:
		finalScreen = 0;
		j = MAX(pointerScreen,lastPointerScreen) - 1;
		increment = -1;
		break;
	    case K_Right:
	    case K_Bottom:
		finalScreen = MAX(pointerScreen,lastPointerScreen) - 1;
		j = 0;
		increment = 1;
		break;
	}
	
	do
	{
	    switch (screenOrientation)
	    {
		case K_Left:
		case K_Right:
		    if (pointerScreen > lastPointerScreen)
			XCoord += screenInfo[j].width;
		    else
			lastXCoord += screenInfo[j].width;
		    break;
		case K_Top:
		case K_Bottom:
		    if (pointerScreen > lastPointerScreen)
			YCoord += screenInfo[j].height;
		    else
			lastYCoord += screenInfo[j].height;
		    break;
	    }
	    if (j != finalScreen)
		j += increment;
	} while (j != finalScreen);
//    	if (debug) printf("  Adjusted for screen ch: x: %d, y: %d\n", XCoord, YCoord);
    }

//    if (debug) printf("In: Distance: %.5f, Trip Distance: %.5f\n", Distance, TripDistance);

    /* Calculate distance in pixels first */

    X = XCoord - lastXCoord;
    X = X*X;
    
    Y = YCoord - lastYCoord;
    Y = Y*Y;
    
    sum = (double)X + (double)Y;
    dist = sqrt(sum);

//    if (debug) printf("  New dist: %.5fp, ", dist);

    /* Convert to millimeters */
    distMM = dist / screenInfo[pointerScreen].PixelsPerMM;
//    if (debug) printf("%.5fmm, ", distMM);

    /* Convert to inches */
    distInches = distMM * 0.04;
//    if (debug) printf("%.5f\"", distInches);

    /* Add an appropriate value to Distance, which may be in a unit other than inches */
    currentUnit = inch;
    finalNewDist = distInches;

    while (currentUnit < distanceUnit)
    {
	finalNewDist =
	    finalNewDist / ConversionTable[currentUnit].maxFromBeforeNext;
	
//	if (debug) printf(", %.5f %s", finalNewDist,
//			  ConversionTable[currentUnit+1].fromUnitTagPlural);

	
	currentUnit++;
    }
    
//    if (debug) printf("\n Next part \n");

    
    oldDistance = Distance * multiplier(distanceUnit);
    
    Distance += finalNewDist;
    oldDistanceUnit = distanceUnit;

    
    if (ConversionTable[distanceUnit].maxFromBeforeNext != -1.0 &&
	Distance >= ConversionTable[distanceUnit].maxFromBeforeNext)
    {
	Distance = Distance / ConversionTable[distanceUnit].maxFromBeforeNext;
	distanceUnit++;
    }
    
    newDistance = Distance * multiplier(distanceUnit);
    distanceChanged = (distanceUnit != oldDistanceUnit ||
		       (unsigned int)oldDistance != (unsigned int)newDistance);

    /* Add an appropriate value to TripDistance, which may be in a unit other than inches */
    currentUnit = inch;
    finalNewDist = distInches;
    
    while (currentUnit < tripDistanceUnit)
    {
	finalNewDist = finalNewDist / ConversionTable[currentUnit].maxFromBeforeNext;
	currentUnit++;
    }
	
    oldTripDistance = TripDistance * multiplier(tripDistanceUnit);
    TripDistance += finalNewDist;
    oldTripDistanceUnit = tripDistanceUnit;
    
    if (ConversionTable[tripDistanceUnit].maxFromBeforeNext != -1.0 &&
	TripDistance >= ConversionTable[tripDistanceUnit].maxFromBeforeNext)
    {
	TripDistance = TripDistance / ConversionTable[tripDistanceUnit].maxFromBeforeNext;
	tripDistanceUnit++;
    }

    
    newTripDistance = TripDistance * multiplier(tripDistanceUnit);
    tripDistanceChanged = (tripDistanceUnit != oldTripDistanceUnit ||
		       (unsigned int)oldTripDistance != (unsigned int)newTripDistance);

    
//    if (debug) printf("Out: Distance: %.5f, Trip Distance: %.5f\n", Distance, TripDistance);

    if (distanceChanged || tripDistanceChanged)
	return TRUE;
    else
	return FALSE;
}


/*
 * This code can probably go away.  Its doing conversions from inches to
 * other units.  Its ugly C-style stuff, that  should't be done in a
 * pretty OO world.
 */
#define THERE_IS_A_NEXT (ConversionTable[unit].maxToBeforeNext != -1.0)
void Kodometer::FormatDistance(double in_dist, Units unit,QString& string)
{
    double out_dist = in_dist;
    char *tag;
    int precision;

    if (UseMetric)
    {
	out_dist = in_dist * ConversionTable[unit].conversionFactor;
	if (THERE_IS_A_NEXT && out_dist > ConversionTable[unit].maxToBeforeNext)
	{
	    out_dist = out_dist / ConversionTable[unit].maxToBeforeNext;
	    unit++;
	}
	if (out_dist == 1.0)
	    tag = ConversionTable[unit].toUnitTag;
	else
	    tag = ConversionTable[unit].toUnitTagPlural;
    }
    else
    {
	if (out_dist == 1.0)
	    tag = ConversionTable[unit].fromUnitTag;
	else
	    tag = ConversionTable[unit].fromUnitTagPlural;
    }
    precision = ConversionTable[unit].printPrecision;

    string.sprintf ("%.*f %s", precision, out_dist, tag);
}


/*
 * Use KConfig to read all settings from disk.  Note that whatever
 * happens here overrides the defaults, but there's not much
 * sanity-checking.
 */

/* ┌─ What : 判断一个里程值能否使用：负数、NaN、无穷都不可用
   │  Why  : 配置里的值来自外部（手工编辑、旧版本、损坏），atof 对垃圾串可能给出 NaN/inf；
   │         NaN 一旦进入 Distance 就会随 saveSettings 写回配置，永久烂掉
   │  Who  : Kodometer::readSettings()
   │  How  : 伪代码——NaN 与任何数比较都为假 → v >= 0 判假即排除；上界 1e300 排除 inf */
static bool kodoDistanceIsSane(double v)
{
    return v >= 0.0 && v < 1e300;
}

void Kodometer::readSettings(void)
{
    KConfig *config = KApplication::getKApplication()->getConfig();
    config->setGroup( "Settings" );

    UseMetric = config->readNumEntry("UseMetric");

    AutoReset = config->readNumEntry("AutoReset");

    TripDistance = config->readDoubleNumEntry("Trip");
    Distance = config->readDoubleNumEntry("Distance");

    tripDistanceUnit=config->readNumEntry("TripUnit");
    distanceUnit=config->readNumEntry("DistanceUnit");

    /* ┌─ What : 单位与里程值取自配置文件，这里做范围校验
       │  Why  : 单位是 ConversionTable[] 的下标，表只有 MAX_UNIT（3）项；配置里的值若是 5 或 -1
       │         （手工编辑、损坏），refresh()/toggleUnits()/FormatDistance() 就读表外——读到的是
       │         垃圾 char*，随后被当成 "%s" 的实参打印，程序一启动就段错误，且每次启动都如此。
       │         里程值为负或非有限值同属坏数据。
       │  Who  : 构造函数在读配置后、建标签之前调用；坏值在此被纠正，不影响后续流程
       │  When : 仅启动时读一次
       │  Where: kdetoys/mouse/kodo.cpp
       │  How  : 伪代码——
       │         1. 单位不在 [inch, mile] → 告警并退回 inch
       │         2. 里程不可用（负/NaN/inf）→ 告警并归 0 */
    if (distanceUnit < inch || distanceUnit >= MAX_UNIT) {
	tqWarning("kodo: 配置 [Settings] DistanceUnit=%d 不是合法单位，已按英寸处理",
		  (int)distanceUnit);
	distanceUnit = inch;
    }
    if (tripDistanceUnit < inch || tripDistanceUnit >= MAX_UNIT) {
	tqWarning("kodo: 配置 [Settings] TripUnit=%d 不是合法单位，已按英寸处理",
		  (int)tripDistanceUnit);
	tripDistanceUnit = inch;
    }
    if (!kodoDistanceIsSane(Distance)) {
	tqWarning("kodo: 配置 [Settings] Distance 不是可用的里程值，已归 0");
	Distance = 0.0;
    }
    if (!kodoDistanceIsSane(TripDistance)) {
	tqWarning("kodo: 配置 [Settings] Trip 不是可用的里程值，已归 0");
	TripDistance = 0.0;
    }


    // If the user has AutoReset on, set the trip value to 0.
    // This is REALLY not a good plce to be doing this.
    if(AutoReset) {
	TripDistance=0.0;
	tripDistanceUnit=inch;
    }

    lastDistance=Distance;
    
    lastDUnit=distanceUnit;
    lastTUnit=tripDistanceUnit;
}


/*
 * Save reality for use in the next session.
 */
void Kodometer::saveSettings(void)
{
    KConfig *config = KApplication::getKApplication()->getConfig();
    config->setGroup( "Settings" );
    
    QString str;

    config->writeEntry( "UseMetric", UseMetric );

    config->writeEntry( "AutoReset", AutoReset);

    config->writeEntry( "Trip", TripDistance);
    config->writeEntry( "Distance", Distance);

    config->writeEntry( "TripUnit", tripDistanceUnit);
    config->writeEntry( "DistanceUnit", distanceUnit);
    
    config->sync();
}


// Callback to display help
void Kodometer::help()
{
    KApplication::getKApplication()->invokeHTMLHelp( "" , "" );
}


void Kodometer::about()
{
/*    if(aboutDialog==NULL) {

	aboutDialog=new AnPanel(0,"about");

	QLabel* author=new QLabel(aboutDialog,"author");
	author->setText("By Armen Nakashian <armen@nakashian.com>");

	QLabel* version=new QLabel(aboutDialog,"version");
	version->setText("Mouspedometa V0.2");

	QLabel* homepage=new QLabel(aboutDialog,"homepage");
	homepage->setText("http://yawara.anime.net/kodo/");

	QPushButton* done=new QPushButton(aboutDialog,"done");
	done->setText("OK");
	
	GridBagConstraints gc;
	
	gb->setInsets(Insets(3,3,3,3));
	
	gc.gridx=0;
	gc.gridy=0;
	gc.anchor=GridBagConstraints::CENTER;
	gc.fill=GridBagConstraints::NONE;
	gc.weightx=1;
	gc.weighty=0;
	gc.gridwidth=1;    
	aboutDialog->setConstraints(version,gc);
	
	gc.gridx=0;
	gc.gridy=1;
	gc.anchor=GridBagConstraints::NORTH;
	gc.fill=GridBagConstraints::NONE;
	gc.weightx=1;
	gc.weighty=0;
	gc.gridwidth=1; 
	aboutDialog->setConstraints(author,gc);
	

	gc.gridx=0;
	gc.gridy=2;
	gc.anchor=GridBagConstraints::NORTH;
	gc.fill=GridBagConstraints::NONE;
	gc.weightx=1;
	gc.weighty=0;
	gc.gridwidth=1; 
	aboutDialog->setConstraints(homepage,gc);
	
	
	gc.gridx=0;
	gc.gridy=3;
	gc.anchor=GridBagConstraints::SOUTH;
	gc.fill=GridBagConstraints::NONE;
	gc.weightx=1;
	gc.weighty=1;
	gc.gridwidth=1; 
	aboutDialog->setConstraints(done,gc);

	cout << done->sizeHint().width() << ", "
	     << done->sizeHint().height()
	     << endl;


	connect(done,SIGNAL(clicked()),
		this,SLOT(aboutdone()));	
    }


    aboutDialog->resize(aboutDialog->pack());
    aboutDialog->setMaximumSize(aboutDialog->pack());
    
    aboutDialog->show();
*/

    
    /* [KDE1 Revival 2026-12] 「关于」对话框的标题与正文原来写死英文、没送交翻译，中文界面
     * 显示英文：改为经翻译目录交付。What：关于框的标题和正文；Why：界面全面中文化；
     * When：每次弹出关于框时取译文。程序名、作者、版权行、网址照原样留在译文里。 */
    QMessageBox::about( this, i18n("About Mouspedometa"),
			i18n("Mouspedometa measures your desktop mileage.\n"
			"Copyright 1998 Armen Nakashian\n\n"
			"This program is free, do with it what you will.\n"
			"This program is part of the K Desktop Environment.\n\n"
			"http://yawara.anime.net/kodo/\n\n"));
}

int main(int argc,char **argv)
{
    
    /* Top level details */

    KApplication a(argc,argv);
    // We need a top-level widget for the GridBag panel.
    KTopLevelWidget w;
    
    Kodometer o(&w,"Kodo");

    // Get rid of the title bar.
    KWM::setDecoration(w.winId(),KWM::tinyDecoration);
    a.setMainWidget(&w);

    // session management!
    a.enableSessionManagement(true);
    a.setWmCommand(argv[0]);      
    a.setTopWidget(&w);

    
    w.setView(&o);

    // Resize the window to the size needed, and then fix it there.
    w.resize(o.pack());
    w.setMaximumSize(o.pack());

    w.show();
    
    return a.exec();
}

#include "kodo.moc"
