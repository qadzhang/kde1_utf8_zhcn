/*
    KFinger - ver 0.8.2
    KDE project - kdenetwork
    
    kfinger.C : Main Widget
    
    (c) Andrea Rizzi <rizzi@kde.org>
	14 Apr 1999
    
    License: GPL

*/

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11] 2 处 SIGNAL(activated(int))（TQt3 已无 const char* 版本）

#include "kfinger.h"
#include "kiconloader.h"
#include <kstdaccel.h>
#include <qdatetime.h>
#include <kprocess.h> /* [2026-11-29] Talk::runtalk 以 KProcess 取代 fork/execl */

/* [2026-11-29] finger 输出缓冲容量（字节）：main() 分配 sstr1 与 FingerProtocol 封顶共用同一常量 */
#define FINGER_BUFSIZE 8000

NetutilView::NetutilView(const char *name )
    : KTopLevelWidget( name )
{    

protocol = 0L;
//  setCaption( klocale->translate("KDE finger utility") );
  app=KApplication::getKApplication();
  config=app->getConfig();
  KStdAccel keys(config);
  menubar = new KMenuBar( this, "menubar" );
   QPopupMenu *file = new QPopupMenu;
    file->insertItem(klocale->translate("F&inger Now"), this, SLOT(button1Clicked()));
    file->insertItem(klocale->translate("&Talk..."),this,SLOT(talk()));
    file->insertSeparator();
    file->insertItem(klocale->translate("&Quit"), qApp, SLOT(quit()),keys.quit());
   QPopupMenu *options = new QPopupMenu;
    options->insertItem(klocale->translate("Setup"), this, SLOT(setup()) );
    options->insertItem(klocale->translate("&Save Options"), this, SLOT(save()));
   QPopupMenu *help = kapp->getHelpMenu( TRUE,
    i18n("kfinger 0.8.2\n\n(c) Andrea Rizzi (rizzi@kde.org)"));
  menubar->insertItem( klocale->translate("&File"), file );
  menubar->insertItem( klocale->translate("&Options"), options  );
  menubar->insertSeparator();
  menubar->insertItem( klocale->translate("&Help"), help );


    config->setGroup("Options");
    statusBar = new KStatusBar(this);
    statusBar->insertItem(klocale->translate("KDE finger utility"),1);
    toolBar = new KToolBar(this);
 
toolBar->insertButton(Icon("mini-connect.xpm"),0,SIGNAL(clicked()),this ,SLOT(button1Clicked()),1,klocale->translate("Finger"),-1);	
toolBar->insertButton(Icon("stop.xpm"),1,SIGNAL(clicked()),this ,SLOT(stopIt()),1,klocale->translate("Stop current finger"),-1);	
toolBar->setItemEnabled(1,FALSE);
toolBar->insertButton(Icon("mini-ktalk.xpm"),4,SIGNAL(clicked()),this ,SLOT(talk()),1,klocale->translate("Talk..."),-1);	
toolBar->insertButton(Icon("mini-clock.xpm"),5,SIGNAL(toggled(int)),this ,SLOT(slotAuto(int)),1,klocale->translate("AutoFinger On/Off"),-1);	
toolBar->setToggle(5,TRUE);


   le = new QMultiLineEdit( this, "lineEdit" );
    le->setGeometry( 10, 70, 420, 160 );
    le->setReadOnly(1);
    	QFont font; font.setPointSize(10); font.setStyleHint(QFont::TypeWriter); // [KDE1 Revival 2026] 弃硬编码字族
	font.setStyleHint( (QFont::StyleHint)0 );
	font.setCharSet( (QFont::CharSet)0 );
	le->setFont( font );
	 
  le->setText( klocale->translate("Welcome to KDE Finger\n"));
    QToolTip::add( le, klocale->translate("Finger result" ));




   QComboBox *combo = new   QComboBox(TRUE,toolBar);
   connect(combo,SIGNAL(activated(int)), this,SLOT(button1Clicked()));  /* [KDE1 Revival 2026] TQt3 的 TQComboBox 无 activated(const char*) */
   toolBar->insertWidget(3,120,combo);

   QComboBox *combo1 = new   QComboBox(TRUE,toolBar);
   connect(combo1,SIGNAL(activated(int)), this,SLOT(button1Clicked()));  /* [KDE1 Revival 2026] 同上 */
   toolBar->insertWidget(2,120,combo1);

ed2Combo = combo1;
ed3Combo = combo;

loadSettings();
setStatusBar(statusBar);
setMenu(menubar);
addToolBar(toolBar);
setView(le); 
toolBar->show();
menubar->show();
le->show();
enableStatusBar(KStatusBar::Show);


show();

}

void NetutilView::slotAuto(int a)
 {
 autofinger=toolBar->isButtonOn(a);
 config->setGroup("Options");
 config->writeEntry("Time",autofinger);
 }

 void NetutilView::save()
 {
 config->sync();
 }


