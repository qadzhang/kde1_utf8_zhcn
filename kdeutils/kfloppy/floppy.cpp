
/*

    $Id$

    Copyright (C) 1997 Bernd Johannes Wuebben   
                       wuebben@math.cornell.edu

    
    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.

    */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "floppy.h"
#include "floppy.moc"

extern KApplication *mykapp;

extern "C" {
int  check_if_mounted(const char *file, int *mount_flags);
}

FloppyData::FloppyData
(
	QWidget* parent,
	const char* name
)
	:
	QWidget( parent, name )
{

        proc = 0L;
	formating = false;
	quickerase = false;
	abort = false;
	fsExitOk = false;
	counter = 0;
	tracks = 0;
	blocks = 0;

        outerframe = new QGroupBox(this,"box");
	outerframe->setGeometry(5,5,350,360);
	outerframe->setFrameStyle(QFrame::Box|QFrame::Sunken);

        label1 = new QLabel(this);
	label1->setText(i18n("Floppy Drive:"));
	label1->setGeometry( 20, 20, 130, 25 );


	deviceComboBox = new QComboBox( FALSE, this, "ComboBox_1" );
	deviceComboBox->setGeometry( 120, 20, 100, 25 );
	deviceComboBox->setAutoResize( FALSE );

        label2 = new QLabel(this);
	label2->setText(i18n("Density:"));
	label2->setGeometry( 20, 55, 130, 25 );


	densityComboBox = new QComboBox( FALSE, this, "ComboBox_1" );
	densityComboBox->setGeometry( 120, 55, 100, 25 );
	densityComboBox->setAutoResize( FALSE );

        label3 = new QLabel(this);
	label3->setText(i18n("File System:"));
	label3->setGeometry( 20,90, 130, 25 );

 	filesystemComboBox = new QComboBox( FALSE, this, "ComboBox_2" );
	filesystemComboBox->setGeometry( 120, 90, 100, 25 );
	filesystemComboBox->setAutoResize( FALSE );
	connect(filesystemComboBox,SIGNAL(activated(int)),
		this,SLOT(filesystemchanged(int)));
	
	quitbutton = new QPushButton( this, "PushButton_1" );
	quitbutton->setGeometry( 240, 40, 100, 25 );
	quitbutton->setText(i18n( "Quit") );
	quitbutton->setAutoRepeat( FALSE );
	quitbutton->setAutoResize( FALSE );
	connect(quitbutton,SIGNAL(clicked()),this,SLOT(quit()));

	aboutbutton = new QPushButton( this, "PushButton_2" );
	aboutbutton->setGeometry( 240, 75, 100, 25 );
	aboutbutton->setText( i18n("About") );
	aboutbutton->setAutoRepeat( FALSE );
	aboutbutton->setAutoResize( FALSE );
	connect(aboutbutton,SIGNAL(clicked()),this,SLOT(about()));

	helpbutton = new QPushButton( this, "PushButton_1" );
	helpbutton->setGeometry( 240, 165, 100, 25 );
	helpbutton->setText(i18n( "Help") );
	helpbutton->setAutoRepeat( FALSE );
	helpbutton->setAutoResize( FALSE );
	connect(helpbutton,SIGNAL(clicked()),this,SLOT(help()));



	formatbutton = new QPushButton( this, "PushButton_3" );
	formatbutton->setGeometry( 240, 200, 100, 25 );
	formatbutton->setText(i18n( "Format") );
	formatbutton->setAutoRepeat( FALSE );
	formatbutton->setAutoResize( FALSE );
	connect(formatbutton,SIGNAL(clicked()),this,SLOT(format()));


	progress = new KProgress( this, "Progress" );
	progress->setGeometry( 20, 325, 320, 30 );
	progress->setFont(QFont("",12,QFont::Normal)); /* [2026-08-31] 默认族：原硬编码西文字族无 CJK 字形，中文渲染 tofu */
	progress->setBarColor(QApplication::winStyleHighlightColor());

	frame = new QLabel( this, "NewsWindow" );
	frame->setGeometry( 20, 275, 320, 38 );
	frame->setFrameStyle(QFrame::Panel | QFrame::Sunken);
	frame->setAlignment(AlignCenter|WordBreak|ExpandTabs);
	
	buttongroup = new QButtonGroup( this, "ButtonGroup_1" );
	buttongroup->setGeometry( 20, 125, 200, 135 );
	buttongroup->setFrameStyle( 49 );
	buttongroup->setAlignment( 1 );

	quick = new QRadioButton( buttongroup, "RadioButton_2" );
	quick->setGeometry( 15, 10, 170, 30 );
	quick->setText(i18n( "Quick Erase") );
	quick->setAutoResize( TRUE );

	fullformat = new QRadioButton( buttongroup, "RadioButton_3" );
	fullformat->setGeometry( 15, 40, 170, 30 );
	fullformat->setText(i18n( "Full Format") );
	fullformat->setAutoResize( TRUE );
	fullformat->setChecked(TRUE);

	labellabel = new QCheckBox( this, "RadioButton_4" );
	labellabel->setGeometry( 35, 195, 170, 30 );
	labellabel->setText(i18n( "Create Label:") );
	labellabel->setAutoResize( TRUE );
	labellabel->setChecked(TRUE);

	lineedit = new QLineEdit( this, "Lineedit" );
	lineedit->setGeometry( 35, 225, 170, 25 );
	lineedit->setText(i18n( "KDE Floppy") );
	lineedit->setMaxLength(10);



	mytimer = new QTimer;
	connect(mytimer,SIGNAL(timeout()),this,SLOT(cf2done()));

	fserrtimer = new QTimer;
	connect(fserrtimer,SIGNAL(timeout()),this,SLOT(fserrslot()));

	errtimer = new QTimer;
	connect(errtimer,SIGNAL(timeout()),this,SLOT(errslot()));

	setCaption(i18n("KDE Floppy Formatter"));

	addDevice(FLOPPYA3);
	addDevice(FLOPPYA5);
	addDevice(FLOPPYB3);
	addDevice(FLOPPYB5);
	addDensity(i18n("HD"));	
	addDensity(i18n("DD"));	
	addFileSystem("Dos");
	addFileSystem("ext2fs");

	readSettings();
	setWidgets();

	if(!findExecutables())
	  formatbutton->setEnabled(FALSE);

	resize( 360, 370 );
	setFixedSize(360,370);
}


