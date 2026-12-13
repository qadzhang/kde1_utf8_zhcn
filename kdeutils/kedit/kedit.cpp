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
#include <time.h>

#include <qfile.h>
#include <qstrlist.h>
#include <qpainter.h>
#include <qdir.h>
#include <qtabdlg.h>
#include <qstringlist.h>

#include "kedit.h"
#include "urldlg.h"
#include "filldlg.h"
#include "kcolordlg.h"
#include "mail.h"
#include "keditcl.h"
#include "kwm.h"

#include "kedit.moc"

#include <klocale.h>
#include <kstdaccel.h>
#include <kiconloader.h>
#include "version.h"

QList<TopLevel> TopLevel::windowList;

KApplication *mykapp;

/* [KDE1 Revival 2026-12] 命令模板分词函数的前置声明：定义在 print() 之前、首次使用在 mail() */
static QStringList kedit_split_command( const QString &cmd, const QStringList &subst );

int default_open = KEdit::OPEN_READWRITE;

TopLevel::TopLevel (QWidget *, const char *name)
    : KTopLevelWidget ( name)
{

  windowList.setAutoDelete( FALSE );
  setMinimumSize (100, 100);

  kfm = 0L;
  recent_files.setAutoDelete(TRUE);

  statusbar_timer = new QTimer(this);
  connect(statusbar_timer, SIGNAL(timeout()),this,SLOT(timer_slot()));

  connect(mykapp,SIGNAL(kdisplayPaletteChanged()),this,SLOT(set_colors()));

  setupMenuBar();
  setupToolBar();
  setupStatusBar();

  readSettings();

  recentpopup->clear();

  for ( int i =0 ; i < (int)recent_files.count(); i++){
    recentpopup->insertItem(recent_files.at(i));

  }

  setupEditWidget();
  set_colors();

  if ( hide_toolbar )	
    options->changeItem( i18n("Show &Tool Bar"), toolID );
  else
    options->changeItem( i18n("Hide &Tool Bar"), toolID );

  if ( hide_statusbar )
    options->changeItem( i18n("Show &Status Bar"), statusID );
  else
    options->changeItem( i18n("Hide &Status Bar"), statusID );

  //  setCaption("KEdit "KEDITVERSION);

  KDNDDropZone * dropZone = new KDNDDropZone( this , DndURL);
  connect( dropZone, SIGNAL( dropAction( KDNDDropZone *) ),
	   this, SLOT( slotDropEvent( KDNDDropZone *) ) );


  resize(editor_width,editor_height);

}


TopLevel::~TopLevel (){

  delete file;
  delete edit;
  delete options;
  delete recentpopup;
  delete toolbar;
}



void TopLevel::setupEditWidget(){


  eframe = new KEdit (mykapp,this, "eframe", i18n("Untitled"));

  connect(eframe, SIGNAL(CursorPositionChanged()),this,SLOT(statusbar_slot()));
  connect(eframe, SIGNAL(toggle_overwrite_signal()),this,SLOT(toggle_overwrite()));
  connect(eframe, SIGNAL(loading()),this,SLOT(loading_slot()));
  connect(eframe, SIGNAL(saving()),this,SLOT(saving_slot()));

  setView(eframe,FALSE);

  eframe->setFillColumnMode(fill_column_value,fill_column_is_set);
  eframe->setWordWrap(word_wrap_is_set);
  eframe->saveBackupCopy(backup_copies_is_set);
  eframe->setFont(generalFont);

  connect(eframe, SIGNAL(fileChanged()), SLOT(setFileCaption()));
  setSensitivity ();

  eframe->setFocus ();

  right_mouse_button = new QPopupMenu;

  right_mouse_button->insertItem (i18n("Open..."),
				  this, 	SLOT(file_open()));
  right_mouse_button->insertItem (i18n("Save"),
				  this, 	SLOT(file_save()));
  right_mouse_button->insertItem (i18n("Save as..."),
				  this, SLOT(file_save_as()));
  right_mouse_button->insertSeparator(-1);
  right_mouse_button->insertItem(i18n("Copy"),
				 this, SLOT(copy()));
  right_mouse_button->insertItem(i18n("Paste"),
				 this, SLOT(paste()));
  right_mouse_button->insertItem(i18n("Cut"),
				 this, SLOT(cut()));
  right_mouse_button->insertItem(i18n("Select All"),
				 this, SLOT(select_all()));
  right_mouse_button->insertSeparator(-1);
  right_mouse_button->insertItem(i18n("Font..."),
				 this,	SLOT(font()));

  eframe->installRBPopup(right_mouse_button);


}


void TopLevel::setupMenuBar(){

  KStdAccel keys(mykapp->getConfig());

  file = 	new QPopupMenu ();
  edit = 	new QPopupMenu ();
  help = 	new QPopupMenu ();
  options = 	new QPopupMenu ();
  colors =  	new QPopupMenu ();
  recentpopup = new QPopupMenu ();

  colors->insertItem(i18n("&Foreground Color"),
		     this, SLOT(set_foreground_color()));
  colors->insertItem(i18n("&Background Color"),
		     this, SLOT(set_background_color()));



	/*
  help->insertItem (i18n("&Help"),
		    this, 	SLOT(helpselected()));
  help->insertSeparator();
  help->insertItem (i18n("&About..."),
		    this, 	SLOT(about()));
		    */

   // DO NOT use keys.openNew() here until we have actual key
   // management in KDE. keys.openNew() currently evalutates to
   // CTRL N and that conflict with the emacs key bindings of
   // the text widget that we all rely on so much.
   // Bernd

   //  file->insertItem (i18n("Ne&w..."),
   //		    this, 	SLOT(file_new()), keys.openNew());

     file->insertItem (i18n("Ne&w..."),
		    this, 	SLOT(file_new()));


  file->insertItem (i18n("&Open..."),
		    this, 	SLOT(file_open()), keys.open());

  file->insertItem (i18n("Open Recen&t..."), recentpopup);
  connect( recentpopup, SIGNAL(activated(int)), SLOT(openRecent(int)) );

  file->insertSeparator (-1);

  file->insertItem (i18n("&Save"),
		    this, 	SLOT(file_save()), keys.save());
  file->insertItem (i18n("S&ave as..."),
		    this, 	SLOT(file_save_as()));
  file->insertItem (i18n("&Close"),
		    this,	SLOT(file_close()), keys.close());
  file->insertSeparator (-1);
  file->insertItem (i18n("Open &URL..."),
		    this,	SLOT(file_open_url()));
  file->insertItem (i18n("Save to U&RL..."),	
		    this,	SLOT(file_save_url()));
  file->insertSeparator (-1);

   // DO NOT use keys.print() here until we have actual key
   // management in KDE. keys.print() currently evalutates to
   // CTRL P and that conflict with the emacs key bindings of
   // the text widget that we all rely on so much.
   // Bernd
   //  file->insertItem (i18n("&Print..."),
   //		    this,	SLOT(print()), keys.print());

  file->insertItem (i18n("&Print..."),
		    this,	SLOT(print()));

  file->insertSeparator (-1);
  file->insertItem (i18n("&Mail..."),
		    this,	SLOT(mail()) );
  //  file->insertItem ("&Fancy Print...",this,SLOT(fancyprint()) );
  file->insertSeparator (-1);
  file->insertItem (i18n("New &Window"),
		    this,	SLOT(newTopLevel()) );
  file->insertSeparator (-1);
  file->insertItem (i18n("E&xit"),
		    this,	SLOT(quiteditor()), keys.quit());

  edit->insertItem(i18n("&Copy"),
		   this, 	SLOT(copy()));
  edit->insertItem(i18n("&Paste"),
		   this, 	SLOT(paste()));
  edit->insertItem(i18n("C&ut"),
		   this, 	SLOT(cut()));
  edit->insertItem(i18n("&Select All"),
		   this, 	SLOT(select_all()));
  edit->insertSeparator(-1);
  edit->insertItem(i18n("&Insert File"),
		   this, 	SLOT(insertFile()));
  edit->insertItem(i18n("Insert &Date"),
		   this, 	SLOT(insertDate()));
  edit->insertSeparator(-1);
  edit->insertItem(i18n("&Find..."),
		   this, 	SLOT(search()), keys.find());
  edit->insertItem(i18n("Find &Again"),
		   this, 	SLOT(search_again()));
  edit->insertItem(i18n("&Replace"),
		   this, 	SLOT(replace()), keys.replace());
  edit->insertItem(i18n("Spellcheck..."),
		   this, SLOT(spellcheck()));


  edit->insertSeparator(-1);
  edit->insertItem(i18n("&Goto Line..."),
		   this, SLOT(gotoLine()));

  options->setCheckable(TRUE);
  options->insertItem(i18n("&Font..."),
		      this,	SLOT(font()));
  options->insertItem(i18n("&Colors"), colors);
  options->insertSeparator(-1);
  // [KDE1 Revival 2026-12] 这个菜单项原来写死英文、没送交翻译，中文界面显示英文：
  // 改为经翻译目录交付（What：选项菜单的「拼写检查器」项；Why：界面全面中文化；
  // When：建菜单时取译文）
  options->insertItem(i18n("&Spellchecker..."),
		      this,  SLOT (spell_configure()));

  options->insertItem(i18n("KEdit &Options..."),
		      this, 	SLOT(fill_column_slot()));
  indentID = options->insertItem(i18n("Auto &Indent"),
				 this, SLOT(toggle_indent_mode()));
  options->insertSeparator(-1);
  toolID   = options->insertItem(i18n("&Tool Bar"),
				 this,SLOT(toggleToolBar()));
  statusID = options->insertItem(i18n("&Status Bar"),
				 this,SLOT(toggleStatusBar()));	
  options->insertSeparator(-1);
  options->insertItem(i18n("Save Options"),
		      this, 	SLOT(save_options()));

  menubar = new KMenuBar (this, "menubar");
  menubar->insertItem (i18n("&File"), file);
  menubar->insertItem (i18n("&Edit"), edit);
  menubar->insertItem (i18n("&Options"), options);
  menubar->insertSeparator(-1);

  QString about;
  about = kde_sprintf(i18n("KEdit %s\n\n"
                     "Copyright 1997-98\n"
                     "Bernd Johannes Wuebben\n"
                     "wuebben@kde.org"),
		KEDITVERSION);
  help = mykapp->getHelpMenu(TRUE, about);


  menubar->insertItem(i18n("&Help"), help);

  setMenu(menubar);


}


