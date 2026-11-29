/* This file is part of the KDE libraries
    Copyright (C) 1997 Matthias Kalle Dalheimer (kalle@kde.org)

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Library General Public
    License as published by the Free Software Foundation; either
    version 2 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Library General Public License for more details.

    You should have received a copy of the GNU Library General Public License
    along with this library; see the file COPYING.LIB.  If not, write to
    the Free Software Foundation, Inc., 59 Temple Place - Suite 330,
    Boston, MA 02111-1307, USA.
*/
// $Id: kconfig.cpp,v 1.21 1999/01/18 10:56:15 kulow Exp $
//
// $Log: kconfig.cpp,v $
// Revision 1.21  1999/01/18 10:56:15  kulow
// .moc files are back in kdelibs. Built fine here using automake 1.3
//
// Revision 1.20  1999/01/15 09:30:33  kulow
// it's official - kdelibs builds with srcdir != builddir. For this I
// automocifized it, the generated rules are easier to maintain than
// selfwritten rules. I have to fight with some bugs of this tool, but
// generally it's better than keeping them updated by hand.
//
// Revision 1.19  1999/01/11 13:53:42  kulow
// fixing bug 1311 - don't use data.sprintf("%s", data.data());
// the meaning is undefined
//
// Revision 1.18  1998/11/08 19:06:46  esken
// Several security fixes by adding checkAccess() tests before the creation
// of files and directorys. This is neccesary for SUID programs. Added
// checkAccess(), which checks if the user may write a file.
//
// checkAccess() is a global function, perhaps it should be moved to some
// KTools class as static member funtion later.
//
// Revision 1.17  1998/09/01 20:21:19  kulow
// I renamed all old qt header files to the new versions. I think, this looks
// nicer (and gives the change in configure a sense :)
//
// Revision 1.16  1998/08/23 15:58:32  kulow
// fixed some more advanced warnings
//
// Revision 1.15  1998/07/23 12:05:15  ettrich
// Matthias: small bugfix. Writing of simple KConfig objects (without
//  arguments constructed) was broken.
//
// Revision 1.14  1998/06/15 12:49:31  kulow
// applied patch to replace .kde with localkdedir()
//
// Revision 1.13  1998/05/26 14:14:56  kalle
// Two bugfixes in KConfig:
//
// - security hole when saving to symlinks in SUID mode
// - trailing comma was needed in string list
//
// Revision 1.12  1998/05/04 20:08:12  ettrich
// Matthias: \n, \t, \r are stored as \\n, \\t and \\r now.
//
// Revision 1.11  1998/01/18 14:38:44  kulow
// reverted the changes, Jacek commited.
// Only the RCS comments were affected, but to keep them consistent, I
// thought, it's better to revert them.
// I checked twice, that only comments are affected ;)
//
// Revision 1.9  1997/12/27 22:57:26  kulow
// I was a little bit nerved by the QFile warnings caused by the KApplication
// constructor, so I investigated a little bit ;) Fixed now
//
// Revision 1.8  1997/12/18 20:51:27  kalle
// Some patches by Alex and me
//
// Revision 1.7  1997/11/20 08:44:54  kalle
// Whoever says A should also say B...
// (reading ~/.kderc works again)
//
// Revision 1.6  1997/11/18 21:40:51  kalle
// KApplication::localconfigdir()
// KApplication::localkdedir()
// KConfig searches in $KDEDIR/share/config/kderc
//
// Revision 1.5  1997/10/21 20:44:43  kulow
// removed all NULLs and replaced it with 0L or "".
// There are some left in mediatool, but this is not C++
//
// Revision 1.4  1997/10/16 11:35:25  kulow
// readded my yesterday bugfixes. I hope, I have not forgotten one.
// I'm not sure, why this have been removed, but I'm sure, they are
// needed.
//
// Revision 1.3  1997/10/16 11:14:29  torben
// Kalle: Copyright headers
// kdoctoolbar removed
//
// Revision 1.1  1997/10/04 19:50:58  kalle
// new KConfig
//

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "kconfig.h"
#include <qfileinfo.h>
#include <stdlib.h>

#include "kapp.h"

#include "config.h"

#ifdef HAVE_SYS_STAT_H
#include <sys/stat.h>
#endif
#ifdef HAVE_UNISTD_H
#include <unistd.h>
#endif
#include <errno.h>
#include <string.h>
#ifdef HAVE_LIMITS_H
#include <limits.h>
#endif