FloppyData::~FloppyData()
{
}

void FloppyData::closeEvent(QCloseEvent*){

  quit();
   
}

void FloppyData::addDevice(const char* name){


  deviceComboBox->insertItem(name);
}



void FloppyData::addDensity(const char* name){


  densityComboBox->insertItem(name);
}



void FloppyData::addFileSystem(const char* name){

  filesystemComboBox->insertItem(name);

}


bool FloppyData::findDevice()
{


  if((QString) deviceComboBox->currentText() == (QString) FLOPPYA3){
    if((QString) densityComboBox->currentText() == (QString)i18n( "HD")){
      device = "/dev/fd0H1440";
      blocks = 1440;
      tracks = 80;
      mdev = "/dev/fd0";
      if(access(device.data(),W_OK) < 0){
	device = "/dev/fd0u1440";
      }
    }
    else{
      device = "/dev/fd0D720";
      blocks = 720;
      tracks = 80;
      mdev = "/dev/fd0";
      if(access(device.data(),W_OK) < 0){
	device = "/dev/fd0u720";
      }
    }
  }

  if((QString) deviceComboBox->currentText() == (QString) FLOPPYA5){
    if((QString) densityComboBox->currentText() == (QString)i18n( "HD")){
      device = "/dev/fd0h1200";
      blocks = 1200;
      tracks = 80;
      mdev = "/dev/fd0";
    }
    else{
      device = "/dev/fd0h360";
      blocks = 360;   /* [KDE1 Revival 2026-12] 5.25" DD 为 360 KB（原写 720），数值用于进度范围与「原始容量」提示 */
      tracks = 40;
      mdev = "/dev/fd0";
    }
  }

  if((QString) deviceComboBox->currentText() == (QString) FLOPPYB3){
    if((QString) densityComboBox->currentText() == (QString)i18n( "HD")){
      device = "/dev/fd1H1440";
      blocks = 1440;  /* [KDE1 Revival 2026-12] 3.5" HD 为 1440 KB（原写 1400），与 A: 盘同规格 */
      tracks = 80;
      mdev = "/dev/fd1";
      if(access(device.data(),W_OK) < 0){
	device = "/dev/fd1u1440";
      }
    }
    else{
      device = "/dev/fd1D720";
      blocks = 720;
      tracks = 80;
      mdev = "/dev/fd1";
      if(access(device.data(),W_OK) < 0){
	device = "/dev/fd1u720";
      }
    }
  }

  if((QString) deviceComboBox->currentText() == (QString) FLOPPYB5){
    if((QString) densityComboBox->currentText() == (QString)i18n( "HD")){
      device = "/dev/fd1h1200";
      blocks = 1200;
      tracks = 80;
      mdev = "/dev/fd1";
    }
    else{
      /* [KDE1 Revival 2026-12] 5.25" DD 的设备名是 h360（fd1h720 并不存在，原来靠密度别名回退才落到 /dev/fd1），
	 容量 360 KB、40 磁道——数值用于进度范围与「原始容量」提示 */
      device = "/dev/fd1h360";
      blocks = 360;
      tracks = 40;
      mdev = "/dev/fd1";
    }
  }


  /* [2026-08-31] 密度别名回退：fd0H1440/fd0u1440 等密度设备节点需要
     fdutils（现代 Debian 默认无）；两者都不可写时退回裸设备 /dev/fd0
     （内核自动按介质密度识别），而不是直接报错拒格式化 */
  if( access(device.data(),W_OK) < 0 && mdev && access(mdev.data(),W_OK) == 0){
      device = mdev;
  }

  if( access(device.data(),W_OK) < 0){

    QString str;
    str = kde_sprintf(i18n(
	      "Cannot access %s\nMake sure that the device exists and that\n"
	      "you have write permission to it."),device.data());
    QMessageBox::critical(this,
		      i18n( "KFloppy"),
		       str.data());

    formatbutton->setEnabled(FALSE);
    return false;

  }
  
  return true;
}