void TopLevel::setupToolBar(){


  toolbar = new KToolBar( this );

  KIconLoader *loader = kapp->getIconLoader();

  QPixmap pixmap;

  pixmap = loader->loadIcon("filenew2.xpm");
  toolbar->insertButton(pixmap, 0,
		      SIGNAL(clicked()), this,
		      SLOT(file_new()), TRUE, i18n("New Document"));


  pixmap = loader->loadIcon("fileopen.xpm");
  toolbar->insertButton(pixmap, 0,
		      SIGNAL(clicked()), this,
		      SLOT(file_open()), TRUE, i18n("Open Document"));

  pixmap = loader->loadIcon("filefloppy.xpm");
  toolbar->insertButton(pixmap, 0,
		      SIGNAL(clicked()), this,
		      SLOT(file_save()), TRUE, i18n("Save Document"));

  toolbar->insertSeparator();

  pixmap = loader->loadIcon("editcopy.xpm");
  toolbar->insertButton(pixmap, 0,
		      SIGNAL(clicked()), this,
		      SLOT(copy()), TRUE, i18n("Copy"));

  pixmap = loader->loadIcon("editpaste.xpm");
  toolbar->insertButton(pixmap, 0,
		      SIGNAL(clicked()), this,
		      SLOT(paste()), TRUE, i18n("Paste"));

  pixmap = loader->loadIcon("editcut.xpm");
  toolbar->insertButton(pixmap, 0,
		      SIGNAL(clicked()), this,
		      SLOT(cut()), TRUE, i18n("Cut"));

  toolbar->insertSeparator();


  pixmap = loader->loadIcon("fileprint.xpm");
  toolbar->insertButton(pixmap, 0,
		      SIGNAL(clicked()), this,
		      SLOT(print()), TRUE, i18n("Print Document"));

  pixmap = loader->loadIcon("send.xpm");
  toolbar->insertButton(pixmap, 0,
		      SIGNAL(clicked()), this,
		      SLOT(mail()), TRUE, i18n("Mail Document"));


  toolbar->insertSeparator();
  pixmap = loader->loadIcon("help.xpm");
  toolbar->insertButton(pixmap, 0,
		      SIGNAL(clicked()), this,
		      SLOT(helpselected()), TRUE, i18n("Help"));

  toolbar->setBarPos( KToolBar::Top );

  toolbar1 = addToolBar(toolbar);

  //  toolbar->show();

}

void TopLevel::setupStatusBar(){

    statusbar = new KStatusBar( this );
    /* [2026-08-31] 状态栏占位文本 i18n 化（首帧闪现英文原是硬编码） */
    statusbar->insertItem(i18n("Line:000000 Col: 000"), ID_LINE_COLUMN);
    /* [KDE1 Revival 2026-12] 插入/改写模式指示原来写死英文、没送交翻译（INS/OVR），中文界面
     * 显示英文缩写：改为经翻译目录交付。插入/改写这一格的宽度是 KStatusBar 在 insertItem 时
     * 按占位文本 "XXX" 量出来、之后 changeItem 不再变（译文「插入」比它宽会被裁），所以占位
     * 文本一并换成译文——下一行随即写入的是同一段文字，首帧显示与原来一致。
     * What：状态栏插入/改写指示；Why：界面全面中文化且不能裁字；When：建状态栏时 */
    statusbar->insertItem(i18n("INS"), ID_INS_OVR);
    statusbar->insertItem("", ID_GENERAL);

    statusbar->changeItem(i18n("Line: 1 Col: 1"), ID_LINE_COLUMN);
    statusbar->changeItem(i18n("INS"), ID_INS_OVR);
    statusbar->changeItem("", ID_GENERAL);

    statusbar->setInsertOrder(KStatusBar::RightToLeft);
    statusbar->setAlignment(ID_INS_OVR,AlignCenter);

    //    statusbar->setInsertOrder(KStatusBar::LeftToRight);
    //    statusbar->setBorderWidth(1);

    setStatusBar( statusbar );

}




void TopLevel::saveProperties(KConfig* config){

    if(strcmp(eframe->getName(), i18n("Untitled"))== 0 && !eframe->isModified())
	return;
    
    config->writeEntry("filename",eframe->getName().data());
    config->writeEntry("modified",eframe->isModified());

    if(eframe->isModified()){

      QString fullname;
      //make sure eframe->getName() is a full pathname !!!

      if (eframe->getName().data()[0] != '/'){

	/* [KDE1 Revival 2026-12] 当前目录改用 QDir 取：原来 getcwd(s, 1024) 失败（路径超过 1024 字节）
	 *   时返回 NULL，fullname 退化成空串，会话恢复文件就存到相对路径下去了 */
	fullname = QDir::currentDirPath() + "/";

      }

      fullname += eframe->getName().data();
      QString string = mykapp->tempSaveName(fullname);
      eframe->saveasfile(string.data());

    }
}


void TopLevel::readProperties(KConfig* config){

    QString filename = config->readEntry("filename","");
    int modified = config->readNumEntry("modified",0);

    if(!filename.isEmpty() && modified){
        bool ok;

        const char* fn = mykapp->checkRecoverFile(filename.data(),ok);

	if(ok){
	  QString file = fn;
	  eframe->loadFile(file,KEdit::OPEN_READWRITE);
	  eframe->setModified();
	  eframe->setFileName(filename.data());
	  setFileCaption();

	}
    }
    else{

      if(!filename.isEmpty()){
	eframe->loadFile(filename,KEdit::OPEN_READWRITE);
      }
    }
}


void TopLevel::copy(){

  eframe->copy();  /* TQt3 迁移 */

}

void TopLevel::select_all(){

  eframe->selectAll();

}

void TopLevel::insertFile(){

  int returncode;

retry_insertFile:

  returncode = eframe->insertFile();
  if(returncode == KEdit::KEDIT_OK)
    setGeneralStatusField(i18n("Done"));
  if(returncode == KEdit::KEDIT_RETRY)
    goto retry_insertFile;

  statusbar_slot();
}




void TopLevel::insertDate(){

  int line, column;

  QString string;
  QDateTime dt = QDateTime::currentDateTime();
  string = dt.toString();

  eframe->getCursorPosition(&line,&column);
  eframe->insertAt(string,line,column);
  eframe->toggleModified(TRUE);

  statusbar_slot();
}

void TopLevel::paste(){

 eframe->paste();
 eframe->toggleModified(TRUE);

 statusbar_slot();
}

void TopLevel::cut(){

 eframe->cut();
 eframe->toggleModified(TRUE);
 statusbar_slot();

}

void TopLevel::file_new(){

  eframe->newFile();
  statusbar_slot();

}

void TopLevel::spellcheck()
{

  // [KDE1 Revival 2026-12] 拼写检查的三条状态栏提示原来写死英文、没送交翻译，中文界面
  // 显示英文：改为经翻译目录交付（What：状态栏消息；Why：界面全面中文化；
  // When：拼写检查开始 / 进度更新 / 结束）。进度那条仍是 C sprintf 的格式串，
  // 译文里的 %d 与 %% 原样保留，按 UTF-8 字节写进 char s[100]（译文最宽约 40 字节）
  statusbar->changeItem(i18n("Spellcheck:  Started."), ID_GENERAL);

  connect (eframe, SIGNAL (spellcheck_progress (unsigned int)),
          this, SLOT (spell_progress (unsigned int)));
  connect (eframe, SIGNAL (spellcheck_done()),
          this, SLOT (spell_done ()));

  if(eframe){
    eframe->spellcheck();
  }
}

