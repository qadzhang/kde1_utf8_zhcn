//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "net.h"

#include <string.h>
#include <errno.h>

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/utsname.h>
#include <unistd.h>
#include <netinet/in.h>
#include <netdb.h>
#include <ctype.h>

#include <qmsgbox.h>

// ┌─ What : 名字进出协议定长字段（char[NAME_LENGTH]，10 字节）的三件小工具：
// │         clipName（从 C 串取）、fieldName（从定长字段取）、putName（写进定长字段）
// │  Why  : 协议里的名字字段都不保证有终止符。原来一律 strncpy(dst, src, 10)：源串够长就不写
// │         终止符，之后 pl[i]->name = 字段 这种 char* 用法会一路读进相邻成员；客户端发送
// │         自己的名字时更是 strncpy 后直接 strlen(name)，越过 name[10] 读到后面的对象内存，
// │         再把多出来的字节原样发给对方（既泄露内存，对方也因「消息过长」拒绝连接）。
// │         名字输入框的 maxLength 是按字符数的（10 个字符），4 个汉字就有 12 字节——
// │         中文环境下很容易踩到；而且 strncpy 会把汉字从中间切断。
// │         统一在入口处截到 NAME_LENGTH-1 字节、在 UTF-8 字符边界上截断，之后所有 strncpy
// │         都能带上终止符。
// │  Who  : checkParam（本方名字）、服务器读客户端名字、双方收发 names_msg / s_msg
// │  When : 名字进出协议字段的每一处
// │  Where: net.cpp 内部
// │  How  : 伪代码——
// │           len = strnlen(s, maxScan)（最多扫 maxScan 字节，不越界）
// │           若 len > NAME_LENGTH-1：len = NAME_LENGTH-1；截断点落在续字节（10xxxxxx）上就回退
// │           返回 QString::fromUtf8(s, len)
// │         putName：strncpy 写入 NAME_LENGTH-1 字节，末尾强制补 '\0'
static QString nameFrom(const char *s, int maxScan)
{
	if ( s==0 ) return QString();
	int len = strnlen(s, maxScan);
	if ( len > NAME_LENGTH-1 ) {
		len = NAME_LENGTH-1;
		while ( len > 0 && ((unsigned char)s[len] & 0xc0)==0x80 ) len--;
	}
	return QString::fromUtf8(s, len);
}
/* 来源是以 NUL 结尾的 C 串 */
static QString clipName(const char *s) { return nameFrom(s, s ? strlen(s) : 0); }
/* 来源是协议里的 char[NAME_LENGTH] 定长字段（不保证有终止符） */
static QString fieldName(const char *p) { return nameFrom(p, NAME_LENGTH); }
/* 写进 char[NAME_LENGTH] 字段 */
static void putName(char *dst, const char *src)
{
	QString s = clipName(src);
	strncpy(dst, s, NAME_LENGTH-1);
	dst[NAME_LENGTH-1] = '\0';
}

// ┌─ What : 往socket发送一条协议消息（write 的替代）
// │  Why  : 对方进程被杀、网络复位之后本端再写，write 会触发 SIGPIPE；TQt3 与 KApplication 都
// │         没有忽略它，进程直接被杀——「对方一崩，这一端也跟着消失」，连报错框都来不及出。
// │         用 send 带 MSG_NOSIGNAL：连接断了只是返回 -1/EPIPE，由随后的 read 判出对方已退出。
// │  Who  : 本文件所有向socket写消息的地方
// │  When : 收发协议消息时
// │  Where: Linux 的 <sys/socket.h> 提供 MSG_NOSIGNAL
// │  How  : 伪代码——return send(sock, buf, len, MSG_NOSIGNAL)
static int sendMessage(int sock, const void *buf, int len)
{
	/* [KDE1 Revival 2026-12] send 与 write 一样可能只送出一部分（对方接收慢、本端发送缓冲满的时候），
	 * 原来发出去多少不管——协议消息缺了后半截，对面只能报「未知数据」。循环到全部送完；
	 * 返回实际送出的字节数，出错返回 -1 */
	const char *p = (const char *)buf;
	int total = 0;
	while ( len > 0 ) {
		int n = (int)send(sock, p, len, MSG_NOSIGNAL);
		if ( n < 0 ) {
			if ( errno==EINTR )
				continue;
			return -1;
		}
		p += n;
		len -= n;
		total += n;
	}
	return total;
}