void NetutilView::loadSettings()
{
int va;
 config->setGroup("Options");
  autofinger = config->readNumEntry("Time");
  toolBar->setButton(5,autofinger);
  va=(config->readNumEntry("Wait")-6) / 6;
  Timer = startTimer(config->readNumEntry("Wait") * 100);
  tencount = 0;    

 while(ed2Combo->count()>0){ ed2Combo->removeItem(0); } 

 config->setGroup("Fserver");
    for(va=1;va<=config->readNumEntry("NumFserver");va++)
      {

	sstr.sprintf("Server%d",va);
	ed2Combo->insertItem(config->readEntry(sstr));
      }
      if(config->readNumEntry("NumFserver")<1)
      ed2Combo->insertItem("localhost");
      
 while(ed3Combo->count()>0) { ed3Combo->removeItem(0); } 
 config->setGroup("Fusers");
    for(va=1;va<=config->readNumEntry("NumFusers");va++)
      {
	sstr.sprintf("User%d",va);
	ed3Combo->insertItem(config->readEntry(sstr));
      }
      if(config->readNumEntry("NumFuser")<1)
      ed3Combo->insertItem(" ");
      
}

/* [2026-11-29] 按用户配置的格式从 finger 输出行解析一个字段（KDE1 Revival 稳定性修复）
 * What : 用 [FoUser]/[FoServer] 组的 O1/F1/F2/Out/Param 规则把一行文本变成用户名/服务器名
 * Why  : 原 talk() 里 sscanf(行, F1, (const char*)sstr2) 把结果直接写进 TQString 的 ASCII
 *        缓存——缓存大小随串内容变化且无上限：默认配置 F1="%s"、sstr2 为空时 ascii()
 *        返回 NULL，sscanf 写 NULL 即段错误；sstr2 有内容时是堆溢出
 * How  : 伪代码：
 *          line = 输入行的 UTF-8 字节副本；tok = TQCString(line 长度+1)
 *          （"%s" 类转换最多复制整段输入，容量按输入封顶，格式串里写不进更多字符）
 *          l1 = line 去掉前 O1 个字符 → sscanf(l1, F1, tok)；l2 = line 去掉前 O2 个字符 → sscanf(l2, F2, &intvar)
 *          按 Param 把 tok / intvar 代入 Out 格式串（TQString::sprintf 自行扩展缓冲）
 * Who  : NetutilView::talk（「Talk...」菜单/工具按钮，kfingerrc 默认 SelectUser=1 即走此路径）
 * When : 每次点击 Talk 时，对 le 中的每一行调用 */
static QString talkParseLine(const QString &textLine, const char *group, KConfig *config)
{
	config->setGroup(group);
	int o1 = config->readNumEntry("O1");
	int o2 = config->readNumEntry("O2");
	int param = config->readNumEntry("Param");
	TQCString f1 = config->readEntry("F1").utf8();
	TQCString f2 = config->readEntry("F2").utf8();
	TQCString out = config->readEntry("Out").utf8();

	TQCString line = textLine.utf8();
	TQCString tok(line.length() + 1);
	int intvar = 0;
	TQCString l1 = (o1 > 0) ? ((o1 < (int)line.length()) ? line.mid(o1) : TQCString()) : line;
	TQCString l2 = (o2 > 0) ? ((o2 < (int)line.length()) ? line.mid(o2) : TQCString()) : line;
	sscanf(l1.data(), f1.data(), tok.data());
	sscanf(l2.data(), f2.data(), &intvar);

	QString result;
	switch (param)
	{
	case 2:  result.sprintf(out.data(), tok.data(), intvar); break;
	case 3:  result.sprintf(out.data(), intvar); break;
	case 4:  result.sprintf(out.data(), intvar, tok.data()); break;
	default: result.sprintf(out.data(), tok.data()); break;  // 1 及其它
	}
	return result;
}

void NetutilView::talk()
{
int i;
QString sstr3;
QString sstr2;
QString user,server;
sstr3="";
sstr2="";
user="";
server="";
config->setGroup("Talk");
Talk *ta= new Talk(this,"Talk...",config->readEntry("TalkCom"));
for(i=config->readNumEntry("StartLine");i<le->numLines()-2;i++){
if(config->readNumEntry("SelectUser")==1) {
	/* [2026-11-29] 原地对行做 remove(0,O1)/sscanf 写 TQString 缓存的解析改为 talkParseLine
	 * （见其块注释）；group 切换后回到 [Talk] 保持后续 readNumEntry 读取的组不变 */
	user=talkParseLine(le->textLine(i), "FoUser", config);
	config->setGroup("Talk");
     }
if(config->readNumEntry("SelectUser")==2)
	{
	  /* [2026-11-29] 原 user.sprintf("%s", 临时 utf8().data())——临时 TQCString 在参数
	   * 求值后即析构（悬垂指针）；直接赋值即可 */
	  user=ed3Combo->currentText();

	} 
if(config->readNumEntry("SelectUser")==3) {
     user=config->readEntry("UserName");
       }


if(config->readNumEntry("SelectServer")==1) {
	/* [2026-11-29] 同上；上游此处把同一段解析复制粘贴了 4 遍（结果层层覆盖），净效果就是
	 * 解析一次，此处只做一次 */
	server=talkParseLine(le->textLine(i), "FoServer", config);
	config->setGroup("Talk");

     }
if(config->readNumEntry("SelectServer")==2)
	{
	  server=ed2Combo->currentText();  /* [2026-11-29] 同上，去掉悬垂的 utf8().data() */
	}
if(config->readNumEntry("SelectServer")==3)    {
      server=config->readEntry("ServerName"); }

user+='@';
user+=server;
ta->adduser(user);
}
ta->show();

}

