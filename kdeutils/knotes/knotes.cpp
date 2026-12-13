
/*

 KNotes -- Notes for the KDE project

 Copyright (C) Bernd Johannes Wuebben
               wuebben@math.cornell.edu
	       wuebben@kde.org

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program; if not, write to the Free Software
 Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.

 (klocale->translate stuff added by didier Belot <dib@avo.fr>)

  */


//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <time.h>
#include <qdrawutil.h>  /* TQt3 迁移 */
#include "knotes.h"
#include <kiconloader.h>
#include <kurl.h>
#include <kfm.h>
#include <kstring.h>

#include "configdlg.h"
#include "fontdlg.h"
#include "mail.h"
#include "alarm.h"
#include "timer.h"
#include "renamedlg.h"
#include "version.h"
#include "docking.h"

#include <X11/Xlib.h>

#include "knotes.moc"
#include <kwm.h>
#include <kprocess.h>
#include <ksavefile.h>

void findPostitFiles();

QList<KPostit> 	  KPostit::PostitList;      // pointers to all postit objects
QStrList 	  KPostit::PostitFilesList; // names of all postit files
QList<AlarmEntry> KPostit::AlarmList;
bool KPostit::dock;

ConfigDlg*      configdlg  = 0L;
FontDlg*        fontdlg    = 0L;
QTabDialog*     tabdialog  = 0L;
DefStruct       newdefstruct;

KApplication* 	mykapp;
DockWidget*     docker;
DefStruct 	postitdefaults;

static void 	cleanup(int);
void 		catchSignals();
void 	        readSettings();
void 	        writeSettings();

QString 	pidFile;
long 		window_id;
QString 	tmpFile;

MyTimer* 	mytimer;
SaveTimer* 	savetimer;
volatile sig_atomic_t cleaning_up = false;

extern bool     savealarms();
extern bool 	readalarms();

#include <dirent.h>
#include <sys/stat.h>


/* ┌─ [KDE1 Revival 2026-12] 便笺默认尺寸的合理区间
// │  What : 宽/高不在 [40, 4096] 像素内就回退到 fallback
// │  Why  : 尺寸来自配置文件或「Change Defaults」里的整数输入框（清空、只敲字母都是 atoi → 0）：
// │        取 0 时之后新建的每条便笺都是 0 像素宽——窗口存在但看不见也点不到，像是「新建便笺
// │        没反应」；取离谱大值时窗口撑出屏幕。原实现照单全收
// │  Who  : readSettings（启动读配置）、KPostit::defaults（对话框确定后）
// │  When : 读配置 / 改默认值时
// │  How  : 伪代码：v < 40 或 v > 4096 → fallback；否则 → v */
static int knotesClampSize( int v, int fallback )
{
  return (v < 40 || v > 4096) ? fallback : v;
}

void testDir( const char *_name )
{
    DIR *dp;
    QString c = getenv( "HOME" );
    c += _name;
    dp = opendir( c.data() );
    if ( dp == NULL )
	::mkdir( c.data(), S_IRWXU );
    else
	closedir( dp );
}



extern "C" {

static int knotes_x_errhandler( Display *dpy, XErrorEvent *err )
{
    char errstr[256];

    XGetErrorText( dpy, err->error_code, errstr, 256 );
    tqFatal( "X Error: %s\n  Major opcode:  %d", errstr, err->request_code );
    return 0;
}


static int knotes_xio_errhandler( Display * ){

  cleanup(0);
  return 0;

}

} /* extern "C" */


KPostitMultilineEdit::KPostitMultilineEdit(QWidget *parent, const char *myname)
  : QMultiLineEdit(parent, myname){
}

void KPostitMultilineEdit::keyPressEvent(QKeyEvent *e){

  if (e->key() == Key_Tab)
    insert( TQString(QChar('\t')) );  /* TQt3 迁移 */

  if(e->key() == Key_Return || e->key() == Key_Enter){

    mynewLine();
    return;
  }

  QMultiLineEdit::keyPressEvent(e);

}

void KPostitMultilineEdit::mouseDoubleClickEvent ( QMouseEvent * e ){

  QMultiLineEdit::mouseDoubleClickEvent(e);

  int line, column = 0;
  getCursorPosition(&line,&column);

  QString text = markedText();
  //  printf("%d %d %s\n",line,column,text.data());

  if (text.isEmpty())
    return;

  KURL kurl(text.data());

  if (kurl.isMalformed())
    return;

  KFM* kfm = new KFM();
  kfm->openURL( text );
  delete kfm;

}


void KPostitMultilineEdit::mynewLine(){

  if (isReadOnly())
    return;

  if(!autoIndentMode){
    newLine();
    return;
  }

  int line,col;
  bool found_one = false;

  getCursorPosition(&line,&col);

  QString string, string2;

  while(line >= 0){

    string  = textLine(line);
    string2 = string.stripWhiteSpace();

    if(!string2.isEmpty()){
      string = prefixString(string);
      found_one = TRUE;
      break;
    }

    line --;
  }

  // string will now contain those whitespace characters that I need to insert
  // on the next line.

  if(found_one){

    // don't ask my why I programmed it this way. I am quite sick of the Qt 1.2
    // MultiLineWidget -- It is anoyingly buggy.
    // I have to put in obscure workarounds all over the place.

    QFocusEvent tmpFEOut(Event_FocusOut);

    focusOutEvent(&tmpFEOut);
    newLine();

    for(uint i = 0; i < string.length();i++){
      insert( TQString(QChar(string.data()[i])) );
    }

    // this doesn't work. in Qt 1.2:
    // insertAt(string.data(),line + 1,0);

    QFocusEvent tmpFEIn(Event_FocusIn);

    focusInEvent(&tmpFEIn);

  }
  else{
    newLine();
  }
}

QString KPostitMultilineEdit::prefixString(QString string){

  // This routine return the whitespace before the first non white space
  // character in string. This is  used in mynewLine() for indent mode.
  // It is assumed that string contains at least one non whitespace character
  // ie \n \r \t \v \f and space

  int size = string.length();
  /* ┌─ [KDE1 Revival 2026-12] 复制整行到临时缓冲
  // │  What : 把 string 的前 size 字节拷进缓冲并以 NUL 收尾
  // │  Why  : 原实现 strncpy 只拷 size-1 字节，再在 buffer[size] 写 NUL——buffer[size-1]
  // │        从未被赋值；下方「找第一个非空白字符」的循环会读到它：整行都是空白的行（正是
  // │        自动缩进要数的那种行）每次都在读一块未初始化的堆内存，结果随垃圾内容而定。
  // │        data() 是 codecForCStrings(UTF-8) 编出的字节串，字节数 ≥ TQString 的码元数，
  // │        拷 size 字节不会越界（多字节字符在此被截断也无所谓：非空白的首字节照样让循环停下）
  // │  When : 自动缩进模式下每敲一次回车
  // │  How  : 伪代码：malloc(size+1) 失败 → 返回空串；否则拷 size 字节、buffer[size]=NUL */
  char* buffer = (char*) malloc(size + 1);
  if (buffer == NULL)
    return QString();
  strncpy (buffer, string.data(),size);
  buffer[size] = '\0';

  int i;
  for (i = 0 ; i < size; i++){
    if(!isspace(buffer[i]))
      break;
  }

  buffer[i] = '\0';

  QString returnstring = buffer;

  free(buffer);
  return returnstring;

}


