 /*

  *  * NOTE THIS CLASS IS NOT THE SAME AS THE ONE IN THE KDEUI LIB
 * The difference is that this one uses KFileDialog instead of
 * QFileDialog. So don't remove this class with the idea in mind to
 * link against kdeui.
 * Bernd
  *
  $Id$

  KEdit, a simple text editor for the KDE project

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

  KEdit, simple editor class, hacked version of the original by


  */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "keditcl.h"
#include <klocale.h>
#include <ksavefile.h>
#include <kapp.h>


#include "keditcl.moc"

#ifndef QT_SCROLL_SUPPORT
#define ScrollUpButton 0x40
#define ScrollDownButton 0x80
#endif

KEdit::KEdit(KApplication *a, QWidget *_parent, const char *name,
	     const char *fname) : QMultiLineEdit(_parent, name){


    mykapp = a;
    parent = _parent;
    filename = fname;
    rb_popup =  0L;
    modified = FALSE;


    // fancy optimized refreshing (Matthias and Paul)
#if QT_VERSION >= 142
    repaintTimer = new QTimer(this);
    connect(repaintTimer, SIGNAL(timeout()), this, SLOT(repaintAll()));
#endif


    // set some defaults

    line_pos = col_pos = 0;
    fill_column_is_set = TRUE;
    word_wrap_is_set = TRUE;
    fill_column_value = 80;
    autoIndentMode = false;
    reduce_white_on_justify = true;

    current_directory = QDir::currentDirPath();

    make_backup_copies = TRUE;

    installEventFilter( this );

    srchdialog = NULL;
    replace_dialog= NULL;
    file_dialog = NULL;
    gotodialog = NULL;

    ksc=new KSpellConfig;


    connect(this, SIGNAL(textChanged()), this, SLOT(setModified()));
    setContextSens();
}



KEdit::~KEdit(){

}



void KEdit::repaintAll(){
    // ┌─ [KDE1 Revival 2026] 内容区全量重绘（Qt1→Qt3 语义修正）
    // │  What : repaintAll 除画框外，对 viewport() 内容区做同步全量重绘
    // │  Why  : Qt1 的 QMultiLineEdit 是 QTableView——内容画在自己身上，
    // │        repaint() 即全量重绘正文；TQt3 的 TQTextEdit 内容画在
    // │        viewport() 子窗，对编辑器本体 repaint() 只重绘画框——
    // │        加载文件后正文从不刷新（初始空白）、滚轮滚动暴露带不
    // │        重绘（内容逐格消失直至全空）皆源于此（用户 2026-09-01
    // │        报障问题4；沙箱实测复现：滚 3 格内容剩一半、11 格全空）
    // │  Who  : loadFile 载入完成、文本块替换等所有 Qt1 时代
    // │        "setAutoUpdate(FALSE)…setAutoUpdate(TRUE);repaint()"
    // │        防闪烁模式的收尾路径
    // │  When : repaintTimer(0ms 单发) 与直接调用两路
    // │  How  : viewport()->repaint()（擦除+绘制均由 TQTextEdit
    // │        的 viewport 绘制路径完成）+ 本体 repaint(FALSE) 兼容画框
    // └───────────────────────────────────────────────────────────────────
    if ( viewport() )
	viewport()->repaint();
    repaint( FALSE );
}

int KEdit::currentLine(){

  computePosition();
  return line_pos;

};


int KEdit::currentColumn(){

  computePosition();
  return col_pos;

}


bool KEdit::WordWrap(){

  return word_wrap_is_set;

}

void  KEdit::setWordWrap(bool flag ){

  word_wrap_is_set = flag;
}

bool  KEdit::FillColumnMode(){

  return fill_column_is_set;
}

void  KEdit::setFillColumnMode(int line, bool set){

  /* ┌─ [KDE1 Revival 2026-12] 填充列 ≤ 0 视为关闭填充列模式
  // │  What : set 为真且 line > 0 才开启；否则关闭（fill_column_value 照旧记录）
  // │  Why  : 头文件文档本就写着「col 为 0 则关闭」，实现却从未做。选项对话框只检查「是整数」，
  // │        0 或负数照放——开启后 format()/format2() 里的 l <= fill_column_value 永不成立，
  // │        每敲一个字符整段都被拆掉重排（行首有空格的行还会被吃掉首空格后把余下文字挤到下一行），
  // │        无断行分支里 col_pos >= 负数 恒真、每敲一个字符就换一行，正文边写边乱
  // │  When : 启动时 readSettings 之后、以及用户在选项对话框确认之后
  // └──────────────────────────────────────────────────────────────────── */
  fill_column_is_set = set && (line > 0);
  fill_column_value = line;


}