bool FloppyData::findExecutables(){

  /* [KDE1 Revival 2026-08-31] ext2 格式化改用系统现代 mke2fs：
   * What : 探测并记录 mke2fs 的绝对路径（Debian 12 的 e2fsprogs 必装）
   * Why  : 1999 年的 kmke2fs 是内嵌 e2fsprogs-1.10 的私有补丁构建
   *        （e2fs/ 子目录），章程 §6.8 禁止内嵌旧库副本；现代 mke2fs
   *        的命令行（[-c] 设备）与本调用点完全兼容
   * When : FloppyData 构造（启动探测）
   * How  : 依次探测 /usr/sbin、/sbin（Debian 12 merged-usr 两者覆盖）
   *        与 PATH 各目录；命中记入 mke2fsPath 供 format 流程 exec */
  bool mkformat = false;
  bool mkdosfs  = false;
  bool mke2fs   = false;
  bool ok 	= true;

  QFileInfo info;
  QString directory;

  directory = mykapp->kde_bindir();

  info.setFile(directory + "/kfdformat");
  if (info.isExecutable()){
    mkformat = true;
  }

  mke2fsPath = "";
  static const char *cand[] = { "/usr/sbin/mke2fs", "/sbin/mke2fs", 0L };
  for (int ci = 0; cand[ci]; ci++) {
    info.setFile(cand[ci]);
    if (info.isExecutable()) { mke2fs = true; mke2fsPath = cand[ci]; break; }
  }
  if (!mke2fs) {              // PATH 兜底（用户 PATH 含 sbin 的情形）
    char *pathEnv = getenv("PATH");
    if (pathEnv) {
      QStringList dirs = QStringList::split(':', QString(pathEnv));
      for (QStringList::Iterator it = dirs.begin(); it != dirs.end(); ++it) {
        if ((*it).isEmpty()) continue;
        info.setFile(*it + "/mke2fs");
        if (info.isExecutable()) { mke2fs = true; mke2fsPath = *it + "/mke2fs"; break; }
      }
    }
  }

  info.setFile(directory + "/kmkdosfs");
  if (info.isExecutable()){
    mkdosfs = true;
  }

  if(!mkformat){
    /* [2026-08-31] 原的 str.sprintf(i18n(...))：TQString::sprintf 格式串按
       Latin-1 逐字节升位，中文译文渲染为豆腐块；无参文案直接赋值 */
    QString str;
    str = i18n(
       	"Cannot find kfdformat\nkfdformat is part of the KFloppy distribution.\n"
	"Please install KFloppy properly.");
    QMessageBox::critical(this,
			  i18n("KFloppy"),
		       str.data());

    formatbutton->setEnabled(FALSE);
    ok = false;

  }

  if( !mke2fs){
    /* [2026-08-31] 同上豆腐块修复；文案改为指向系统 e2fsprogs（本项目
       已弃内嵌 kmke2fs，改用现代 mke2fs，见 findExecutables 注释） */
    QString str;
    str = i18n(
          "Cannot find mke2fs\nmke2fs is part of the e2fsprogs package.\n"
	  "Please install e2fsprogs properly.");
    QMessageBox::critical(this,
		       i18n("KFloppy"),
		       str.data());

    formatbutton->setEnabled(FALSE);
    ok = false;
  }

  if( !mkdosfs){
    /* [2026-08-31] 同上豆腐块修复 */
    QString str;
    str = i18n(
		"Cannot find kmkdosfs\nkmkdosfs is part of the KFloppy distribution.\n"
		"Please install KFloppy properly.");
    QMessageBox::critical(this,
		       i18n("KFloppy"),
		       str.data());

    formatbutton->setEnabled(FALSE);
    ok = false;

  }


  return ok;

}