KPostit::KPostit(QWidget *parent, const char *myname,int  _number, QString pname)
  : QFrame(parent, myname){
  /* [KDE1 Revival 2026-12] 命令表只记指针：退出槽里要先摘表再 deleteLater（TQt3 信号发射路径里直接销毁发送者不安全） */
  cmdJobs.setAutoDelete(FALSE);

    XSetTransientForHint(qt_xdisplay(), winId(), winId());
    KWM::setWmCommand(winId(), "");
    KWM::setIcon(winId(), kapp->getIcon());
    KWM::setMiniIcon(winId(), kapp->getMiniIcon());

    label = new QLabel(this);
    label->setText(i18n("Hello"));
    label->setAlignment( AlignHCenter);
    label->installEventFilter(this);
    dragging = false;

    mybutton = new myPushButton(this);
    mybutton->setGeometry(200-30,0,30,30);
    mybutton->setPixmap(mykapp->getIconLoader()->loadIcon("knotesclose.xpm"));
    connect(mybutton,SIGNAL(clicked()),this,SLOT(hideKPostit()));

    edit = new KPostitMultilineEdit(this);
    edit->setGeometry(0,30,200,100);
    edit->installEventFilter(this);
    /* [KDE1 Revival 2026-12] TQt3 的多行编辑框是滚动视图：鼠标与右键菜单事件先送到它的 viewport（子窗口），
       再由编辑框自己转发——只装在编辑框上的过滤器看不到这些事件，所以 viewport 上也要装一份 */
    edit->viewport()->installEventFilter(this);
    edit->setFocus();
    edit->setFrameStyle(QFrame::NoFrame);

    hidden = false;
    number = _number; 	// index in popup. Not used anymore, but I'll leave it in
                        // the structure for now.
    name = pname;    // name of postit and name on the popup

    kfm = 0L;

    //set the defaults
    forecolor 		= postitdefaults.forecolor;
    backcolor 		= postitdefaults.backcolor;
    edit->autoIndentMode 	= postitdefaults.autoindent;
    font 		= postitdefaults.font;
    frame3d 		= postitdefaults.frame3d;

    resize(postitdefaults.width,postitdefaults.height + 30);
    edit->resize(postitdefaults.width,postitdefaults.height);

    loadnotes();

    colors =  	new QPopupMenu ();

    colors->insertItem(klocale->translate("Text Color..."),this, SLOT(set_foreground_color()));
    colors->insertItem(klocale->translate("Background Color..."),this, SLOT(set_background_color()));

    operations =  	new QPopupMenu ();
    operations->insertItem(klocale->translate("Clear"),this, SLOT(clear_text()));

    operations->insertSeparator();
    operations->insertItem (klocale->translate("New Note"), this, 	
				    SLOT(newKPostit()));
    operations->insertItem (klocale->translate("Delete Note"), this, 	
				    SLOT(deleteKPostit()));
    operations->insertItem (klocale->translate("Rename Note..."),this,SLOT(renameKPostit()));
    operations->insertSeparator();
    operations->insertItem (klocale->translate("Alarm ..."), this, 	
				    SLOT(setAlarm()));
    operations->insertSeparator();
    operations->insertItem (klocale->translate("Calendar"), this, 	
				    SLOT(insertCalendar()));
    operations->insertItem (klocale->translate("Mail Note ..."), this, 	
				    SLOT(mail()));
    operations->insertItem (klocale->translate("Print Note"), this, 	
				    SLOT(print()));

    operations->insertItem (klocale->translate("Save Notes"), this, 	
				    SLOT(save_all()));

    options = new QPopupMenu();
    options->setCheckable(TRUE);
/*    options->setFont(QFont("Helvetica",12)); */
    frame3dID = options->insertItem(klocale->translate("3D Frame"),this, SLOT(toggleFrame()));
    edit->autoIndentID = options->insertItem(klocale->translate("Auto Indent"),this,
				       SLOT(toggleIndentMode()));

    options->insertItem(klocale->translate("Font..."),this, SLOT(selectFont()));
    options->insertItem(klocale->translate("Colors"),colors);
    options->insertSeparator();
    options->insertItem(klocale->translate("Change Defaults ..."),this, SLOT(defaults()));
    dockID = options->insertItem(klocale->translate("Dock in panel"), this, 
                                 SLOT(toggleDock()));

    operations->insertSeparator();
    operations->insertItem (klocale->translate("Help"),this,SLOT(help()));

    // operations->insertSeparator();
    // operations->insertItem (klocale->translate("Options"),options);
    //    operations->insertSeparator();
    operations->insertItem ( klocale->translate("Quit"), this,
                             SLOT(quit()));


    right_mouse_button = new QPopupMenu;

    for ( uint i = 0; i < PostitFilesList.count(); i++){

      int k = right_mouse_button->insertItem (PostitFilesList.at(i));
      k = k;
    }

    connect( right_mouse_button, SIGNAL(activated( int )),
	     SLOT(findKPostit(int)) );


    right_mouse_button->insertSeparator();
    //    right_mouse_button->insertItem(klocale->translate("Hide Note"), this,
    //	       SLOT(hideKPostit()));
    right_mouse_button->insertItem (klocale->translate("Insert Date"), this, 	
				    SLOT(insertDate()));
    right_mouse_button->insertSeparator();
    right_mouse_button->insertItem (klocale->translate("Operations"),operations);
    right_mouse_button->insertItem (klocale->translate("Options"),options);

    right_mouse_button->insertSeparator();

    sticky_id = right_mouse_button->insertItem("", this, SLOT(toggleSticky()));

    desktops = new QPopupMenu;
    connect( desktops, SIGNAL(activated( int )),
	     SLOT(toDesktop(int)) );

    right_mouse_button->insertItem(KWM::getToDesktopString(),
				   desktops);

    //    right_mouse_button->insertSeparator();

//     right_mouse_button->insertItem (klocale->translate("Quit"), this,
// 				    SLOT(quit()));

    //    right_mouse_button->insertItem(klocale->translate("Delete Note"), this,
    //	       SLOT(deleteKPostit()));



    installEventFilter( this );

    window_id = winId();

    KDNDDropZone * dropZone = new KDNDDropZone( this , DndURL);
    connect( dropZone, SIGNAL( dropAction( KDNDDropZone *) ),
	   this, SLOT( slotDropEvent( KDNDDropZone *) ) );


    if(!frame3d){
      setNoFrame();
      //      options->changeItem(klocale->translate("3D Frame"),frame3dID);
    }
    else{
      set3DFrame();
      //      options->changeItem(klocale->translate("No Frame"),frame3dID);
    }

    if(!edit->autoIndentMode){
      setNoAutoIndent();
      options->setItemChecked(edit->autoIndentID,FALSE);
    }
    else{
      setAutoIndent();
      options->setItemChecked(edit->autoIndentID,TRUE);
    }

    options->setItemChecked(dockID,dock);

    set_colors();
    connect(mykapp,SIGNAL(kdisplayPaletteChanged()),this,SLOT(set_colors()));

    edit->setFont(font);
    //    label->setFont(font);

    bool have_alarm = FALSE;

    QListIterator<AlarmEntry> it( AlarmList );
    AlarmEntry *entry;

    while ( (entry=it.current()) ) {
      if(entry->name == name){
	have_alarm = TRUE;
	break;
      }
      ++it;
    }

    if (have_alarm){
      label->setText(name + " (A)");
      setCaption(QString(klocale->translate("Note: ")) + name + " (A)");
    }
    else {
      label->setText(name);
      setCaption(QString(klocale->translate("Note: ")) + name);
    }

}

void KPostit::clear_text(){

  edit->clear();	
}

void KPostit::selectFont(){

  QFont myfont = edit->font();
  KFontDialog::getFont(myfont);
  edit->setFont(myfont);
  //  label->setFont(myfont);
  font = myfont;

}

void KPostit::quit(){

  for(PostitList.first();PostitList.current();PostitList.next()){

    if (!PostitList.current()->savenotes()){
      int result = QMessageBox::warning(
					 this,
					 klocale->translate("Sorry"),
					 klocale->translate("Could not save a KNote.\n"\
							    "Quit anyways?"),
					 klocale->translate("Yes"),
					 klocale->translate("No"),
					 klocale->translate("Cancel"),
					 1,2
					 );

      if (result){
	return;
      }
    }
  }	

  remove( pidFile.data() );
  writeSettings();
  if(!savealarms()){
    /* [2026-08-31] 翻译串当 TQString::sprintf 格式串会把中文译文按字节
       Latin-1 升位出乱码——无参文案直接赋值即可 */
    QString str;
    str = klocale->translate("Could not save KNote Alarms\n");
    QMessageBox::warning(
			 this,
			 klocale->translate("Sorry"),
			 str.data()
                         );
  }
  QApplication::exit();

}


void KPostit::help(){

  mykapp->invokeHTMLHelp("","");

}

void KPostit::insertDate(){

  int line, column;

  QString string;
  QDateTime dt = QDateTime::currentDateTime();
  string = dt.toString();

  edit->getCursorPosition(&line,&column);
  edit->insertAt(string,line,column);

}

/* ┌─ [KDE1 Revival 2026-12] 把带 %s 占位的命令模板改写成 sh -c 脚本：占位换成位置参数
// │  What : 返回改写后的脚本，占位个数经 nsubs 带回——第 i 个 %s 按它在模板里所处的引号环境换成
// │        ${i}（在双引号里）、'"${i}"'（在单引号里）或不加引号的 ${i}（裸露）；%% 换成字面的 %
// │  Why  : 原来把主题/收件人（邮件）或便签名（打印）sprintf 进命令串再 popen()：用户随手输入的文本只要含引号、
// │        分号、$(...)、反引号就被 shell 当作命令执行，中文与空格也会把没加引号的参数截断。命令模板本身是
// │        用户在设置里配好的可信内容，而且可以带管道（默认打印命令末尾的 "| lpr"），不能简单切成参数表
// │        （kedit 的做法）——改为：模板整段作为 sh -c 的脚本原样解析，各占位的值经 argv（$1、$2……）传入。
// │        shell 先解析脚本再展开参数，展开结果不会被二次解析成命令，所以值里有什么字符都只是数据。
// │        占位原有的引号环境保持不变（1999 年的行为）：在引号里 → 整体一个参数；裸露 → 仍按空格拆分
// │        （收件人栏里空格分隔的多个地址还是多个参数）
// │  Who  : KPostit::runNoteCommand
// │  When : 每次发邮件 / 打印时各调用一次
// │  Where: kdeutils/knotes/knotes.cpp
// │  How  : 伪代码：逐字节扫描模板的 UTF-8 文本（引号、百分号都是 ASCII，不会落进多字节序列的内部）：
// │          引号外的反斜杠连同它转义的下一个字节原样拷贝（不算引号）
// │          单引号（不在双引号里时）→ 翻转「在单引号里」；双引号（不在单引号里时）→ 翻转「在双引号里」
// │          遇到 %s → 占位序号 +1，按引号环境追加参数展开
// │          遇到 %% → 追加 %；其余字节原样拷贝 */
static QString knotes_cmd_script( const QString &tmpl, uint &nsubs )
{
  QCString bytes = tmpl.utf8();
  const char *p = bytes.data();
  QString script;
  bool inSingle = false;
  bool inDouble = false;
  nsubs = 0;
  while ( *p ) {
    if ( *p == '\\' && !inSingle && p[1] ) {
      script += *p++;
      script += *p++;
      continue;
    }
    if ( *p == '\'' && !inDouble ) {
      inSingle = !inSingle;
      script += *p++;
      continue;
    }
    if ( *p == '"' && !inSingle ) {
      inDouble = !inDouble;
      script += *p++;
      continue;
    }
    if ( p[0] == '%' && p[1] == 's' ) {
      nsubs++;
      QString ref;
      ref.sprintf( "${%u}", nsubs );
      if ( inSingle )
	script += QString( "'\"" ) + ref + QString( "\"'" );
      else
	script += ref;
      p += 2;
      continue;
    }
    if ( p[0] == '%' && p[1] == '%' ) {
      script += '%';
      p += 2;
      continue;
    }
    script += *p++;
  }
  return script;
}