int KEdit::loadFile(QString name, int mode){

    int fdesc;
    struct stat s;
    char *addr;
    QFileInfo info(name);

    if(!info.exists()){
      QMessageBox::warning(
		  parent,
		  klocale->translate("Sorry"),
		  klocale->translate("The specified File does not exist"),
		  klocale->translate("OK"),
		  "",
		  "",
		  0,0
		  );

      return KEDIT_RETRY;
    }

    if(info.isDir()){
      QMessageBox::warning(
		   parent,
		   klocale->translate("Sorry:"),
		   klocale->translate("You have specificated a directory"),
		   klocale->translate("OK"),
		  "",
		  "",
		  0,0
		   );		

      return KEDIT_RETRY;
    }


   if(!info.isReadable()){
      QMessageBox::warning(
		  parent,
		  klocale->translate("Sorry"),
                  klocale->translate("You do not have read permission to this file."),
                  klocale->translate("OK"),
		  "",
		  "",
		  0,0
		  );


      return KEDIT_RETRY;
    }


    /* ┌─ [KDE1 Revival 2026-12] 载入前的打开方式加固
    // │  What : open 加 O_NONBLOCK
    // │  Why  : 被打开的若是命名管道（FIFO）而当时没有写端，O_RDONLY 会一直阻塞在 open 里，
    // │        整个编辑器失去响应；非阻塞打开后由下面 fstat 判定不是普通文件即报错返回
    // │  When : 每次打开文件
    // └──────────────────────────────────────────────────────────────────── */
    fdesc = open(name, O_RDONLY | O_NONBLOCK);

    if(fdesc == -1) {
        switch(errno) {
        case EACCES:

	  QMessageBox::warning(
		  parent,
		  klocale->translate("Sorry"),
                  klocale->translate("You do not have read permission to this file."),
                  klocale->translate("OK"),
		  "",
		  "",
		  0,0
		  );

	  return KEDIT_OS_ERROR;

        default:
            QMessageBox::warning(
		  parent,
		  klocale->translate("Sorry"),				
		  klocale->translate("An Error occured while trying to open this Document"),
                  klocale->translate("OK"),
		  "",
		  "",
		  0,0
		  );
            return KEDIT_OS_ERROR;
        }
    }

    emit loading();
    mykapp->processEvents();

    /* ┌─ [KDE1 Revival 2026-12] 载入前的三道检查（原来一概不查）
    // │  What : ① fstat 返回值与文件类型；② mmap 返回值；③ 描述符用完即关
    // │  Why  : ① 后面全靠 mmap 建映射再逐字节扫描：FIFO/设备/套接字 mmap 必失败返回 MAP_FAILED，
    //           接着 *(addr + i) 就是解引用 -1——1999 年的代码对它们一概崩溃；只放行普通文件
    //         ② mmap 对普通文件也可能失败（ENODEV/ENOMEM/文件系统不支持），同样会崩溃；
    //           空文件（size == 0）的 mmap 必失败但属正常，下方循环按 size 为 0 直接跳过
    //         ③ 原来 fdesc 从不 close：每打开一个文件漏一个描述符，约千次后 open 报
    //           "Too many open files"，此后任何文件都打不开
    // │  When : 每次打开文件，在 mmap 之前/之后
    // │  How  : 伪代码：
    //           fstat 失败 或 不是普通文件   → 关描述符、报错返回
    //           size ≠ 0 且 mmap 失败        → 关描述符、报错返回
    //           映射建立后描述符即不再需要   → close
    // └──────────────────────────────────────────────────────────────────── */
    if (fstat(fdesc, &s) == -1 || !S_ISREG(s.st_mode)) {
      ::close(fdesc);   /* 必须写 ::close——见下方说明 */
      QMessageBox::warning(
			  parent,
			  klocale->translate("Sorry"),
			  klocale->translate("An Error occured while trying to open this Document"),
			  klocale->translate("OK"),
			  "",
			  "",
			  0,0
			  );
      return KEDIT_OS_ERROR;
    }

    addr = s.st_size != 0
      ? (char *)mmap(0, s.st_size, PROT_READ | PROT_WRITE, MAP_PRIVATE, fdesc, 0)
      : (char *)MAP_FAILED;

    /* [KDE1 Revival 2026-12] 这里必须是带作用域的 ::close：本函数是 TQWidget 派生类的成员，裸写 close(fdesc)
       解析到的是 TQWidget::close(bool alsoDelete)——等于「关掉编辑器窗口并删除自己」，紧接着再用 this 即段错误
       （打开任何文件必崩）。上面错误分支里的那一处同理 */
    ::close(fdesc);

    if (s.st_size != 0 && addr == MAP_FAILED) {
      QMessageBox::warning(
			  parent,
			  klocale->translate("Sorry"),
			  klocale->translate("An Error occured while trying to open this Document"),
			  klocale->translate("OK"),
			  "",
			  "",
			  0,0
			  );
      return KEDIT_OS_ERROR;
    }

    setAutoUpdate(FALSE);

    disconnect(this, SIGNAL(textChanged()), this, SLOT(setModified()));

// The following is a horrible hack that we need to put up with until
// Qt 1.3 comes along. The problem is that QMultiLineEdit::setText(char*)
// is O(n^2) which makes loading larger files very slow. We resort here to
// a workaroud which load the file line by line. I use a memmap construction
// but probably a QTextStream is just about as fast.

    if(mode & OPEN_INSERT) {

      register long int  i;
      char *beginning_of_line;
      beginning_of_line = addr;
      int line, col;

      char c = '\n';

      if(s.st_size != 0){
	c = *(addr + s.st_size - 1 ); // save the last character of the file
      }

      // this boolean will indicate whether we already have inserted the first line.
      bool past_first_line = false;

      getCursorPosition(&line,&col);

      // let's save the position of the cursor
      int save_line = line;
      int save_col = col;

      for(i = 0; i < s.st_size; i++){

	if( *(addr + i) == '\n' ){

	  *(addr + i) = '\0';

	  if(!past_first_line){
	    QString string;
	    string = beginning_of_line;
	    string += '\n';
	    insertAt(string,line,col);
	    past_first_line = true;
	  }
	  else{
	    insertLine(beginning_of_line,line);
	  }

	  line ++;
	  beginning_of_line = addr + i + 1;

	}
      }

      // What if the last char of the file wasn't a newline?
      // In this case we have to manually insert the last "couple" of characters.
      // This routine could be avoided if I knew for sure that I could
      // memmap a file into a block of memory larger than the file size.
      // In that case I would simply put a zero after the last char in the file.
      // and the above would go through almost unmodified. Well, I don't, so
      // here we go:

      if( c != '\n'){ // we're in here if s.st_size != 0 and last char != '\n'

	char* buf = (char*)malloc(addr + i - 1 - beginning_of_line + 2);
	strncpy(buf, beginning_of_line, addr + i - 1 - beginning_of_line +1);
	buf[ addr + i - 1 - beginning_of_line + 1 ] = '\0';
	append(buf);

	free(buf);

      }
      // restore the initial Curosor Position
      setCursorPosition(save_line,save_col);

    }
    else{ // Not inserting but loading a completely new file.

      register long int  i;
      char *beginning_of_line;
      beginning_of_line = addr;

      // eradicate the old text.
      this->clear();
      char c = '\n';

      if(s.st_size != 0){
	c = *(addr + s.st_size - 1 ); // save the last character of the file
      }

      for(i = 0; i < s.st_size; i++){
	if( *(addr + i) == '\n' ){
	  *(addr + i) = '\0';
	  append(beginning_of_line);
	  beginning_of_line = addr + i + 1;
	}
      }

      // Same consideration as above:

      if( c != '\n'){ // we're in here if s.st_size != 0 and last char != '\n'

	char* buf = (char*)malloc(addr + i - 1 - beginning_of_line + 2);
	strncpy(buf, beginning_of_line, addr + i - 1 - beginning_of_line +1);
	buf[ addr + i - 1 - beginning_of_line + 1 ] = '\0';
	append(buf);

	free(buf);

      }
    }

    setAutoUpdate(TRUE);
#if QT_VERSION < 142
    repaint();
#else
    // [KDE1 Revival 2026] 载入完成的收尾重绘走内容区（见 repaintAll 注释）。
    // repaintTimer(0ms 单发) → repaintAll() 已覆盖 viewport 全量重绘。
    if (!repaintTimer->isActive())
	repaintTimer->start(0,TRUE);
#endif

    connect(this, SIGNAL(textChanged()), this, SLOT(setModified()));

    munmap(addr, s.st_size);

    if ( mode == OPEN_INSERT)
      toggleModified(TRUE);
    else
      toggleModified(FALSE);


    if(!(mode == OPEN_INSERT)){
        filename = name;
    }

    if( mode == OPEN_READONLY)
      this->setReadOnly(TRUE);
    else
      this->setReadOnly(FALSE);


    emit(fileChanged());
    setFocus();

    return KEDIT_OK;
}