void TopLevel::spell_progress (unsigned int percent)
{
  /* [KDE1 Revival 2026-12] 进度文字改经 kde_sprintf：原写作把译文当 printf 格式串 sprintf 进 100 字节的栈缓冲，
     译文比缓冲长就冲栈；译文的格式串是 UTF-8，交给 sprintf 也不保证按字节取宽度 */
  statusbar->changeItem (kde_sprintf(i18n("Spellcheck:  %d%% complete"), percent), ID_GENERAL);
}

void TopLevel::spell_done()
{
  statusbar->changeItem (i18n("Spellcheck:  Complete"), ID_GENERAL);
}

void TopLevel::file_open(){

  int result;

tryagain_fileopen:

  result = eframe->openFile(KEdit::OPEN_READWRITE);
  switch (result){

  case KEdit::KEDIT_OK :	
    {
      QString string;
      setGeneralStatusField(i18n("Done"));
      add_recent_file(eframe->getName());
      break;
    }

  case KEdit::KEDIT_RETRY :
    {
      goto tryagain_fileopen;
      break;
    }
  case KEdit::KEDIT_OS_ERROR :
    {
      break;
    }
  default:
    break;
  }

  statusbar_slot();

}


void TopLevel::file_open_url(){

  UrlDlg l(this, i18n("Open Location:"), url_location.data());
  if ( l.exec() )
    {
      QString n = l.getText();
      url_location = n;
      /*      if ( n.left(5) != "file:" && n.left(4) == "ftp:" )*/
      openNetFile( l.getText(), KEdit::OPEN_READWRITE );
    }

  statusbar_slot();
}

void TopLevel::file_save_url(){

  UrlDlg l( this, i18n("Save to Location:"), eframe->getName());
  if ( l.exec() )
    {
      QString n = l.getText();
      url_location = n;
      /*if ( n.left(5) != "file:" && n.left(4) == "ftp:" )*/
      saveNetFile( l.getText() );
    }

  statusbar_slot();
}

void TopLevel::quiteditor(){

  bool frame_modified = false;
  int result;

  // check the normal case of only 1 editor window
  if(windowList.count() == 1){
    if(!eframe->isModified()){
      writeSettings();
      mykapp->quit();
      return;
    }
    else{ /// modified

      switch( QMessageBox::information( this, i18n("Message"),
			     i18n("This Document has been modified.\n"\
						"Would you like to save it?"),
					i18n("Yes"),
					i18n("No"),
					i18n("Cancel"),
					0,      // Enter == button 0
					2 ) ){

      case 0: // Save clicked, Enter pressed.
	result = eframe->doSave();
	
	if( result == KEdit::KEDIT_USER_CANCEL)
	  return;
	if(result != KEdit::KEDIT_OK){


	  switch( QMessageBox::warning( this, i18n("Sorry"),
			  i18n("Could not save the file.\n"\
					     "Exit anyways?"),
					     i18n("Yes"),
					     i18n("No"),
					0,      // Enter == button 0
					1 ) ){
	  case 0: // yes exit
	    break;
	  case 1: // no don't exit
	    return;
	    break;
	  }
	}
	
	break;
    case 1: // Don't Save clicked
        // don't save but exit
        break;
    case 2: // Cancel clicked, Alt-C or Escape pressed
        return;
        break;
	}


    }
      writeSettings();
      mykapp->quit();
      return;
	
  }


  TopLevel *ptoplevel;
  for ( ptoplevel=windowList.first(); ptoplevel!= 0; ptoplevel=windowList.next() ){
    if (ptoplevel->eframe->isModified())
      frame_modified = true;
  }

  if(!frame_modified){ // no frame was modified
    writeSettings();
    mykapp->quit();
  }

  switch( QMessageBox::warning(
		    this,
		    i18n("Message"),
		    i18n("There are windows with modified content open.\n"\
		    "If you exit now, you will loose those changes\n"\
		    "Quit anyways?"),
		     i18n("Yes"),
		     i18n("No"),
		    "",
		     1,      // Enter == button 0
		     1 ) ){
  case 0: // yes exit
    writeSettings();
    mykapp->quit();
    break;
  case 1: // no don't exit
    return;
    break;
  }

  return;

}

void TopLevel::openRecent(int i){

  if (eframe->isModified ()) {


    switch( QMessageBox::information(
			    this,
			    i18n("Message"),
			    i18n("The current document has been modified.\n"\
					       "Continue anyways ?"),
			    i18n("Yes"),
			    i18n("No"),
			    i18n("Cancel"),
			    1,      // Enter == button 0
			    2 ) ){

      case 0: // Save clicked, Enter pressed.
	break;

      case 1:
	return;
        break;
    case 2:
        return;
        break;
	}

  }

  openNetFile( recent_files.at(i), KEdit::OPEN_READWRITE );	

	
}

void TopLevel::add_recent_file(const char* newfile){

  if(recent_files.find(newfile) != -1)
    return; // it's already there

  if( recent_files.count() < 5)
    recent_files.insert(0,newfile);
  else{
    recent_files.remove(4);
    recent_files.insert(0,newfile);
  }

  recentpopup->clear();

  for ( int i =0 ; i < (int)recent_files.count(); i++){
    recentpopup->insertItem(recent_files.at(i));

  }

}

void TopLevel::newTopLevel(){

  TopLevel *t = new TopLevel ();
  t->show ();
  windowList.append( t );
}


void TopLevel::file_close(){

  int result;

  if (eframe->isModified ()) {


      switch( QMessageBox::information( this,i18n("Message"),
			     i18n("This Document has been modified.\n"\
						"Would you like to save it?"),
					i18n("Yes"),
					i18n("No"),
					i18n("Cancel"),
					0,      // Enter == button 0
					2 ) ){

      case 0: // Save clicked, Enter pressed.

	result = eframe->doSave();
	if( result == KEdit::KEDIT_USER_CANCEL)
	  return;
	if(result != KEdit::KEDIT_OK){


	  switch( QMessageBox::warning( this,i18n("Sorry"),
			  i18n("Could not save the file.\n"\
					     "Exit anyways?"),
					     i18n("Yes"),
					     i18n("No"),
					0,      // Enter == button 0
					1 ) ){
	  case 0: // yes exit
	    break;
	  case 1: // no don't exit
	    return;
	    break;
	  }
	}
	
	break;

    case 1: // Don't Save clicked
        // don't save but exit
        break;
    case 2: // Cancel clicked, Alt-C or Escape pressed
        return;
        break;
	}



  }

  if ( windowList.count() > 1 ){  /* more than one window is open */

    windowList.remove( this );
    delete this;
  }	
  else{
    writeSettings();
    mykapp->quit();
  }

}

void TopLevel::file_save(){

  if ( eframe->isModified() )
  {
      KURL u( eframe->getName() );
      if ( !u.isMalformed() && strcmp( u.protocol(), "file" ) != 0L )
      {
	
	  url_location = eframe->getName();
	  saveNetFile( url_location );
	  statusbar_slot();
	  return;
      }

      int result = KEdit::KEDIT_OK;

      result =  eframe->doSave(); // error messages are handled by ::KEdit

      if ( result == KEdit::KEDIT_OK ){
	  setFileCaption();
	  QString string;
	  string = kde_sprintf(i18n("Wrote: %s"),eframe->getName().data());
	  setGeneralStatusField(string);
      }
  }
  else
  {
      setGeneralStatusField(i18n("No changes need to be saved"));
  }
}

void TopLevel::setGeneralStatusField(QString text){

    statusbar_timer->stop();

    statusbar->changeItem(text.data(),ID_GENERAL);
    statusbar_timer->start(10000,TRUE); // single shot

}


void TopLevel::file_save_as(){

  if (eframe->saveAs()== KEdit::KEDIT_OK){
    setFileCaption();
    QString string;
    string = kde_sprintf(i18n("Saved as: %s"),eframe->getName().data());
    setGeneralStatusField(string);
  }
}

