//
// KBlackbox
//
// A simple game inspired by an emacs module
// 
// File: main.cpp
//
// The main() function
// 


//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#include <kapp.h>

#include "kbbgame.h"
#include "version.h"

/*
  The program starts here. 
*/

int main( int argc, char **argv )
{
  KApplication a(argc,argv);			
  KBBGame v;
  
  a.setMainWidget( &v );
  tqDebug( "Thank you for running KBlackBox, version %s.", KBVERSION );
  v.show();
  return a.exec();
}