int KEdit::insertFile(){

    QString file_to_insert;


    // static QString getOpenFileName(const char *dir= 0, const char *filter= 0,
    //			   QWidget *parent= 0, const char *name= 0);

    QString d;
    if ( !filename.isEmpty() )
      d = QFileInfo( filename ).dirPath();   /* [2026-08-31] sprintf 拷贝改赋值：路径含 % 即格式串 UB、含中文按字节升位乱码 */
    else
      d = QDir::currentDirPath();             /* [2026-08-31] 同上 */

    file_to_insert = KFileDialog::getOpenFileName(d.data(),"*");

    if (file_to_insert.isEmpty()) {
      return KEDIT_USER_CANCEL;
    }


    int result = loadFile(file_to_insert, OPEN_INSERT);

    if (result == KEDIT_OK )
      setModified();

    return  result;


}

int KEdit::openFile(int mode)
{
    QString fname;


  int result;

    if( isModified() ) {
      switch( QMessageBox::warning(
			 parent,
			 klocale->translate("Warning:"), 	
			 klocale->translate("The current Document has been modified.\n"\
					    "Would you like to save it?"),
			 klocale->translate("Yes"),
			 klocale->translate("No"),
			 klocale->translate("Cancel"),
                                  0, 2
			 )
	      )
	{
	case 0: // Yes or Enter

	result = doSave();

	if ( result == KEDIT_USER_CANCEL)
	  return KEDIT_USER_CANCEL;

	if (result != KEDIT_OK){

	  switch(QMessageBox::warning(
			   parent,
			   klocale->translate("Sorry:"),
			   klocale->translate("Could not save the document.\n"\
                                              "Open a new document anyways?"),
			   klocale->translate("Yes"),
                           klocale->translate("No"),
			       "",
			       0,1
			   )
		 )
	    {

	    case 0:
	      break;
	    case 1:
	      return KEDIT_USER_CANCEL;
	      break;
	    }

	}

        break;

	case 1: // No

	  break;
	case 2: // cancel
	  return KEDIT_USER_CANCEL;
	  break;

	}
    }

    QString d;

    if ( !filename.isEmpty() )
      d = QFileInfo( filename ).dirPath();   /* [2026-08-31] sprintf 拷贝改赋值：路径含 % 即格式串 UB、含中文按字节升位乱码 */
    else
      d = QDir::currentDirPath();             /* [2026-08-31] 同上 */

    fname = KFileDialog::getOpenFileName(d.data(),"*");

    if (fname.isEmpty()) {
      return KEDIT_USER_CANCEL;
    }


    int result2 =  loadFile(fname, mode);

    if ( result2 == KEDIT_OK )
      toggleModified(FALSE);

    return result2;
	

}

int KEdit::newFile(){

  int result;

    if( isModified() ) {
      switch( QMessageBox::warning(
			 parent,
			 klocale->translate("Warning:"), 	
			 klocale->translate("The current Document has been modified.\n"\
					    "Would you like to save it?"),
			 klocale->translate("Yes"),
			 klocale->translate("No"),
			 klocale->translate("Cancel"),
                                  0, 2 )
	      )
	{
	
	case 0: // Yes or Enter

	  result = doSave();

	  if ( result == KEDIT_USER_CANCEL)
	    return KEDIT_USER_CANCEL;

	  if (result != KEDIT_OK){

	    switch(QMessageBox::warning(parent,
			   klocale->translate("Sorry:"),
			   klocale->translate("Could not save the document.\n"\
                                              "Create a new document anyways?"),
			   klocale->translate("Yes"),
                           klocale->translate("No"),
			       "",
			       0,1
				      )){

	  case 0:
	    break;
	  case 1:
	    return KEDIT_USER_CANCEL;
	    break;
	  }

	}

        break;

      case 1: // No

        break;
      case 2: // cancel
	 return KEDIT_USER_CANCEL;
	 break;

      }
    }


    this->clear();
    toggleModified(FALSE);

    setFocus();

    filename = klocale->translate("Untitled");

    computePosition();
    emit(fileChanged());

    return KEDIT_OK;


}



void KEdit::computePosition(){

  int line, col, coltemp;

  getCursorPosition(&line,&col);
  QString linetext = textLine(line);

  // O.K here is the deal: The function getCursorPositoin returns the character
  // position of the cursor, not the screenposition. I.e,. assume the line
  // consists of ab\tc then the character c will be on the screen on position 8
  // whereas getCursorPosition will return 3 if the cursors is on the character c.
  // Therefore we need to compute the screen position from the character position.
  // That's what all the following trouble is all about:

  coltemp  = 	col;
  int pos  = 	0;
  int find = 	0;
  int mem  = 	0;
  bool found_one = false;

  // if you understand the following algorithm you are worthy to look at the
  // kedit+ sources -- if not, go away ;-)

  while(find >=0 && find <= coltemp- 1 ){
    find = linetext.find('\t', find, TRUE );
    if( find >=0 && find <= coltemp - 1 ){
      found_one = true;
      pos = pos + find - mem;
      pos = pos + 8  - pos % 8;
      mem = find;
      find ++;
    }
  }

  pos = pos + coltemp - mem ;  // add the number of characters behind the
                               // last tab on the line.

  if (found_one){	
    pos = pos - 1;
  }

  line_pos = line;
  col_pos = pos;

}