void TopLevel::mail(){

  Mail* maildlg ;

  maildlg = new Mail(this,"maildialog");

  if(!maildlg->exec()){
    delete maildlg;
    return;
  }

  /* ┌─ [KDE1 Revival 2026-12] 发邮件改走 KProcess（不经 shell）
  // │  What : 把 MailCmd 模板与主题/收件人切成参数表（kedit_split_command），fork+execvp 启动
  // │        邮件命令，正文经 stdin 异步送入
  // │  Why  : 原来把主题、收件人 sprintf 进命令串再 popen()：两者都是用户在对话框里随手输入的文本，
  // │        含引号/分号/反引号/$(...) 即被 shell 当作命令执行；pclose 之前界面一直阻塞
  // │  When : 用户在邮件对话框确认之后
  // │  How  : 伪代码：
  //           取主题/收件人 → 切参数表 → 建进程、接「发完/退出」两个信号
  //           参数表为空或启动失败 → 告警返回
  //           正文（每行后补换行）的 UTF-8 字节存进成员缓冲 → 整块交给 writeStdin
  //           （之后 mailWroteStdin 关 stdin、mailExited 收尾） */
  /*  cmd = mailcmd;*/
  const QString subject = maildlg->getSubject();
  const QString recipient = maildlg->getRecipient();
  delete maildlg;

  QStringList subst;
  subst.append(subject);
  subst.append(recipient);
  QStringList args = kedit_split_command(mailcmd, subst);

  /*  printf("%s\n",cmd.data());*/

  KProcess *proc = new KProcess();
  for (uint i = 0; i < args.size(); i++)
    *proc << args[i];

  connect(proc, SIGNAL(processExited(KProcess*)), this, SLOT(mailExited(KProcess*)));
  connect(proc, SIGNAL(wroteStdin(KProcess*)), this, SLOT(mailWroteStdin(KProcess*)));

  if (args.empty() || !proc->start(KProcess::NotifyOnExit, KProcess::Stdin)) {
    QMessageBox::warning(
			 this,
			 i18n("Sorry"),
			 kde_sprintf(i18n("Could not pipe the contents"
					  "of this Document into:\n %s"), mailcmd.data()).data(),
			 i18n("OK"),
			 "",
			 "",
			 0,0);
    delete proc;
    return;
  }

  QString text;
  int line_count = eframe->numLines();

  for(int i = 0 ; i < line_count ; i++)
    text += eframe->textLine(i) + '\n';

  mailBuffer = text.utf8();
  proc->writeStdin(mailBuffer.data(), mailBuffer.length());

}

/* ┌─ [KDE1 Revival 2026-12] 正文已全部进入邮件命令的 stdin：关掉写端让对方见到文件尾
// │  What : KProcess::wroteStdin 的槽，调用 closeStdin()
// │  Why  : writeStdin 只负责把数据灌进管道，邮件命令（mail 等）要读到 EOF 才认为正文结束并投递，
// │        不关写端子进程会一直等
// │  When : writeStdin 交接的缓冲全部写完时（正文为空时 writeStdin 内部同步发一次） */
void TopLevel::mailWroteStdin(KProcess *proc)
{
  proc->closeStdin();
}

/* ┌─ [KDE1 Revival 2026-12] 邮件命令退出：核对退出状态、收尾进程对象
// │  What : 非 0 退出或被信号杀死时在状态栏报失败；进程对象 deleteLater() 销毁
// │  Why  : 原 pclose() 的返回值从不检查，命令不存在/投递失败用户毫无察觉；
// │        用 deleteLater 而不是直接 delete：TQt3 信号发射路径里在槽内直接销毁发送者并不安全
// │  When : 收到 processExited */
void TopLevel::mailExited(KProcess *proc)
{
  if (!proc->normalExit() || proc->exitStatus() != 0)
    setGeneralStatusField(kde_sprintf(i18n("Could not pipe the contents"
					   "of this Document into:\n %s"), mailcmd.data()));
  proc->deleteLater();
}

/* ┌─ [KDE1 Revival 2026-12] 打印命令退出：删临时文件、收尾进程对象
// │  What : 进程对象名上记着临时文件路径的（见 print()）就 unlink 掉，然后 deleteLater()
// │  Why  : 原来靠命令串里的 "; rm %s &" 清理，改走 KProcess 后由这里负责；打印的是磁盘上
// │        已有文件时对象名为空，不删任何东西
// │  When : 收到 processExited */
void TopLevel::printJobExited(KProcess *proc)
{
  const char *tmpname = proc->name();
  if (tmpname && *tmpname)
    unlink(tmpname);
  proc->deleteLater();
}


/*
void TopLevel::fancyprint(){

  QPrinter prt;
  char buf[200];
  if ( prt.setup(0) ) {

    int y =10;
    QPainter p;
    p.begin( &prt );
    p.setFont( eframe->font() );
    QFontMetrics fm = p.fontMetrics();

    int numlines = eframe->numLines();
    for(int i = 0; i< numlines; i++){
      y += fm.ascent();
      QString line;
      line = eframe->textLine(i);
      line.replace( QRegExp("\t"), "        " );
      strncpy(buf,line.data(),160);
      for (int j = 0 ; j <150; j++){
	if (!isprint(buf[j]))
	    buf[j] = ' ';
      }
      buf[line.length()] = '\0';
      p.drawText( 10, y, buf );
      y += fm.descent();
    }

    p.end();
  }
  return ;
}
*/
/*
void TopLevel::about(){

  QDialog *dlg = new About(0);

  QPoint point = this->mapToGlobal (QPoint (0,0));

  QRect pos = this->geometry();
  dlg->setGeometry(point.x() + pos.width()/2  - dlg->width()/2,
		   point.y() + pos.height()/2 - dlg->height()/2,
		   dlg->width(),dlg->height());

  dlg->exec();
  delete dlg;
}
*/
void TopLevel::helpselected(){

  mykapp->invokeHTMLHelp( "" , "" );

}

void TopLevel::toggle_indent_mode(){

  if(!eframe)
    return;

  bool mode = eframe->AutoIndentMode();
  mode = !mode;

  eframe->setAutoIndentMode(mode);
  options->setItemChecked( indentID, mode);

  if(mode)
    setGeneralStatusField(i18n("Auto Indent Mode: On"));
  else
    setGeneralStatusField(i18n("Auto Indent Mode: Off"));

}

void TopLevel::search(){

      eframe->Search();
      statusbar_slot();
}

void TopLevel::replace(){

      eframe->Replace();
      statusbar_slot();
}

void TopLevel::font(){

  eframe->selectFont();
  generalFont = eframe->font();

}


void TopLevel::toggleStatusBar(){

  if(hide_statusbar) {

    hide_statusbar=FALSE;
    enableStatusBar( KStatusBar::Show );
    options->changeItem(i18n("Hide &Status Bar"), statusID);

  }
  else {

    hide_statusbar=TRUE;
    enableStatusBar( KStatusBar::Hide );
    options->changeItem(i18n("Show &Status Bar"), statusID);

  }

}


void TopLevel::toggleToolBar(){

  if(hide_toolbar) {

    hide_toolbar=FALSE;
    enableToolBar( KToolBar::Show, toolbar1 );
    options->changeItem(i18n("Hide &Tool Bar"), toolID);

  }
  else {

    hide_toolbar=TRUE;
    enableToolBar( KToolBar::Hide, toolbar1 );
    options->changeItem(i18n("Show &Tool Bar"), toolID);

  }

}	


void TopLevel::closeEvent( QCloseEvent *e ){

  (void) e;

  file_close();

};

void TopLevel::search_again(){

      eframe->repeatSearch();
      statusbar_slot();
}


void TopLevel::setFileCaption(){

  QString string;
  /*  string = mykapp->getCaption() + " ";*/
  string += eframe->getName();
  setCaption(string);
}


void TopLevel::gotoLine() {
	eframe->doGotoLine();
}

void TopLevel::statusbar_slot(){

  QString linenumber;

  linenumber = kde_sprintf(i18n("Line: %d Col: %d"),
		     eframe->currentLine() + 1,
		     eframe->currentColumn() +1
		     );

  statusbar->changeItem(linenumber.data(),ID_LINE_COLUMN);

}




void TopLevel::fill_column_slot(){

  FillDlg *dlg;

  dlg = new FillDlg(this, "optionsdialog");
  dlg->setCaption(i18n("KEdit Options"));

  struct fill_struct fillstr;

  fillstr.fill_column_is_set  = fill_column_is_set;
  fillstr.word_wrap_is_set    = word_wrap_is_set;
  fillstr.backup_copies_is_set= backup_copies_is_set;
  fillstr.fill_column_value   = fill_column_value;
  fillstr.mailcmd 	      = mailcmd;

  dlg->setWidgets(fillstr);


  if(dlg->exec() == QDialog::Accepted){

    struct fill_struct fillstr = dlg->getFillCol();

    word_wrap_is_set = fillstr.word_wrap_is_set;;
    eframe->setWordWrap(word_wrap_is_set);

    backup_copies_is_set = fillstr.backup_copies_is_set;
    eframe->saveBackupCopy(backup_copies_is_set);

    fill_column_is_set = fillstr.fill_column_is_set;
    fill_column_value = fillstr.fill_column_value;;

    //    if(fill_column_is_set)
      eframe->setFillColumnMode(fill_column_value,fill_column_is_set);
    /*    else	
      eframe->setFillColumnMode(0);*/

  }

  delete dlg;

}


/* ┌─ [KDE1 Revival 2026-12] 把一段文本的 UTF-8 字节全部写进文件，返回 writeBlock 的结果
// │  What : 供「保存选中内容」「发邮件」「打印」三处写出文本使用
// │  Why  : 原来写的是 writeBlock(text().data(), text().length())——data() 是 UTF-8 字节，length()
// │        却是 UTF-16 码元数：中文每字 3 字节，只写出前三分之一（还可能断在字符中间）
// │  Who  : kedit.cpp 的 fileSaveSelected / 调用外部命令前落临时文件的各处
// │  When : 需要把编辑器里的文字原样落盘时
// │  How  : 伪代码：取文本的 UTF-8 字节串 → 按字节数写入（不含结尾 NUL）→ 返回写入结果 */
static int kedit_write_text( QFile &file, const QString &text )
{
  TQCString bytes = text.utf8();
  return file.writeBlock( bytes.data(), bytes.size() - 1 );
}

