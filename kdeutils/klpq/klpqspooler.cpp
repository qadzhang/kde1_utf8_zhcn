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

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <qfileinf.h>
#include <qlistbox.h>
#include <qstring.h>
#include <qmsgbox.h>
#include <qchkbox.h>

#include <kapp.h>
#include <kprocess.h>

#include "queueview.h"
#include "klpqspooler.h"


void Spooler::setPrintingCommand( KProcess *proc, QString queue, bool b )
{
  if( b )
    *proc << lpc_path << "start" << queue;
  else
    *proc << lpc_path << "stop" << queue;
}

void Spooler::statusCommand( KProcess *proc, QString queue )
{
  *proc << lpc_path << "status" << queue;
}

void Spooler::updateCommand( KProcess *proc, QString queue )
{
  *proc << lpq_path << "-P" << queue;
}

void Spooler::setQueuingCommand( KProcess *proc, QString queue, bool b )
{
  if( b )
    *proc << lpc_path << "enable" << queue;
  else
    *proc << lpc_path << "disable" << queue;
}

/* ┌─ [KDE1 Revival 2026-12] 删除打印任务的命令改为参数向量
// │  What : 往 proc 里依次填 lprm、-P、队列名、任务号
// │  Why  : 原实现拼成一条命令串交给 Klpq::remove() 的 system()——队列名与命令路径里的空格、
// │        引号、; | & $() 等 shell 元字符会被 shell 解释（参数被拆散，甚至执行别的命令）。
// │        KProcess 以 execvp 直接启动，每个参数原样到达程序。返回类型随之改为 void
// │  Who  : Klpq::remove()（与 makeTop 同一条 KProcess 通路）
// │  When : 用户确认删除某个任务后
// │  How  : 伪代码：proc << lprm_path << "-P" << queue << id */
void Spooler::removeCommand( KProcess *proc, QString queue, QString id )
{
  *proc << lprm_path << "-P" << queue << id;
}

void Spooler::makeTopCommand( KProcess *proc, QString queue, QString id )
{
  *proc << lpc_path << "topq" << queue << id;
}

void Spooler::parseUpdate( MyRowTable *lb_list, QListBox *lb_status, QString lpq_in_buffer )
{
  QString temp;
  unsigned int i = 0, j = 0;
  /* ┌─ [KDE1 Revival 2026-12] lpq 输出按字符逐个取，不再逐字节取
  // │  What : 把 lpq 的输出按行拆开：含 "Rank" 的行之后的每一行进任务表，之前的进状态表
  // │  Why  : 原实现取 lpq_in_buffer[j].latin1()——TQChar::latin1() 对 U+0100 以上的字符
  // │        （中文）返回 0，队列里的中文文件名被整段吞成空字符；而且缓冲本身原先是在
  // │        recvLpq 里一个字节一个字节按 Latin-1 追加成的（UTF-8 的三个字节变成三个假字符）。
  // │        现在 recvLpq 按原始字节收集、进程结束时整体按 UTF-8 解码（见 klpq.cpp），
  // │        这里直接按 TQChar 搬运
  // │  Who  : Klpq::updateList（每次刷新队列）
  // │  When : lpq 退出后
  // │  How  : 伪代码：逐字符：非 '\n' → 累进行缓冲；'\n' → 含 "Rank" → 开始收任务行；
  // │        空行 → 跳过；未到任务区 → 状态表；否则 → 任务表 */
  TQChar c;
  for( j = 0; j < lpq_in_buffer.length(); j++ )
    {
      c = lpq_in_buffer[j];
      if ( c != '\n' )
	temp += c;
      else
	{
	  if(temp.contains("Rank"))
	     { i = 1; temp = ""; continue; }
	  if( temp.length() == 0 )
	    { temp = ""; continue; }
	  if(i == 0) 
	    {
	      lb_status->insertItem(temp);
	    }
	  else
	    {
	      lb_list->insertItem(temp);
	    }
	  temp = "";
	}
    }
}

int Spooler::parsePrinting( char *buffer, int len )
{
  unsigned char c;
  int j = 0;
  QString temp;
  while( j < len && (c = *(buffer+j)) != 0 )   /* [KDE1 Revival 2026-12] 先查长度再取字节：KProcess 的缓冲不以 NUL 结尾，原写法在 j==len 时多读一字节 */
    {
      j++;
      if ( c >= 128) break;
      if ( c != '\n' )
	temp += c;
      else
	{
	  if(temp.contains("Privileged"))
	    return -1;
	  temp = "";
	  }
    }
  return 0;
}