/* ┌─ [KDE1 Revival 2026-12] 出错提示里给用户看的命令：模板的各个 %s 依次换成本次的值
// │  What : 仅用于显示——只是把值填回模板，不经 shell 执行
// │  Why  : 命令失败时提示「无法把便签内容送入：<命令>」，给的是用户配置的那条命令填好参数的样子
// │  Who  : KPostit::runNoteCommand
// │  How  : 伪代码：对每个值：找到模板里第一个 %s → 换成这个值；找不到就停 */
static QString knotes_display_command( const QString &tmpl, const QStringList &values )
{
  QString shown = tmpl;
  for ( uint i = 0; i < values.size(); i++ ) {
    int at = shown.find( "%s" );
    if ( at < 0 )
      break;
    shown.replace( at, 2, values[i] );
  }
  return shown;
}

/* ┌─ [KDE1 Revival 2026-12] 一条正在运行的邮件 / 打印命令
// │  What : 在 KProcess 上多带两样数据：要送进 stdin 的正文、出错时给用户看的命令
// │  Why  : KProcess::writeStdin 不复制缓冲（写完之前调用方不得释放），正文随命令对象走最稳——
// │        同一张便签先后启动两条命令互不干扰，对象销毁时缓冲一并释放 */
class KNotesCmd : public KProcess {
public:
  QCString body;
  QString shown;
};

/* ┌─ [KDE1 Revival 2026-12] 启动邮件 / 打印命令并把便签正文送进它的标准输入
// │  What : 把命令模板（knotes_cmd_script 改写后）交给 sh -c，占位的值经 argv 传入，正文经 stdin 异步送入
// │  Why  : 原实现 popen 一个拼好的命令串、写完正文再 pclose：主题、收件人、便签名被 shell 二次解析
// │        （详见 knotes_cmd_script），写正文期间界面阻塞，命令不存在、投递失败时没有任何提示。
// │        sh 保留是因为模板可以带管道与重定向；命令与值分开传之后 shell 只解析模板
// │  Who  : KPostit::mail()、KPostit::print()
// │  When : 用户选「邮件」并在对话框确认、或选「打印」之后
// │  Where: kdeutils/knotes/knotes.cpp；命令对象记在 cmdJobs 里，随便签销毁
// │  How  : 伪代码：
//            改写模板 → 新建命令对象，记下显示用的命令串
//            参数表 = sh、-c、脚本、knotes（$0）、各个值（$1、$2……）
//            接「写完 / 退出」两个信号；模板里没有占位或启动失败 → 提示后销毁对象、返回
//            正文（每行后补换行）的 UTF-8 字节存进命令对象 → 整块交给 writeStdin
//            （之后 cmdWroteStdin 关 stdin 让对方见到文件尾；cmdExited 核对退出状态、销毁对象） */
bool KPostit::runNoteCommand( const QString &tmpl, const QStringList &values )
{
  uint nsubs = 0;
  QString script = knotes_cmd_script( tmpl, nsubs );

  KNotesCmd *job = new KNotesCmd();
  *job << "sh" << "-c" << script << "knotes";
  for ( uint i = 0; i < values.size(); i++ )
    *job << values[i];
  job->shown = knotes_display_command( tmpl, values );

  connect( job, SIGNAL(processExited(KProcess*)), this, SLOT(cmdExited(KProcess*)) );
  connect( job, SIGNAL(wroteStdin(KProcess*)), this, SLOT(cmdWroteStdin(KProcess*)) );

  if ( nsubs == 0 || !job->start( KProcess::NotifyOnExit, KProcess::Stdin ) ) {
    QMessageBox::information(
			     this,
			     klocale->translate("Sorry"),
			     kde_sprintf( klocale->translate("Could not pipe the contents of this KNote into:\n %s"),
					  (const char *)job->shown.utf8() ).data()
			     );
    delete job;
    return false;
  }

  QString text;
  int line_count = edit->numLines();
  for ( int i = 0; i < line_count; i++ )
    text += edit->textLine( i ) + '\n';

  job->body = text.utf8();
  job->writeStdin( job->body.data(), job->body.length() );
  cmdJobs.append( job );
  return true;
}

/* ┌─ [KDE1 Revival 2026-12] 正文已全部进入命令的 stdin：关掉写端让对方见到文件尾
// │  What : KProcess::wroteStdin 的槽，调用 closeStdin()
// │  Why  : writeStdin 只负责把数据灌进管道，mail、a2ps 等要读到 EOF 才认为输入结束，不关写端子进程会一直等
// │  When : writeStdin 交接的缓冲全部写完时（正文为空时 writeStdin 内部同步发一次） */
void KPostit::cmdWroteStdin( KProcess *proc )
{
  proc->closeStdin();
}

/* ┌─ [KDE1 Revival 2026-12] 邮件 / 打印命令退出：核对退出状态、收尾命令对象
// │  What : 非 0 退出或被信号杀死时弹提示；命令对象从 cmdJobs 摘表后 deleteLater()
// │  Why  : 原 pclose() 的返回值从不检查，命令不存在（sh 退出码 127）、投递或打印失败时用户毫无察觉；
// │        用 deleteLater 而不是直接 delete：TQt3 信号发射路径里在槽内直接销毁发送者并不安全
// │  When : 收到 processExited */
void KPostit::cmdExited( KProcess *proc )
{
  KNotesCmd *job = static_cast<KNotesCmd *>( proc );
  cmdJobs.removeRef( proc );
  if ( !job->normalExit() || job->exitStatus() != 0 )
    QMessageBox::warning(
			 this,
			 klocale->translate("Sorry"),
			 kde_sprintf( klocale->translate("Could not pipe the contents of this KNote into:\n %s"),
				      (const char *)job->shown.utf8() ).data()
			 );
  job->deleteLater();
}

void KPostit::mail(){

  Mail* maildlg ;

  maildlg = new Mail(this,"maildialog");

  if(!maildlg->exec()){
    return;
  }

  /* ┌─ [KDE1 Revival 2026-12] 发邮件改走 runNoteCommand（命令模板与占位的值分开传，正文异步送入）
  // │  What : 取主题、收件人，依次对应邮件命令模板里的第 1、2 个 %s
  // │  Why  : 原来把两者 sprintf 进命令串再 popen()，详见 knotes_cmd_script 与 runNoteCommand 的说明
  // │  When : 用户在邮件对话框确认之后
  // │  How  : 伪代码：取主题 / 收件人 → 关对话框 → 交给 runNoteCommand */
  QStringList values;
  values.append( maildlg->getSubject() );
  values.append( maildlg->getRecipient() );
  delete maildlg;
  runNoteCommand( postitdefaults.mailcommand, values );

}

void KPostit::insertCalendar(){

  FILE* calfile;
  calfile = popen("cal","r");

  QTextStream t(calfile,IO_ReadOnly );

  while ( !t.eof() ) {
    QString s = t.readLine();
//    if(!t.eof())
      edit->insertLine( s );
  }
  //  pclose(calfile);  QTextStream already close the file
  repaint();
}

void KPostit::setAlarm(){

  AlarmDlg* alarm;

  alarm = new AlarmDlg(this,"alarmdlg");

  if(alarm->exec() == QDialog::Rejected)
    return;

  QDateTime qdt = alarm->getDateTime();

  AlarmEntry* entry;
  entry = new AlarmEntry;
  entry->name = name;
  entry->dt = qdt;

  AlarmList.append(entry);
  QString str;
  str.sprintf("%s (A)",name.data());
  setCaption(QString(klocale->translate("Note: ") )+str);
  label->setText(str.data());

  //  QDate date = qdt.date();
  //  QTime time = qdt.time();
  //  printf("%d %d %d %d %d %d\n", date.day(),date.month(),date.year(),
  //	 time.hour(),time.minute(),time.second());



}