/* ┌─ [KDE1 Revival 2026-12] 创建独占的临时文件，返回路径（失败返回空串）
// │  What : 在 /tmp 下以 mkstemp 建立 0600 的独占文件并立即关闭，返回其路径
// │  Why  : 原来用 tmpnam(NULL) 取名再 QFile::open(IO_WriteOnly) 创建——名字可预测（glibc 为
// │        /tmp/fileXXXXXX 顺序递增），创建也不带 O_EXCL：他人抢先在同名处放一个符号链接，
// │        编辑器就把要打印的正文覆盖写到链接指向的文件里。mkstemp 以 O_CREAT|O_EXCL 原子创建，
// │        名字猜不出、抢不到
// │  Who  : TopLevel::print()——打印「尚未命名」文档或选区时正文落盘
// │  When : 每次需要临时文件时；调用方用完自行 unlink
// │  How  : 伪代码：按 pid 组模板 /tmp/kedit-<pid>-XXXXXX → mkstemp → 失败告警返回空串 →
// │        成功则关闭描述符返回路径 */
static QString kedit_make_temp_file()
{
  char pattern[64];
  snprintf(pattern, sizeof(pattern), "/tmp/kedit-%ld-XXXXXX", (long)getpid());
  int fd = mkstemp(pattern);
  if (fd < 0) {
    tqWarning("kedit: 创建临时文件失败（%s）：%s", pattern, strerror(errno));
    return QString();
  }
  close(fd);
  return QString(pattern);
}

/* ┌─ [KDE1 Revival 2026-12] 创建私有的临时目录（0700），返回路径（失败返回空串）
// │  What : mkdtemp 建一个仅本用户可进入的目录，供 kfm 中转文件落在其中
// │  Why  : 经 kfm 上传/下载的中转文件由 kfm 进程创建（它对已存在的目标会弹「覆盖」确认，不能预建），
// │        而原来固定用 /tmp/kedit<秒数>：同一秒开两个窗口即互相覆盖，名字人人可猜——谁都能抢先
// │        在那里放一个符号链接，让下载的内容写进任意文件。放在 0700 的私有目录里，别人无法在其中
// │        创建任何东西，文件名本身也就不必再保密
// │  Who  : TopLevel::saveNetFile() / openNetFile()，用完由 slotKFMFinished() 删文件、删目录
// │  When : 每次发起网络传输时
// │  How  : 伪代码：模板 /tmp/kedit-<pid>-XXXXXX → mkdtemp → 失败告警返回空串 → 返回目录路径 */
static QString kedit_make_temp_dir()
{
  char pattern[64];
  snprintf(pattern, sizeof(pattern), "/tmp/kedit-%ld-XXXXXX", (long)getpid());
  if (!mkdtemp(pattern)) {
    tqWarning("kedit: 创建临时目录失败（%s）：%s", pattern, strerror(errno));
    return QString();
  }
  return QString(pattern);
}

/* ┌─ [KDE1 Revival 2026-12] 把用户配置的命令模板切成参数表（不经 shell）
// │  What : 按 POSIX sh 的分词规则把 cmd 切成 argv：空白分词、单引号/双引号成组（引号本身去掉）、
// │        反斜杠转义下一个字符；模板里的 %s 依次替换为 subst 中的参数（替换值原样并入所在的词）
// │  Why  : 原来把主题/收件人/文件名直接 sprintf 进命令串再 popen()/system()——文本里带引号、
// │        分号、反引号或 $(...) 即被 shell 当作命令执行（邮件对话框的收件人里输入 x`; rm -rf ~`
// │        就会中招；文件名含单引号时打印命令的引号被截断同理）。KProcess 直接 fork+execvp 传参数表，
// │        不经 shell，参数内容再特殊也只是数据
// │  Who  : TopLevel::mail()（MailCmd 模板，两个 %s）、TopLevel::print()（打印命令，无占位符）
// │  When : 用户确认邮件/打印对话框之后
// │  How  : 伪代码：
// │          对模板逐字符扫描，word 为当前词、quoted 记录本词是否出现过引号或占位符：
// │            词外空白          → word 非空或带引号则收尾入表
// │            ' … '             → 两个单引号之间的内容原样并入 word
// │            " … "             → 两个双引号之间的内容并入 word，其中反斜杠转义 " 与 \
// │            \                 → 转义下一个字符
// │            %s 且 subst 还有  → 替换值原样并入 word（值本身不再解析：含空格/引号也只属于这一个
// │                                 参数，与 shell 的 -s"%s" 得到一个参数同理）
// │            其他              → 并入 word
// │          结尾把未收尾的 word 入表；返回参数表（空模板得到空表，调用方按失败处理） */
static QStringList kedit_split_command( const QString &cmd, const QStringList &subst )
{
  QStringList args;
  QString word;
  bool quoted = false;
  const int n = cmd.length();
  const int nSubst = (int)subst.size();
  int nextSubst = 0;

  for (int i = 0; i < n; ) {
    TQChar c = cmd.at(i);
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
      if (!word.isEmpty() || quoted) {
	args.append(word);
	word = "";
	quoted = false;
      }
      i++;
      continue;
    }
    if (c == '\'') {
      quoted = true;
      i++;
      while (i < n && cmd.at(i) != '\'') {
	if (cmd.at(i) == '%' && i + 1 < n && cmd.at(i + 1) == 's' && nextSubst < nSubst) {
	  word += subst[nextSubst++];         // 占位符按模板语义替换，单引号内也一样
	  i += 2;
	  continue;
	}
	word += cmd.at(i++);
      }
      if (i < n)
	i++;                                  // 跳过收尾单引号（引号没闭合就取到串尾为止）
      continue;
    }
    if (c == '"') {
      quoted = true;
      i++;
      while (i < n && cmd.at(i) != '"') {
	if (cmd.at(i) == '%' && i + 1 < n && cmd.at(i + 1) == 's' && nextSubst < nSubst) {
	  word += subst[nextSubst++];         // 占位符按模板语义替换，双引号内也一样
	  i += 2;
	  continue;
	}
	if (cmd.at(i) == '\\' && i + 1 < n && (cmd.at(i + 1) == '"' || cmd.at(i + 1) == '\\'))
	  i++;                                // 双引号内反斜杠只转义 " 与 \，其余原样保留
	word += cmd.at(i++);
      }
      if (i < n)
	i++;
      continue;
    }
    if (c == '\\') {
      i++;
      if (i < n) {
	word += cmd.at(i);
	i++;
      }
      continue;
    }
    if (c == '%' && i + 1 < n && cmd.at(i + 1) == 's' && nextSubst < nSubst) {
      word += subst[nextSubst++];
      quoted = true;
      i += 2;
      continue;
    }
    word += c;
    i++;
  }
  if (!word.isEmpty() || quoted)
    args.append(word);
  return args;
}