Player::Player( NetObject *pa )
{
	parent = pa;
	sock = -1;
	label = 0;
	height = 0;
	lines = 0;
	racc = 0;
}

Player::~Player()
{
	if ( label!=0 ) delete label;
	
	/* if connected : try to send an END_MSG */
	if ( sock!=-1 ) {
		parent->writeSelect();
		if ( parent->writeIsset(sock) ) {
			sendMessage( sock, END_MSG, (int)strlen(END_MSG) ); /* [2026-12] 见 sendMessage */
		}
		close(sock);
	}
}

NetObject::NetObject( const char *tmp_address, const char *tmp_name,
					 const char *tmp_port )
{
	if ( tmp_address ) t_address = tmp_address;
	else {
		// Lookup things via uname
		struct utsname thishost;
		if ( uname(&thishost) == 0)
			// Success: uname tells me the host name
			t_address = thishost.nodename;
		else
			// Last resort: Read Environment name
			t_address = getenv("HOSTNAME");
	}
	
	if ( tmp_name ) t_name = tmp_name;
	else t_name = NET_DEFAULT_NAME;
	
	if ( tmp_port ) t_port = tmp_port;
	else t_port = NET_DEFAULT_PORT;
	
	init();
}

void NetObject::init( )
{
	max_fd = 0;
	FD_ZERO(&read_set);
	FD_ZERO(&write_set);
	
	/* create a first player */
	nb_pl = 0;
	pl = new Player *[1];          /* [2026-12] 与各处的 new[] 统一，释放时一律 delete [] */
	pl[0] = new Player(this);
}

void NetObject::clean()
{
	for (int i=0; i<=nb_pl; i++)
		delete pl[i];
	delete [] pl;

	init();
}

void NetObject::deleteLabel(int i)
{
	if ( pl[i]->label!=0 ) {
		delete pl[i]->label;
		pl[i]->label = 0;
	}
}

void NetObject::initSelect(int time)
{
	read_tmp = read_set;
	write_tmp = write_set;
	
	tv.tv_sec = time;
	tv.tv_usec = 0;
}

void NetObject::readSelect(int time)
{
	initSelect(time);
	select(max_fd+1, &read_tmp, 0, 0, &tv);
}

void NetObject::writeSelect(int time)
{
	initSelect(time);
	select(max_fd+1, 0, &write_tmp, 0, &tv);
}

bool NetObject::checkParam( const char *nname, const char *naddress,
						    const char *nport, QString &serror )
{
	struct hostent *host = 0;
	bool ok;
	
	serror = "";
	
	/* set address and name of the first player */
	pl[0]->address = naddress;
	pl[0]->name = clipName(nname);   /* [2026-12] 按协议字段长度/字符边界截断，见 nameFrom */

	/* test & set the port */
	t_port = nport;
	int tmp_port = t_port.toInt(&ok);
	if ( !ok || tmp_port<=0 ) {
		serror = i18n("Illegal port");
		return FALSE;
	}

	/* test the address */
	if ( naddress[0]==0 ) {
		serror = i18n("Null address");
		return FALSE;
	}
	// ┌─ What : 把服务器地址（数字形式或主机名）解析成 IPv4 地址
	// │  Why  : 原来的代码只处理数字开头的地址（isdigit 才去 gethostbyname），主机名直接跳过，
	// │         netaddr 保持未初始化就去 connect；而对话框预填的默认地址正是本机名（uname），
	// │         照默认值点「连接」只会得到 Connect error。gethostbyname 对数字地址不需要 DNS，
	// │         对主机名才去解析——两种形式统一交给它。
	// │  Who  : NetDialog::connecting → checkParam
	// │  When : 点击「连接」时
	// │  Where: netaddr（in_addr_t，32 位，与 struct in_addr 等长）；原来是 *(long *)host->h_addr，
	// │         在 x86-64 上从 4 字节的地址里多读 4 字节
	// │  How  : 伪代码——
	// │           host = gethostbyname(地址)；失败或不是 IPv4 → Unknown address
	// │           memcpy(netaddr ← host->h_addr, sizeof(netaddr))
	host = gethostbyname(naddress);
	if ( host==0 || host->h_addrtype!=AF_INET || host->h_addr==0 ) {
		serror = i18n("Unknown address");
		return FALSE;
	}
	memcpy(&netaddr, host->h_addr, sizeof(netaddr));
	return TRUE;
}

