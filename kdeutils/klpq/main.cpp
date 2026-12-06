// -*- C++ -*-

//
//  klpq
//
//  Copyright (C) 1997 Christoph Neerfeld
//  email:  Christoph.Neerfeld@home.ivm.de or chris@kde.org
//
//  This program is free software; you can redistribute it and/or modify
//  it under the terms of the GNU General Public License as published by
//  the Free Software Foundation; either version 2 of the License, or
//  (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
//

extern "C" {

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <unistd.h>
#include <signal.h>
};

#include <qapp.h>
#include <qdir.h>
#include <qfileinf.h>
#include <qstring.h>
#include <qfile.h>
#include <qtstream.h>
#include <qstrlist.h>

#include <kapp.h>
#include <kprocess.h>
#include <kurl.h>
#include <drag.h>

#include "klpq.h"

Klpq *main_widget;

int main( int argc, char **argv )
{
  KApplication a( argc, argv, "klpq" );

  KConfig *config = a.getConfig();
  config->setGroup("klpq");

  QString choice, version, last_printer;
  QStrList file_list;
  choice = (QString) getenv("PRINTER");
  last_printer = config->readEntry("lastQueue", "lp");
  char c;
  bool popup = TRUE;
  while ( ( c = getopt (argc, argv, "nvhP:")) != -1)
    {
      switch (c)
        {
        case 'h':
          tqDebug("usage: klpq [ [-n] [-P printername] file ]");
	  tqDebug("-n: don't popup klpq; just send the file to spooler.");
          exit(1);
        case 'P':
          choice = (QString) optarg;
          break;
        case 'n':
	  popup = FALSE;
          break;
        case '?':
          break;
	case 'v':
	  version = "Klpq v";
	  version += (QString) KLPQ_VERSION;
	  tqDebug("%s Copyright 1997,98 Christoph Neerfeld.\n"
"Christoph.Neerfeld@home.ivm.de or chris@kde.org", (const char *) version);
	  exit(1);
          break;
        default:
	  exit(1); 
        }
    }
  if( optind < argc )
    {
      int i;
      QString file;
      for( i = optind; i < argc; i++ )
	{
	  file = (QString) argv[i];
	  if( file.left(5) == "http:" || file.left(4) == "ftp:" )
	    {
	      file_list.append( (QString) choice + ":" + file);
	    }
	  else
	    {
	      /* ┌─ [KDE1 Revival 2026-12] 命令行打印改用 KProcess，参数向量不经 shell
	      // │  What : lpr [-P 队列] 文件 以 execvp 启动，Block 模式同步等待（与原 system() 一致）
	      // │  Why  : 原实现把文件名直接拼进命令串交给 system()：带空格的文件名被拆成多个
	      // │        参数，带 ; | & 等字符的文件名被 shell 解释成命令。另外 file: 形式的
	      // │        参数是百分号转义过的 URL，原实现只去掉前缀不解码，带空格/中文的路径
	      // │        永远找不到文件
	      // │  When : klpq [选项] 文件… 的每个本地文件参数
	      // │  How  : 伪代码：file: 前缀 → 去前缀并解码百分号转义；进程 << "lpr"；
	      // │        队列已指定 → << "-P" << 队列；<< 文件 → 同步启动 */
	      if( file.left(5) == "file:" )
		{
		  file = file.remove(0,5);
		  KURL::decodeURL(file);
		}
	      KProcess lpr;
	      lpr << "lpr";
	      if ( !choice.isNull() )
		lpr << "-P" << choice;
	      lpr << file;
	      lpr.start( KProcess::Block, KProcess::NoCommunication );
	    }
	}
    }
  else
    popup = TRUE;
  Klpq klpq;
  if( file_list.count() != 0 )
    {
      klpq.printRemote(file_list);
    }
  else if( !popup )
    exit(0);
  main_widget = &klpq;

  QString temp, name;
  bool empty_printcap = TRUE;

  bool no_printcap = TRUE;
  int iprintcap=0,nprintcap=1;
  char pcpath[3][80]={"/etc/printers.conf", "/etc/printcap",
                      "/usr/local/etc/printcap"};
  while (iprintcap <= nprintcap)
    {
      QFile printcap(pcpath[iprintcap]);
      if( !printcap.open(IO_ReadOnly) )
	{
	  iprintcap++;
	  continue;
	}
      no_printcap = FALSE;
      QTextStream st( (QIODevice *) &printcap);
      while( !st.eof() )
	{
	  temp = st.readLine();
	  temp = temp.stripWhiteSpace();
	  if( temp[0] == '#' || temp.isEmpty() )
	    continue;
	  name = temp.left( temp.find(':') );
	  if( name.isEmpty() )
	    continue;
	  //tqDebug("name = %s", (const char *) name);
	  if( name.contains('|') )
	    name = name.left( name.find('|') );
	  name = name.stripWhiteSpace();
	  if( name.isEmpty() )
	    continue;
	  else
	    empty_printcap = FALSE;
	  /*
	  do {
	    temp = st.readLine();
	    temp = temp.stripWhiteSpace();
	    if( temp[0] == '#')
	      temp = ":";
	  } while( temp.simplifyWhiteSpace().left(1) == (QString) ":");
	  */
          if(name.right(1) == "\\" )
            name = name.left(name.length() - 1);
	  klpq.addPrintQueue(name);
	  if( choice.isEmpty() && name == last_printer )
	    klpq.setLastPrinterCurrent();
	  if( name == choice)
	    klpq.setLastPrinterCurrent();
	}
      printcap.close();
      iprintcap++;
    }
  if( no_printcap )
    {
      tqDebug("%s", klocale->translate("Sorry, can't open your printcap file."));
      exit(1);
    }
  if( empty_printcap )
    {
      tqDebug("%s", klocale->translate("Sorry, unable to parse your printcap."));
      tqDebug("%s", klocale->translate("Please email your printcap to Christoph.Neerfeld@home.ivm.de"));
      exit(1);
    }

  a.setMainWidget( (QWidget *) &klpq );
  a.setRootDropZone( new KDNDDropZone( (QWidget *) &klpq, DndNotDnd ) );
  klpq.callUpdate();
  if( popup )
    klpq.show();
  klpq.resize(klpq.size());
  return a.exec();
}