void NetutilView::button1Clicked()
{

 if(protocol!=NULL)
   delete protocol;
  protocol = 0L;
  le->clear();
  toolBar->setItemEnabled(0,FALSE);
  toolBar->setItemEnabled(1,TRUE);
      qApp->processEvents();
      qApp->flushX();

  QString sstr,sstr2;
  sstr2.sprintf("%s",(ed2Combo->currentText()).utf8().data());  //server name
  sstr.sprintf("%s\n\r",(ed3Combo->currentText()).utf8().data()); //user name
  
  if (sstr[0]==0) sstr[0]=' ';
  protocol=new FingerProtocol( sstr1, FINGER_BUFSIZE);  /* [2026-11-29] 把缓冲容量交给协议对象，readBuff 据此封顶 */
  
  connect(protocol,SIGNAL(finish()),this,SLOT(stopIt()));
  connect(protocol,SIGNAL(update()),this,SLOT(writeIt()));
 if (!protocol->connection((const char *)sstr2,79)) // 79 : finger port
  {
    /* [2026-11-29] %s 实参原样传 TQString 对象（非 POD 经可变参数传递 → 读到的是对象头而非字符），
     * 状态栏显示乱码/崩溃；改传 utf8 字节（具名 TQCString 保活）
     * [2026-11-30] 译文格式串改走 kde_sprintf：TQString::sprintf 把格式串按字节 Latin-1 升位，
     * zh_CN 译文（"服务器错误 : %s"）会显示成逐字节假字符（项目约定，见 port/q1compat.h） */
    TQCString errHost8 = ed2Combo->currentText().utf8();
    sstr2 = kde_sprintf(klocale->translate("Error on server : %s"), errHost8.data());
    statusBar->changeItem((const char*)sstr2,1);
      if(protocol!=NULL)
	    delete protocol;
    protocol = 0L;
    toolBar->setItemEnabled(1,FALSE);
    toolBar->setItemEnabled(0,TRUE);
  } else {
    sstr2.sprintf("%s\n\r",(ed3Combo->currentText()).utf8().data());
    if( protocol->writeString(sstr2)==111)
    {
    /* [2026-11-29] 同上 */
    TQCString refHost8 = ed2Combo->currentText().utf8();  /* [2026-11-30] 同上：kde_sprintf + 具名字节串 */
    sstr2 = kde_sprintf(klocale->translate("Connection refused by  %s"), refHost8.data());
    statusBar->changeItem((const char*)sstr2,1);
    
    }
 }

}

void NetutilView::writeIt()
{
 QString sstr;
 le->setText(sstr1);
 /* [2026-11-29] 三个 %s 实参原为 TQString 对象/临时串的 ascii() 指针（乱码）；改传 utf8 字节，
  * 具名 TQCString 保活到 sprintf 结束
  * [2026-11-30] 译文格式串改走 kde_sprintf（见 button1Clicked 处说明） */
 TQCString user8 = ed3Combo->currentText().utf8();
 TQCString host8 = ed2Combo->currentText().utf8();
 TQCString now8 = QDateTime::currentDateTime().toString().utf8();
 sstr = kde_sprintf(klocale->translate("Finger  %s@%s   --   %s"),user8.data(),host8.data(),now8.data());
 statusBar->changeItem(sstr,1);
}

void NetutilView::stopIt()
{
if(protocol!=NULL)
{ 
protocol->stopFlag=FALSE;
//delete protocol;
}
protocol = 0L;

toolBar->setItemEnabled(0,TRUE);
toolBar->setItemEnabled(1,FALSE);
}



void NetutilView::about()
 {
  KMsgBox::message(this,klocale->translate("About"),klocale->translate("Kfinger 0.8.1\n(c) by Andrea Rizzi\nrizzi@kde.org"));
 }

void NetutilView::HtmlHelp()
{ 
 KApplication::getKApplication()->invokeHTMLHelp("kfinger/index.html", "");	/* [KDE1 Revival 2026-12] 文档的首页是 index.html，文档目录里从来没有 kfinger.html，原路径打开的是空页 */
}



void NetutilView::timerEvent(QTimerEvent  * )
{
tencount++;
if( (tencount==10)&&(autofinger )) 
 {    
  button1Clicked();
  tencount=0; 
 }
}