void KEdit::keyPressEvent ( QKeyEvent *e){


  if ((e->state() & ControlButton ) && (e->key() == Key_K) ){

    int line = 0;
    int col  = 0;
    QString killstring;

    if(!killing){
      killbufferstring = "";
      killtrue = false;
      lastwasanewline = false;
    }

    getCursorPosition(&line,&col);
    killstring = textLine(line);
    killstring = killstring.mid(col,killstring.length());


    if(!killbufferstring.isEmpty() && !killtrue && !lastwasanewline){
      killbufferstring += "\n";
    }

    if( (killstring.length() == 0) && !killtrue){
      killbufferstring += "\n";
      lastwasanewline = true;
    }

    if(killstring.length() > 0){

      killbufferstring += killstring;
      lastwasanewline = false;
      killtrue = true;

    }else{

      lastwasanewline = false;
      killtrue = !killtrue;

    }

    killing = true;

    QMultiLineEdit::keyPressEvent(e);
    setModified();
    emit CursorPositionChanged();
    return;
  }

  if ((e->state() & ControlButton ) && (e->key() == Key_Y) ){

    int line = 0;
    int col  = 0;

    getCursorPosition(&line,&col);

    if(!killtrue)
      killbufferstring += '\n';

    insertAt(killbufferstring,line,col);

    killing = false;
    setModified();
    emit CursorPositionChanged();
    return;
  }

  killing = false;

  if (e->key() == Key_Insert){
    this->setOverwriteMode(!this->isOverwriteMode());
    emit toggle_overwrite_signal();
    return;
  }

  if( fill_column_value > 20 ){

    if ((e->state() & ControlButton ) && (e->key() == Key_J) ){
	deselect(); //Matthias
	int templine,tempcol;
	getCursorPosition(&templine,&tempcol);	
	setAutoUpdate(false);
	int upperbound;

	bool did_format = format2(par,upperbound);

	if(!did_format)
	  return;

	int num_of_rows = 0;
	QString newpar;

	int cursorline = upperbound; //Matthias
	int cursorcol = 0; //Matthias
	bool cursor_found = false; //Matthias
	for( int k = 0; k < (int)par.count(); k++){
	  QString tmp = par.at(k); //Matthias
	  { //Matthias
	    int f = tmp.find((char)1);
	    if (f>-1){
	      cursor_found = true;
	      cursorcol = f;
	      tmp.remove(f,1);
	    }
	  }
	  newpar += tmp; //Matthias
	  if (!cursor_found) cursorline++; //Matthias
	  if(k != (int)par.count() -1 )
	    newpar += '\n';
	}
	insertLine(newpar,upperbound);
	//printf("%s\n",newpar.data());
	newpar = "";
	num_of_rows = par.count();
	par.clear();

	setAutoUpdate(true);

	// setCursorPosition(templine,tempcol); Matthias: do the next line instead
	setCursorPosition(cursorline, cursorcol); //Matthias

#if QT_VERSION < 142
	repaint();
#else
	if (!repaintTimer->isActive())
	    repaintTimer->start(0,TRUE);
#endif

	computePosition();
	setModified();
	emit CursorPositionChanged();

	return;
    }
  }


  if(fill_column_is_set && word_wrap_is_set ){

    // word break algorithm
    if(isprint(e->ascii()) || e->key() == Key_Tab || e->key() == Key_Return ||
       e->key() == Key_Enter){

	if (e->key() == Key_Return || e->key() == Key_Enter){
	  mynewLine();
	}
	else{
	  if (e->key() == Key_Tab){
	    if (isReadOnly())
	      return;
	    QMultiLineEdit::insert( TQString(QChar('\t')) );
	  }
	  else{
	    QMultiLineEdit::keyPressEvent(e);
	  }
	}

	int templine,tempcol;
	getCursorPosition(&templine,&tempcol);

	//	printf("GETCURSOR %d %d\n",templine,tempcol);
	
	computePosition();
	//	printf("LINEPOS %d\n",col_pos);
	setAutoUpdate(false);
	
	bool did_break = format(par);
	int num_of_rows = 0;

	if(did_break){

	  QString newpar;

	  int cursorline = templine; //Matthias
	  int cursorcol = 0; //Matthias
	  bool cursor_found = false; //Matthias
	  for( int k = 0; k < (int)par.count(); k++){
	    QString tmp = par.at(k); //Matthias
	    { //Matthias
	      int f = tmp.find((char)1);
	      if (f>-1){
		cursor_found = true;
		cursorcol = f;
		tmp.remove(f,1);
	      }
	    }
	    newpar += tmp; //Matthias
	    if (!cursor_found) cursorline++; //Matthias
	    if(k != (int)par.count() -1 )
	      newpar += '\n';
	  }
	  insertLine(newpar,templine);
	  //printf("%s\n",newpar.data());
	  newpar = "";
	  num_of_rows = par.count();
	  par.clear();

	  /*
	    Matthias: no longer necessary
	  if(col_pos +1 > fill_column_value){
	    setCursorPosition(templine+1,cursor_offset);
	    //	    printf("SETCURSOR1 %d %d\n",templine +1,cursor_offset);
	  }
	  else{
	      setCursorPosition(templine,tempcol);
	    //	    printf("SETCURSOR2 %d %d\n",templine ,tempcol);

	  }
	  */
	  // do this instead:
	  setCursorPosition(cursorline, cursorcol); //Matthias
	}

	setAutoUpdate(true);

	// Let's try to reduce flicker by updating only what we need to update
	// printf("NUMOFROWS %d\n",num_of_rows);

	if(did_break){
#if QT_VERSION < 142
 	  int y1  = -1;
 	  int y2  = -1;

 	  rowYPos(templine,&y1);
 	  rowYPos(templine + num_of_rows ,&y2);

 	  if(y1 == -1)
 	    y1 = 0;
 	  //	  if(y2 == -1)
	  y2 = this->height();

 	  repaint(0,y1,this->width(),y2);
#else
	if (!repaintTimer->isActive())
	    repaintTimer->start(0,TRUE);
#endif		
	}
	computePosition();
	setModified();
	emit CursorPositionChanged();
	return;
    }

    QMultiLineEdit::keyPressEvent(e);
    computePosition();
    emit CursorPositionChanged();
    return;

  } // end do_wordbreak && fillcolumn_set


  // fillcolumn but no wordbreak

  if (fill_column_is_set){

    if (e->key() == Key_Tab){
      if (isReadOnly())
	return;
      QMultiLineEdit::insert( TQString(QChar('\t')) );
      emit CursorPositionChanged();
      return;
    }

    if(e->key() == Key_Return || e->key() == Key_Enter){

      mynewLine();
      emit CursorPositionChanged();
      return;

    }

    if(isprint(e->ascii())){

      if( col_pos >= fill_column_value ){
	  mynewLine();
      }

    }

    QMultiLineEdit::keyPressEvent(e);
    emit CursorPositionChanged();
    return;

  }

  // default action
  if(e->key() == Key_Return || e->key() == Key_Enter){

    mynewLine();
    emit CursorPositionChanged();
    return;

  }

  if (e->key() == Key_Tab){
    if (isReadOnly())
      return;
    QMultiLineEdit::insert( TQString(QChar('\t')) );
    emit CursorPositionChanged();
    return;
  }

  QMultiLineEdit::keyPressEvent(e);
  emit CursorPositionChanged();

}