int Spooler::parseQueuing( char *buffer, int len )
{
  unsigned char c;
  int j = 0;
  QString temp;
  while( j < len && (c = *(buffer+j)) != 0 )   /* [KDE1 Revival 2026-12] 先查长度再取字节：KProcess 的缓冲不以 NUL 结尾，原写法在 j==len 时多读一字节 */
    {
      j++;
      if ( c >= 128) break;
      if ( c != '\n' )
	temp += c;
      else
	{
	  if(temp.contains("Privileged"))
	    return -1;
	  temp = "";
	}
    }
  return 0;
}

void Spooler::parseStatus( char *buffer, int len, QCheckBox *c_queuing, QCheckBox *c_printing )
{
  unsigned char c;
  int j = 0;
  QString temp;
  while( j < len && (c = *(buffer+j)) != 0 )   /* [KDE1 Revival 2026-12] 先查长度再取字节：KProcess 的缓冲不以 NUL 结尾，原写法在 j==len 时多读一字节 */
    {
      j++;
      if ( c >= 128) break;
      if ( c != '\n' )
	temp += c;
      else
	{
	  if(temp.contains("queuing"))
	    { 
	      if(temp.contains("disabled"))
		{ c_queuing->setChecked(FALSE); }
	      else
		{ c_queuing->setChecked(TRUE); }
	      temp = ""; continue; 
	    }
	  else if (temp.contains("printing"))
	    { 
	      if(temp.contains("disabled"))
		{ c_printing->setChecked(FALSE); }
		else
		  { c_printing->setChecked(TRUE); }
	      temp = ""; continue; 
	    }
	  temp = "";
	}
    }
}

// ------------------------------------------

SpoolerBsd::SpoolerBsd()
{
  KConfig *config = KApplication::getKApplication()->getConfig();
  config->setGroup("klpqBsd");
  lpc_path = config->readEntry("lpcCommand");
  QFileInfo fi;
  fi.setFile(lpc_path);
  if( !fi.isExecutable() )
    {
      fi.setFile("/usr/sbin/lpc");
      lpc_path = "/usr/sbin/lpc";
      if( !fi.isExecutable() )
	{
	  fi.setFile("/usr/bin/lpc");
	  lpc_path = "/usr/bin/lpc";
	  if( !fi.isExecutable() )
	    {
	      QMessageBox::warning( 0, klocale->translate("Can't find your lpc program !"),
				    klocale->translate("Sorry, I can't find your lpc program.\n"
"Please check the configuration under Config->Spooler.") );
	      lpc_path = "/usr/sbin/lpc";
	    }
	}
    }
  lpq_path = config->readEntry("lpqCommand", "lpq" );
  lprm_path = config->readEntry("lprmCommand", "lprm" );
  config->writeEntry("lpcCommand", lpc_path);
}

//----------------------------------------------------------------

SpoolerPpr::SpoolerPpr()
{
  KConfig *config = KApplication::getKApplication()->getConfig();
  config->setGroup("klpqPpr");
  lpc_path = config->readEntry("lpcCommand", "ppop" );
  lpq_path = config->readEntry("lpqCommand", "ppop" );
  lprm_path = config->readEntry("lprmCommand", "ppop" );
  config->writeEntry("lpcCommand", lpc_path);
}

void SpoolerPpr::updateCommand( KProcess * proc, QString queue )
{
  *proc << lpq_path << "lpq" << queue;
}

void SpoolerPpr::setQueuingCommand( KProcess *proc, QString queue, bool b )
{
  if( b )
    *proc << lpc_path << "accept" << queue;
  else
    *proc << lpc_path << "reject" << queue;
}

void SpoolerPpr::removeCommand( KProcess *proc, QString queue, QString id )
{
  /* [KDE1 Revival 2026-12] 同 Spooler::removeCommand：参数向量，不经 shell */
  *proc << lprm_path << "cancel" << queue + "-" + id;
}

void SpoolerPpr::makeTopCommand( KProcess *proc, QString queue, QString id )
{
  /* [KDE1 Revival 2026-12] "rush" 与 "队列-任务号" 是两个参数：原实现把它们连成
     "rush xxx-123" 一个参数传给 ppop，ppop 收到的是一个带着空格的怪参数，置顶从未生效 */
  *proc << lpc_path << "rush" << queue + "-" + id;
}

// ------------------------------------------