void NetutilView::setup()
{
 if(new Setup() == 0L)
   tqWarning("Could not start setup");
 loadSettings();
}











// SETUP DIALOG


Setup::Setup( QWidget *parent, const char *name )
    : QDialog( parent, name,TRUE )
{
setMinimumSize(350,340);
setMaximumSize(350,340);
    KTabCtl *tab = new KTabCtl( this, "ktab" );
setCaption( klocale->translate("Kfinger Setup" ));

    QWidget *w = new QWidget( tab, "page one" );

	tmpQListBox = new QListBox( w, "ListBox_1" );
	tmpQListBox->setGeometry( 10, 100, 200, 150 );
    KApplication *app=KApplication::getKApplication();
//    KConfig *
config=app->getConfig();
int va;
QString sstr;
    config->setGroup("Fserver");
    for(va=1;va<=config->readNumEntry("NumFserver");va++)
      {

	sstr.sprintf("Server%d",va);
	tmpQListBox->insertItem(config->readEntry(sstr));
      }


	tmpQLineEdit = new QLineEdit( w, "LineEdit_1" );
	tmpQLineEdit->setGeometry( 10, 40, 200, 30 );
    connect( tmpQLineEdit, SIGNAL(returnPressed()), SLOT(Add()) );
	QPushButton* tmpQPushButton;
	tmpQPushButton = new QPushButton( w, "PushButton_1" );
	tmpQPushButton->setGeometry( 260, 40, 80, 30 );
	connect( tmpQPushButton, SIGNAL(clicked()), SLOT(Add()) );

	tmpQPushButton->setText( klocale->translate("&Add" ));

	tmpQPushButton = new QPushButton( w, "PushButton_2" );
	tmpQPushButton->setGeometry( 260, 100, 80, 30 );
	connect( tmpQPushButton, SIGNAL(clicked()), SLOT(Remove()) );
	tmpQPushButton->setText( klocale->translate("&Remove") );

	QLabel* tmpQLabel;
	tmpQLabel = new QLabel( w, "Label_1" );
	tmpQLabel->setGeometry( 10, 10, 200, 30 );
	tmpQLabel->setText( klocale->translate("Server Name" ));

	tmpQLabel = new QLabel( w, "Label_2" );
	tmpQLabel->setGeometry( 10, 70, 200, 30 );
	tmpQLabel->setText( klocale->translate("Server list" ));

	w->resize( 350, 300 );
    tab->addTab( w, klocale->translate("Server list" ));

    w = new QWidget( tab, "page two" );


	tmpQListBox1 = new QListBox( w, "ListBox_1" );
	tmpQListBox1->setGeometry( 10, 100, 200, 150 );

    config->setGroup("Fusers");
    for(va=1;va<=config->readNumEntry("NumFusers");va++)
      {

	sstr.sprintf("User%d",va);
	tmpQListBox1->insertItem(config->readEntry(sstr));
      }

	tmpQLineEdit1 = new QLineEdit( w, "LineEdit_1" );
	tmpQLineEdit1->setGeometry( 10, 40, 200, 30 );
        connect( tmpQLineEdit1, SIGNAL(returnPressed()), SLOT(Add1() ) );

	tmpQPushButton = new QPushButton( w, "PushButton_1" );
	tmpQPushButton->setGeometry( 260, 40, 80, 30 );
	connect( tmpQPushButton, SIGNAL(clicked()), SLOT(Add1()) );
	tmpQPushButton->setText( klocale->translate("&Add") );

	tmpQPushButton = new QPushButton( w, "PushButton_2" );
	tmpQPushButton->setGeometry( 260, 100, 80, 30 );
	connect( tmpQPushButton, SIGNAL(clicked()), SLOT(Remove1()) );
	tmpQPushButton->setText( klocale->translate("&Remove") );

	//QLabel* tmpQLabel;
	tmpQLabel = new QLabel( w, "Label_1" );
	tmpQLabel->setGeometry( 10, 10, 200, 30 );
	tmpQLabel->setText( klocale->translate("User Name" ));

	tmpQLabel = new QLabel( w, "Label_2" );
	tmpQLabel->setGeometry( 10, 70, 200, 30 );
	tmpQLabel->setText( klocale->translate("Users list" ));

	w->resize( 350, 300 );
    tab->addTab( w, klocale->translate("Users list" ));

    w = new QWidget( tab, "page three" );

    config->setGroup("Options");

	tmpQCheckBox = new QCheckBox( w, "CheckBox_1" );
	tmpQCheckBox->setGeometry( 10, 30, 160, 30 );
	
		QFont font; font.setPointSize(14); // [KDE1 Revival 2026] 弃硬编码字族
		font.setStyleHint( (QFont::StyleHint)0 );
		font.setCharSet( (QFont::CharSet)0 );
		tmpQCheckBox->setFont( font );
	
	tmpQCheckBox->setText( klocale->translate("Timed finger") );

	tmpQCheckBox->setChecked(config->readNumEntry("Time"));

        tmpQSlider = new KSlider(KSlider::Horizontal,w, "Slider_1" );
	tmpQSlider->setGeometry( 10, 70, 330, 50 );
	tmpQSlider->setSteps( 10, 10 );
        va=(config->readNumEntry("Wait")-6) / 6;
	tmpQSlider->setValue( va );
	connect( tmpQSlider, SIGNAL(valueChanged(int)), SLOT(value(int)) );
	FingerTime = new QLabel( w, "Label_3" );
	FingerTime->setGeometry( 10, 100, 180, 30 );
	
		FingerTime->setFont( font );
	
	sstr = kde_sprintf(klocale->translate("Finger wait: %d\""),(va+1)*6);  /* [2026-11-30] 译文格式串走 kde_sprintf，见 button1Clicked 处说明 */
        FingerTime->setText(sstr );

	QLabel *tmpLabel = new QLabel( w, "Label_4" );
	tmpLabel->setGeometry( 10, 180, 150, 30 );
        tmpLabel->setText(klocale->translate("Talk Command "));
        	tmpLabel->setFont( font );
	tmpLabel->setAlignment( AlignVCenter | AlignRight );
        
	config->setGroup("Talk");
	lineEdit11 = new QLineEdit( w, "LineEdit_11" );
	lineEdit11->setGeometry( 170, 180, 150, 30 );
        lineEdit11->setText(config->readEntry("TalkCom"));    
	
	resize( 350, 300 );
        tab->addTab( w, klocale->translate("Misc") );
    
    w = new QWidget( tab, "page four" );
	but[4] = new QRadioButton( w, "RadioButton_1" );
	but[4]->setGeometry( 20, 165, 150, 20 );
	but[4]->setText( klocale->translate("Finger Output" ));

	but[5] = new QRadioButton( w, "RadioButton_2" );
	but[5]->setGeometry( 20, 225, 150, 20 );
	but[5]->setText( klocale->translate("Finger server" ));

	but[6] = new QRadioButton( w, "RadioButton_3" );
	but[6]->setGeometry( 20, 245, 150, 20 );
	but[6]->setText( klocale->translate("Fixed" ));

	but[1] = new QRadioButton( w, "RadioButton_4" );
	but[1]->setGeometry( 20, 45, 150, 20 );
	but[1]->setText( klocale->translate("Finger Output") );

	but[2] = new QRadioButton( w, "RadioButton_5" );
	but[2]->setGeometry( 20, 105, 150, 20 );
	but[2]->setText( klocale->translate("Finger User") );

	but[3] = new QRadioButton( w, "RadioButton_6" );
	but[3]->setGeometry( 20, 125, 150, 20 );
	but[3]->setText( klocale->translate("Fixed" ));

	UQLineEdit = new QLineEdit( w, "LineEdit_2" );
	UQLineEdit->setGeometry( 80, 245, 200, 20 );
	UQLineEdit->setText(config->readEntry("ServerName"));

	SQLineEdit = new QLineEdit( w, "LineEdit_3" );
	SQLineEdit->setGeometry( 80, 125, 200, 20 );
	SQLineEdit->setText(config->readEntry("UserName") );

	lineEdit10 = new QLineEdit( w, "LineEdit_4" );
	lineEdit10->setGeometry( 250, 10, 50, 20 );
	lineEdit10->setText( config->readEntry("StartLine") );

	tmpQLabel = new QLabel( w, "Label_1" );
	tmpQLabel->setGeometry( 60, 10, 180, 20 );
	tmpQLabel->setText( klocale->translate("Lines to skip :" ));
	tmpQLabel->setAlignment( AlignRight );
	tmpQLabel->setMargin( -1 );

	
	tmpQPushButton = new QPushButton( w, "PushButton" );
	tmpQPushButton->setGeometry( 190, 70, 120, 30 );
	connect( tmpQPushButton, SIGNAL(clicked()), SLOT(format()) );
	tmpQPushButton->setText( klocale->translate("Format..." ));

	tmpQPushButton = new QPushButton( w, "PushButton" );
	tmpQPushButton->setGeometry( 190, 190, 120, 30 );
	connect( tmpQPushButton, SIGNAL(clicked()), SLOT(format1() ) );
	tmpQPushButton->setText( klocale->translate("Format...") );
        

	QButtonGroup* tmpQButtonGroup;
	tmpQButtonGroup = new QButtonGroup( w, "ButtonGroup_2" );
	tmpQButtonGroup->setGeometry( 10, 30, 330, 120 );
	tmpQButtonGroup->setFrameStyle( 49 );
	tmpQButtonGroup->setTitle( klocale->translate("User" ));
	tmpQButtonGroup->setAlignment( 1 );
	tmpQButtonGroup->insert( but[1] );
	tmpQButtonGroup->insert( but[2] );
	tmpQButtonGroup->insert( but[3] );
	tmpQButtonGroup->lower();
	tmpQButtonGroup->setExclusive( TRUE );

	tmpQButtonGroup = new QButtonGroup( w, "ButtonGroup_1" );
	tmpQButtonGroup->setGeometry( 10, 150, 330, 120 );
	tmpQButtonGroup->setFrameStyle( 49 );
	tmpQButtonGroup->setTitle( klocale->translate("Server" ));
	tmpQButtonGroup->setAlignment( 1 );
	tmpQButtonGroup->insert( but[4] );
	tmpQButtonGroup->insert( but[5] );
	tmpQButtonGroup->insert( but[6] );
	tmpQButtonGroup->lower();
	tmpQButtonGroup->setExclusive( TRUE );

        if(config->readNumEntry("SelectUser")>0) but[config->readNumEntry("SelectUser")]->setChecked(1);
        if(config->readNumEntry("SelectServer")>0) but[config->readNumEntry("SelectServer")+3]->setChecked(1);

	w->resize( 350, 300 );
	tab->addTab( w, klocale->translate("Talk" ));



    QPushButton *quitButton = new QPushButton( this, "cancelButton" );
    quitButton->setText( klocale->translate("Cancel") );
    quitButton->setGeometry( 275,305, 65,30 );
    connect( quitButton, SIGNAL(clicked()), SLOT(quit()) );
    
quitButton = new QPushButton( this, "OKButton" );
    quitButton->setText( klocale->translate("OK" ));
    quitButton->setGeometry( 10,305, 65,30 );
    connect( quitButton, SIGNAL(clicked()), SLOT(save()) );
    tab->resize( 350, 300 );




show();
}



  