static const char* aConfigFileName[] = 
{ 
  // !!! If you add/remove pathnames here, update CONFIGFILECOUNT a few lines
  // below!!!
  "/etc/kderc",
  KDEDIR"/share/config/kderc",
  "~/.kderc",
};

// [2026-08-31] 移除 1999 年的 /usr/lib/KDE/system.kderc 两个死路径：本项目
// 前缀为 /usr/kde1（KDEDIR 宏），Debian 12 上该两路径永不存在，留着徒增
// 无效探测与被外部文件劫持的风险（CONFIGFILECOUNT 同步 5→3）
const int CONFIGFILECOUNT = 3; // number of entries in aConfigFileName[]


static QString stringToPrintable(const QString& s){
  QString result;
  unsigned int i;
  for (i=0;i<s.length();i++){
    if (s[i] == '\n')
      result.append("\\n");
    else if (s[i] == '\t')
      result.append("\\t");
    else if (s[i] == '\r')
      result.append("\\r");
    else if (s[i] == '\\')
      result.append("\\\\");
    else
      result.insert(result.length(), s[i]);
  }
  return result;
}


KConfig::KConfig( const char* pGlobalAppFile, const char* pLocalAppFile )
{
  if( pGlobalAppFile )
	{
	  data()->aGlobalAppFile = pGlobalAppFile;
	  // the file should exist in any case
	  QFileInfo info( pGlobalAppFile );
	  if( !info.exists() )
		{
		  // Can we allow the write? (see above)
		  if( checkAccess( pGlobalAppFile, W_OK ) )
		    {
		      // Yes, write OK
		      QFile file( pGlobalAppFile );
		      file.open( IO_WriteOnly );
		      file.close();
		    }
		}
	}
  if( pLocalAppFile )
	{
	  data()->aLocalAppFile = pLocalAppFile;
	  // the file should exist in any case
	  QFileInfo info( pLocalAppFile );
	  if( !info.exists() )
		{
		  // Can we allow the write? (see above)
		  if ( checkAccess( pLocalAppFile, W_OK ) )
		    {
		      // Yes, write OK
		      QFile file( pLocalAppFile );
		      file.open( IO_WriteOnly );
                      // Set uid/gid (neccesary for SUID programs)
                      chown(file.name(), getuid(), getgid());
		      file.close();
		    }
		}
	}

  parseConfigFiles();
}


KConfig::~KConfig()
{
  sync();
}


void KConfig::parseConfigFiles()
{
  // Parse all desired files from the least to the most specific. This
  // gives the intended behaviour because the QDict returns the last
  // appropriate entry.
  
  // Parse the general config files
  for( int i = 0; i < CONFIGFILECOUNT; i++ )
    {
      QString aFileName = aConfigFileName[i];
     // replace a leading tilde with the home directory
      // is there a more portable way to find out the home directory?
      char* pHome = getenv( "HOME" );
      if( (aFileName[0] == '~') && pHome )
		aFileName.replace( 0, 1, pHome );

      QFile aConfigFile( aFileName );
      QFileInfo aInfo( aConfigFile );
      // only work with existing files currently
      if( !aInfo.exists() )
		continue;
      aConfigFile.open( IO_ReadOnly );
      parseOneConfigFile( aConfigFile, 0L, true ); 
	  aConfigFile.close();
    }
  
  // Parse app-specific config files if available
  if( !data()->aGlobalAppFile.isEmpty() )
	{
	  QFile aConfigFile( data()->aGlobalAppFile );
	  // we can already be sure that this file exists
	  aConfigFile.open( IO_ReadOnly );
	  parseOneConfigFile( aConfigFile, 0L, false );
	  aConfigFile.close();
	}
  if( !data()->aLocalAppFile.isEmpty() )
	{
	  QFile aConfigFile( data()->aLocalAppFile );
	  // we can already be sure that this file exists
 	  /* Actually, we can't: CHange by Alex */
 	  if (!aConfigFile.open( IO_ReadOnly)) {
		QString tmp = data()->aLocalAppFile.copy();
		data()->aLocalAppFile.sprintf("%s/share/config/%s",KApplication::localkdedir().data(),tmp.data());
 		aConfigFile.close();
 		aConfigFile.setName(data()->aLocalAppFile.data());
 		aConfigFile.open(IO_ReadOnly);
 	  } 

	  parseOneConfigFile( aConfigFile, 0L, false );
	  aConfigFile.close();
	}
}


