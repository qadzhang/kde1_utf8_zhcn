//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#include "kintlist.h"

int KIntList::compareItems( TQPtrCollection::Item item1, TQPtrCollection::Item item2 )
{
  int* item1x = (int*)item1;
  int* item2x = (int*)item2;
  if( *item1x == *item2x )
    return 0;
  else if( *item1x < *item2x )
         return(-1);  
       else
         return(1);
}

