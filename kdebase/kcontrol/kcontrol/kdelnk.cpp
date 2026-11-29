//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#include "kdelnk.h"
#include "kdelnk.moc"

KKdelnk::KKdelnk( const char* pFile )
  : configFile(pFile)
{  
  parseConfigFiles();

  setGroup("KDE Desktop Entry");
}


void KKdelnk::parseConfigFiles()
{
  QFile aFile( configFile );
  aFile.open( IO_ReadOnly );
  parseOneConfigFile( aFile, 0L );
  aFile.close();
}