void KPostit::save_all(){

    for( KPostit::PostitList.first();
	 KPostit::PostitList.current();
	 KPostit::PostitList.next()
	 ){

      KPostit::PostitList.current()->savenotes();

    }

}
void KPostit::print(){

  /* ┌─ [KDE1 Revival 2026-12] 打印改走 runNoteCommand（命令模板与便签名分开传，正文异步送入）
  // │  What : 便签名对应打印命令模板里的第 1 个 %s（默认模板把它放在 a2ps 的 --center-title 里）
  // │  Why  : 原来把便签名 sprintf 进命令串再 popen()，详见 knotes_cmd_script 与 runNoteCommand 的说明
  // │  When : 用户选「打印」之后
  // │  How  : 伪代码：便签名作为第 1 个值 → 交给 runNoteCommand */
  QStringList values;
  values.append( name );
  runNoteCommand( postitdefaults.printcommand, values );

}

void KPostit::newKPostit(){

  QString pname;
  bool exists = FALSE;

  // lets give it the next available name of the for kpostit %d, with %d
  // and integer. If we have more than fifty of those, we give up.

  for (int i = 1; i < 50; i++){

    exists = FALSE;
    pname = "";
    pname.sprintf("knote %d",i);

    for(PostitFilesList.first();
	(PostitFilesList.current() && (!exists));
	  PostitFilesList.next()){

      if ( QString(PostitFilesList.current()) == pname){ // file exist already

	exists = TRUE;
	break;
      }
    }
    if (!exists)
      break;

  }

  if (exists){ // all 50 names are taken
    QMessageBox::warning(this,
			 klocale->translate("Sorry"),
			 klocale->translate("You have exeeded the "
					    "arbitrary and unjustly set "
			 "limit of 50 knotes.\n Please complain to the author.")
			 );
    return;

  }


  // update all popup menus
  for(PostitList.first();PostitList.current();PostitList.next()){

    // now remove and then reinsert, in a sorted fashion, the popup menu entries
    for(uint i = 0 ; i < PostitFilesList.count();i++){
      PostitList.current()->right_mouse_button->removeItemAt(0);
    }

  }



  PostitFilesList.inSort(pname);

  for(PostitList.first();PostitList.current();PostitList.next()){
    int k = 0;
    for(PostitFilesList.first();PostitFilesList.current();PostitFilesList.next()){
      PostitList.current()->right_mouse_button->insertItem(
	     PostitFilesList.current(),k,k);
      k++;
    }
  }



  KPostit *t = new KPostit (NULL,NULL,PostitFilesList.count() - 1 ,pname);

  t->show ();
  PostitList.append( t );

  docker->createLeftPopUp();

}

void KPostit::findKPostit(int i){


  if ( i < 0)
    return;

  if ( i >= (int)PostitFilesList.count()){// this is not a kpostit file menue entry
                                          // this should however already been caught
                                          // by the above if (i < 0)
    return;
  }

  // activate the correponding kpostit if a windget already exists for it

  for(PostitList.first(); PostitList.current() ; PostitList.next()){
    if (PostitList.current()->name == QString(right_mouse_button->text(
					      right_mouse_button->idAt( i)))) {
      if( PostitList.current()->hidden == true){
	PostitList.current()->hidden = false;
	if(propertystring != (QString) "")
	  { /* TQt3 迁移:空 QRect 防御,同 knotes.cpp:984 处 */
	    TQRect kr2 = KWM::setProperties(PostitList.current()->winId(),
			     PostitList.current()->propertystring);
	    if (!kr2.isNull() && kr2.width() > 1 && kr2.height() > 1)
	      PostitList.current()->setGeometry(kr2);
	  }

      }
      PostitList.current()->show();
      KWM::activate(PostitList.current()->winId());
      return;
    }
  }

  KPostit *t = new KPostit (NULL,NULL,i,
			    right_mouse_button->text(
			    right_mouse_button->idAt(i)));
  t->show ();
  PostitList.append( t );

}


void KPostit::renameKPostit(){

  QString newName;
  RenameDlg* dlg = new RenameDlg(this,"renamedlg",&newName,&PostitFilesList);
  if(dlg->exec()){

    QString notesfile;
    QString newnotesfile;
    notesfile = KApplication::localkdedir() + "/share/apps/knotes/notes";
    newnotesfile = notesfile;
    notesfile += name;
    newnotesfile += newName;

    if(rename(notesfile.data(),newnotesfile.data())){

    }


    for(PostitFilesList.first();PostitFilesList.current();PostitFilesList.next()){
      if(name == QString(PostitFilesList.current())){
	PostitFilesList.remove(PostitFilesList.at());
	break;
      }
    }

    // update name in timer list if this postit was registered there

    bool have_alarm = FALSE;

    mytimer->stop();
    for(KPostit::AlarmList.first();KPostit::AlarmList.current();
	KPostit::AlarmList.next()){

      if (KPostit::AlarmList.current()->name == name){
        have_alarm = TRUE;
	KPostit::AlarmList.current()->name = newName;
      }
    }
    mytimer->start();

    PostitFilesList.inSort(newName);
    name = newName;

    if (have_alarm){
      label->setText(name + " (A)");
      setCaption(QString(klocale->translate("Note: ")) + name + " (A)");
    }
    else {
      label->setText(name);
      setCaption(QString(klocale->translate("Note: ")) + name);
    }

    // remove and reinsert the popup menues in a sorted fashion

    for(PostitList.first();PostitList.current();PostitList.next()){
      for(uint i = 0 ; i < PostitFilesList.count();i++){
	PostitList.current()->right_mouse_button->removeItemAt(0);
      }

      int k = 0;
      for(PostitFilesList.first();PostitFilesList.current();PostitFilesList.next()){
	PostitList.current()->right_mouse_button->insertItem(
			     PostitFilesList.current(),k,k);
	k++;	
      }
      docker->createLeftPopUp();
    }
  }
  delete dlg;
}

void KPostit::hideKPostit(){

  int numVisible = 0;

  hidden = true;
  propertystring = KWM::getProperties(winId());
  this->hide();

  for(PostitList.first(); PostitList.current() ; PostitList.next())
    if(PostitList.current()->hidden == false)
      numVisible++;

  if ((numVisible == 0) && !dock) 
    // no more visible notes and not docked = no menu !
    toggleDock();
}


void KPostit::deleteKPostit(){


  int result = QMessageBox::warning(this,
				    klocale->translate("Question"),
				    klocale->translate("Are you sure you "\
						       "want to delete this\n"\
						       "note permanently?"),
				    klocale->translate("Yes"),
				    klocale->translate("Cancel"),
				    "",
				    1,
				    1);

  if(result)
    return;

  QString notesfile;
  notesfile = KApplication::localkdedir() + "/share/apps/knotes/notes/";
  notesfile += name;

  if(remove(notesfile.data())){
  }


  for(PostitList.first();PostitList.current();PostitList.next()){
    // remove popup entries
    for(uint i = 0 ; i < PostitFilesList.count();i++){
      PostitList.current()->right_mouse_button->removeItemAt(0);
    }	
  }



  for(PostitFilesList.first();PostitFilesList.current();PostitFilesList.next()){
    if(name == QString(PostitFilesList.current())){
      PostitFilesList.remove(PostitFilesList.at());
      break;
    }
  }

  if ((PostitFilesList.count()==0) && !dock) 
    // no more notes and non docked = no menu !
    toggleDock();

  // reinsert PostitFilesList into popus in a sorted fashion
  for(PostitList.first();PostitList.current();PostitList.next()){
    int k = 0;
    for(PostitFilesList.first();PostitFilesList.current();PostitFilesList.next()){
      PostitList.current()->right_mouse_button->insertItem(
					      PostitFilesList.current(),k,k);
      k++;
    }
  }

  docker->createLeftPopUp();

  mytimer->stop();
  /* ┌─ [KDE1 Revival 2026-12] 删除便笺时清掉它的闹钟：先收集，再逐条 take() 后 delete
  // │  What : 把闹钟表里名字与本便笺相同的条目全部取走并释放
  // │  Why  : 原实现先 delete current() 再拿这个已释放的指针去 remove()——remove 内部只比较
  // │        指针值、且 AlarmList 没开 autoDelete，眼下侥幸没有二次释放，但只要日后打开
  // │        autoDelete 就是双重释放；并且摘除节点后 next() 会跳过紧挨的下一条，同名闹钟
  // │        有两条时（把便笺 A 改名成已有闹钟的便笺 B 的名字即出现）第二条留下成为孤儿
  // │  Who  : deleteKPostit（右键「Delete Note」、窗口管理器关闭按钮）
  // │  When : 删除便笺时；处理期间 MyTimer 停表，避免到期处理并发进入闹钟表
  // │  How  : 伪代码：遍历闹钟表，同名条目的指针收进临时表 → 对每一条：find 定位 →
  // │        take() 取走（不删除）→ delete */
  QList<AlarmEntry> doomed;
  doomed.setAutoDelete(FALSE);
  for(KPostit::AlarmList.first();KPostit::AlarmList.current();KPostit::AlarmList.next()){
    if (KPostit::AlarmList.current()->name == name)
      doomed.append(KPostit::AlarmList.current());
  }
  for(doomed.first(); doomed.current(); doomed.next()){
    KPostit::AlarmList.find(doomed.current());
    delete KPostit::AlarmList.take();
  }
  mytimer->start();

  PostitList.remove( this );
  delete this;
}

