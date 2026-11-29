// kmfoldernode.cpp

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#include "kmfoldernode.h"
#include "kmfolderdir.h"

static QString sEmpty("");

//-----------------------------------------------------------------------------
KMFolderNode::KMFolderNode(KMFolderDir* aParent, const char* aName):
  KMFolderNodeInherited(aParent)
{

  mType = "node";
  mName = aName;
  setName(mName);
}


//-----------------------------------------------------------------------------
KMFolderNode::~KMFolderNode()
{
}


//-----------------------------------------------------------------------------
const char* KMFolderNode::type(void) const
{
  return mType;
}


//-----------------------------------------------------------------------------
void KMFolderNode::setType(const char* aType)
{
  mType = aType;
}


//-----------------------------------------------------------------------------
bool KMFolderNode::isDir(void) const
{
  return FALSE;
}


//-----------------------------------------------------------------------------
const QString& KMFolderNode::path(void) const
{
  if (parent()) return parent()->path();
  return sEmpty;
}


//-----------------------------------------------------------------------------
const QString KMFolderNode::label(void) const
{
  return name();
}

#include "kmfoldernode.moc"