bool KConfig::writeConfigFile( QFile& rConfigFile, bool bGlobal )
{
  bool bEntriesLeft = false;

  QTextStream* pStream = new QTextStream( &rConfigFile );

  // create a temporary dictionary that represents the file to be written
  QDict<KEntryDict> aTempDict( 37, FALSE );
  aTempDict.setAutoDelete( true );
  
  // setup a group entry for the default group
  KEntryDict* pDefGroup = new KEntryDict( 37, false );
  pDefGroup->setAutoDelete( true );
  aTempDict.insert( "<default>", pDefGroup );
  
  // fill the temporary structure with entries from the file
  parseOneConfigFile( rConfigFile, &aTempDict, bGlobal );

  // augment this structure with the dirty entries from the normal structure
  QDictIterator<KEntryDict> aIt( data()->aGroupDict );

  // loop over all the groups
  const char* pCurrentGroup;
  while( (pCurrentGroup = aIt.currentKey()) )
	{
	  QDictIterator<KEntryDictEntry> aInnerIt( *aIt.current() );
	  // loop over all the entries
	  KEntryDictEntry* pCurrentEntry;
	  while( (pCurrentEntry = aInnerIt.current()) )
		{
		  if( pCurrentEntry->bDirty )
			{
			  // only write back entries that have the same
			  // "globality" as the file
			  if( pCurrentEntry->bGlobal == bGlobal )
				{
				  // enter the
				  // *aInnerIt.currentKey()/pCurrentEntry->aValue pair
				  // into group *pCurrentGroup in aTempDict
				  KEntryDict* pTempGroup;
				  if( !( pTempGroup = aTempDict[ pCurrentGroup ] ) )
					{
					  // group does not exist in aTempDict
					  pTempGroup = new KEntryDict( 37, false );
					  pTempGroup->setAutoDelete( true );
					  aTempDict.insert( pCurrentGroup, pTempGroup );
					}
				  KEntryDictEntry* pNewEntry = new KEntryDictEntry();
				  pNewEntry->aValue = pCurrentEntry->aValue;
				  pNewEntry->bDirty = false;
				  pNewEntry->bGlobal = pCurrentEntry->bGlobal;
				  pNewEntry->bNLS = pCurrentEntry->bNLS;
				  pTempGroup->replace( aInnerIt.currentKey(), 
									   pNewEntry );
				}
			  else
				// wrong "globality" - might have to be saved later
				bEntriesLeft = true;
			}
		  ++aInnerIt;
		}
	  ++aIt;
	}
  // truncate file
  delete pStream;
  rConfigFile.close();

  /* Does program run SUID and user would not be allowed to write 
   * to the file, if it doesn't run  SUID?
   */
  if( ! checkAccess( rConfigFile.name(), W_OK ) ) // write not allowed
    return false; // can't allow to write config data.


  /* [KDE1 Revival 2026] 配置先写同目录临时文件，再 rename 原子替换
   * What : 把全部配置内容写入与目标同目录的临时文件，成功后 rename 覆盖目标文件
   * Why  : 1999 年原实现以 IO_Truncate 原地截断重写：写入期间进程被杀（注销时 kwm 杀客户端、
   *        会话保存）、崩溃、磁盘满、断电，配置文件即被截断为空或半截——下次登录 kpanelrc/
   *        kwmrc 等全部丢失；原实现也不检查 open 返回值，失败时所有 << 写入静默丢弃。
   *        rename 在同一文件系统内原子：目标文件要么原样保留，要么被完整的新文件替换。
   * Who  : KConfig::sync → 本函数（所有经 KConfig 落盘的配置）
   * When : sync() 判定有脏条目时
   * Where: 临时文件与目标同目录（保证同文件系统）；目标若为符号链接则取 realpath 后的真实文件
   *        （保持 1999 年"写穿符号链接"的行为）
   * How  : 伪代码——
   *          1. 目标 = realpath(原名) 失败则原名；stat 目标：存在 → 记下权限位与属主
   *          2. 临时名 = 目标 + ".<pid>.tmp"；打开 IO_WriteOnly|IO_Truncate
   *             失败 → 告警并退回 1999 年的原地截断写入（目录不可写但文件可写的场合）
   *          3. 目标已存在 → 临时文件 fchmod 为原权限位、fchown 为原属主；
   *             不存在 → fchown 为真实 uid/gid（SUID 程序落盘的配置须归真实用户，对应原实现的 chown）
   *          4. 写入全部条目 → flush → fsync → close；任一步失败 → 删除临时文件、告警、保留原文件
   *          5. rename(临时, 目标) 失败 → 删除临时文件、告警、保留原文件
   *          6. 原有收尾：重新打开目标文件（调用方随后 close） */
  QString aTarget = rConfigFile.name();
  {
    char resolved[ PATH_MAX ];
    if ( realpath( aTarget.data(), resolved ) )
      aTarget = resolved;
  }
  struct stat st;
  const bool bExists = ( ::stat( aTarget.data(), &st ) == 0 );

  QString aTempName = aTarget + "." + QString::number( (long)getpid() ) + ".tmp";
  QFile aTempFile( aTempName );
  QFile* pWriteFile;
  if ( aTempFile.open( IO_WriteOnly | IO_Truncate ) )
    {
      if ( bExists )
        {
          fchmod( aTempFile.handle(), st.st_mode & 0777 );
          int r = fchown( aTempFile.handle(), st.st_uid, st.st_gid ); (void)r; // 非属主时失败属正常，与原 chown 一样忽略
        }
      else
        {
          int r = fchown( aTempFile.handle(), getuid(), getgid() ); (void)r;
        }
      pWriteFile = &aTempFile;
    }
  else
    {
      tqWarning( "KConfig::writeConfigFile: 无法创建临时文件 %s（%s），退回原地写入",
                 aTempName.data(), strerror( errno ) );
      if ( ! rConfigFile.open( IO_Truncate | IO_WriteOnly ) )
        tqWarning( "KConfig::writeConfigFile: 无法打开 %s 写入（%s），本次修改未能保存",
                   rConfigFile.name().data(), strerror( errno ) );
      pWriteFile = &rConfigFile;
    }

  pStream = new QTextStream( pWriteFile );
  
  // write a magic cookie for Fritz' mime magic
  *pStream << "# KDE Config File\n";

  // write back -- start with the default group
  KEntryDict* pDefWriteGroup = aTempDict[ "<default>" ];
  if( pDefWriteGroup )
	{
	  QDictIterator<KEntryDictEntry> aWriteInnerIt( *pDefWriteGroup );
	  while( aWriteInnerIt.current() )
		{
		  if( aWriteInnerIt.current()->bNLS && 
			  QString( aWriteInnerIt.currentKey() ).right( 1 ) != "]" )
			// not yet localized, but should be
			*pStream << aWriteInnerIt.currentKey() << '[' 
					 << data()->aLocaleString << ']' << "=" 
					 << stringToPrintable(aWriteInnerIt.current()->aValue) << '\n';
		  else
			// need not be localized or already is
			*pStream << aWriteInnerIt.currentKey() << "=" 
					 << stringToPrintable(aWriteInnerIt.current()->aValue) << '\n';
		  ++aWriteInnerIt;
		}
	}
  
  QDictIterator<KEntryDict> aWriteIt( aTempDict );
  while( aWriteIt.current() )
	{
	  // check if it's not the default group (which has already been written)
	  if( strcmp (aWriteIt.currentKey(), "<default>" ) )
		{
		  *pStream << '[' << aWriteIt.currentKey() << ']' << '\n';
		  QDictIterator<KEntryDictEntry> aWriteInnerIt( *aWriteIt.current() );
		  while( aWriteInnerIt.current() )
			{
			  if( aWriteInnerIt.current()->bNLS && 
				  QString( aWriteInnerIt.currentKey() ).right( 1 ) != "]" )
				// not yet localized, but should be
				*pStream << aWriteInnerIt.currentKey() << '[' 
						 << data()->aLocaleString << ']' << "=" 
						 << stringToPrintable(aWriteInnerIt.current()->aValue) << '\n';
			  else
				// need not be localized or already is
				*pStream << aWriteInnerIt.currentKey() << "="
						 << stringToPrintable(aWriteInnerIt.current()->aValue) << '\n';
			  ++aWriteInnerIt;
			}
		}
	  ++aWriteIt;
	}
  
  // clean up
  delete pStream;
  /* [KDE1 Revival 2026] 临时文件路径：刷到磁盘再 rename；写入出错或 rename 失败则删临时文件、
   * 原文件分毫未动。原地写入路径只需 close（与原实现一致） */
  pWriteFile->flush();
  if ( pWriteFile == &aTempFile )
    ::fsync( aTempFile.handle() );
  pWriteFile->close();
  if ( pWriteFile == &aTempFile )
    {
      const bool bReplaced = ( aTempFile.status() == IO_Ok &&
                               ::rename( aTempName.data(), aTarget.data() ) == 0 );
      if ( !bReplaced )
        {
          tqWarning( "KConfig::writeConfigFile: 写入 %s 失败（%s），保留原文件",
                     aTarget.data(), strerror( errno ) );
          ::unlink( aTempName.data() );
        }
    }


  // Reopen the config file.

  // Can we allow the write? (see above)
  if( checkAccess( rConfigFile.name(), W_OK ) )
    // Yes, write OK
    rConfigFile.open( IO_ReadWrite );
  else
    rConfigFile.open( IO_ReadOnly );
  
  return bEntriesLeft;
}