bool KPostit::loadnotes(){


  QString notesfile;
  notesfile = KApplication::localkdedir() + "/share/apps/knotes/notes/";
  notesfile += name;

  QFile file(notesfile.data());


  if( !file.open( IO_ReadOnly )) {
    return FALSE;
  }

  edit->setAutoUpdate(FALSE);
  QTextStream t(&file);

  // get the name
  QString name = t.readLine();

  // get the geomtery

  QString geom = t.readLine();
  propertystring = geom;

  { /* TQt3 迁移:首次运行无 KWM 属性时 setProperties 返回空 QRect,
       会把便笺压成 1x1;空结果跳过,保留构造时的默认尺寸 */
    TQRect kr = KWM::setProperties(winId(), geom);
    if (!kr.isNull() && kr.width() > 1 && kr.height() > 1)
      setGeometry(kr);
  }

  // get the backcolor

  QString red = t.readLine();
  QString green = t.readLine();
  QString blue = t.readLine();

  backcolor.setRgb(red.toUInt(),green.toUInt(),blue.toUInt());

  // get the forecolor

  red = t.readLine();
  green = t.readLine();
  blue = t.readLine();

  forecolor.setRgb(red.toUInt(),green.toUInt(),blue.toUInt());

  // get the font

  QString fontfamily = t.readLine();

  int 	pointsize;
  int 	weight;
  bool 	italic = FALSE;

  QString pointsizestr = t.readLine();
  QString weightstr    = t.readLine();
  QString italicstr    = t.readLine();

  pointsize = pointsizestr.toUInt();
  weight   = weightstr.toUInt();
  int italicint	 = italicstr.toUInt();

  if(italicint == 1)
    italic = TRUE;
  else
    italic = FALSE;

  font = QFont(fontfamily.data(),pointsize,weight,italic);


  int int3d;
  QString int3dstr = t.readLine();
  int3d = int3dstr.toUInt();
  if(int3d == 1)
    frame3d = TRUE;
  else
    frame3d = FALSE;

  int indent;
  QString autostr = t.readLine();
  indent = autostr.toUInt();
  if(indent == 1)
    edit->autoIndentMode = TRUE;
  else
    edit->autoIndentMode = FALSE;

  QString hiddenstring = t.readLine();
  int hiddenint = hiddenstring.toUInt();
  if(hiddenint == 1)
    hidden = true;
  else
    hidden = false;

  // get the text body

  while ( !t.eof() ) {
    QString s = t.readLine();
//    if(!t.eof())
      edit->insertLine( s );
  }

  edit->setAutoUpdate(TRUE);
  file.close();
  return TRUE;

}

bool KPostit::insertFile(const char* filename){


  QFile file(filename);


  if( !file.open( IO_ReadOnly )) {
    /* [2026-08-31] 翻译格式串带 %s（中文文件名）——走 kde_sprintf，
       %s 经 fromUtf8 解码，格式串明文段同样按 UTF-8 处理 */
    QString string;
    string = kde_sprintf(klocale->translate("Could not load:\n %s"),filename);
    QMessageBox::warning(
			 this,
			 klocale->translate("Sorry"),
			 string.data()
			 );
    return FALSE;
  }

  edit->setAutoUpdate(FALSE);
  QTextStream t(&file);


  while ( !t.eof() ) {
    QString s = t.readLine();
//    if(!t.eof())
      edit->insertLine( s );
  }

  edit->setAutoUpdate(TRUE);
  file.close();
  kde1_full_repaint( edit ); /* [KDE1 Revival 2026] viewport 语义桥 */
  return TRUE;

}



void KPostit::resizeEvent( QResizeEvent * ){
  label->adjustSize();
  label->setGeometry(1,1,width()-label->height()-2,label->height());
  edit->setGeometry(1, label->height()+1, width()-2, height()-label->height()-2);
  mybutton->setGeometry(this->width()-label->height()-1 ,1,label->height(),label->height());
}

void KPostit::closeEvent( QCloseEvent * ){
  deleteKPostit();
};

bool KPostit::savenotes(){

  QString notesfile;
  notesfile = KApplication::localkdedir() + "/share/apps/knotes/notes/";
  notesfile += name;

  /* [KDE1 Revival 2026-12] 改经 KSaveFile 保存：先写同目录的临时文件，写全了再改名覆盖——
   * 原实现不带 IO_Truncate 直接往旧文件上写，新内容比旧的短时文件尾部留着旧内容的残渣，
   * 写到一半失败又是整张便签只剩半截；不适合改名的文件与建不了临时文件的目录，
   * KSaveFile 内部退回直接写（见 kdelibs/kdecore/ksavefile.h） */
  KSaveFile savefile(notesfile);
  //  QFile file2("/home/wuebben/knotes.txt");

  QFile *filep = savefile.open();
  if( !filep ) {
    return FALSE;
  }

  /* if( !file2.open( IO_WriteOnly | IO_Truncate )) {
    return FALSE;
  }*/

  QTextStream t(filep);
// QTextStream t2(&file2);

  t << name <<'\n';
  //  t2 << name <<'\n';

  if( this->hidden){

    t << propertystring.data() << '\n';
    //    t2 << propertystring.data() << '\n';
  }
  else{
    t << KWM::getProperties(winId()) <<'\n';
    //    t2 << KWM::getProperties(winId()) <<'\n';
  }

  t << backcolor.red() <<'\n';
  t << backcolor.green()<< '\n';
  t << backcolor.blue() <<'\n';

  t << forecolor.red()<< '\n';
  t << forecolor.green() <<'\n';
  t << forecolor.blue()<< '\n';


  t << font.family() <<'\n';
  t << font.pointSize()<< '\n';
  t << font.weight() <<'\n';
  if (font.italic())
    t << 1 <<'\n';
  else
    t <<  0 << '\n';

  if (frame3d)
    t << 1 <<'\n';
  else
    t <<  0 << '\n';

  if (edit->autoIndentMode)
    t << 1 <<'\n';
  else
    t <<  0 << '\n';

  if (hidden)
    t << 1 <<'\n';
  else
    t <<  0 << '\n';



  int line_count = edit->numLines();

  for(int i = 0 ; i < line_count ; i++){
    t << edit->textLine(i) << '\n';
  }

  //  file2.close();

  /* ┌─ [KDE1 Revival 2026-12] 保存结果以 I/O 状态为准
  // │  What : finalize() 关闭文件、核对 I/O 状态、改名到位，全部正常才返回 TRUE
  // │  Why  : 原实现无条件返回 TRUE——磁盘满/配额超限时文件只写进去一部分（文件已被 "w" 截成 0），
  // │        调用方（退出时的「Could not save a KNote」询问、Close 时 likewise、wm_saveyourself）
  // │        全被蒙在鼓里，便笺内容静默丢失。TQt3 的 QFile 在 writeBlock 失败与 fclose 失败时
  // │        都会把错误记进 status()，关闭之后查一次即可
  // │  When : 每次保存便笺
  // │  How  : 伪代码：finalize()（关闭 → status() == IO_Ok → 改名到位）→ TRUE，否则 FALSE */
  return savefile.finalize();
}

/* ┌─ [KDE1 Revival 2026-12] 弹出便签自己的右键菜单
// │  What : 把「列出各便签、插入日期、操作、选项、粘滞、移至桌面」这个菜单弹在鼠标指针处
// │  Why  : 原来内联在 eventFilter 末尾；正文区的右键改到松开时再弹（见下），弹出部分得从两处调用
// │  When : 鼠标右键按下（标题条、边框）或右键松开（正文区）
// │  How  : 伪代码：桌面子菜单按当前桌面数重建 → 粘滞一项按窗口当前状态换文案 → popup(指针位置) */
void KPostit::popupNoteMenu(){

  static QPoint tmp_point;

  tmp_point = QCursor::pos();

  if(right_mouse_button){
    desktops->clear();
    int i;
    int n = KWM::numberOfDesktops();
    for (i=1; i <= n; i++){
      QString b = "&";
      b.append(KWM::getDesktopName(i));
      desktops->insertItem(b, i);
    }
    desktops->setItemChecked(KWM::currentDesktop(), TRUE);
    if (KWM::isSticky(winId()))
      right_mouse_button->changeItem(KWM::getUnStickyString(), sticky_id);
    else
      right_mouse_button->changeItem(KWM::getStickyString(), sticky_id);
    right_mouse_button->popup(tmp_point);
  }

}