void FloppyData::quit(){

  if(proc){
    if(proc->isRunning())
      proc->kill();
    
  }
  writeSettings();
  mykapp->quit();



}

void FloppyData::reset(){


  formating = false;
  quickerase = false;

  /* [KDE1 Revival 2026-12] 进程对象：在跑的只 kill（processExited 稍后到达，由对应的 *done 槽按发送者
   *   指针销毁）；已经不在跑的（启动失败、或已退出）不再有信号来收尸，这里直接删掉——原来两种情况
   *   都是成员指针一置了之，每中止/失败一次漏一个 KProcess 及其管道 */
  if(proc){
    if(proc->isRunning())
      proc->kill();
    else
      delete proc;
  }
  proc = 0L;
  progress->setValue(0);
  frame->setText("");
  formatbutton->setText(i18n("Format"));

}

void FloppyData::format(){

  errstring = "";
  formatstring ="";
  mdev = "";

  if(formating){
    abort = true;
    reset();
    return;
  }

  formatbutton->setText(i18n("Abort"));

  if(!findDevice()){
    reset();
    return;
  }

  if(!checkmount()){
    reset();
    return;
  }


  if(quick->isChecked()){
    quickerase = true;
    formating = false;
    createfilesystem();
    return;
  }


  badblocks = 0;
  abort = false;
  formating = true;
  progress->setRange(0,tracks);
  progress->setValue(0);
  counter = 0;

  proc = new KProcess;

  proc->setExecutable("kfdformat");
  *proc << "-n" << device.data();


  connect(proc, SIGNAL(processExited(KProcess *)),this, SLOT(formatdone(KProcess*)));

  connect(proc, SIGNAL(receivedStdout(KProcess *,char*,int)),this, 
	  SLOT(readStdout(KProcess*,char*,int)));

  connect(proc, SIGNAL(receivedStderr(KProcess *,char*,int)),this, 
	  SLOT(readStderr(KProcess*,char*,int)));

  bool result = proc->start(KProcess::NotifyOnExit , KProcess::All);

  if(!result){
    QString str;
    str = i18n("Cannot start a new program: fork() failed.");  /* [2026-08-31] 豆腐块 sprintf 修复 */
    QMessageBox::critical(this,
		       i18n("KFloppy"),
		       str.data());
    reset();
  }


}