void KConfig::sync()
{
  // write-sync is only necessary if there are dirty entries
  if( data()->bDirty ) 
	{
	  bool bEntriesLeft = true;
	  bool bLocalGood = false;

	  // find out the file to write to (most specific writable file)
	  // try local app-specific file first
	  if( !data()->aLocalAppFile.isEmpty() )
	    {
	      // Can we allow the write? We can, if the program
	      // doesn't run SUID. But if it runs SUID, we must
	      // check if the user would be allowed to write if
	      // it wasn't SUID.
	      if( checkAccess( data()->aLocalAppFile, W_OK ) ) // we would be allowed anyhow
		{    
		  // is it writable?
		  QFile aConfigFile( data()->aLocalAppFile );
		  aConfigFile.open( IO_ReadWrite );
                  // Set uid/gid (neccesary for SUID programs)
                  chown(aConfigFile.name(), getuid(), getgid());
 
		  if ( aConfigFile.isWritable() )
		    {
		      bEntriesLeft = writeConfigFile( aConfigFile, false );   
		      bLocalGood = true;
		    }
		  aConfigFile.close();
		}
	    }

	  // If we could not write to the local app-specific config file,
	  // we can try the global app-specific one. This will only work
	  // as root, but is worth a try.
	  if( !bLocalGood && !data()->aGlobalAppFile.isEmpty() )
	    {
	      // Can we allow the write? (see above)
	      if( checkAccess( data()->aGlobalAppFile, W_OK ) )
		{    
		  // is it writable?
		  QFile aConfigFile( data()->aGlobalAppFile );
		  aConfigFile.open( IO_ReadWrite );
		  if ( aConfigFile.isWritable() )
		    {
		      bEntriesLeft = writeConfigFile( aConfigFile, false );   
		      bLocalGood = true;
		    }
		  aConfigFile.close();
		}
	    }

	  if( bEntriesLeft )
		// If there are entries left, either something went wrong with
		// the app-specific files or there were global entries to write.
		{
		  // try other files
		  for( int i = CONFIGFILECOUNT-1; i >= 0; i-- )
			{
			  QString aFileName = aConfigFileName[i];
			  // replace a leading tilde with the home directory
			  // is there a more portable way to find out the home directory?
			  char* pHome = getenv( "HOME" );
			  if( (aFileName[0] == '~') && pHome )
				aFileName.replace( 0, 1, pHome );
	  
			  QFile aConfigFile( aFileName );
			  QFileInfo aInfo( aConfigFile );
			  // can we allow the write? (see above)
			  if( checkAccess ( aFileName, W_OK ) )
			    {

			      if( ( aInfo.exists() && aInfo.isWritable() ) ||
				  ( !aInfo.exists() && 
				    QFileInfo( aInfo.dirPath( true ) ).isWritable() ) )
				{
				  aConfigFile.open( IO_ReadWrite );
                                  // Set uid/gid (neccesary for SUID programs)
                                  chown(aConfigFile.name(), getuid(), getgid());
 				  writeConfigFile( aConfigFile, true );
				  break;
				}
			    }
			}
		}
	}

  // no more dirty entries
  rollback();
}
#include "kconfig.moc"