bool KPostit::eventFilter(QObject *o, QEvent *ev){

  QMouseEvent *e = (QMouseEvent *)ev;

  /* ┌─ [KDE1 Revival 2026-12] 正文区的右键：弹出便签自己的菜单，而不是 TQt3 编辑框自带的右键菜单
  // │  What : 正文区（多行编辑框）里：右键按下只吞掉、不弹；右键松开后 TQt3 发来的 ContextMenu 事件
  // │        弹便签菜单并吞掉
  // │  Why  : TQt3 的多行编辑框在右键松开时会弹出「撤销 / 剪切 / 粘贴」菜单（TQTextEdit::contextMenuEvent）。
  // │        便签的菜单是在右键按下的那一刻弹的，一松开就被顶掉，正文区里右键只见得到编辑菜单——
  // │        1999 年的「发送 / 打印 / 闹钟 / 重命名 / 删除」全都点不到（只有标题条和边框上右键才行）。
  // │        编辑框的那些功能都有快捷键（Ctrl+Z、Ctrl+X、Ctrl+C、Ctrl+V、Ctrl+A），菜单还原成 1999 年的样子
  // │  Who  : KPostit::eventFilter（装在正文区及其 viewport、标题条和便签窗口自己身上——viewport 是滚动视图
  // │        里真正接收鼠标与右键菜单事件的子窗口）
  // │  When : 正文区收到右键按下 / ContextMenu 事件
  // │  How  : 伪代码：
  //            对象是正文区 且 事件是 ContextMenu → popupNoteMenu() → 吞掉
  //            对象是正文区 且 事件是右键按下 → 吞掉（不走下面「按下即弹」的旧路径）
  //            其余照旧：右键按下即弹（标题条、边框） */
  if ( (o == edit || o == edit->viewport()) && ev->type() == TQEvent::ContextMenu ) {
    popupNoteMenu();
    return TRUE;
  }
  if ( (o == edit || o == edit->viewport()) && ev->type() == Event_MouseButtonPress && e->button() == RightButton )
    return TRUE;


  if (o == label){
    if (ev->type() == Event_MouseButtonRelease){
      if (e->button() == LeftButton){
        dragging = false;
        label->releaseMouse();
	raise();
      }
      if (e->button() == MidButton)
	lower();
      return TRUE;
    }

    if (ev->type() == Event_MouseButtonPress
	&& e->button() == LeftButton){
      pointerOffset = e->pos();
      label->grabMouse(sizeAllCursor);
      return TRUE;
    }
    if (ev->type() == Event_MouseMove
	&& label == mouseGrabber()){
	if (dragging) {
	    move(QCursor::pos()-pointerOffset);
	}
      else {
	dragging = (
	  (e->pos().x() - pointerOffset.x())
	  *
	  (e->pos().x() - pointerOffset.x())
	  +
	  (e->pos().y() - pointerOffset.y())
	    *
	  (e->pos().y() - pointerOffset.y())
	  >= 9);
      }
      return TRUE;
    }

    if (ev->type() == Event_MouseMove)
      return TRUE;
  }

  (void) o;

  if(ev->type() != Event_MouseButtonPress)
    return FALSE;

  if(e->button() != RightButton)
    return FALSE;

  popupNoteMenu();

  return TRUE;

}


void KPostit::set3DFrame(){

  frame3d = TRUE;
  //  options->changeItem(klocale->translate("No Frame"),frame3dID);
  options->setItemChecked(frame3dID,TRUE);
  //  edit->setFrameStyle(QFrame::WinPanel | QFrame::Sunken);
  KWM::setDecoration(winId(), KWM::tinyDecoration);
  kde1_full_repaint( edit ); /* [KDE1 Revival 2026] viewport 语义桥 */
}

void KPostit::setNoFrame(){

  frame3d = FALSE;
  //  options->changeItem(klocale->translate("3D Frame"),frame3dID);
  options->setItemChecked(frame3dID,FALSE);
  //  edit->setFrameStyle(QFrame::NoFrame);
  KWM::setDecoration(winId(), KWM::noDecoration);
  kde1_full_repaint( edit ); /* [KDE1 Revival 2026] viewport 语义桥 */
}

void KPostit::toggleFrame(){
  if(frame3d)
    setNoFrame();
  else
    set3DFrame();
}

void KPostit::toggleDock(){
  if (dock)
  {
    dock = FALSE;
    docker->undock();
  }
  else
  {
    dock = TRUE;
    docker->dock();
  }
  options->setItemChecked(dockID,dock);
}

void KPostit::defaults()
{



  newdefstruct.forecolor  = postitdefaults.forecolor;
  newdefstruct.backcolor  = postitdefaults.backcolor;
  newdefstruct.width 	  = postitdefaults.width;
  newdefstruct.height 	  = postitdefaults.height;
  newdefstruct.frame3d 	  = postitdefaults.frame3d;
  newdefstruct.autoindent = postitdefaults.autoindent;
  newdefstruct.font       = postitdefaults.font;
  newdefstruct.mailcommand = postitdefaults.mailcommand;
  newdefstruct.printcommand = postitdefaults.printcommand;


  if(!tabdialog){

    tabdialog = new QTabDialog(0,"tabdialog",TRUE);
    tabdialog->setCaption( klocale->translate("KNotes Configuraton") );
    tabdialog->resize( 350, 350 );
    tabdialog->setCancelButton( klocale->translate("Cancel") );
    tabdialog->setOkButton( klocale->translate("OK") );

    QWidget *about = new QWidget(tabdialog,"about");

    QGroupBox *box = new QGroupBox(about,"box");
    QLabel  *label = new QLabel(box,"label");
    box->setGeometry(10,10,315,260);

    box->setTitle(i18n("About"));


    label->setGeometry(140,60,160,170);

    QString labelstring;
    ksprintf(&labelstring, i18n("KNotes %s\n"
				"Bernd Johannes Wuebben\n"
				"wuebben@math.cornell.edu\n"
				"wuebben@kde.org\n"
				"Copyright (C) 1997\n\n"
				"With contributions by:\n"
				"Matthias Ettrich <ettrich@kde.org>\n\n\n"),
	     KNOTES_VERSION);


    label->setAlignment(AlignLeft|WordBreak|ExpandTabs);
    label->setText(labelstring.data());

    QString pixdir = mykapp->kde_datadir() + "/knotes/pics/";


    QPixmap pm((pixdir + "knoteslogo.xpm").data());
    QLabel *logo = new QLabel(box);
    logo->setPixmap(pm);
    logo->setGeometry(30, 50, pm.width(), pm.height());

    if(!configdlg)
      configdlg = new ConfigDlg(tabdialog,"configdlg",mykapp,&newdefstruct);

    if(!fontdlg)
      fontdlg = new FontDlg(tabdialog,"fontdlg",mykapp,&newdefstruct);

    tabdialog->addTab(configdlg,klocale->translate("Defaults"));
    tabdialog->addTab(fontdlg,klocale->translate("More ..."));
    tabdialog->addTab(about,klocale->translate("About"));
  }

  if(configdlg)
    configdlg->setWidgets(&newdefstruct);

  if(fontdlg)
    fontdlg->setWidgets(&newdefstruct);

  if(tabdialog->exec()){

    //    printf("Returned from exec() accepted.\n");
    postitdefaults.forecolor  = newdefstruct.forecolor;
    postitdefaults.backcolor  = newdefstruct.backcolor;
    postitdefaults.width      = knotesClampSize(newdefstruct.width, postitdefaults.width);
    postitdefaults.height     = knotesClampSize(newdefstruct.height, postitdefaults.height);
    postitdefaults.frame3d    = newdefstruct.frame3d;
    postitdefaults.autoindent = newdefstruct.autoindent;
    postitdefaults.font       = newdefstruct.font;
    postitdefaults.mailcommand = newdefstruct.mailcommand;
    postitdefaults.printcommand = newdefstruct.printcommand;

  }
  else{

    //    printf("Returned from exec() not accepted\n");
  }

  //  printf("leaving\n");
}


void KPostit::set_colors(){


  QPalette mypalette = (edit->palette());

  QColorGroup cgrp = mypalette.normal();
  QColorGroup ncgrp(forecolor,cgrp.background(),
		    cgrp.light(),cgrp.dark(),cgrp.mid(),forecolor,backcolor);

  mypalette.setNormal(ncgrp);
  mypalette.setDisabled(ncgrp);
  mypalette.setActive(ncgrp);

  edit->setPalette(mypalette);
  edit->setBackgroundColor(backcolor);
  label->setPalette(mypalette);
  label->setBackgroundColor(backcolor.dark(120));
  mybutton->setPalette(mypalette);
  mybutton->setBackgroundColor(backcolor.dark(120));
  setBackgroundColor(backcolor.dark(150));

}


void KPostit::set_foreground_color(){

  QColor color;

  color = forecolor;

  if(KColorDialog::getColor(color) != QDialog::Accepted)
    return;

  forecolor = color;
  set_colors();



}

void KPostit::set_background_color(){

  QColor color;

  color = backcolor;

  if( KColorDialog::getColor(color) != QDialog::Accepted)
    return;

  backcolor = color;
  set_colors();

}


static void siguser1(int sig){
  sig = sig;

  if (KPostit::PostitList.count() == 0){
    KPostit::PostitFilesList.append("knote 1");
    KPostit* postit = new KPostit(NULL,NULL,0,"knote 1");
    KPostit::PostitList.append(postit);
    postit->show();
  }
  else {
    if( KPostit::PostitList.last()->hidden == true){
      KPostit::PostitList.last()->hidden = false;
      if(KPostit::PostitList.last()->propertystring != (QString) "")
	  KPostit::PostitList.last()->setGeometry(KWM::setProperties(KPostit::PostitList.last()->winId(),
			   KPostit::PostitList.last()->propertystring));

    }
    KPostit::PostitList.last()->show();
    KWM::activate(KPostit::PostitList.last()->winId());
    //    KPostit::PostitList.last()->newKPostit();
  }

  signal(SIGUSR1, siguser1);
}


