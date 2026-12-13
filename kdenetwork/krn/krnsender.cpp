//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "krnsender.h"

#include <unistd.h>
#include <sys/utsname.h>
#include <stdlib.h>
#include <time.h>
#include <kmsgbox.h>
#include <kapp.h>

#include "kfileio.h"

#include "krnsender.moc"

extern QString outpath;

void KRNSender::setNNTP(NNTP *_server)
{
    server=_server;
    setMethod(smSMTP);
}

bool KRNSender::send(KMMessage *aMsg, short sendnow)  /* TQt3 迁移:默认参数只在声明处 */
{
    readConfig();
    tqDebug("KRNSender::send");
    aMsg->cleanupHeader();
    //Create a better Message-ID

//    aMsg->setHeaderField("Message-ID",
    if (sendnow==-1 && server->isConnected())
        sendnow=1;
    else if (sendnow==-1)
        sendnow=0;

    if (sendnow)
        return sendNow(aMsg);
    else
        return queue(aMsg);
}

bool KRNSender::doSendNNTP (KMMessage *msg)
{
    QString str, msgStr;
    assert(msg != NULL);
    msg->cleanupHeader();

    //Empty bodies make news servers and readers go insane
    if (msg->body().isEmpty())
        msg->setBody("\n\n\n");

    QString t;
    srand((int)time(NULL));
    t.sprintf("<%ld.%d@%s>",time(NULL),rand(),server->hostname.data());
    tqDebug("posting with ID=%s",t.data());
    msg->setHeaderField("Message-ID",t.data());
    msgStr = msg->asString();
    if (server->isReadOnly())
    {
        KMsgBox::message(0,klocale->translate("KRN - Error"), /* [KDE1 Revival 2026-12] 标题原来写死英文 */
                         klocale->translate("This server is read only"
                                            "you can't post here!"));
        return false;
    }
    int errcode=server->Post();
    tqDebug("post/errcode-->%d",errcode);
    if (!errcode)
    {
        tqWarning("The server closed the connection!");
        return false;
    }
    if (errcode!=340)
    {
        tqWarning("error posting, I said POST, and the server said:\n%s",
                 server->StatusResponse().data());
        return false;
    }
    errcode=server->SendData((const char *)msgStr);
    tqDebug("senddata/errcode-->%d",errcode);
    if (!errcode)
    {
        tqWarning("The server closed the connection!");
        return false;
    }
    if (errcode>240)
    {
        tqWarning("error posting, I said DATA, and the server said:\n%s",
                 server->StatusResponse().data());
        return false;
    }
    return true;
}

bool KRNSender::sendNow(KMMessage *aMsg)
{
    bool success=false;
    tqDebug("sending now!!!");
    if ((!aMsg->to().isEmpty()) ||
        (!aMsg->cc().isEmpty()) ||
        (!aMsg->bcc().isEmpty())) //It has an email recipient
    {
        tqDebug("sending by SMTP");
        KMSendSMTP *realSender = new KMSendSMTP(this);
        success=realSender->start();
        if (!success)
        {
            tqWarning("failed to send by SMTP");
            return success;
        }
        success=realSender->send(aMsg);
        if (!success)
        {
            tqWarning("failed to send by SMTP");
            return success;
        }
        success=realSender->finish();
        if (!success)
        {
            tqWarning("failed to send by SMTP");
            return success;
        }
        delete realSender;
    }
    if (!aMsg->groups().isEmpty())//It has destination groups
    {
        success=doSendNNTP(aMsg);
    }
    return success;
}

bool KRNSender::queue(KMMessage *aMsg)
{
    tqDebug("queuing now!!!");
    QFile f(outpath+aMsg->id());
    if (f.exists())
    {
        tqWarning("There exists another message with this ID!\n That shouldn't happen!!!");
        return FALSE;
    }
    if (!f.open (IO_WriteOnly))
    {
        tqWarning("I can't open for writing, so I can't spool this thing");
        return FALSE;
    }
    tqDebug("Spooling the message");
    f.writeBlock(aMsg->asString(),strlen(aMsg->asString()));
    f.close();
    
    return true;
}


bool KRNSender::sendQueued(const char *fname)
{
    bool success=false;
    KMMessage *mm=new KMMessage;
    mm->fromString(kFileToString(outpath+fname,TRUE,TRUE));
    success=sendNow(mm);
    delete mm;
    unlink(QString(outpath+fname).data());
    return success;
}