bool NetObject::createSocket( QString& serror )
{
	int sock;

	// ┌─ What : 创建套接字之前，先把本对象上一只socket关掉
	// │  Why  : 对话框里 connect/bind 失败后可以改参数重试，每次重试都重新走这里；
	// │         原来直接覆盖 pl[0]->sock，上一只socket再没人关——每重试一次泄漏一个描述符
	// │         （客户端 connect 成功但发送失败的那只还是已连接的）。
	// │  Who  : NetDialog::connecting
	// │  When : 每次点击「连接」
	// │  Where: 第一玩家 pl[0] 的socket
	// │  How  : 伪代码——若 pl[0]->sock != -1：从 fd 集合里摘掉、close、置回 -1
	if ( pl[0]->sock!=-1 ) {
		FD_CLR(pl[0]->sock, &read_set);
		FD_CLR(pl[0]->sock, &write_set);
		close(pl[0]->sock);
		pl[0]->sock = -1;
	}

	/* create socket */
	sock = socket(PF_INET, SOCK_STREAM, 0);
	if ( sock<0 ) {
		serror = i18n("Cannot create socket");
		return FALSE;
	}
	max_fd = sock;
	
	/* set socket's options */
	int one = 1;
	setsockopt(sock, SOL_SOCKET, SO_REUSEADDR,
			   (const void *)&one, sizeof(one));
	
	/* assign the descriptor to the first player */
	pl[0]->sock = sock;
	return TRUE;
}

bool NetObject::hasReceivedMsg(const char *msg)
{
	return ( strncmp(buff, msg, strlen(msg))==0 );
}

/* ┌─ [KDE1 Revival 2026-12] 把一条协议消息读全
// │  What : 把第 i 个玩家这条连接上到达的数据攒进 pl[i]->rbuf，直到攒够 want 字节（或 untilNul 时读到终止符）
// │  Why  : TCP 是字节流，不保留消息边界：一次 read() 读到多少全看当时到了多少。原实现每条消息只 read 一次——
// │         一条消息分两次到达（广域网上很常见），后半截还没到就判定「未知数据」散场；后半截下次又被当成
// │         新的一条消息，整个流从此错位。服务器收名字那一处更隐蔽：名字的前一半被当成整个名字。
// │         另外两处对套接字调 fsync()：Linux 上返回 EINVAL，什么也不做
// │  Who  : ClientNetObject / ServerNetObject 的 dialogTimeout、initGame、playTimeout
// │  When : 每次要读一条固定长度的协议消息时
// │  Where: 每条连接一个接收缓冲（Player::rbuf），多个客户端互不串扰
// │  How  : 伪代码：
// │            循环：
// │              攒够了（≥ want 字节，或 untilNul 且缓冲里有 '\0'）→ 返回 1
// │              没地方再放（untilNul 而缓冲已满）→ 返回 1（调用方按「超长」处理）
// │              非阻塞地收一次（MSG_DONTWAIT）：
// │                收到 → 计数、继续
// │                对方关闭 → 返回 -1
// │                暂时没有数据 → waitMs > 0 且没超过期限：用 select 等这条连接可读（至多剩余的毫秒数）后继续；
// │                              否则返回 0（「还没收全」，调用方下一拍再来）
// │                被信号打断 → 继续；其他错误 → 返回 -1
// │          收全之后：数据在 pl[i]->rbuf，字节数 pl[i]->racc；用完调 consumeMessage() */
int NetObject::fillMessage(int i, int want, bool untilNul, int waitMs)
{
	Player *p = pl[i];
	if ( want > MAX_BUFF )
		want = MAX_BUFF;
	struct timeval start;
	bool timed = waitMs > 0;
	if ( timed )
		gettimeofday(&start, 0);

	for (;;) {
		if ( p->racc >= want || (untilNul && memchr(p->rbuf, '\0', p->racc)) )
			return 1;
		int room = untilNul ? MAX_BUFF : want;
		if ( p->racc >= room )
			return 1;
		int n = (int)recv(p->sock, p->rbuf + p->racc, room - p->racc, MSG_DONTWAIT);
		if ( n > 0 ) {
			p->racc += n;
			continue;
		}
		if ( n == 0 )
			return -1;
		if ( errno==EINTR )
			continue;
		if ( errno!=EAGAIN && errno!=EWOULDBLOCK )
			return -1;

		if ( !timed )
			return 0;
		struct timeval now;
		gettimeofday(&now, 0);
		long left = (long)waitMs - ((now.tv_sec - start.tv_sec) * 1000
									+ (now.tv_usec - start.tv_usec) / 1000);
		if ( left <= 0 )
			return 0;
		fd_set fds;
		FD_ZERO(&fds);
		FD_SET(p->sock, &fds);
		struct timeval tv;
		tv.tv_sec = left / 1000;
		tv.tv_usec = (left % 1000) * 1000;
		if ( select(p->sock + 1, &fds, 0, 0, &tv) < 0 && errno!=EINTR )
			return -1;
	}
}