void KPostit::slotDropEvent( KDNDDropZone * _dropZone )
{
    QStrList & list = _dropZone->getURLList();

    char *s;

    // Load the first file in this window
    if ( (s = list.getFirst()) )
      {
	QString n = s;
	insertNetFile( n.data());
      }			

}

void KPostit::insertNetFile( const char *_url)
{

  QString string;
  QString netFile = _url;
  KURL u( netFile.data() );

  if ( u.isMalformed() )
    {
	QMessageBox::warning(
			     this,
			     klocale->translate("Sorry"),
			     klocale->translate("Malformed URL")
			     );
	return;
    }

    // Just a usual file ?
    if ( strcmp( u.protocol(), "file" ) == 0 )
    {
      insertFile( u.path());
      return;
    }

    if ( kfm != 0L )
    {
	QMessageBox::warning(
			     this,
			     klocale->translate("Sorry"),
			     klocale->translate("KNotes is already waiting\n"\
			      "for an internet job to finish\n"\
			      "Please wait until it has finished\n"\
			      "Alternatively stop the running one.")
			     );
	return;
    }

    kfm = new KFM;
    if ( !kfm->isOK() )
    {
	QMessageBox::warning(
			     this,
			     klocale->translate("Sorry"),
			     klocale->translate("Could not start or find KFM")
			     );
	delete kfm;
	kfm = 0L;
	return;
    }

    tmpFile.sprintf( "file:/tmp/knotes%lu", time( 0L ) );
    connect( kfm, SIGNAL( finished() ), this, SLOT( slotKFMFinished() ) );
    kfm->copy( netFile.data(), tmpFile.data() );

}

void KPostit::close(){

  bool result;


  if (!savenotes()){
    result = QMessageBox::warning(
				  this,
				  klocale->translate("Sorry"),
				  klocale->translate("Could not save the KNotes.\n"\
				  "Close anyways?"),
				  klocale->translate("Yes"),
				  klocale->translate("No"),
				  klocale->translate("Cancel"),
				  1,2);

	if (result){
	    return;         // we don't want to exit.
	}
  }

  if ( PostitList.count() > 1 ){

    PostitList.remove( this );
    delete this;
  }	
  else{
    quit();
  }

}

void KPostit::slotKFMFinished()
{

  QString string;

  KURL u( tmpFile.data() );
  insertFile( u.path());

  unlink( tmpFile.data() );
  delete kfm;
  kfm = 0L;

}



void KPostit::toggleIndentMode(){
  if(edit->autoIndentMode)
    setNoAutoIndent();
  else
    setAutoIndent();
}

void KPostit::toDesktop(int d){
  KWM::moveToDesktop(winId(), d);
}

void KPostit::toggleSticky(){
  KWM::setSticky(winId(), !KWM::isSticky(winId()));
}

void KPostit::setAutoIndent(){

  edit->autoIndentMode = TRUE;
  options->setItemChecked(edit->autoIndentID,TRUE);
}

void KPostit::setNoAutoIndent(){

  edit->autoIndentMode = FALSE;
  options->setItemChecked(edit->autoIndentID,FALSE);

}


void findPostitFiles(){

  QString p = KApplication::localkdedir();
  QString filesdir = p + "/share/apps/knotes/notes/";

  QString alarmdir = p + "/share/apps/knotes/xyalarms";

  if ( access( filesdir.data(), F_OK ) ){
    mkdir( filesdir.data(), 0700 );
  }

  if ( access( alarmdir.data(), F_OK ) ){
    mkdir( alarmdir.data(), 0700 );
  }



  QDir d(filesdir);
  d.setSorting( QDir::Name );

  static TQStrList k1l; k1l.clear();  /* TQt3 迁移：值语义承接 */
  { QStringList k1sl = d.entryList();
    for (unsigned k1i=0;k1i<k1sl.count();++k1i) k1l.append(k1sl[k1i]); }
  QStrListIterator it( k1l );      // create list iterator
  char *fi;                          // pointer for traversing

  while ( (fi=it.current()) ) {           // for each file...
    if (strcmp(".",fi) ==0 || strcmp("..",fi) ==0 ||strcmp("xyalarms",fi) ==0){
      ++it;
      continue;
    }

    KPostit::PostitFilesList.inSort(fi);
    ++it;
  }

}

void alarmConsistencyCheck(){

  /* ┌─ [KDE1 Revival 2026-12] 孤儿闹钟先收集再摘除
  // │  What : 找出便笺文件已不存在的闹钟条目，逐条提醒后从闹钟表里拿掉并释放
  // │  Why  : 原实现一边 first()/next() 遍历，一边 remove(current())——TQt3 的 QList 在摘除
  // │        节点后让「后一个节点」成为当前节点，循环再 next() 就跳过紧挨着的下一条：连续
  // │        两条孤儿闹钟时第二条漏检，启动后照常触发，凭空建出一条没有对应文件的便笺。
  // │        另外 AlarmList 没开 autoDelete，remove() 返回的指针没人 delete，条目泄漏
  // │  Who  : main() 启动时一次（readalarms 之后）
  // │  When : 每次启动
  // │  How  : 伪代码：第一遍遍历，把「便笺文件不存在」的条目指针收进临时表（不负责删除）
  // │        → 第二遍对每一条：弹提醒 → 闹钟表定位到它 → take() 取走 → delete
  // │        （与 timer.cpp 到期处理的写法一致） */
  QList<AlarmEntry> orphans;
  orphans.setAutoDelete(FALSE);
  for(KPostit::AlarmList.first();KPostit::AlarmList.current();
      KPostit::AlarmList.next()){

    if (KPostit::PostitFilesList.find(KPostit::AlarmList.current()->name.data()) == -1)
      orphans.append(KPostit::AlarmList.current());
  }

  AlarmEntry *entry;
  for(orphans.first(); (entry = orphans.current()); orphans.next()){

      QString str;
      /* [2026-08-31] 翻译格式串带 %s（中文便签名）——走 kde_sprintf（同上） */
      str = kde_sprintf(klocale->translate("Found an alarm to which the underlying\n"\
		  "KNotes file:\n"\
		  "%s\n no longer exists.\n\n"\
		  "I will correct the Problem for you.")
		  ,entry->name.data());

      QMessageBox::warning(
				   0,
				   klocale->translate("Inconsistency"),
				   str.data()
				   );

      KPostit::AlarmList.find(entry);
      /* take() 只取走不删除（autoDelete 关），对象在这里释放 */
      delete KPostit::AlarmList.take();
    }
}

sessionWidget::sessionWidget() {
  // the only function of this widget is to catch & forward the
  // saveYourself() signal from the session manager
  connect(mykapp, SIGNAL(saveYourself()), SLOT(wm_saveyourself()));
}

void sessionWidget::wm_saveyourself() {

  remove( pidFile.data() );
  savealarms();
  writeSettings();

  for(KPostit::PostitList.first();KPostit::PostitList.current();
      KPostit::PostitList.next())

    KPostit::PostitList.current()->savenotes();
}

int main( int argc, char **argv ) {

  FILE *fp;
  int pid;
  KPostit* postit;

  // Torben
  testDir( "/.kde" );
  testDir( "/.kde/share" );
  testDir( "/.kde/share/config" );
  testDir( "/.kde/share/apps" );
  testDir( "/.kde/share/apps/knotes" );
  testDir( "/.kde/share/apps/knotes/notes" );
  testDir( "/.kde/share/apps/knotes/xyalarms" );

  QString p = KApplication::localkdedir();
  QString rcDir = p + "/share/apps/knotes";
  pidFile = rcDir + "/knotes.pid";


  XSetErrorHandler( knotes_x_errhandler );
  XSetIOErrorHandler( knotes_xio_errhandler );

  // if there is a pidFile then this is not the first instance of kpostit

  /* ┌─ [KDE1 Revival 2026-12] 读 pid 文件必须核对 scanf 结果
  // │  What : 只有 pid 文件里确实读出一个正整数时才向它发 SIGUSR1；写 pid 文件前判空
  // │  Why  : 原实现不看 fscanf 的返回值：pid 文件损坏/为空（上次崩溃时被截断）时 pid 是
  // │        未初始化的栈上垃圾，kill(垃圾 pid, SIGUSR1) 会把 SIGUSR1（缺省动作是终止进程）
  // │        发给本用户一个毫不相干的进程。写 pid 文件那步 fopen 失败（目录不可写）时
  // │        fprintf(NULL) 直接段错误
  // │  When : 每次启动
  // │  How  : 伪代码：pid ← 0；打开 pid 文件成功 → scanf 没读到数或 pid ≤ 0 → 视为残留文件
  // │        跳过；否则 kill 成功 → 已有实例在跑，本进程退出 → 写新 pid 文件，fopen 失败则跳过 */
  pid = 0;
  if ( ( fp = fopen( pidFile, "r" ) ) != NULL )
    {

      /* pid 恰好等于本进程号（残留文件 + 进程号复用）也不能发——此时 SIGUSR1 处理函数还没装上，
         缺省动作是终止自己 */
      if ( fscanf( fp, "%d", &pid) == 1 && pid > 0 && pid != (int)getpid() ){

        printf("pid %d\n",pid);

        // if this fails I assume that the pid file is left over from a bad exit
        // and continue on
        //
        if ( kill( pid, SIGUSR1 ) == 0){

	  // the kpostit is still alive
	  // it could however be zombi or a recycled pid -- use IPC instead.

	  exit(0);
        }
      }

      fclose( fp );
    }

  catchSignals();

  if ( ( fp = fopen( pidFile, "w" ) ) != NULL ){
    fprintf( fp, "%d\n", getpid());
    fclose( fp );
  }

  KApplication a(argc, argv, "knotes");
  mykapp = &a;

  readSettings();

  findPostitFiles();
  readalarms();
  alarmConsistencyCheck();

  mytimer = new MyTimer();
  savetimer = new SaveTimer();

  bool restoring = false;

  if (QString("-knotes_restore") == (QString)argv[1]){
    restoring = true;
  }


  if(KPostit::PostitFilesList.count() == 0 && !restoring){
    KPostit::PostitFilesList.append("knote 1");
  }

  unsigned int i;
  bool one_is_visible = false;

  for (i=0; i<KPostit::PostitFilesList.count(); i++){
    postit = new KPostit(NULL,NULL,0,KPostit::PostitFilesList.at(i));
    KPostit::PostitList.append(postit);
    if(!postit->hidden){
      postit->show();
      one_is_visible = true;
    }
  }


  // manual session management (knotes alredy stores everything)
  kapp->setTopWidget(new sessionWidget);
  kapp->enableSessionManagement(true);
  kapp->setWmCommand("knotes -knotes_restore");

  docker = new DockWidget();
  if (KPostit::dock)
      docker->dock();

  return a.exec();

}