/* ┌─ [KDE1 Revival 2026-12] 低级格式化结束：按发送者销毁进程对象、核对退出码
// │  What : kfdformat 正常退出且退出码为 0 才接着建文件系统；否则按失败处理
// │  Why  : ① 原来对成员指针操作：用户按「中止」后 reset() 已把成员清零，这里 delete 的是空指针，
// │           真正的 KProcess 对象（信号的发送者）从此无人回收；
// │        ② 原来不看退出码——kfdformat 以非 0 退出但没往 stderr 写东西时（例如被内核 OOM 杀掉），
// │           照样在没格式化好的盘上建文件系统，最后还弹「格式化成功」
// │  When : kfdformat 退出
// │  How  : 伪代码：成员指针若正是发送者则清零 → 发送者不在跑就销毁 → abort 已置位则到此为止
// │        → 退出码非 0：置 abort、errstring 记下退出码、交给 errslot 报错 → 否则建文件系统 */
void FloppyData::formatdone(KProcess *p){

  if (proc == p)
    proc = 0L;

  int exitcode = -1;
  if (p) {
    if (p->isRunning())
      p->kill();
    else if (p->normalExit())
      exitcode = p->exitStatus();   // 必须在销毁之前读取
  }

  delete p;

  if (abort)
    return;

  if (exitcode != 0) {
    // 非 0 退出（或被信号杀死）而 stderr 没有任何输出：把退出码补进错误串，交 errslot 弹「无法格式化」
    abort = true;
    errstring += "kfdformat: " + QString::number(exitcode) + "\n";
    errtimer->start(0, true);
    return;
  }

  createfilesystem();

}

void FloppyData::readStdout(KProcess *, char *buffer, int buflen){

  char mybuffer[1001];
  int amount;
  bool  increment = true;

  if(buflen > 1000)
    amount = 1000;
  else
    amount = buflen;

  memcpy(mybuffer,buffer,amount);
  mybuffer[amount] = '\0';

  formatstring = mybuffer;


  if(formatstring.contains("track")){
    int pos = formatstring.find('\n');
    QString newstring;

    if(pos != -1)
      newstring = formatstring.left(pos);
    else
      newstring = formatstring;

    frame->setText(newstring.data());
    increment =false;
  }


  if(increment){
    counter ++;
    progress->setValue(counter);     
  }
#ifdef MY_DEBUG
    printf("STDOUT:%s\n",mybuffer);
#endif 
}

void FloppyData::readStderr(KProcess *, char *buffer, int buflen){

  char mybuffer[1001];
  int amount;


  if(buflen > 1000)
    amount = 1000;
  else
    amount = buflen;

  memcpy(mybuffer,buffer,amount);
  mybuffer[amount] = '\0';

  abort = true;
  errstring  +=mybuffer;


  errtimer->start(300,true);
#ifdef MY_DEBUG
  printf("STDERR:%s\n",mybuffer);
#endif
}