void Setup::format()
{
 if(new Format(0,0,"FoUser")==0)
   tqWarning("Could not open Format Dialog");
}

void Setup::format1()
{
 if(new Format(0,0,"FoServer")==0)
   tqWarning("Could not open Format Dialog");
}

void Setup::quit()
{
close();
}

void Setup::save()
{
unsigned int va;
config->setGroup("Options");
config->writeEntry("Time",tmpQCheckBox->isChecked());
config->writeEntry("Wait",(tmpQSlider->value()+1)*6);
QString sstr;
config->setGroup("Fusers");
config->writeEntry("NumFusers",tmpQListBox1->count());
   
 for(va=1;va<=tmpQListBox1->count();va++)
      {
	sstr.sprintf("User%d",va);
	config->writeEntry(sstr,tmpQListBox1->text(va-1));
      }
config->setGroup("Fserver");
config->writeEntry("NumFserver",tmpQListBox->count());
   
 for(va=1;va<=tmpQListBox->count();va++)
      {
	sstr.sprintf("Server%d",va);
	config->writeEntry(sstr,tmpQListBox->text(va-1));
      }

config->setGroup("Talk");
config->writeEntry("TalkCom",lineEdit11->text());
config->writeEntry("StartLine",lineEdit10->text());

for(va=1;va<=3;va++){
   if(but[va]->isChecked())config->writeEntry("SelectUser",va); 
   if(but[va+3]->isChecked())config->writeEntry("SelectServer",va);
 }

config->writeEntry("UserName",SQLineEdit->text());
config->writeEntry("ServerName",UQLineEdit->text());


close();
}




