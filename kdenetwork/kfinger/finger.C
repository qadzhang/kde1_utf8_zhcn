/*
    KFinger - ver 0.8.2

    KDE project - kdenetwork
    
    finger.C : Internet Finger protocol
    
    (c) Andrea Rizzi <rizzi@kde.org>
	27 May 1999
    
    License: GPL

*/

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <netdb.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/resource.h>
#include <stdlib.h>
#include <sys/time.h>
#include <fcntl.h>
#include <kapp.h>
#include "finger.h"
#include <unistd.h>
#include <errno.h>
#include <string.h> /* [2026-11-29] strerror */

FingerProtocol::FingerProtocol(/*const char * host,int port,*/char *buff, unsigned int size)
{
stopFlag=true ;
s=buff;
buf=buff;      // [2026-11-29] 见 finger.h：readBuff 追加上限
bufSize=size;
sock = -1;     // [2026-11-29] 连接建立前析构不得关闭随机值
sockNotif = 0; // [2026-11-29] 同上（仅由 connection() 创建）
}


FingerProtocol::~FingerProtocol()
{
    /* [2026-11-29] 只关闭仍有效的套接字（KDE1 Revival 稳定性修复）：readBuff 在对端关闭时已
     * close(sock) 并置 -1，原析构无条件再 close(sock) 会关掉被复用的描述符 */
    if (sock >= 0)
      ::close( sock);
    sock = -1;
}


bool FingerProtocol::connection(  const char * host,int port) 
{
  sock=::socket(PF_INET,SOCK_STREAM,0);
  if (sock < 0) return false;        
  
  struct sockaddr_in server;
  struct hostent *hostinfo;
  server.sin_family = AF_INET;
  server.sin_port = htons(port);
  hostinfo = gethostbyname(host);
  if ( !hostinfo )
    {
	  perror("Unknown host ");
	  ::close( sock );
	  sock = -1;
	  return false;	    
    }
  server.sin_addr = *(struct in_addr*) hostinfo->h_addr;      
  fcntl(sock,F_SETFL,(fcntl(sock,F_GETFL)|O_NDELAY));

  errno = 0;
  if (::connect(sock, (struct sockaddr*)(&server), sizeof(server))){
      if(errno != EINPROGRESS && errno != EWOULDBLOCK){
          ::close( sock );
          sock = -1;
          return false;   
      }
      }  else 
      {
       sockNotif = new QSocketNotifier(sock,QSocketNotifier::Read,this);
      QObject::connect(sockNotif, SIGNAL(activated(int )),this,SLOT(readBuff(int ))); 
       sockNotif->setEnabled(TRUE);
      return true;
      }
//tqWarning("Connecting...");  
  fd_set rd, wr;
  struct timeval timeout;
  int retval=0, n;

  n = 30 ; //60 seconds of TimeOut 

  while(n-- && stopFlag){
      /* [2026-11-29] 连接等待循环三处修正（KDE1 Revival 稳定性修复）：
       * ① select 的 nfds 须为 sock+1——原用 getrlimit(RLIMIT_NOFILE) 的软限（常见 1024，
       *    systemd 用户会话可到 100 万），超过 FD_SETSIZE 时内核越界写栈上的 fd_set；
       * ② rd/wr 须每轮重新 FD_SET——select 超时返回时会清空集合，原实现第二轮起等的是
       *    空集合，select 立即返回 0，60 s 超时实际只等了 2 s；
       * ③ 只把 retval>0 当连接成功——原 if(retval) 把 -1（EINTR 等错误）也当成已连接 */
      FD_ZERO(&rd);
      FD_ZERO(&wr);
      FD_SET(sock, &rd);
      FD_SET(sock, &wr);
      timeout.tv_usec = 0;
      timeout.tv_sec = 2;
      retval=select(sock+1, (fd_set *)&rd, (fd_set *)&wr, (fd_set *)0,
                   (struct timeval *)&timeout);
//      tqWarning("retval %i, val %i",retval,val);
      if(retval > 0){
          int soerr = 0;
          socklen_t solen = sizeof(soerr);
          if (getsockopt(sock, SOL_SOCKET, SO_ERROR, &soerr, &solen) < 0 || soerr != 0) {
              tqWarning("KFinger: connect failed: %s", strerror(soerr ? soerr : errno));
              break;  // 连接失败（拒绝/不可达），走下方的超时清理路径
          }
//	tqWarning("connected");    
           sockNotif = new QSocketNotifier(sock,QSocketNotifier::Read,this);
           QObject::connect(sockNotif, SIGNAL(activated(int )),this,SLOT(readBuff(int ))); 
           sockNotif->setEnabled(TRUE);
           return true ;
          }
      if (retval < 0 && errno != EINTR)
          break;
      qApp->processEvents();
      qApp->flushX();
  }
if(n<0)  /* 原 n==0 永不成立：while(n-- …) 退出时 n 为 -1（超时）或 ≥0（stopFlag 被清） */
  perror("Connection timeout");
  ::close( sock );
  sock= -1;
  return false;       
}



void FingerProtocol::readBuff( int     ) 
{
  tqWarning("read buff" );
  /* [2026-11-29] 重写（KDE1 Revival 稳定性修复）
   * What : 把到达的 finger 输出（去掉 CR）追加进缓冲，封顶 bufSize-1 字节，NUL 结尾后刷新显示
   * Why  : 原 do { n=read(&c,1); if (c!='\r') *s++=c; } while (n==1) 无边界检查——远端输出
   *        >8000 字节（finger @host 列全部用户、长 .plan）即堆溢出；read 返回 ≠1 时 c 未初始化
   *        仍被写入；MSG_PEEK 直接探入 *s 可能写到缓冲末尾之外
   * How  : 伪代码：peek 到局部字节；≤0 → 对端关闭：stopFlag=false, close, sock=-1, emit finish
   *          否则循环 read 1 字节：n==1 且非 '\r' 且 s<buf+bufSize-1 → 追加；n≠1 → 退出
   *          *s=0 → update() → 重新启用通知 */
  sockNotif->setEnabled(FALSE);
  char c;
  char probe;
  ssize_t n;
  int mn = recv( sock, &probe, 1, MSG_PEEK );
  if ( mn <= 0) {
	stopFlag=false;
        ::close( sock);
        sock = -1;  // 析构不再重复关闭
        emit finish();
	}
  else
	{
	do  {
	     n=read(sock,&c,1);
	     if (n==1 && c!='\r' && (unsigned int)(s - buf) < bufSize - 1)
	         *s++=c;
	    } while (n==1);
	 *s=0;
         update();
         sockNotif->setEnabled(TRUE);
        }
 
}

int FingerProtocol::writeString(QString st) 
{
    /* [2026-11-29] getsockopt 参数修正（KDE1 Revival 稳定性修复）：SO_ERROR 的值是 int，
     * 长度参数须传入 sizeof(val)——原以 1 字节 char 作缓冲且 len 未初始化，内核要么 EINVAL，
     * 要么把 4 字节写进 1 字节栈变量（栈越界写） */
    int val = 0;
    socklen_t len = sizeof(val);
    getsockopt(sock,SOL_SOCKET,SO_ERROR,(void*)&val,&len );
    //tqWarning("error %d ",val);
    if(val==0)
	write(sock,st,strlen(st));
    return val;
}
#include "finger.moc"