bool KEdit::format(QStrList& par){

  QString mstring;
  QString pstring;

  int space_pos;
  int right; /* char to right of space */

  int templine,tempcol;

  getCursorPosition(&templine,&tempcol);
  mstring = textLine(templine);

  /*  if((int)mstring.length() <= fill_column_value)
    return false;*/

  int l = 0;
  int k = 0;

  /* ┌─ [KDE1 Revival 2026-12] 逐「字符」而不是逐「字节」扫描（本函数与下方 format2() 全部
  // │        xxx.data()[k] 的取字符点一并改为 xxx.at(k)）
  // │  What : 折行时按 TQString 的码元下标取字符比较制表符/空格
  // │  Why  : TQt3 的 TQString::data() 返回的是 UTF-8 字节串（经 codecForCStrings），而 length()
  // │        是 UTF-16 码元数——原写法 data()[k] 取的是第 k 个字节：一个汉字占 3 字节，
  // │        「中文 abc 中文」length() 为 9、data() 却有 17 字节，循环只扫到前 9 个字节，
  // │        第二个空格根本扫不到；l 也按字节累加，列数被高估近三倍。结果是中文段落一过
  // │        二十来个字就被判定超列、在错误的更早位置折断，或该折的长行找不到断点。
  // │        at(k) 返回第 k 个 TQChar，与 length()/left()/mid() 同一口径，断点落在字符边界
  // │  When : 开启填充列时每敲一个可打印字符之后（keyPressEvent → format）
  // └──────────────────────────────────────────────────────────────────── */
  for( k = 0, l = 0; k < (int) mstring.length() && l <= fill_column_value; k++){

    if(mstring.at(k) == '\t')
      l +=8 - l%8;
    else
      l ++;

  }

  if( l <= fill_column_value)
    return false;

  // ########################## TODO consider a autoupdate(false) aroudn getpar #####
  getpar(templine,par);
  // ########################## TODO consider a autoupdate(false) aroudn getpar #####

  /*
    printf("\n");
    for ( int i = 0 ; i < (int)par.count() ; i ++){
       printf("%s\n",par.at(i));
    }
    printf("\n");
    */

  for ( int i = 0 ; i < (int)par.count() ; i ++){
    //    printf("par.count %d line %d\n",par.count(),i);
    k = 0;
    l = 0;
    int last_ok = 0;
    pstring = par.at(i);

    /*    if((int)pstring.length() <= fill_column_value)
      break;*/
    space_pos = -1; //Matthias
    for( k = 0, l = 0; k < (int) pstring.length() /* && l <= fill_column_value */; k++){//Matthias: commented out

      if(pstring.at(k) == '\t')
        l +=8 - l%8;
      else
	l ++;

      if ((!space_pos||l<=fill_column_value) &&
	  (pstring.at(k)==' '||pstring.at(k)=='\t')) //Matthias
	space_pos = k;

      if( l <= fill_column_value )
	last_ok = k;
    }

    if( l <= fill_column_value)
      break;

    //mstring = pstring.left( k ); //Matthias no longer needed
    //space_pos = mstring.findRev( " ", -1, TRUE );//Matthias no longer needed
//     if(space_pos == -1) // well let try to find a TAB then ..//Matthias no longer needed
//           space_pos = mstring.findRev( "\t", -1, TRUE );//Matthias no longer needed

    right = col_pos - space_pos - 1;

    if( space_pos == -1 ){
      /* Matthias: commented it out. Was broken, unfortunately

      // no space to be found on line, just break, what else could we do?
      par.remove(i);
      par.insert(i,pstring.left(last_ok+1));

      if(i < (int)par.count() - 1){
	QString temp1 = par.at(i+1);
	QString temp2;
	if(autoIndentMode){
	  temp1 = temp1.mid(prefixString(temp1).length(),temp1.length());
	}
	temp2 = pstring.mid(last_ok +1,pstring.length()) + (QString) " " + temp1;
	temp1 = temp2;
	if(autoIndentMode)
	  temp1 = prefixString(pstring) + temp1;
	par.remove(i+1);
	par.insert(i+1,temp1);
      }
      else{
	if(autoIndentMode)
	  par.append(prefixString(pstring) + pstring.mid(last_ok + 1,pstring.length()));
	else
	  par.append(pstring.mid(last_ok +1,pstring.length()));
      }
      if(i==0){
	cursor_offset = pstring.length() - last_ok -1;
	if(autoIndentMode)
	  cursor_offset += prefixString(pstring).length();
	//printf("CURSOROFFSET1 %d\n",cursor_offset);
      }
      */
    }
    else{

      par.remove(i);
      par.insert(i,pstring.left(space_pos));


      if(i < (int)par.count() - 1){
	QString temp1 = par.at(i+1);
	QString temp2;
	if(autoIndentMode){
	  temp1 = temp1.mid(prefixString(temp1).length(),temp1.length());
	}
	temp2 = pstring.mid(space_pos +1,pstring.length()) + (QString) " " + temp1;
	temp1 = temp2;
	if(autoIndentMode)
	  temp1 = prefixString(pstring) + temp1;
	par.remove(i+1);
	par.insert(i+1,temp1);
      }
      else{
	if(autoIndentMode)
	  par.append(prefixString(pstring) + pstring.mid(space_pos + 1,pstring.length()));
	else
	  par.append(pstring.mid(space_pos+1,pstring.length()));
      }
      if(i==0){
	cursor_offset = pstring.length() - space_pos -1;
	if(autoIndentMode)
	  cursor_offset += prefixString(pstring).length();
	//	printf("CURSOROFFSET2 %d\n",cursor_offset);
      }
    }

  }

  return true;

}


void KEdit::getpar(int line,QStrList& par){


  int templine,tempcol; //Matthias
  getCursorPosition(&templine,&tempcol);//Matthias

  QString linestr;
  par.clear();
  int num = numLines();
  for(int i = line ; i < num ; i++){
    linestr = textLine(line);
    if (i == templine){
      // Matthias
      // cursor is in this line. At least it was. Insert mark.
      linestr.insert(tempcol, (char)1);
    }
    if(linestr.isEmpty())
      break;
    par.append(linestr);
    removeLine(line);
  }

}