void Setup::value(int valu)
{
QString sstr;
sstr = kde_sprintf(klocale->translate("Finger wait: %d\""),(valu+1)*6);  /* [2026-11-30] 译文格式串走 kde_sprintf，见 button1Clicked 处说明 */
FingerTime->setText(sstr);
}
void Setup::Add()
{
tmpQListBox->insertItem(tmpQLineEdit->text(),tmpQListBox->currentItem());
}
void Setup::Remove()
{
tmpQListBox->removeItem(tmpQListBox->currentItem());
}
void Setup::Add1()
{
tmpQListBox1->insertItem(tmpQLineEdit1->text(),tmpQListBox1->currentItem());
}
void Setup::Remove1()
{
tmpQListBox1->removeItem(tmpQListBox1->currentItem());
}

//TALK DIALOG



Talk::Talk( QWidget *parent, const char *name,QString command)
    : QDialog( parent, name,TRUE )
{
       theCommand=command;
       setMinimumSize(400,310);
       setMaximumSize(400,310);

	usrQListBox = new QListBox( this, "ListBox_1" );
	usrQListBox->setGeometry( 10, 80, 380, 180 );
	connect( usrQListBox, SIGNAL(selected(int)), SLOT(newselect(int)) );
	usrQListBox->setFrameStyle( 51 );
	usrQListBox->setLineWidth( 2 );

	//QLineEdit* tmpQLineEdit;
	TalkLineEdit = new QLineEdit( this, "LineEdit_1" );
	TalkLineEdit->setGeometry( 140, 30, 250, 30 );
	connect( TalkLineEdit, SIGNAL(returnPressed()), SLOT(runtalk()) );
	TalkLineEdit->setText( "" );

	QPushButton* tmpQPushButton;
	tmpQPushButton = new QPushButton( this, "PushButton_1" );
	tmpQPushButton->setGeometry( 20, 30, 100, 30 );
	connect( tmpQPushButton, SIGNAL(clicked()), SLOT(runtalk()) );
	tmpQPushButton->setText( klocale->translate("Talk with..." ));
	tmpQPushButton->setAutoRepeat( FALSE );
	tmpQPushButton->setAutoResize( FALSE );
	tmpQPushButton->setAutoDefault( TRUE );

	tmpQPushButton = new QPushButton( this, "PushButton_2" );
	tmpQPushButton->setGeometry( 150, 270, 100, 30 );
	connect( tmpQPushButton, SIGNAL(clicked()), SLOT(quit()) );
	tmpQPushButton->setText( klocale->translate("Cancel" ));
	tmpQPushButton->setAutoRepeat( FALSE );
	tmpQPushButton->setAutoResize( FALSE );

	resize( 400, 310 );
//show();
}