/* ┌─ [KDE1 Revival 2026-12] fillMessage 报告连接断了：区分「对方取消」与「对方消失」
// │  What : r ≥ 0 → 没出错，返回 false；r < 0 → 断开之前收到的数据以 END_MSG 开头就是对方取消（serror = cancel），
// │         否则是对方消失（serror = died），返回 true
// │  Why  : 取消的消息可能和关闭连接挤在一起到达：原来先 read 后判断，只要这一次 read 返回 0 就报「消失」，
// │         明明收到了 END_MSG */
bool NetObject::fillError(int r, int i, const char *died, const char *cancel,
						 QString& serror )
{
	if ( r >= 0 )
		return FALSE;
	if ( pl[i]->racc > 0 ) {
		memcpy(buff, pl[i]->rbuf, pl[i]->racc);
		buff[pl[i]->racc] = '\0';
		if ( hasReceivedMsg(END_MSG) ) {
			serror = cancel;
			return TRUE;
		}
	}
	serror = died;
	return TRUE;
}

/* [KDE1 Revival 2026-12] 一条消息处理完：从接收缓冲里取走 used 字节，剩下的（同一拍里跟着到的下一条消息）前移 */
void NetObject::consumeMessage(int i, int used)
{
	Player *p = pl[i];
	if ( used < 0 )
		used = 0;
	if ( used > p->racc )
		used = p->racc;
	if ( used < p->racc )
		memmove(p->rbuf, p->rbuf + used, p->racc - used);
	p->racc -= used;
}

void NetObject::getPlayerInfos(QString &infos, int i)
{
	infos = (const char *)pl[i]->name;
	infos += " "; infos += i18n("at"); infos += " ";
	infos += (const char *)pl[i]->address;
}

void NetObject::ownStatus(int height, int lines)
{
	pl[0]->height = height;
	pl[0]->lines = lines;
}

void NetObject::gameOver( QString& serror )
{
	QString msg = i18n("Game over");;
	msg += " :" + serror;
	ERROR(msg);
	endClientConnection();
}

/*********************/
/* client net object */
ClientNetObject::ClientNetObject( const char *tmp_address,
								 const char *tmp_name, const char *tmp_port )
: NetObject(tmp_address, tmp_name, tmp_port)
{
	timeout = CLIENT_TIMEOUT;
	mode = CLIENT_MODE;
}

bool ClientNetObject::connectSocket( QString &serror )
{
	/* set the net address */
	sin.sin_family = AF_INET;
	sin.sin_port = htons(port);
	sin.sin_addr.s_addr = netaddr;
	
	/* connect the socket to server */
	if ( ::connect(pl[0]->sock, (struct sockaddr *)&sin, sizeof(sin))<0 ) {
		serror = i18n("Connect error");
		return FALSE;
	}
	
	FD_SET(pl[0]->sock, &read_set);
	FD_SET(pl[0]->sock, &write_set );

	/* send name */
	writeSelect();
    if ( !writeIsset(pl[0]->sock) ) {	
		serror = i18n("Server unreachable");
        return FALSE;    
	}
	putName(name, (const char *)pl[0]->name);   /* [2026-12] 见 putName */
    sendMessage( pl[0]->sock, name, (int)strlen(name)+1 );
	
	return TRUE;
}