bool KEdit::format2(QStrList& par, int& upperbound){

  QString mstring;
  QString pstring;
  QString prefix;
  int right, space_pos;
  int i;
  int fill_column = fill_column_value;

  int templine,tempcol;
  getCursorPosition(&templine,&tempcol);

  // ########################## TODO consider a autoupdate(false) around getpar #####
  getpar2(templine,par,upperbound,prefix);
  // ########################## TODO consider a autoupdate(false) around getpar #####

  int k = 0;
  int l = 0;
  int last_ok = 0;

  for( k = 0, l = 0; k < (int) prefix.length(); k++){

    if(prefix.at(k) == '\t')
      l +=8 - l%8;
    else
      l ++;
  }

  fill_column_value = fill_column_value - l;

  // safety net --
  if(fill_column_value < 10 )
    fill_column_value = 10;

  if(par.count() == 0 ){
    fill_column_value = fill_column;
    return false;
  }

  /*
   printf("PASS 1\n");	
   for ( int i = 0 ; i < (int)par.count() ; i ++){
     printf("%s\n",par.at(i));
   }
   printf("\n");
   */
   // first pass: break overfull lines

  for (i = 0 ; i < (int)par.count() ; i ++){
    //    printf("par.count %d line %d\n",par.count(),i);
    k = 0;
    l = 0;
    last_ok = 0;
    pstring = par.at(i);

    space_pos = -1; //Matthias
    for( k = 0, l = 0; k < (int) pstring.length() /* && l <= fill_column_value */; k++){ //Matthias: commented out

      if(pstring.at(k) == '\t')
        l +=8 - l%8;
      else
	l ++;

      if ((!space_pos||l<=fill_column_value) &&
	  (pstring.at(k)==' '||pstring.at(k)=='\t')) //Matthias
	space_pos = k;

      if( l <= fill_column_value )
	last_ok = k;
    }

    if( l <= fill_column_value)
      continue;

//     mstring = pstring.left( k );
//     space_pos = mstring.findRev( " ", -1, TRUE ); // Matthias: no longer needed
//     if(space_pos == -1) // well let try to find a TAB then ..// Matthias: no longer needed
//           space_pos = mstring.findRev( "\t", -1, TRUE );// Matthias: no longer needed

    right = col_pos - space_pos - 1;

    if( space_pos == -1 ){
      /* Matthias: commented it out. Was broken, unfortunately
      // no space to be found on line, just break, what else could we do?
      par.remove(i);
      par.insert(i,pstring.left(last_ok+1));

      if(i < (int)par.count() - 1){
	QString temp1 = par.at(i+1);
	QString temp2;
	if(autoIndentMode){
	  temp1 = temp1.mid(prefixString(temp1).length(),temp1.length());
	}
	temp2 = pstring.mid(last_ok +1,pstring.length()) + (QString) " " + temp1;
	temp1 = temp2;
	if(autoIndentMode)
	  temp1 = prefixString(pstring) + temp1;
	par.remove(i+1);
	par.insert(i+1,temp1);

      }
      else{
	if(autoIndentMode)
	  par.append(prefixString(pstring) + pstring.mid(last_ok + 1,pstring.length()));
	else
	  par.append(pstring.mid(last_ok +1,pstring.length()));
      }
      if(i==0){
	cursor_offset = pstring.length() - last_ok -1;
	if(autoIndentMode)
	  cursor_offset += prefixString(pstring).length();
	//printf("CURSOROFFSET1 %d\n",cursor_offset);
      }

      */
    }
    else{

      par.remove(i);
      par.insert(i,pstring.left(space_pos));

      if(i < (int)par.count() - 1){
	QString temp1 = par.at(i+1);
	QString temp2;
	if(autoIndentMode){
	  temp1 = temp1.mid(prefixString(temp1).length(),temp1.length());
	}
	temp2 = pstring.mid(space_pos +1,pstring.length()) + (QString) " " + temp1;
	temp1 = temp2;
	if(autoIndentMode)
	  temp1 = prefixString(pstring) + temp1;
	par.remove(i+1);
	par.insert(i+1,temp1);
      }
      else{
	if(autoIndentMode)
	  par.append(prefixString(pstring) + pstring.mid(space_pos + 1,pstring.length()));
	else
	  par.append(pstring.mid(space_pos+1,pstring.length()));
      }
      if(i==0){
	cursor_offset = pstring.length() - space_pos -1;
	if(autoIndentMode)
	  cursor_offset += prefixString(pstring).length();
	//	printf("CURSOROFFSET2 %d\n",cursor_offset);
      }
    }

  }

  // Second Pass let's see whether we can fill each line more
  /*
   printf("PASS 2\n");	
   for ( int i = 0 ; i < (int)par.count() ; i ++){
     printf("%s\n",par.at(i));
   }
   printf("\n");
   */
  for (i = 0 ; i < (int)par.count() - 1 ; i ++){
    //    printf("par.count %d line %d\n",par.count(),i);
    int k = 0;
    int l = 0;
    int last_ok = 0;
    int free = 0;
    pstring = par.at(i);

    // printf("LENGTH of line %d = %d\n",i,pstring.length());

    for( k = 0, l = 0; k < (int) pstring.length() && l <= fill_column_value; k++){

      if(pstring.at(k) == '\t')
        l +=8 - l%8;
      else
	l ++;

      if( l <= fill_column_value )
	last_ok = k;
    }

    if( l >= fill_column_value) // line is full go on to next line
      continue;

    free = fill_column_value - l -1; // -1 for the extra space we need to insert
    //    printf("free %d\n",free);

    mstring = par.at(i+1);

    for( k = 0, l = 0; k < (int) mstring.length() && l <= fill_column_value; k++){

      if(mstring.at(k) == '\t')
        l +=8 - l%8;
      else
	l ++;

      if( l <= free )
	last_ok = k;
    }

    if( (int) l <= free){

      pstring = pstring + QString(" ") + mstring;
      par.remove(i);
      par.insert(i,pstring);
      par.remove(i+1);
      i --; // check again whether line i is full now

    }
    else{

      space_pos = mstring.findRev( " ", QMIN(free,last_ok), TRUE );
      if(space_pos == -1) // well let's try to find a TAB then ..
	space_pos = mstring.findRev( "\t", QMIN(free,last_ok), TRUE );

      if(space_pos == -1)
	continue; // can't find a word to add to the previous line

      pstring = pstring + QString(" ") + mstring.left(space_pos );
      //printf("adding: %s %d\n",mstring.left(space_pos).data(),space_pos);
      par.remove(i);
      par.insert(i,pstring);
      mstring = mstring.mid(space_pos + 1,mstring.length());
      par.remove(i+1);
      par.insert(i+1,mstring);
    }

  }

  /*   printf("PASS 3\n");	
   for ( int i = 0 ; i < (int)par.count() ; i ++){
     printf("%s\n",par.at(i));
   }
   printf("\n");
   */
   QString prerun;
   for (i = 0 ; i < (int)par.count() ; i ++){
     prerun = prefix + (QString) par.at(i);
     par.remove(i);
     par.insert(i,prerun);
   }
   /*
   printf("PASS 4\n");	
   for ( int i = 0 ; i < (int)par.count() ; i ++){
     printf("%s\n",par.at(i));
   }
   printf("\n");
   */
   fill_column_value = fill_column;
   return true;

}


void KEdit::getpar2(int line,QStrList& par,int& upperbound,QString& prefix){

  int templine,tempcol; //Matthias
  getCursorPosition(&templine,&tempcol);//Matthias

  QString linestr;
  QString string, string2;
  bool foundone = false;

  int line2;
  line2 = line;

  string  = textLine(line2);
  string = string.stripWhiteSpace();

  if(string.isEmpty()){
    upperbound = 0;
    par.clear();
    return;
  }	


  while(line2 >= 0){
    string  = textLine(line2);
    string2 = string.stripWhiteSpace();

    if(string2.isEmpty()){
      foundone = true;
      break;
    }

    line2 --;
  }

  if(foundone)
    line2 ++;

  if(line2 < 0)
    line2 = 0;

  upperbound = line2;

  par.clear();

  prefix = prefixString(textLine(line2));

  int num = numLines();
  for(int i = line2 ; i < num ; i++){
    linestr = textLine(line2);
    if (i == templine){
      // Matthias
      // cursor is in this line. At least it was. Insert mark.
      linestr.insert(tempcol, (char)1);
    }

    if((linestr.stripWhiteSpace()).isEmpty())
      break;
    if(reduce_white_on_justify){
      linestr = linestr.stripWhiteSpace();
    }
    par.append(linestr);
    removeLine(line2);
  }

}