Talk::~Talk()
{
}
void Talk::adduser(const char *username)
{
usrQListBox->insertItem(username);
}

void Talk::newselect(int a)
{
TalkLineEdit->setText(usrQListBox->text(a) );
}


void Talk::runtalk()
{
  /* [2026-11-29] 重写（KDE1 Revival 稳定性修复）
   * What : 以后台子进程执行 TalkCom 配置的命令并带上用户@主机参数
   * Why  : 原 sprintf(sstr1, theCommand+" %s", TalkLineEdit->text()) 把 TQString 对象经 %s
   *        可变参数传入（读到的是对象头而非字符，命令串为乱码），且借用 finger 输出缓冲 sstr1；
   *        fork 后不 waitpid，每次留下僵尸进程
   * How  : KProcess 以 /bin/sh -c "<TalkCom> <text>" 启动，DontCare 模式不等待、由 init 收养；
   *        命令串本身来自用户自己的配置与输入，经 sh 解释的原有语义不变 */
  TQString cmd = theCommand + " " + TalkLineEdit->text();
  KProcess proc;
  proc.setExecutable("/bin/sh");
  proc << "-c" << cmd.utf8().data();
  proc.start(KProcess::DontCare);
}
void Talk::quit()
{
close();
}


// Format Dialog

Format::Format( QWidget *parent, const char *name,const char *sufi )
    : QDialog( parent, name,TRUE )
{
KApplication *app=KApplication::getKApplication();
config=app->getConfig();

setMinimumSize(410,330);
setMaximumSize(410,330);
	var1Format = new QLineEdit( this, "LineEdit_1" );
	var1Format->setGeometry( 220, 20, 80, 30 );
	var1Format->setText( "" );
	var1Format->setMaxLength( 32767 );
	var1Format->setEchoMode( QLineEdit::Normal );
	var1Format->setFrame( TRUE );

	QLabel* tmpQLabel;
	tmpQLabel = new QLabel( this, "Label_1" );
	tmpQLabel->setGeometry( 10, 20, 210, 30 );
	tmpQLabel->setText( klocale->translate("Format string for var1(string)") );
	tmpQLabel->setAlignment( 289 );
	tmpQLabel->setMargin( -1 );

	tmpQLabel = new QLabel( this, "Label_2" );
	tmpQLabel->setGeometry( 10, 70, 210, 30 );
	tmpQLabel->setText( klocale->translate("Fromat string for var2(int)" ));
	tmpQLabel->setAlignment( 289 );
	tmpQLabel->setMargin( -1 );

	var2Format = new QLineEdit( this, "LineEdit_2" );
	var2Format->setGeometry( 220, 70, 80, 30 );
	var2Format->setText( "" );
	var2Format->setMaxLength( 32767 );
	var2Format->setEchoMode( QLineEdit::Normal );
	var2Format->setFrame( TRUE );

	var1Offset = new QLineEdit( this, "LineEdit_3" );
	var1Offset->setGeometry( 375, 20, 30, 30 );
	var1Offset->setText( "" );
	var1Offset->setMaxLength( 32767 );
	var1Offset->setEchoMode( QLineEdit::Normal );
	var1Offset->setFrame( TRUE );

	tmpQLabel = new QLabel( this, "Label_3" );
	tmpQLabel->setGeometry( 300, 20, 75, 30 );
	tmpQLabel->setText( klocale->translate("Offset" ));
	tmpQLabel->setAlignment( 289 );
	tmpQLabel->setMargin( -1 );

	tmpQLabel = new QLabel( this, "Label_4" );
	tmpQLabel->setGeometry( 300, 70, 75, 30 );
	tmpQLabel->setText( klocale->translate("Offset" ));
	tmpQLabel->setAlignment( 289 );
	tmpQLabel->setMargin( -1 );

	var2Offset = new QLineEdit( this, "LineEdit_4" );
	var2Offset->setGeometry( 375, 70,30, 30 );
	var2Offset->setText( "" );
	var2Offset->setMaxLength( 32767 );
	var2Offset->setEchoMode( QLineEdit::Normal );
	var2Offset->setFrame( TRUE );

	cbvar[1] = new QRadioButton( this, "RadioButton_1" );
	cbvar[1]->setGeometry( 80, 140, 100, 30 );
	cbvar[1]->setText( klocale->translate("Only var1") );
	cbvar[1]->setAutoRepeat( FALSE );
	cbvar[1]->setAutoResize( FALSE );

	cbvar[3] = new QRadioButton( this, "RadioButton_2" );
	cbvar[3]->setGeometry( 80, 180, 100, 30 );
	cbvar[3]->setText( klocale->translate("Only var2" ));
	cbvar[3]->setAutoRepeat( FALSE );
	cbvar[3]->setAutoResize( FALSE );

	cbvar[2] = new QRadioButton( this, "RadioButton_3" );
	cbvar[2]->setGeometry( 210, 140, 100, 30 );
	cbvar[2]->setText( klocale->translate("var1, var2" ));
	cbvar[2]->setAutoRepeat( FALSE );
	cbvar[2]->setAutoResize( FALSE );

	cbvar[4] = new QRadioButton( this, "RadioButton_4" );
	cbvar[4]->setGeometry( 210, 180, 100, 30 );
	cbvar[4]->setText( klocale->translate("var2, var1" ));
	cbvar[4]->setAutoRepeat( FALSE );
	cbvar[4]->setAutoResize( FALSE );

	outFormat = new QLineEdit( this, "LineEdit_5" );
	outFormat->setGeometry( 230, 230, 150, 30 );
	outFormat->setText( "" );
	outFormat->setMaxLength( 32767 );
	outFormat->setEchoMode( QLineEdit::Normal );
	outFormat->setFrame( TRUE );

	tmpQLabel = new QLabel( this, "Label_5" );
	tmpQLabel->setGeometry( 10, 230, 190, 30 );
	tmpQLabel->setText( klocale->translate("Output format string" ));
	tmpQLabel->setAlignment( 289 );
	tmpQLabel->setMargin( -1 );

	QPushButton* tmpQPushButton;
	tmpQPushButton = new QPushButton( this, "PushButton_1" );
	tmpQPushButton->setGeometry( 20, 280, 100, 40 );
	tmpQPushButton->setText( klocale->translate("Save & Quit" ));
	connect( tmpQPushButton, SIGNAL(clicked()), SLOT(save()) );	
	tmpQPushButton = new QPushButton( this, "PushButton_2" );
	tmpQPushButton->setGeometry( 290, 280, 100, 40 );
	tmpQPushButton->setText( klocale->translate("Cancel" ));
	connect( tmpQPushButton, SIGNAL(clicked()), SLOT(quit()) );	
	QButtonGroup* tmpQButtonGroup;
	tmpQButtonGroup = new QButtonGroup( this, "ButtonGroup_1" );
	tmpQButtonGroup->setGeometry( 60, 120, 260, 100 );
	tmpQButtonGroup->setFrameStyle( 49 );
	tmpQButtonGroup->setTitle( klocale->translate("Output parameters " ));
	tmpQButtonGroup->setAlignment( 1 );
	tmpQButtonGroup->insert( cbvar[1] );
	tmpQButtonGroup->insert( cbvar[3] );
	tmpQButtonGroup->insert( cbvar[2] );
	tmpQButtonGroup->insert( cbvar[4] );
	tmpQButtonGroup->lower();
suf.sprintf("%s",sufi);
config->setGroup(suf);

if(config->readNumEntry("Param")>0) cbvar[config->readNumEntry("Param")]->setChecked(1);
var1Format->setText(config->readEntry("F1"));
var1Offset->setText(config->readEntry("O1"));
var2Format->setText(config->readEntry("F2"));
var2Offset->setText(config->readEntry("O2"));
outFormat->setText(config->readEntry("Out"));

	resize( 410, 330 );
show();
}

void Format::save()
{
QString sstr;
int i;
config->setGroup(suf);
for(i=1;i<=4;i++)
if(cbvar[i]->isChecked()) config->writeEntry("Param",i);
config->writeEntry("F1",var1Format->text());
config->writeEntry("O1",var1Offset->text());

config->writeEntry("F2",var2Format->text());
config->writeEntry("O2",var2Offset->text());

config->writeEntry("Out",outFormat->text());
config->setGroup("Talk");
close();
}

void Format::quit()
{
close();
}



#include "kfinger.moc"

int main( int argc, char **argv )
{
    sstr1=(char *) malloc(FINGER_BUFSIZE);  // Try to change it if you recieve a segmentation fault
    KApplication *a=new KApplication(argc,argv,QString("kfinger"));
    NetutilView  *w = new NetutilView;
    a->setMainWidget( w );
    w->show();
    return a->exec();
}