void readSettings()
{

  QString str;

  KConfig *config = mykapp->getConfig();
  config->setGroup( "Font" );
  QFont defaultFont("",12);  /* [2026-08-31] 空族=系统默认族（helvetica 无 CJK 字形，便笺中文全豆腐块） */
  postitdefaults.font = config->readFontEntry("Font", &defaultFont);

  config->setGroup("Colors");

  QColor blackC(black);
  QColor yellowC(yellow);

  postitdefaults.forecolor = config->readColorEntry("ForeColor",&blackC);
  postitdefaults.backcolor = config->readColorEntry("BackColor",&yellowC);

  config->setGroup("Geometry");

  /* 便笺尺寸取自配置/对话框的任意整数（atoi），过小或离谱的值回退到默认（见 knotesClampSize） */
  postitdefaults.width = knotesClampSize(config->readNumEntry("width",230), 230);
  postitdefaults.height = knotesClampSize(config->readNumEntry("height",165), 165);

  config->setGroup("Misc");

  postitdefaults.frame3d = (bool) config->readNumEntry("frame3d",(int)FALSE);
  postitdefaults.autoindent = (bool) config->readNumEntry("autoindent",(int)TRUE);
  KPostit::dock = config->readBoolEntry("dock",TRUE);

  config->setGroup("Commands");

  postitdefaults.mailcommand = config->readEntry("mailCmd");
  if (postitdefaults.mailcommand.isEmpty())
    postitdefaults.mailcommand = "mail -s\"%s\" %s";

  postitdefaults.printcommand = config->readEntry("printCmd");
  if (postitdefaults.printcommand.isEmpty())
    postitdefaults.printcommand = "a2ps -1 --center-title=\"%s\" "\
      "--underlay=\"KDE\"";
			
}

void writeSettings()
{

  KConfig *config = mykapp->getConfig();		

  config->setGroup( "Font" );
  config->writeEntry("Font",postitdefaults.font);

  config->setGroup("Colors");
  config->writeEntry("ForeColor",postitdefaults.forecolor);
  config->writeEntry("BackColor",postitdefaults.backcolor);

  config->setGroup("Geometry");
  config->writeEntry("width",  postitdefaults.width);
  config->writeEntry("height",  postitdefaults.height);

  config->setGroup("Misc");
  config->writeEntry("frame3d",postitdefaults.frame3d);
  config->writeEntry("autoindent",postitdefaults.autoindent);
  config->writeEntry("dock",KPostit::dock);

  config->setGroup("Commands");
  config->writeEntry("mailCmd",postitdefaults.mailcommand);
  config->writeEntry("printCmd",postitdefaults.printcommand);

  config->sync();

}



static void cleanup( int sig )
{

  (void) sig;
  if(cleaning_up)
    return;
  cleaning_up = true;
  //  printf("KPostit: Caught signal %d. Tyring to save state.\n",sig);
  remove( pidFile.data() );
  savealarms();
  writeSettings();

  for(KPostit::PostitList.first();KPostit::PostitList.current();
      KPostit::PostitList.next()){

    KPostit::PostitList.current()->savenotes();

  }


  QApplication::exit();
}


// make sure the pid file is cleaned up when exiting unexpectedly.

void catchSignals()
{
	signal(SIGHUP, cleanup);		/* Hangup */
	signal(SIGINT, cleanup);		/* Interrupt */
	signal(SIGTERM, cleanup);		/* Terminate */
//	signal(SIGCHLD, cleanup);

	signal(SIGABRT, cleanup);
	signal(SIGUSR1, siguser1);
	signal(SIGALRM, cleanup);
	signal(SIGFPE, cleanup);
	signal(SIGILL, cleanup);
//	signal(SIGPIPE, cleanup);
	signal(SIGQUIT, cleanup);
//	signal(SIGSEGV, cleanup);

#ifdef SIGBUS
	signal(SIGBUS, cleanup);
#endif
#ifdef SIGPOLL
	signal(SIGPOLL, cleanup);
#endif
#ifdef SIGSYS
	signal(SIGSYS, cleanup);
#endif
#ifdef SIGTRAP
	signal(SIGTRAP, cleanup);
#endif
#ifdef SIGVTALRM
	signal(SIGVTALRM, cleanup);
#endif
#ifdef SIGXCPU
	signal(SIGXCPU, cleanup);
#endif
#ifdef SIGXFSZ
	signal(SIGXFSZ, cleanup);
#endif
}


myPushButton::myPushButton(QWidget *parent, const char* name)
  : QPushButton( parent, name ){
    setFocusPolicy(NoFocus);
    flat = True;
    last_button = 0;
}

void myPushButton::enterEvent( QEvent * ){
  flat = False;
  repaint(FALSE);
}

void myPushButton::leaveEvent( QEvent * ){
  flat = True;
    repaint();
}

void myPushButton::paint(QPainter *painter){
  if ( isDown() || (isOn() && !flat)) {
    if ( style().inherits("TQWindowsStyle") )
      qDrawWinButton( painter, 0, 0, width(),
		      height(), colorGroup(), TRUE );
    else
      qDrawShadePanel( painter, 0, 0, width(),
		       height(), colorGroup(), TRUE, 2, 0L );
  }
  else if (!flat ) {
    if ( style().inherits("TQWindowsStyle") )
      qDrawWinButton( painter, 0, 0, width(), height(),
		      colorGroup(), FALSE );
    else {
      qDrawShadePanel( painter, 0, 0, width(), height(),
		       colorGroup(), FALSE, 2, 0L );
//       painter->setPen(black);
//       painter->drawRect(0,0,width(),height());
    }
  }


   int dx = ( width() - pixmap()->width() ) / 2;
  int dy = ( height() - pixmap()->height() ) / 2;
  if ( isDown() && style().inherits("TQWindowsStyle") ) {
    dx++;
    dy++;
  }

  painter->drawPixmap( dx, dy, *pixmap());

  /*
  QPen pen = painter->pen();
  pen.setWidth(2);
  pen.setColor(backgroundColor().light(180));
  //  pen.setColor(white);
  painter->setPen(pen);

  painter->drawLine(2,2,width()-3,height()-2);
  painter->drawLine(width()-3,2,2,height()-2);
  */
}

void myPushButton::mousePressEvent( QMouseEvent *e){

  if ( isDown())
    return;

  bool hit = hitButton( e->pos() );
  if ( hit ){
    last_button = e->button();
    setDown( TRUE );
    repaint( FALSE );
    emit pressed();
  }
}

void myPushButton::mouseReleaseEvent( QMouseEvent *e){
  if ( !isDown() ){
    last_button = 0;
    return;
  }
  bool hit = hitButton( e->pos() );
  setDown( FALSE );
  if ( hit ){
    if ( isToggleButton() )
      setOn( !isOn() );
    repaint( FALSE );
    if ( isToggleButton() )
      emit toggled( isOn() );
    emit released();
    emit clicked();
  }
  else {
    repaint();
    emit released();
  }
  last_button = 0;
}

void myPushButton::mouseMoveEvent( QMouseEvent *e ){

  if (!last_button)
    return;

  if ( !(e->state() & LeftButton) &&
       !(e->state() & MidButton) &&
       !(e->state() & RightButton))
    return;


  bool hit = hitButton( e->pos() );
  if ( hit ) {
    if ( !isDown() ) {
      setDown(TRUE);
      repaint(FALSE);
      emit pressed();
    }
  } else {
    if ( isDown() ) {
      setDown(FALSE);
      repaint();
      emit released();
    }
  }
}