void KEdit::mynewLine(){


  if (isReadOnly())
    return;

  setModified();

  if(!autoIndentMode){ // if not indent mode
    newLine();
    return;
  }

  int line,col, line2;
  bool found_one = false;

  getCursorPosition(&line,&col);
  line2 = line;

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
    newLine();
    insertAt(string.data(),line2 + 1,0);
  }
  else{
    newLine();
  }
}

void KEdit::setAutoIndentMode(bool mode){

  autoIndentMode = mode;

}


QString KEdit::prefixString(QString string){

  // This routine return the whitespace before the first non white space
  // character in string. This is  used in mynewLine() for indent mode.
  // It is assumed that string contains at least one non whitespace character
  // ie \n \r \t \v \f and space

  //  printf(":%s\n",string.data());

  /* ┌─ [KDE1 Revival 2026-12] 直接在 TQString 上按字符找前导空白
  // │  What : 返回 string 开头连续空白字符组成的串
  // │  Why  : 原实现 malloc 后 strncpy(buffer, string.data(), size - 1) 再逐字节 isspace()：
  // │        ① TQt3 的 data() 是 UTF-8 字节串，中文的字节（负的 char）被喂给 isspace 是未定义行为；
  // │        ② size 为 1 时 strncpy 拷 0 个字节，buffer[0] 从未初始化就被 isspace 读取，
  // │           结果随堆里残留而变——仅含光标标记的那一行（"\x01"）就会走到这里；
  // │        ③ size 为 0 时 size - 1 变成 SIZE_MAX，strncpy 会一直写到崩溃（调用方保证非空，但防线不该靠约定）
  // │  How  : 伪代码：从下标 0 起逐字符取，遇到第一个非空白即停 → 返回 left(停点)；
  // │        空串自然得到空串。isSpace() 与 TQString::stripWhiteSpace() 用的是同一套判定，
  // │        自动缩进取的前缀与 stripWhiteSpace 去掉的部分严格互补
  // └──────────────────────────────────────────────────────────────────── */
  int size = string.length();
  int i;
  for (i = 0; i < size; i++){
    if(!string.at(i).isSpace())
      break;
  }

  //  printf(":%s:\n",returnstring.data());
  return string.left(i);

}

// ┌─ [KDE1 Revival 2026] 滚轮接管（问题4 根治之一）
// │  What : 滚轮事件自行处理——按行滚动 + 内容区同步全量重绘
// │  Why  : TQTextEdit(QScrollView) 滚动后的暴露带增量重绘在长文档下
// │        不完整（沙箱实测：滚 3 格内容剩一半、11 格全空），滚动本身
// │        正常但新暴露的带不重绘。全量同步重绘一次到位，1999 年规模
// │        的文档毫无性能压力，且彻底规避增量机制
// │  Who  : KEdit（kdeutils 副本；kdelibs/kdeui 的 KEdit 无滚轮路径需求）
// │  When : 收到滚轮事件（Button4/5）
// │  How  : delta/120 格数 ×3 行 × 行高 → scrollBy 像素滚动 →
// │        viewport()->repaint() 全量重绘 → accept
// └───────────────────────────────────────────────────────────────────
void KEdit::wheelEvent( TQWheelEvent * e )
{
    int notches = -( e->delta() / 120 );
    if ( notches == 0 )
	notches = ( e->delta() < 0 ) ? 1 : -1;
    int pixels = notches * 3 * fontMetrics().lineSpacing();
    scrollBy( 0, pixels );
    if ( viewport() )
	viewport()->repaint();
    e->accept();
}

void KEdit::mousePressEvent (QMouseEvent* e){
  if ( e->button() == ScrollUpButton ) {
      verticalScrollBar()->setValue(verticalScrollBar()->value() - fontMetrics().lineSpacing()  /* TQt3 迁移 */);
      return;
  }
  if ( e->button() == ScrollDownButton ) {
      verticalScrollBar()->setValue(verticalScrollBar()->value() + fontMetrics().lineSpacing()  /* TQt3 迁移 */);
      return;
  }


  QMultiLineEdit::mousePressEvent(e);
  emit CursorPositionChanged();

}

void KEdit::mouseMoveEvent (QMouseEvent* e){

  QMultiLineEdit::mouseMoveEvent(e);
  emit CursorPositionChanged();


}


void KEdit::installRBPopup(QPopupMenu* p){

  rb_popup = p;

}

void KEdit::mouseReleaseEvent (QMouseEvent* e){


  QMultiLineEdit::mouseReleaseEvent(e);
  emit CursorPositionChanged();

}


int KEdit::saveFile(){

    struct stat st;
    int stat_ok = -1;
    bool exists_already;

    if(!modified) {
      emit saving();
      mykapp->processEvents();
      return KEDIT_OK;
    }

    QFile probe(filename);
    QString backup_filename;
    exists_already = probe.exists();

    if(exists_already){
      stat_ok = stat(filename.data(), &st);
      if(make_backup_copies){
        backup_filename = filename;
        backup_filename += '~';

        rename(filename.data(),backup_filename.data());
      }
    }

    /* ┌─ [KDE1 Revival 2026-12] 改经 KSaveFile 保存：先写同目录的临时文件，写全了再改名覆盖
    // │  What : 目标文件的权限位先交给 KSaveFile（原来成功之后才 chmod），打开交给 KSaveFile::open()
    // │  Why  : 原来 open(IO_Truncate) 一上来就把文件截成 0 字节：不设备份时写到一半失败，用户手里只剩残缺的
    // │        前半截。改名到位之前任何一步失败，目标文件都是原封不动的；备份文件的制作与还原逻辑不变
    // │        （不适合改名的文件与建不了临时文件的目录，KSaveFile 内部退回直接写，见 ksavefile.cpp）
    // │  Who  : KEdit::saveFile
    // │  When : 每次保存
    // │  How  : 伪代码：目标存在且 stat 成功 → setMode(它的权限位) → open() 失败 → 还原备份、告警、返回错误 */
    KSaveFile savefile(filename);
    if(exists_already && stat_ok == 0)
      savefile.setMode(st.st_mode);// preseve filepermissions
    QFile *fp = savefile.open();
    if( !fp ) {
      if(make_backup_copies)
        rename(backup_filename.data(),filename.data());
      QMessageBox::warning(
			   parent,
			   klocale->translate("Sorry"),
			   klocale->translate("Could not save the document\n"),
			   klocale->translate("OK"),
			   "",
			   "",
			   0,0
			   );
      return KEDIT_OS_ERROR;
    }

    emit saving();
    mykapp->processEvents();

    QTextStream t(fp);

    int line_count = numLines();

    for(int i = 0 ; i < line_count ; i++){
	t << textLine(i) << '\n';
    }

    /* [KDE1 Revival 2026-12] 写完核对结果：磁盘满、配额用尽时文件只写了一半，原来照样返回「已保存」
     *   并清掉已修改标记，用户关窗后内容就丢了。出错时保留已修改标记、把备份换回来、返回错误。
     *   finalize() 关闭文件、核对 I/O 状态、再改名到位，任一步失败都算没保存 */
    if(!savefile.finalize()) {
      if(make_backup_copies && exists_already)
        rename(backup_filename.data(), filename.data());
      return KEDIT_OS_ERROR;
    }
    modified = FALSE;

    return KEDIT_OK;

}