SpoolerLprng::SpoolerLprng()
{
  KConfig *config = KApplication::getKApplication()->getConfig();
  config->setGroup("klpqLprng");
  lpc_path = config->readEntry("lpcCommand");
  QFileInfo fi;
  fi.setFile(lpc_path);
  if( !fi.isExecutable() )
    {
      fi.setFile("/usr/sbin/lpc");
      lpc_path = "/usr/sbin/lpc";
      if( !fi.isExecutable() )
	{
	  fi.setFile("/usr/bin/lpc");
	  lpc_path = "/usr/bin/lpc";
	  if( !fi.isExecutable() )
	    {
	      QMessageBox::warning( 0, klocale->translate("Can't find your lpc program !"),
				    klocale->translate("Sorry, I can't find your lpc program.\n"
"Please check the configuration under Config->Spooler.") );
	      lpc_path = "/usr/sbin/lpc";
	    }
	}
    }
  lpq_path = config->readEntry("lpqCommand", "lpq" );
  lprm_path = config->readEntry("lprmCommand", "lprm" );
  config->writeEntry("lpcCommand", lpc_path);
}

void SpoolerLprng::parseUpdate( MyRowTable *lb_list, QListBox *lb_status, QString lpq_in_buffer )
{
  QString temp;
  unsigned int i = 0, j = 0, k = 0, start = 0;
  /* [KDE1 Revival 2026-12] 按字符取（理由同 Spooler::parseUpdate）；下方按 k 游标删「class」
     一段用的也是 TQString 自己的下标，字符与下标口径一致 */
  TQChar c;
  for( j = 0; j < lpq_in_buffer.length(); j++ )
    {
      c = lpq_in_buffer[j];
      if ( c != '\n' )
	temp += c;
      else
	{
	  if( temp.contains("Rank") )
	    { i = 1; temp = ""; continue; }
	  if( temp.length() == 0 )
	    { temp = ""; continue; }
	  if( i == 0 ) 
	    {
	      lb_status->insertItem(temp);
	    }
	  else
	    {
	      temp = temp.simplifyWhiteSpace();
	      k = start = 0;
	      while( temp[k] != ' ' && temp[k] != 0 ) // skip rank
		k++;
	      k++;
	      while( temp[k] != ' ' && temp[k] != 0 ) // skip owner
		k++;
	      k++;
	      start = k;
	      while( temp[k] != ' ' && temp[k] != 0 )
		k++;
	      temp = temp.remove(start, k-start); // remove class
	      lb_list->insertItem(temp);
	    }
	  temp = "";
	}
    }
}

int SpoolerLprng::parsePrinting( char *buffer, int len )
{
  unsigned char c;
  int j = 0;
  QString temp;
  while( j < len && (c = *(buffer+j)) != 0 )   /* [KDE1 Revival 2026-12] 先查长度再取字节：KProcess 的缓冲不以 NUL 结尾，原写法在 j==len 时多读一字节 */
    {
      j++;
      if ( c >= 128) break;
      if ( c != '\n' )
	temp += c;
      else
	{
	  if(temp.contains("permission"))
	    return -1;
	  temp = "";
	  }
    }
  return 0;
}

int SpoolerLprng::parseQueuing( char *buffer, int len )
{
  unsigned char c;
  int j = 0;
  QString temp;
  while( j < len && (c = *(buffer+j)) != 0 )   /* [KDE1 Revival 2026-12] 先查长度再取字节：KProcess 的缓冲不以 NUL 结尾，原写法在 j==len 时多读一字节 */
    {
      j++;
      if ( c >= 128) break;
      if ( c != '\n' )
	temp += c;
      else
	{
	  if(temp.contains("permission"))
	    return -1;
	  temp = "";
	}
    }
  return 0;
}

void SpoolerLprng::parseStatus(char *buffer, int len, QCheckBox *c_queuing, QCheckBox *c_printing)
{
  unsigned char c;
  int j = 0;
  int i = 0;
  QString temp;
  while( j < len && (c = *(buffer+j)) != 0 )   /* [KDE1 Revival 2026-12] 先查长度再取字节：KProcess 的缓冲不以 NUL 结尾，原写法在 j==len 时多读一字节 */
    {
      j++;
      if ( c >= 128) break;
      if ( c != '\n' )
	temp += c;
      else
	{
	  if( !temp.contains("Printer") )
	    {
	      temp = temp.simplifyWhiteSpace();
	      i = temp.find(' ')+1;
	      if( temp.mid(i, 2) == "di" )
		{ c_printing->setChecked(FALSE); }
	      else
		{ c_printing->setChecked(TRUE); }
	      if( temp.mid(temp.find(' ', i)+1, 2 ) == "di" )
		{ c_queuing->setChecked(FALSE); }
	      else
		{ c_queuing->setChecked(TRUE); }
	    }
	  temp = "";
	}
    }
}