void FloppyData::errslot(){

  abort = true;

  if(errstring.contains("ioctl(FDFMTBEG)")){

    QString str;
    str.sprintf("%s",
		i18n(
		"Cannot access floppy or floppy drive\n"\
		"Please insert a floppy and make sure that you\n"
		"have selected a valid floppy drive.\n")
		);

    QMessageBox::warning(this,
		       i18n("KFloppy"),
		       str.data());
    
    reset();
    return;

  }

  QString str;
  str = kde_sprintf(i18n("Cannot format: "\
	      "%s\n"\
	      "%s"),device.data(),errstring.data());

  QMessageBox::warning(this,
		   i18n(    "KFloppy"),
		       str.data());


  reset();

}
void FloppyData::readfsStdout(KProcess *, char *buffer, int buflen){

  char mybuffer[1001];
  int amount;

  if(buflen > 1000)
    amount = 1000;
  else
    amount = buflen;

  memcpy(mybuffer,buffer,amount);
  mybuffer[amount] = '\0';

  fsstring += mybuffer;
  if( fsstring.find('\n') == -1)
    return;
  
  QString string ;
  QString newstring = fsstring;

  int i;

  while( (i =newstring.find('\n')) != -1){

    QString mystring;
    mystring = newstring.left(i);

#ifdef MY_DEBUG
printf("NEWLINE:%s\n",mystring.data());
#endif

    if(findKeyWord(mystring,"BBF ")){
      int bblock = atoi(mystring.left(8).data());
      QString mstr;
      mstr = kde_sprintf(i18n("Block %d is bad. Continuing ..."),bblock);
      frame->setText(mstr.data());
    }

    if(findKeyWord(mystring,"TNBB ")){
      badblocks = atoi(mystring.left(8).data());
    }
    newstring = newstring.mid(i+1,newstring.length());
  }

  counter += findKeyWord(fsstring,"BLOCK");
#ifdef MY_DEBUG
printf("Block Counter: %d\n",counter);  
#endif
  if(quickerase){

    if(findKeyWord(fsstring,"START"))
      counter ++;

    if(findKeyWord(fsstring,"EXIT"))
      counter ++;

    
  }

  fsstring = newstring;

  progress->setValue(counter);     
#ifdef MY_DEBUG
  printf("STDOUT:%s\n",mybuffer);
#endif
}


void FloppyData::readfsStderr(KProcess *, char *buffer, int buflen){

  char mybuffer[1001];
  int amount;


  if(buflen > 1000)
    amount = 1000;
  else
    amount = buflen;

  memcpy(mybuffer,buffer,amount);
  mybuffer[amount] = '\0';

  abort = true;
  fserrstring += mybuffer;

  // the timers are put in so that I get all of the error message.
  fserrtimer->start(300,true);
#ifdef MY_DEBUG
  printf("STDERR:%s\n",mybuffer);
#endif
}

void FloppyData::fserrslot(){


  if(fserrstring.contains("No such device")){

    QString str;
    str.sprintf("%s",
		i18n(
		"Cannot access floppy or floppy drive\n"\
		"Please insert a floppy and make sure that you\n"
 		"have selected a valid floppy drive.\n"
		)
		);

    QMessageBox::warning(this,
		       i18n("KFloppy"),
		       str.data());
    
    reset();
    return;
  }

  reset();

  QString str;
  str = kde_sprintf(i18n("Cannot create a filesystem on: %s\n%s")
	      ,device.data(),fserrstring.data());

  QMessageBox::warning(this,
		       i18n("KFloppy"),
		       str.data());

}


/* ┌─ [KDE1 Revival 2026-12] 建文件系统命令结束：按发送者销毁、记下退出码
// │  What : mke2fs/kmkdosfs 正常退出且退出码为 0 记入 fsExitOk；否则把退出码补进 fserrstring
// │  Why  : ① 原来对成员指针 delete：与 formatdone 同理，用户中止后成员已清零，发送者对象无人回收；
// │        ② 原来完全不看退出码——命令失败但没往 stderr 写（被信号杀死等）时 cf2done 照样报
// │           「格式化成功」。有 stderr 输出的失败原本由 readfsStderr → fserrslot 报错，不受影响
// │  When : 建文件系统命令退出
// │  How  : 伪代码：成员指针若正是发送者则清零 → 销毁前读取退出状态 → 销毁 → 定时触发 cf2done */
void FloppyData::cfdone(KProcess *p){

  if (proc == p)
    proc = 0L;

  fsExitOk = false;
  int exitcode = -1;
  if (p && p->normalExit()) {
    exitcode = p->exitStatus();
    fsExitOk = (exitcode == 0);
  }
  delete p;

  if (!fsExitOk && fserrstring.isEmpty())
    fserrstring = "mkfs: " + QString::number(exitcode) + "\n";

  mytimer->start(10,TRUE);

}