void KEdit::setFileName(char* name){

  filename = name;

}

void KEdit::saveasfile(char* name){

  QString filenamebackup;
  filenamebackup = filename;
  filename = name;
  saveFile();
  filename = filenamebackup;

}



int KEdit::saveAs(){


  QFileInfo info;
  QString tmpfilename;
  QString tmpfilename2;
  QString d;

  int result;


try_again:


    if ( !filename.isEmpty() )
      d = QFileInfo( filename ).dirPath();   /* [2026-08-31] sprintf 拷贝改赋值：路径含 % 即格式串 UB、含中文按字节升位乱码 */
    else
      d = QDir::currentDirPath();             /* [2026-08-31] 同上 */

    tmpfilename2 = KFileDialog::getSaveFileName(d.data(),"*");

    if (tmpfilename2.isEmpty()) {
      return KEDIT_USER_CANCEL;
    }

  info.setFile(tmpfilename2.data());

  if(info.exists()){

    switch( QMessageBox::warning(
			   parent,
			   klocale->translate("Warning:"), 	
			   klocale->translate("A Document with this Name exists already\n"\
						     "Do you want to overwrite it ?"),
                           klocale->translate("Yes"),
			   klocale->translate("No"),
				  "",
                                  1, 1 )
	    ){
    case 0: // Yes or Enter
        // try again
        break;
    case 1: // No or Escape
        goto try_again;
        break;
    }
  }


  tmpfilename = filename;

  filename = tmpfilename2;

  // we need this for saveFile();
  modified = TRUE;

  result =  saveFile();

  if( result != KEDIT_OK)
    filename = tmpfilename; // revert filename

  return result;

}



int KEdit::doSave()
{


  int result = 0;

    if(filename == klocale->translate("Untitled")) {
      result = saveAs();

      if(result == KEDIT_OK)
	setCaption(filename);

      return result;
    }

    QFileInfo info(filename);

    if(info.exists() && !info.isWritable()){

      QMessageBox::warning(
			   parent,
			   klocale->translate("Sorry:"),
			   klocale->translate("You do not have write permission "\
					      "to this file.\n"),
			   klocale->translate("OK"),
			   "",
			   "",
			   0,0
			   );

      return KEDIT_NOPERMISSIONS;
    }


    result =  saveFile();
    return result;

}

int KEdit::doSave( const char *_name ){

    QString temp  = filename;
    filename =  _name;

    int result = saveFile();

    filename = temp;
    return result;
}


void KEdit::setName( const char *_name ){

    filename = _name;
}


QString KEdit::getName(){

    return filename;
}


void KEdit::saveBackupCopy(bool par){

  make_backup_copies = par;

}
void KEdit::selectFont(){

  QFont font = this->font();
  KFontDialog::getFont(font);
  this->setFont(font);

}

void KEdit::setModified(){

  modified = TRUE;


}

void KEdit::toggleModified( bool _mod ){

    modified = _mod;
}



bool KEdit::isModified(){

    return modified;
}



void KEdit::setContextSens(){

}


bool KEdit::eventFilter(QObject *o, QEvent *ev){

  static QPoint tmp_point;

  (void) o;

  if (ev->type() == Event_Paint)
	{
	if (srchdialog)
		if (srchdialog->isVisible())
			srchdialog->raise();

	if (replace_dialog)
		if (replace_dialog->isVisible())
			replace_dialog->raise();
	}



  /* [KDE1 Revival 2026] eventFilter chains to base: TQScrollView::eventFilter
   * routes ALL viewport events (paint/mouse/wheel); returning FALSE here
   * silently dropped them - blank body after load, wheel erasure, dead
   * mouse selection (harmless in Qt1 where QTableView had no such route). */
  if(ev->type() != Event_MouseButtonPress)
    return TQMultiLineEdit::eventFilter(o, ev);

  QMouseEvent *e = (QMouseEvent *)ev;

  if(e->button() != RightButton)
    return TQMultiLineEdit::eventFilter(o, ev);

  tmp_point = QCursor::pos();

  if(rb_popup)
    rb_popup->popup(tmp_point);

  return TRUE;

}


QString KEdit::markedText(){

  return QMultiLineEdit::markedText();

}

void KEdit::doGotoLine() {

  /* ┌─ [KDE1 Revival 2026-12] 「跳转到行」改为真正生效并核对行号边界
  // │  What : 以 exec() 等对话框结束，确认后把行号夹到 [1, 总行数] 再定位
  // │  Why  : ① 原写法 show() 之后立刻读 result()：TQt3 的 QDialog::show() 不阻塞，此刻结果恒为 0，
  // │           定位分支永远不执行——对话框能弹出、填完按「转到」却毫无反应；
  // │        ② 对话框的 KIntLineEdit 用 atoi 取值，空输入或 0 得到 0，减 1 成 -1；超出末行的
  // │           行号也不拦。把 -1 或超界段落号交给 TQTextEdit::setCursorPosition，光标段落指向
  // │           不存在的段落，后续按段落取文本/画光标的路径会解引用空指针
  // │        ② 对话框的 KIntLineEdit 用 atoi 取值，空输入或 0 得到 0，减 1 成 -1；超出末行的
  // │           行号也不拦。越界段落号会被 TQTextEdit::setCursorPosition 静默丢弃（查无此段落
  // │           即返回），光标原地不动——按了「转到」没反应。边界行为应是夹到首行/末行
  // │  When : 用户选菜单「跳转到行…」
  // │  How  : 伪代码：
  //           对话框不存在则创建 → 弹出并阻塞等待（exec）
  //           结果非 Accepted → 返回
  //           行号 ← clamp(输入值, 1, numLines()) → 光标移到 行号-1 行第 0 列 → 回焦
  // └──────────────────────────────────────────────────────────────────── */
	if( !gotodialog )
		gotodialog = new KEdGotoLine( this, "gotodialog" );

	this->clearFocus();

	// this seems to be not necessary
	// gotodialog->setFocus();
	if( gotodialog->exec() != QDialog::Accepted )
		return;

	int line = gotodialog->getLineNumber();
	if ( line < 1 )
		line = 1;
	if ( line > numLines() )
		line = numLines();

	setCursorPosition( line - 1 , 0, FALSE );
	emit CursorPositionChanged();
	setFocus();
}

void  KEdit::setReduceWhiteOnJustify(bool reduce){

  reduce_white_on_justify = reduce;

}