void TopLevel::print(){

  int result;

  /*  if(strcmp(eframe->getName(), i18n("Untitled"))!= 0){*/


  if (eframe->isModified ()) {


      switch( QMessageBox::information( this,i18n("Message"),
			    i18n("The current document has been modified.\n"\
					       "Would you like to save the changes before \n"\
					       "printing this Document?"),
			    i18n("Yes"),
			    i18n("No"),
			    i18n("Cancel"),
			    0,      // Enter == button 0
			    2 ) ){

      case 0: // Save clicked, Enter pressed.

	result = eframe->doSave();
	if( result == KEdit::KEDIT_USER_CANCEL)
	  return;
	if(result != KEdit::KEDIT_OK){


	  switch( QMessageBox::warning( this,i18n("Sorry"),
			  i18n("Could not save the file.\n"\
					     "Print anyways?"),
					     i18n("Yes"),
					     i18n("No"),
					0,      // Enter == button 0
					1 ) ){
	  case 0: // yes exit
	    break;
	  case 1: // no don't exit
	    return;
	    break;
	  }
	}
	
	break;

    case 1: // Don't Save clicked
        // don't save but exit
        break;
    case 2: // Cancel clicked, Alt-C or Escape pressed
        return;
        break;
	}

  }

  /*  }*/

  PrintDialog *printing;
  printing = new PrintDialog(this,"print",true);
  printing->setWidgets(pi);


  if(printing->exec() == QDialog::Accepted){

    int result = 0;

    pi = printing->getCommand();

    QString command;
    if (pi.raw){
      command = "lpr";
    }	
    else{
      command = pi.command;
    }

    /* ┌─ [KDE1 Revival 2026-12] 打印流程加固：独占临时文件 + 命令经 KProcess 启动
    // │  What : 「尚未命名」文档或选区先落进 mkstemp 建的独占临时文件（打开/写入结果都核对），
    // │        打印命令按分词规则切成参数表、末尾追加要打印的文件，经 KProcess fork+execvp 启动，
    // │        命令退出后由 printJobExited() 删临时文件
    // │  Why  : ① 原用 tmpnam(NULL) 取名（可预测、不带 O_EXCL），QFile::open 的返回值从不检查——
    // │           打开失败照样把空路径交给打印命令，写入失败（磁盘满）也照常「打印」；
    // │        ② 原命令串 sprintf("%s '%s' &") 交给 system()：文件名含单引号时引号被截断、
    // │           后面的字符被 shell 当命令执行；临时文件靠命令串里的 "; rm %s &" 清理，同样可被注入；
    // │        ③ 原命令末尾的 & 让 system() 立即返回，界面不卡——KProcess 本就不等待子进程，保持这一点
    // │  When : 打印对话框确认之后
    // │  How  : 伪代码：
    //            尚未命名 或 只打印选区 → 建独占临时文件（失败即提示返回）→ 写入选区或全文
    //                                      → 写失败则删文件、提示返回；否则要打印的就是磁盘上的原文件
    //            切参数表、追加文件路径 → 建进程（临时文件路径记在对象名上）→ 接退出信号
    //            参数表为空或启动失败 → 删临时文件、告警返回
    //            状态栏提示 */
    // we go through all of this so that we can print an "Untitled" document
    // quickly without going through the hassle of saving it. This will
    // however result in a temporary filename and your printout will
    // usually show that temp name, such as /tmp/00432aaa
    // for a non "untitled" document we don't want that to happen so
    // we asked the user to save before we print the document.

    // TODO find a smarter solution for the above!
    const bool untitled = (strcmp(eframe->getName(), i18n("Untitled")) == 0);
    QString fileToPrint = eframe->getName();
    bool is_temp = false;

    if (untitled || pi.selection){
      fileToPrint = kedit_make_temp_file();
      is_temp = true;
      bool ok = !fileToPrint.isEmpty();

      if (ok){
	QFile file(fileToPrint);
	ok = file.open(IO_WriteOnly | IO_Truncate);
	if (ok)
	  ok = (kedit_write_text(file, pi.selection ? eframe->markedText() : eframe->text()) != -1);
	file.close();

      // TODO error handling
      }

      if (!ok){
	result = KEdit::KEDIT_OS_ERROR;
	if (!fileToPrint.isEmpty())
	  unlink(fileToPrint.data());
	QMessageBox::warning(
			     this,
			     i18n("Sorry"),
			     i18n("Could not save the document\n"),
			     i18n("OK"),
			     "",
			     "",
			     0,0);
	delete printing;
	return;
      }
    }

    QStringList args = kedit_split_command(command, QStringList());
    args.append(fileToPrint);

    KProcess *proc = new KProcess();
    for (uint i = 0; i < args.size(); i++)
      *proc << args[i];
    if (is_temp)
      proc->setName(fileToPrint);           // 退出后按对象名找到临时文件删掉（见 printJobExited）
    connect(proc, SIGNAL(processExited(KProcess*)), this, SLOT(printJobExited(KProcess*)));

    if (args.size() < 2 || !proc->start(KProcess::NotifyOnExit)) {
      if (is_temp)
	unlink(fileToPrint.data());
      delete proc;
      QMessageBox::warning(
			   this,
			   i18n("Sorry"),
			   kde_sprintf(i18n("Could not pipe the contents"
					    "of this Document into:\n %s"), command.data()).data(),
			   i18n("OK"),
			   "",
			   "",
			   0,0);
      delete printing;
      return;
    }

    QString string;
    if (untitled){
      if (pi.selection)
	string = kde_sprintf(i18n("Printing: %s Untitled (Selection)")
			     , command.data());
      else
	string = kde_sprintf(i18n("Printing: %s Untitled")
			     , command.data());
    }
    else{ // document name != Untiteled
      if (!pi.selection){ // print the whole file
	string = kde_sprintf(i18n("Printing: %s"), command.data());
      }
      else{ // print only the selection
	string = kde_sprintf(i18n("Printing: %s %s (Selection)"),
			     command.data(), eframe->getName().data());
      }
    }
    setGeneralStatusField(string);

  }

  delete printing;
}


void TopLevel::setSensitivity (){

}

void TopLevel::save_options(){

  writeSettings();

}

void TopLevel::saving_slot(){

  setGeneralStatusField(i18n("Saving ..."));

}


void TopLevel::loading_slot(){

  setGeneralStatusField(i18n("Loading ..."));

}


void TopLevel::saveNetFile( const char *_url )
{

    netFile = _url;
    KURL u( netFile.data() );
    if ( u.isMalformed() )
    {
	QMessageBox::message (i18n("Sorry"),
        i18n("Malformed URL"),
	i18n("OK"));
	return;
    }


    // Just a usual file ?
    if ( strcmp( u.protocol(), "file" ) == 0 )
   {
      QString string;
      setGeneralStatusField(string);
      eframe->doSave( u.path() );
      return;
    }

    if ( kfm != 0L )
    {
	QMessageBox::information(
			      this,
			      i18n("Sorry"),
			      i18n("KEdit is already waiting\n"\
						 "for an internet job to finish\n"\
						 "Please wait until has finished\n"\
						 "Alternatively stop the running one."),
			      i18n("OK"),
			      "",
			      "",
			      0,0);
	return;
    }

    kfm = new KFM;
    if ( !kfm->isOK() )
    {
	QMessageBox::warning(
			     this,
			     i18n("Sorry"),
			     i18n("Could not start or find KFM"),
			     i18n("OK"),
			     "",
			     "",
			     0,0);
	delete kfm;
	kfm = 0L;
	return;
    }

    /* ┌─ [KDE1 Revival 2026-12] 上传中转文件放进私有临时目录
    // │  What : kedit_make_temp_dir() 建 0700 目录，正文存为其中的 <目录>/transfer，URL 记在 tmpFile
    // │  Why  : 原固定为 /tmp/kedit<秒数>——同一秒开两个窗口即相互覆盖，名字人人可猜（见
    // │        kedit_make_temp_dir 说明）；中转文件已存在时 saveFile 会按「备份拷贝」设置先把它改名成
    // │        「~」留在 /tmp，故保存期间暂关备份
    // │  When : 用户选「保存到 URL」且目标不是本地文件
    // │  How  : 伪代码：建目录（失败提示返回）→ doSave 写正文（期间关备份）→ kfm 从中转文件复制到目标 */
    const QString tmpdir = kedit_make_temp_dir();
    if (tmpdir.isEmpty()) {
      QMessageBox::warning(
			   this,
			   i18n("Sorry"),
			   i18n("Could not save the document\n"),
			   i18n("OK"),
			   "",
			   "",
			   0,0);
      delete kfm;
      kfm = 0L;
      return;
    }
    const QString tmppath = tmpdir + "/transfer";
    tmpFile = QString("file:") + tmppath;

    eframe->toggleModified( TRUE );
    eframe->saveBackupCopy( FALSE );
    eframe->doSave( tmppath.data() );
    eframe->saveBackupCopy( backup_copies_is_set );
    eframe->toggleModified( TRUE );

    connect( kfm, SIGNAL( finished() ), this, SLOT( slotKFMFinished() ) );
    kfm->copy( tmpFile.data(), netFile.data() );
    kfmAction = TopLevel::PUT;
}