void FloppyData::cf2done(){


  bool lcquick;
  lcquick = quickerase;

  mytimer->stop();
  
  reset();
  
  if(abort)
    return;

  /* [KDE1 Revival 2026-12] 非 0 退出而没有 stderr 输出：按失败报告（fserrslot 弹框并复位），
   *   而不是落到下面的「格式化成功」 */
  if(!fsExitOk){
    fserrslot();
    return;
  }

  if(!lcquick){
    QString str;

    /* [KDE1 Revival 2026-12] 译文作格式串的 sprintf 改 kde_sprintf：TQString::sprintf 把格式串里的
     *   多字节译文按 Latin-1 逐字节升位，中文整段变成豆腐块 */
    str = kde_sprintf(
		i18n(
		"The floppy was sucessfully formatted.\n"\
		"Blocks marked bad: %d\n"\
		"Raw Capacity: %d\n"),
		badblocks,
		(blocks - badblocks)*1024
		);

    /*    str.sprintf("The floppy was sucessfully formatted.\n"\
		"Raw Capacity: %d\n"
		"Blocks marked bad: %d\n"\
		"Free Space: %d",blocks*1024,badblocks,
		(blocks - badblocks) * 1024);
		*/

    QMessageBox::information(this,
			     i18n("KFloppy"),
			     str.data());
  }
  else{

    QString str;
    str = kde_sprintf(i18n("All files were sucessfully erased."));

    QMessageBox::information(this,
			     i18n("KFloppy"),
			     str.data());

  }

}


int FloppyData::findKeyWord(QString& string,char* word){

  int count = 0;
  int index = 0;
  int len = 0;

  QString wordstring = word;
  len = wordstring.length();
    
  while( (index = string.find(word)) >= 0){

    count ++;
    string = string.mid(index + len,string.length());

  }

  return count;

}


void FloppyData::createfilesystem(){

  fsstring = "";
  fserrstring = "";

  if(quickerase){
    if(!findDevice())
      return;
    quickerase = true;
  }

  if(quickerase)
    progress->setRange(0,3);
  else
    progress->setRange(0,blocks/16);


  if(quickerase)
    counter = 1;	
  else
    counter = 0;

  progress->setValue(counter);

  if(quickerase){

    frame->setText(i18n("Creating Filesystem ..."));
  }
  else{

    frame->setText(i18n("Verifying ..."));

  }

  proc = new KProcess;

  if((QString)filesystemComboBox->currentText() == "Dos"){

    proc->setExecutable("kmkdosfs");
    if(!quickerase)
      
      *proc << "-c" ;

    if(labellabel->isChecked())
      *proc << "-n" <<lineedit->text();

    *proc << device.data();
  }
  else{

    proc->setExecutable(mke2fsPath);   /* [2026-08-31] 系统 mke2fs 绝对路径（findExecutables 探测） */

    if(!quickerase)
      *proc << "-c" ;

    *proc << device.data();

  }



  connect(proc, SIGNAL(processExited(KProcess *)),this, SLOT(cfdone(KProcess*)));

  connect(proc, SIGNAL(receivedStdout(KProcess *,char*,int)),this, 
	  SLOT(readfsStdout(KProcess*,char*,int)));

  connect(proc, SIGNAL(receivedStderr(KProcess *,char*,int)),this, 
	  SLOT(readfsStderr(KProcess*,char*,int)));

  bool result = proc->start(KProcess::NotifyOnExit , KProcess::All);

  if(!result){
    QString str;
    str = i18n("Cannot start a new program\nfork() failed.");  /* [2026-08-31] 豆腐块 sprintf 修复 */
    QMessageBox::critical(this,
		       i18n("KFloppy"),
		       str.data());
    /* [KDE1 Revival 2026-12] 改走 reset()：启动失败不会有 processExited 来收尸，原来只把成员指针
     *   置零，进程对象漏掉；按钮也仍停在「中止」字样 */
    reset();
  }


}



bool FloppyData::checkmount(){

  int		retval;
  int		mount_flags;


  retval = check_if_mounted(mdev.data(), &mount_flags);
  if (retval) {
    QMessageBox::warning(this,
		      i18n("KFloppy"),
		      i18n(
		      "Error while trying to determine whether floppy is mounted\n"
		      )
			 );
    return false;
  }


  if (!(mount_flags & EXT2_MF_MOUNTED)){
   return true;
  }




  QString str;
  /* [KDE1 Revival 2026-12] 翻译格式串走 kde_sprintf：译文交给 TQString::sprintf 时中文是乱码 */
  str = kde_sprintf(
	      i18n(
	      "%s is mounted.\nPlease unmount the floppy first."
	      )
	      ,(const char *)mdev.data());

  QMessageBox::warning(this,
		       i18n("KFloppy"),
		       str.data());  


 return false;

}