bool ClientNetObject::dialogTimeout( QString& serror )
{
	/* message from server :
	 * 	   <=0 means the server died (or an error)
	 * 	   END_MSG means a cancel of the server
	 * 	   PLAY_MSG means to get ready for the following */
	readSelect();
	
	if ( !readIsset(pl[0]->sock) ) {
		serror = "";
		return FALSE;
	}
	/* [KDE1 Revival 2026-12] 开局消息 = PLAY_MSG + 两个名字（定长）：读全了才认，没收全下一拍接着收 */
	const int need = (int)strlen(PLAY_MSG) + (int)sizeof(names_msg);
	int r = fillMessage(0, need);
	if ( r==0 ) {
		serror = "";
		return FALSE;
	}
	if ( fillError(r, 0, i18n("The server has died"),
				   i18n("Cancel from server"), serror) )
		return FALSE;

	memcpy(buff, pl[0]->rbuf, need);
	buff[need] = '\0';
	consumeMessage(0, need);
	if ( hasReceivedMsg(PLAY_MSG) )
		return TRUE;
	
	serror = i18n("Unknown data from server");
	return FALSE;
}

bool ClientNetObject::initGame( QString& serror )
{
	/* create the previous and the next opponent ie the players #1 & #2 */
	new_pl = new Player *[3];
	new_pl[0] = pl[0];
	delete [] pl;
	pl = new_pl;
	pl[1] = new Player(this);
	pl[2] = new Player(this);
	nb_pl = 2;
	
	/* read name of these opponents */
	/* [2026-12] buff 是 read() 读进来的，不保证有终止符：按字段宽度取（见 nameFrom） */
	pl[2]->name = fieldName( &buff[strlen(PLAY_MSG)] );
	pl[1]->name = fieldName( &buff[strlen(PLAY_MSG)+NAME_LENGTH] );
	
	/* send READY_MSG to server */
	writeSelect();
	
	if ( !writeIsset(pl[0]->sock) ) {
		serror = i18n("Server unreachable");
		return FALSE;
	}
	sendMessage( pl[0]->sock, READY_MSG, (int)strlen(READY_MSG) );
	
	return TRUE;
}

bool ClientNetObject::playTimeout( QString& serror )
{
	int r;
	/* send client message to server */
	writeSelect();
	if ( !writeIsset(pl[0]->sock) ) {
		serror = i18n("Cannot send to server");
		return FALSE;
	}
	c_msg.height = pl[0]->height;
	c_msg.lines = pl[0]->lines;
	c_msg.end = 0;
	sendMessage(pl[0]->sock, &c_msg, sizeof(c_msg));

	/* read server message */
	readSelect(1);
	if ( !readIsset(pl[0]->sock) ) {
		serror = i18n("Client timeout (No message from server)");
		return FALSE;
	}
	/* [KDE1 Revival 2026-12] 定长消息读全：至多再等 500 毫秒；还没到全就不更新对手状态，
	 * 这一拍当无事发生（下一拍会再发自己的状态、再读），不散场 */
	r = fillMessage(0, (int)sizeof(s_msg), FALSE, 500);
	if ( fillError(r, 0, i18n("Server has vanished"),
				   i18n("Cancel from server"), serror) )
		return FALSE;
	if ( r==0 )
		return TRUE;
	memcpy(&s_msg, pl[0]->rbuf, sizeof(s_msg));
	consumeMessage(0, (int)sizeof(s_msg));
	pl[2]->height = s_msg.height_prev;
	pl[2]->name = fieldName(s_msg.name_prev);   /* [2026-12] 见 nameFrom */
	pl[1]->height = s_msg.height_next;
	pl[1]->name = fieldName(s_msg.name_next);
	/* the full lines done by the previous opponent */
	pl[2]->lines = s_msg.lines;
	
	return TRUE;
}

/*********************/
/* server net object */
ServerNetObject::ServerNetObject( const char *tmp_address,
								 const char *tmp_name, const char *tmp_port )
: NetObject(tmp_address, tmp_name, tmp_port)
{
	timeout = SERVER_TIMEOUT;
	mode = SERVER_MODE;
	isConnected = FALSE;
}

bool ServerNetObject::connectSocket( QString& serror )
{
	/* set the net address */
	sin.sin_family = AF_INET;
	sin.sin_port = htons(port);
	sin.sin_addr.s_addr = htonl (INADDR_ANY);

	/* bind the socket */
	if ( bind(pl[0]->sock, (struct sockaddr *) &sin, sizeof (sin))<0 ) {
		serror = i18n("Bind error");
		return FALSE;
	}
	/* listen */
	if ( listen(pl[0]->sock, 1)<0 ) {
		serror = i18n("Listen error");
		return FALSE;
	}
	FD_SET(pl[0]->sock, &read_set);
	
	isConnected = TRUE;
	
	return TRUE;
}