void TopLevel::openNetFile( const char *_url, int _mode )
{

  QString string;
  netFile = _url;
  /* [KDE1 Revival 2026-12] KURL 改为栈对象：原 new 出来的指针在「kfm 忙」「找不到 kfm」两条
   *   返回路径上从不 delete，每失败一次漏一个 KURL */
  KURL u( netFile.data() );
  if ( u.isMalformed() )
    {

        if (netFile.data()[0] == '/'){
	  // absolute path
          u = KURL( QString(QString("file:")+QString(netFile.data())) );
	}
        else{
          u = KURL( QString(QString("file:")+
				      QDir::currentDirPath()+QString(netFile.data())) );
	}
        if (u.isMalformed()){
	  QString string;
	  string = kde_sprintf(i18n( "Malformed URL\n%s"),netFile.data());

  	  QMessageBox::warning(this,
			       i18n("Sorry"),
			       string.data(),
			       i18n("OK"),
			       "",
			       "",
			       0,0);
	  return;
	}
    }

    // Just a usual file ?
    if ( strcmp( u.protocol(), "file" ) == 0 && !u.hasSubProtocol() )
    {
	QString decoded( u.path() );
	KURL::decodeURL( decoded );
	QString string;
	string = kde_sprintf(i18n("Loading '%s'"),decoded.data() );
	setGeneralStatusField(string);
	eframe->loadFile( decoded, _mode );
	add_recent_file( decoded );
	// [KDE1 Revival 2026-12] 同一函数族里的「完成」提示有三处送交了翻译、这一处漏了
	// （写死英文）：补上，译文与 kedit.po 现有的「Done」条目共用
	setGeneralStatusField(i18n("Done"));
	return;
    }

    if ( kfm != 0L )
    {
	QMessageBox::information(
				 this,
				 i18n("Sorry"),
				 i18n("KEdit is already waiting\n"\
					    "for an internet job to finish\n"\
					    "Please wait until has finished\n"\
					    "Alternatively stop the running one."),
				 i18n("OK"),
				 "",
				 "",
				 0,0);
	return;
    }
    setGeneralStatusField(i18n("Calling KFM"));

    kfm = new KFM;
    setGeneralStatusField(i18n("Done"));
    if ( !kfm->isOK() )
    {
	QMessageBox::warning(
			     this,
			     i18n("Sorry"),
			     i18n("Could not start or find KFM"),
			     i18n("OK"),
			     "",
			     "",
			     0,0);
	delete kfm;
	kfm = 0L;
	return;
    }

    /* [KDE1 Revival 2026-12] 下载中转文件放进 mkdtemp 建的私有目录（原来固定 /tmp/kedit<秒数>：
     *   同一秒两个窗口互相覆盖、名字人人可猜，详见 kedit_make_temp_dir 说明）。中转文件由 kfm 创建——
     *   它对已存在的目标会弹「覆盖」确认，所以这里只建目录不建文件 */
    setGeneralStatusField(i18n("Starting Job"));
    const QString tmpdir = kedit_make_temp_dir();
    if (tmpdir.isEmpty()) {
	QMessageBox::warning(
			     this,
			     i18n("Sorry"),
			     i18n("An Error occured while trying to open this Document"),
			     i18n("OK"),
			     "",
			     "",
			     0,0);
	delete kfm;
	kfm = 0L;
	return;
    }
    tmpFile = QString("file:") + tmpdir + "/transfer";
    connect( kfm, SIGNAL( finished() ), this, SLOT( slotKFMFinished() ) );
    setGeneralStatusField(i18n("Connected"));
    kfm->copy( netFile.data(), tmpFile.data() );
    setGeneralStatusField(i18n("Waiting..."));
    kfmAction = TopLevel::GET;
    openMode = _mode;
}

void TopLevel::slotKFMFinished()
{
  QString string;
  string = kde_sprintf(i18n("Finished '%s'"),tmpFile.data());
  setGeneralStatusField(string);

  /* [KDE1 Revival 2026-12] 清理中转文件与私有目录：原来 unlink(tmpFile) 传的是 URL
   *   （"file:/tmp/kedit…"），unlink 自然失败，中转文件一直留在 /tmp。
   *   kfm 未把文件复制成功时中转文件不存在，unlink 失败属正常，目录照删 */
  const QString tmppath( KURL( tmpFile.data() ).path() );          // 中转文件路径
  const QString tmpdir = tmppath.left( tmppath.findRev('/') );     // 它所在的私有目录

  if ( kfmAction == TopLevel::GET )
    {
	KURL u( tmpFile.data() );
	eframe->loadFile( u.path(), openMode );
	eframe->setName( netFile.data() );
	setCaption( netFile.data() );
	add_recent_file(netFile.data());
	// Clean up
	unlink( tmppath.data() );
	rmdir( tmpdir.data() );
	delete kfm;
	kfm = 0L;
    }
  if ( kfmAction == TopLevel::PUT )
    {
	eframe->toggleModified( FALSE );
	unlink( tmppath.data() );
	rmdir( tmpdir.data() );
	delete kfm;
	kfm = 0L;
    }
}
void TopLevel::slotDropEvent( KDNDDropZone * _dropZone )
{
    QStrList & list = _dropZone->getURLList();

    char *s;

    for ( s = list.first(); s != 0L; s = list.next() )
    {
	// Load the first file in this window
	if ( s == list.getFirst() && !eframe->isModified() )
	{
	    QString n = s;
	    /*	    if ( n.left(5) != "file:" && n.left(4) == "ftp:" )*/
		openNetFile( n.data(), KEdit::OPEN_READWRITE );
	}
	else
	{
	    setGeneralStatusField(i18n("New Window"));
	    TopLevel *t = new TopLevel ();
	    t->show ();
	    windowList.append( t );
	    setGeneralStatusField(i18n("New Window Created"));
	    QString n = s;
	    /*	    if ( n.left(5) != "file:" && n.left(4) == "ftp:" )*/
		t->openNetFile( n.data(), KEdit::OPEN_READWRITE );
		/*	    else
		t->openNetFile( n.data(), KEdit::OPEN_READWRITE );*/
	    setGeneralStatusField(i18n("Load Command Done"));
	}
    }
}

void TopLevel::timer_slot(){

  statusbar->changeItem("",ID_GENERAL);

}


void TopLevel::set_foreground_color(){

  QColor color;

  color = forecolor;

  if(KColorDialog::getColor(color) != QDialog::Accepted)
    return;

  forecolor = color;
  set_colors();



}

void TopLevel::set_background_color(){

  QColor color;

  color = backcolor;

  if( KColorDialog::getColor(color) != QDialog::Accepted)
    return;

  backcolor = color;
  set_colors();

}


void TopLevel::set_colors(){


  QPalette mypalette = (eframe->palette());

  QColorGroup cgrp = mypalette.normal();
  QColorGroup ncgrp(forecolor,cgrp.background(),
		    cgrp.light(),cgrp.dark(),cgrp.mid(),forecolor,backcolor);

  mypalette.setNormal(ncgrp);
  mypalette.setDisabled(ncgrp);
  mypalette.setActive(ncgrp);

  eframe->setPalette(mypalette);
  eframe->setBackgroundColor(backcolor);

}


void TopLevel::readSettings(){

	// let's set the defaults

	// [KDE1 Revival 2026] 弃用硬编码字族（fontconfig 默认族），保留字号 12（字重默认即 Normal）
	generalFont = QFont();
	generalFont.setPointSize(12);
	editor_width = 550;
	editor_height = 400;
	hide_statusbar = FALSE;
	hide_toolbar = FALSE;
	forecolor = QColor(black);
	backcolor = QColor(white);
	fill_column_is_set = true;
	word_wrap_is_set = true;
	backup_copies_is_set = true;
	fill_column_value = 79;
	mailcmd = "mail -s \"%s\" \"%s\"";

	pi.command = "enscript -2rG";
	pi.raw = 1;
	pi.selection = 0;

	//////////////////////////////////////////////////

	QString str;
	
	config = mykapp->getConfig();

	///////////////////////////////////////////////////

       	config->setGroup( "Text Font" );

	generalFont = config->readFontEntry("KEditFont", &generalFont);

	/* ┌─ [KDE1 Revival 2026] 配置字族有效性校验
	   │  What : 读入 KEditFont 后比对 QFontInfo 实际匹配字族与请求字族，
	   │        不一致则清空字族回退默认
	   │  Why  : 历史配置存有损坏的字族名（UTF-8 替换符开头的乱码），
	   │        fontconfig 无匹配时 TQt3 静默回退到度量异常的兜底字体，
	   │        正文被巨型字形整体覆盖成"全黑"（2026-09-01 实测复现：
	   │        干净配置白底黑字正常、带旧配置全黑）。请求名==实际名才放行
	   │  When : 每次读取配置（启动/应用设置）
	   └──────────────────────────────────────────────────────────── */
	{
	    QFontInfo fi(generalFont);
	    if ( TQString(fi.family()) != generalFont.family() )
		generalFont.setFamily( TQString() );
	}

	/*	str = config->readEntry( "Family" );
	if ( !str.isNull() )
		generalFont.setFamily(str.data());
		
		
	str = config->readEntry( "Point Size" );
		if ( !str.isNull() )
		generalFont.setPointSize(atoi(str.data()));
		
	
	str = config->readEntry( "Weight" );
		if ( !str.isNull() )
	generalFont.setWeight(atoi(str.data()));
		
	
	str = config->readEntry( "Italic" );
		if ( !str.isNull() )
			if ( atoi(str.data()) != 0 )
				generalFont.setItalic(TRUE);
				*/
	///////////////////////////////////////////////////

	config->setGroup("Recently_Opened_Files");

	str = config->readEntry("1","");
	if (!str.isEmpty())
	  recent_files.append(str.data());

	str = config->readEntry("2","");
	if (!str.isEmpty())
	  recent_files.append(str.data());

	str = config->readEntry("3","");
	if (!str.isEmpty())
	  recent_files.append(str.data());

	str = config->readEntry("4","");
	if (!str.isEmpty())
	  recent_files.append(str.data());

	str = config->readEntry("5","");
	if (!str.isEmpty())
	  recent_files.append(str.data());

	///////////////////////////////////////////////////

	config->setGroup("General Options");


	url_location = config->readEntry("default_url","ftp://localhost/welcome.msg");

	str = config->readEntry("MailCmd");
		if ( !str.isNull() )
		  mailcmd = str.data();

	str = config->readEntry("Width");
		if ( !str.isNull() )
		  editor_width = atoi(str.data());

	str = config->readEntry("Height");
		if ( !str.isNull() )
		  editor_height = atoi(str.data());

	str = config->readEntry( "StatusBar" );
	if ( !str.isNull() && str.find( "off" ) == 0 ) {
		hide_statusbar = TRUE;
		enableStatusBar( KStatusBar::Hide );

	} else
	  {
		hide_statusbar = FALSE;
		enableStatusBar( KStatusBar::Show );
	  }

	str = config->readEntry( "ToolBar" );

	if ( !str.isNull() && str.find( "off" ) == 0 ) {
		hide_toolbar = TRUE;
		enableToolBar( KToolBar::Hide, toolbar1 );
	} else{
		hide_toolbar = FALSE;
		enableToolBar( KToolBar::Show, toolbar1 );

	}
	str = config->readEntry("UseFillColumn");
		if ( !str.isNull() )
		  fill_column_is_set = (bool) atoi(str.data());

	str = config->readEntry("WordWrap");
		if ( !str.isNull() )
		  word_wrap_is_set = (bool) atoi(str.data());

	str = config->readEntry("BackupCopies");
		if ( !str.isNull() )
		  backup_copies_is_set = (bool) atoi(str.data());

	str = config->readEntry("FillColumn");
		if ( !str.isNull() )
		  fill_column_value = atoi(str.data());


        str = config->readEntry( "ForeColor" );
		if ( !str.isNull() )
			forecolor.setNamedColor( str );

        str = config->readEntry( "BackColor" );
		if ( !str.isNull() )
			backcolor.setNamedColor( str );

	str = config->readEntry( "Toolbar position" );
	if ( !str.isNull() ) {
		if( str == "Left" ) {
			toolbar->setBarPos( KToolBar::Left );
		} else if( str == "Right" ) {
			toolbar->setBarPos( KToolBar::Right );
		} else if( str == "Bottom" ) {
			toolbar->setBarPos( KToolBar::Bottom );
		} else
			toolbar->setBarPos( KToolBar::Top );
	}			

	///////////////////////////////////////////////////

	config->setGroup("Printing");

	str = config->readEntry("PrntCmd1");
		if ( !str.isNull() )
		  pi.command = str;

	str = config->readEntry("PrintSelection");
		if ( !str.isNull() )
		  pi.selection = atoi(str.data());

	str = config->readEntry("PrintRaw");
		if ( !str.isNull() )
		  pi.raw = atoi(str.data());


}