void FloppyData::about(){

  QDialog *dlg = new MyAbout(0);

  QPoint point = this->mapToGlobal (QPoint (0,0));

  QRect pos = this->geometry();
  dlg->setGeometry(point.x() + pos.width()/2  - dlg->width()/2,
		   point.y() + pos.height()/2 - dlg->height()/2, 
		   dlg->width(),dlg->height());

  dlg->exec();
  delete dlg;


}



void FloppyData::help(){

  mykapp->invokeHTMLHelp("kfloppy/kfloppy.html","");


}


void FloppyData::writeSettings(){

        config = mykapp->getConfig();
	config->setGroup("GeneralData");

	densityconfig = densityComboBox->currentText();
	densityconfig = densityconfig.stripWhiteSpace();
	filesystemconfig = filesystemComboBox->currentText();
	filesystemconfig = filesystemconfig.stripWhiteSpace();
	driveconfig = deviceComboBox->currentText();
	driveconfig = driveconfig.stripWhiteSpace();

	if(quick->isChecked())
	  quickformatconfig  = 1;
	else
	  quickformatconfig = 0;

	labelnameconfig = lineedit->text();
	labelnameconfig = labelnameconfig.stripWhiteSpace();

	labelconfig = labellabel->isChecked();

	config->writeEntry("CreateLabel",labelconfig);
	config->writeEntry("Label",labelnameconfig.data());


	config->writeEntry("QuickFormat",quickformatconfig);
	config->writeEntry("FLoppyDrive",driveconfig.data());
	config->writeEntry("Density",densityconfig.data());
	config->writeEntry("Filesystem",filesystemconfig.data());
	config->sync();

}

void FloppyData::readSettings(){

        config = mykapp->getConfig();
	config->setGroup("GeneralData");

	labelconfig = config->readNumEntry("CreateLabel",1);
	labelnameconfig = config->readEntry("Label","KDE Floppy");
	quickformatconfig = config->readNumEntry("QuickFormat",0);
	driveconfig = config->readEntry("FLoppyDrive",FLOPPYA3);
	densityconfig = config->readEntry("Density",i18n("HD"));
	filesystemconfig = config->readEntry("Filesystem","Dos");

}

void FloppyData::setWidgets(){

  if(labelconfig){
    labellabel->setChecked(TRUE);
  }
  else{

    labellabel->setChecked(FALSE);
  }

  if(quickformatconfig){
    quick->setChecked(TRUE);
    fullformat->setChecked(FALSE);
  }
  else{
    quick->setChecked(FALSE);
    fullformat->setChecked(TRUE);
  }
  lineedit->setText(labelnameconfig.data());

  for(int i = 0 ; i < deviceComboBox->count(); i++){
    if ( (QString) deviceComboBox->text(i) == driveconfig){
      deviceComboBox->setCurrentItem(i);
    }
  }

  for(int i = 0 ; i < filesystemComboBox->count(); i++){
    if ( (QString) filesystemComboBox->text(i) == filesystemconfig){
      filesystemComboBox->setCurrentItem(i);
    }
  }

  for(int i = 0 ; i < densityComboBox->count(); i++){
    if ( (QString) densityComboBox->text(i) == densityconfig){
      densityComboBox->setCurrentItem(i);
    }
  }

  if((QString) filesystemComboBox->currentText() == (QString) "ext2fs"){
    labellabel->setEnabled(FALSE);
    lineedit->setEnabled(FALSE);
  }

}

void  FloppyData::filesystemchanged(int index){


  if ((QString)filesystemComboBox->text(index) == (QString)"ext2fs"){

    labellabel->setEnabled(FALSE);
    lineedit->setEnabled(FALSE);

  }
  else{

    labellabel->setEnabled(TRUE);
    lineedit->setEnabled(TRUE);

  }


}