bool ServerNetObject::dialogTimeout( QString& serror )
{
	readSelect();
	
	/* contact from a new player */
	if ( readIsset(pl[0]->sock) ) {
		addrlen = (KSIZE_T)sizeof(sin);
		new_sock = accept( pl[0]->sock, (struct sockaddr *)&sin, &addrlen );
		if ( new_sock<0 ) {
			serror = i18n("Unknown message from unknown player (??)");
			return FALSE;
		}
		
		/* create a list of players bigger of one */
		nb_pl++;
		new_pl = new Player *[nb_pl+1];
		for (int k=0; k<=(nb_pl-1); k++)
			new_pl[k] = pl[k];
		new_pl[nb_pl] = new Player(this);
		delete [] pl;
		pl = new_pl;
		
		/* set the new player parameters */
		pl[nb_pl]->sock = new_sock;
		pl[nb_pl]->name = "";
		
		addr = inet_ntoa(sin.sin_addr);
		// ┌─ What : 新玩家的地址直接记数字地址（inet_ntoa 的结果）
		// │  Why  : 原来这里做反向域名解析：gethostbyaddr( (char *)&netaddr, sizeof(netaddr), AF_INET )
		// │         里的 netaddr 是 long，x86-64 上 sizeof 是 8，而 IPv4 地址只认 4——实测恒返回 NULL
		// │         （h_errno=HOST_NOT_FOUND，连 127.0.0.1 也一样），紧接着的 host->h_name 就是
		// │         空指针解引用：客户端一连上来，服务器端立刻崩溃。即使长度改对，在没有反向解析
		// │         的网络（如今的家用的内网正是如此）这一步也会阻塞到 DNS 超时，对话框卡死几秒。
		// │  Who  : ServerNetObject::dialogTimeout（NetDialog 的定时器槽）
		// │  When : 每有客户端接入
		// │  Where: pl[nb_pl]->address，供对话框的玩家列表显示
		// │  How  : 伪代码——address = inet_ntoa(对方地址)
		pl[nb_pl]->address = addr;

		FD_SET(new_sock, &read_set);
		FD_SET(new_sock, &write_set);
		if ( new_sock>max_fd )
			max_fd = new_sock;
		return TRUE;
	}
	
	/* message from other known players
	 * 	 <=0 means player died (or another error)
	 * 	 END_MSG means a cancel from player */
	for (int i=1; i<=nb_pl; i++)
		if ( readIsset(pl[i]->sock) ) {
			/* [KDE1 Revival 2026-12] 名字消息 = 名字 + 终止符（至多 NAME_LENGTH 字节）：读到终止符才算到全 */
			int r = fillMessage(i, NAME_LENGTH, TRUE);
			if ( r==0 )
				return TRUE;

			if ( r<0 ) {
				/* delete the corresponding player */
				nb_pl--;
				FD_CLR(pl[i]->sock, &read_set);
				FD_CLR(pl[i]->sock, &write_set);
				
				delete pl[i];
				
				/* reorganize list of players */
				new_pl = new Player *[nb_pl+1];
				for (int k=0; k<=nb_pl; k++) {
					if ( k<i )
						new_pl[k] = pl[k];
					else
						new_pl[k] = pl[k+1];
				}
				delete [] pl;
				pl = new_pl;
				} else {
					/* NAME_LENGTH 字节里没有终止符：不是协议里的名字消息 */
					/* [2026-12] 按字段长度/字符边界截断（见 nameFrom）；缓冲里必有终止符 */
					if ( !memchr(pl[i]->rbuf, '\0', pl[i]->racc) ) {
						serror = i18n("Unknown message from client");
						return FALSE;
					}
					pl[i]->name = clipName(pl[i]->rbuf);
					consumeMessage(i, (int)strlen(pl[i]->rbuf) + 1);
				}
			return TRUE;
		}

	serror = "";
	return FALSE;
}

