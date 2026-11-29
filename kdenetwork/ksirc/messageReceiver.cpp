//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#include "messageReceiver.h"
#include "ksircprocess.h"

KSircMessageReceiver::~KSircMessageReceiver()
{
}

void KSircMessageReceiver::sirc_receive(QString)
{
  tqWarning("Pure virtual sirc_receive called!!!!");
}

void KSircMessageReceiver::control_message(int, QString)
{
  tqWarning("Pure virutal control_messaga called for a message_receiver!\n");
}

void KSircMessageReceiver::setBroadcast(bool bd)
{
  broadcast = bd;
}

bool KSircMessageReceiver::getBroadcast()
{
  return broadcast;
}

filterRuleList *KSircMessageReceiver::defaultRules()
{
  return new  filterRuleList();
}