void TopLevel::writeSettings(){
		
	config = mykapp->getConfig();
	
	///////////////////////////////////////////////////

	config->setGroup( "Text Font" );

	config->writeEntry("KEditFont",generalFont);

	/*
	config->writeEntry("Family", generalFont.family());
	
	QString pointSizeStr;
	pointSizeStr.sprintf("%d", generalFont.pointSize() );
	config->writeEntry("Point Size", pointSizeStr);
	
	QString weightStr;
	weightStr.sprintf("%d", generalFont.weight() );
	config->writeEntry("Weight", weightStr);
	
	QString italicStr;
	italicStr.sprintf("%d", (int)generalFont.italic() );
	config->writeEntry("Italic", italicStr);
	*/
	////////////////////////////////////////////////////

	config->setGroup("Recently_Opened_Files");

	QString recent_number;
	for(int i = 0; i <(int) recent_files.count();i++){
	  recent_number.setNum(i+1);
	  config->writeEntry(recent_number.data(),recent_files.at(i));
	}	

	////////////////////////////////////////////////////
	config->setGroup("General Options");

	config->writeEntry("default_url", url_location);

	QString widthstring;
	widthstring.sprintf("%d", this->width() );
	config->writeEntry("Width",  widthstring);

	QString heightstring;
	heightstring.sprintf("%d", this->height() );

	config->writeEntry("Height",  heightstring);

	config->writeEntry( "StatusBar", hide_statusbar ? "off" : "on" );
	config->writeEntry( "ToolBar", hide_toolbar ? "off" : "on" );
	config->writeEntry("MailCmd",mailcmd);

	QString string;
	string.sprintf("%d", fill_column_is_set );
	config->writeEntry("UseFillColumn", string);

	string="";
	string.sprintf("%d", word_wrap_is_set );
	config->writeEntry("WordWrap", string);

	string="";
	string.sprintf("%d", backup_copies_is_set);
	config->writeEntry("BackupCopies", string);

	string="";
	string.sprintf("%d", fill_column_value );
	config->writeEntry("FillColumn", string);

	string="";
	string.sprintf("#%02x%02x%02x", forecolor.red(),
		       forecolor.green(), forecolor.blue());
	config->writeEntry( "ForeColor", string );

	string="";
	string.sprintf("#%02x%02x%02x", backcolor.red(),
		       backcolor.green(), backcolor.blue());
	config->writeEntry( "BackColor", string );
	
	string="";
	if ( toolbar->barPos() == KToolBar::Left )
		string.sprintf("Left");
	else if ( toolbar->barPos() == KToolBar::Right )
		string.sprintf("Right");
	else if ( toolbar->barPos() == KToolBar::Bottom )
		string.sprintf("Bottom");
	else
		string.sprintf("Top");

	config->writeEntry( "Toolbar position", string );

	////////////////////////////////////////////////////

	config->setGroup("Printing");

	config->writeEntry("PrntCmd1", pi.command);

        string="";
	string.sprintf("%d", pi.selection );
	config->writeEntry("PrintSelection", string);

	string="";
	string.sprintf("%d", pi.raw );
	config->writeEntry("PrintRaw", string);


	config->sync();

	
}

void TopLevel::toggle_overwrite(){

  // [KDE1 Revival 2026-12] 插入/改写指示原来写死英文、没送交翻译：改为经翻译目录交付
  //（What：状态栏插入/改写指示；Why：界面全面中文化；When：每次切换插入/改写模式）
  if(eframe->isOverwriteMode()){
    statusbar->changeItem(i18n("OVR"),ID_INS_OVR);
  }
  else{
    statusbar->changeItem(i18n("INS"),ID_INS_OVR);
  }

}

int main (int argc, char **argv)
{

  bool have_top_window = false;
  mykapp = new KApplication (argc, argv, "kedit");

  if ( mykapp->isRestored() ) {

      int n = 1;

      while (KTopLevelWidget::canBeRestored(n)) {
	  TopLevel *tl = new TopLevel();
	  tl->restore(n);
	  TopLevel::windowList.append( tl );
          n++;
	  have_top_window = true;
      }

  }
  else{

    have_top_window = false;
    if (argc > 1) {

    /*
     * check cmdline args
     * FIXME: not completely done yet
     */

        for (int i = 1; i < argc; i++) {

	  bool ok = true;
	
	  if (*argv[i] == '-'){
	    fprintf(stderr,"%s: %s -- no such option\n",argv[0],argv[i]);
	    continue;
	  }
	
	    TopLevel *t = new TopLevel ();
	    t->show ();
	    TopLevel::windowList.append( t );
	    have_top_window = true;

	    QString f = argv[i];
	
	    if ( f.find( ":/" ) == -1 && f.left(1) != "/" )
	    {
		/* [KDE1 Revival 2026-12] 当前目录改用 QDir 取：原来 getcwd(buffer, 1023) 不查返回值，
		 *   工作目录路径超过 1023 字节时返回 NULL、buffer 内容未定义，照样拼进文件名 */
		f = QDir::currentDirPath() + "/" + argv[i];
	    }
	    if( f.find(":/") == -1){
	      // a normal file, let's see whether it exists. If it doesn't
	      // exist try to creat  and open it

	      QFileInfo info(f.data());

	      if ( !info.exists()){

		QFile file(f.data());

		if(!file.open( IO_ReadWrite)){

		  QString string;
		  string = kde_sprintf(i18n("Can not create:\n%s"),f.data());
		  QMessageBox::warning(0,
			     i18n("Sorry"),
			     string.data(),
			     i18n("OK"),
			     0,0);
		  ok = false;

		}
		file.close();
	      }

	    }
		
	    if( ok){
	      t->openNetFile( f.data(), default_open );
	    }
        }
    }

    if(!have_top_window){
      TopLevel *t = new TopLevel ();
      t->show ();
      TopLevel::windowList.append( t );
    }
  }

  return mykapp->exec ();
}


///////////
// Spellchecking

void TopLevel::spell_configure ()
{
  KWM kwm;
  QTabDialog qtd (this, "tabdialog", true);

  qtd.setCaption(i18n("Spellchecker Options"));

  KSpellConfig ksc (&qtd, 0, eframe->ksConfig());
  // [KDE1 Revival 2026-12] 标签页标题原来写死英文、没送交翻译，中文界面显示英文：
  // 改为经翻译目录交付（What：拼写检查器设置对话框的标签页名；Why：界面全面中文化；
  // When：对话框构造时取译文）
  qtd.addTab (&ksc, i18n("Spellchecker"));
  qtd.setCancelButton ();

  //  qtd.resize (ksc.sizeHint().width(), ksc.sizeHint().height());
  kwm.setMiniIcon (qtd.winId(), kapp->getMiniIcon());

  if (qtd.exec())
    {
      ksc.writeGlobalSettings();
      eframe->setKSConfig (ksc);
    }

}