bool ServerNetObject::initGame( QString& serror)
{
	for (int i=1; i<=nb_pl; i++) {	
		writeSelect(1);
		if ( writeIsset(pl[i]->sock) ) {
			/* send PLAY_MSG to clients */
			sendMessage( pl[i]->sock, PLAY_MSG, (int)strlen(PLAY_MSG) );
			
			/* send opponents' names */
				/* [2026-12] 名字经 putName 写入：必带终止符（见 putName） */
				putName(names_msg.prev, (const char *)pl[i-1]->name);
				if ( i!=nb_pl )
					putName( names_msg.next, (const char *)pl[i+1]->name );
				else
					putName( names_msg.next, (const char *)pl[0]->name );
			sendMessage( pl[i]->sock, &names_msg, sizeof(names_msg) );
		}
	 }

	/* receive READY_MSG from clients */
	for (int i=1; i<=nb_pl; i++) {
		/* [KDE1 Revival 2026-12] READY_MSG 是定长文本：读全（每家至多等 1 秒，与原来的 readSelect(1) 同一期限） */
		int r = fillMessage(i, (int)strlen(READY_MSG), FALSE, 1000);
		if ( fillError(r, i, i18n("Client has died"),
					   i18n("Cancel from client"), serror) )
			return FALSE;
		if ( r==0 ) {
			serror = i18n("Timeout");
			return FALSE;        
		}
		memcpy(buff, pl[i]->rbuf, strlen(READY_MSG));
		buff[strlen(READY_MSG)] = '\0';
		consumeMessage(i, (int)strlen(READY_MSG));
		if ( !hasReceivedMsg(READY_MSG) ) {
			serror = i18n("Unknown message from client");
			return FALSE;
		}
	}
	
	/* set the "first time" bool */
	firstTime = TRUE;
	
	return TRUE;
}

bool ServerNetObject::playTimeout( QString& serror )
{
	int i, r;

	readSelect();
	
	if ( !firstTime ) {
		/* read the message sent by client : */
		/*   - no message
		 *   - nb_b<=0 : client canceled or died 
		 *   - nb_b != sizeof(clientMsg) : unknown data
	     *   else store data */
		
		for (i=1; i<=nb_pl; i++) {
			if ( !readIsset(pl[i]->sock) ) {
				serror = i18n("No message from client");
				return FALSE;
			}
			/* [KDE1 Revival 2026-12] 定长消息读全：至多再等 500 毫秒；还差着就是数据流不对 */
			r = fillMessage(i, (int)sizeof(c_msg), FALSE, 500);
			if ( fillError(r, i, i18n("Client has vanished"),
						   i18n("End message from client"), serror) )
				return FALSE;
			if ( r==0 ) {
				serror = i18n("Unknown data from client");
				return FALSE;
			}
			memcpy(&c_msg, pl[i]->rbuf, sizeof(c_msg));
			consumeMessage(i, (int)sizeof(c_msg));
			if ( c_msg.end!=0 ) {
				serror = i18n("End message from client");
				return FALSE;
			}
			
			pl[i]->height = c_msg.height;
			pl[i]->lines = c_msg.lines;
		}
	} else
		firstTime = FALSE;
	
	writeSelect();
	
	for (i=1; i<=nb_pl; i++) {
		/* send message to all clients : */
		/*   - cannot send
		 * 	 else send s_msg */
		if ( !writeIsset(pl[i]->sock) ) {
			serror = i18n("Cannot send to client");
			return FALSE;
		}
			putName(s_msg.name_prev, (const char *)pl[i-1]->name); /* [2026-12] 见 putName */
		s_msg.height_prev = pl[i-1]->height;
		s_msg.lines = pl[i-1]->lines;
		if ( i!=nb_pl ) {
			s_msg.height_next = pl[i+1]->height;
				putName(s_msg.name_next, (const char *)pl[i+1]->name);
		} else {
			s_msg.height_next = pl[0]->height;
				putName(s_msg.name_next, (const char *)pl[0]->name);
		}
		sendMessage(pl[i]->sock, &s_msg, sizeof(s_msg));
	}
	return TRUE;
}

void ServerNetObject::endClientConnection()
{
	/* if not connected : clean
	 else delete all connections except the original one */
	if ( !isConnected )
		clean();
	else {
		for (int i=1; i<=nb_pl; i++)
			delete pl[i];
		
		new_pl = new Player*[1];
		new_pl[0] = pl[0];
		delete [] pl;
		pl = new_pl;

		nb_pl = 0;
		max_fd = pl[0]->sock;
		
		/* clean fd_set */
		FD_ZERO(&read_set);
		FD_SET(pl[0]->sock, &read_set);
		FD_ZERO(&write_set);
	}
}
