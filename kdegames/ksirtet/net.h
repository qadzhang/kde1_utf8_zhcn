//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef KTETRIS_NE_H
#define KTETRIS_NE_H 

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <sys/types.h>
#include <sys/socket.h>

#ifdef HAVE_SYS_SELECT_H
#include <sys/select.h>
#endif

#include "defines.h"

#include <unistd.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/time.h>
#include <stdlib.h>

#include <qstring.h>
#include <qlabel.h>
#include <qsocknot.h>

#define CLIENT_MODE 1
#define SERVER_MODE 2

#define END_MSG   "end"
#define PLAY_MSG  "play"
#define READY_MSG "ready"

#define NAME_LENGTH 10

#define CLIENT_TIMEOUT 400
#define SERVER_TIMEOUT 500

typedef struct {
	char prev[NAME_LENGTH];
	char next[NAME_LENGTH];
} NamesMessage; 

typedef struct {
	int height, lines, end;
} _ClientMessage;

typedef struct {
	int height_prev, height_next, lines;
	char name_prev[NAME_LENGTH], name_next[NAME_LENGTH];
	bool win;
} ServerMessage;


class NetObject;
class ClientNetObject;
class ServerNetObject;

class Player
{
 friend NetObject;
 friend ClientNetObject;
 friend ServerNetObject;
	
 protected:
	Player( NetObject *parent );
	~Player();
	
	NetObject *parent;
	
	int sock;
	QString address, name;
	QLabel *label;
	int height, lines;

	/* [KDE1 Revival 2026-12] 这条连接上已经收到、还没处理的数据（TCP 是字节流：一条消息可能分几次到达，
	 * 也可能几条消息一起到达——每次 read() 读到多少全看当时到了多少） */
	char rbuf[MAX_BUFF];
	int racc;
};

class NetObject
{
 friend Player;
	
 public:
	NetObject( const char *address = 0,
			  const char *name = 0, const char *port = 0);
	// ┌─ What : 析构时释放全部 Player 与数组本身
	// │  Why  : 原来析构直接调 clean()，而 clean() 结尾会 init() 再分配一份新的玩家表，
	// │         紧接着对象就销毁了——每个 NetObject 析构都漏一份（玩家对象 + 指针表）。
	// │  Who  : Field 持有并释放 NetObject（Field::multiGame、~Field）；NetDialog 兜底释放
	// │  When : 对象销毁时；Player 析构会向对方发 END_MSG 并关闭socket
	// │  Where: net.h；pl 是 new[] 出来的数组，必须用 delete []
	// │  How  : 伪代码——逐个 delete pl[i]（i=0..nb_pl）；delete [] pl
	virtual ~NetObject() {
		for (int i=0; i<=nb_pl; i++) delete pl[i];
		delete [] pl;
	}
	
	bool checkParam( const char *name, const char *address,
					const char *nport, QString& serror );
	bool createSocket( QString& serror );
	bool connectSocketExists() { return pl[0]->sock!=-1; }
	bool samePort()            { return port==t_port.toInt(0); }
	void setPort()             { port = t_port.toInt(0); }
	virtual bool connectSocket( QString& serror ) = 0;
	virtual bool dialogTimeout( QString& serror ) = 0;
	virtual bool initGame( QString& serror) = 0;
	virtual bool playTimeout( QString& serror ) = 0;
	virtual void endClientConnection() { clean(); }
	
	void deleteLabel(int index);
	void createLabel(int index, QLabel *label)
		{ pl[index]->label = label; }

	void ownStatus(int height, int lines);
	void gameOver( QString &serror );
	
	void init();
	void clean();

	bool isClient()    { return mode==CLIENT_MODE; }
	bool isServer()    { return mode==SERVER_MODE; }
	int getTimeout()   { return timeout; }
	int getNbPlayers() { return nb_pl; }
    void getPlayerInfos(QString& infos, int index);
	
	QString getPrevName() { return pl[nb_pl]->name; }
	QString getNextName() { return pl[1]->name; }
	int getPrevHeight()   { return pl[nb_pl]->height; }
	int getNextHeight()   { return pl[1]->height; }

	int getOpponentGift() { return pl[nb_pl]->lines; }
	
	QString t_address, t_name, t_port, client_name;
	
 protected:
	void readSelect(int time=0);
	void writeSelect(int time=0);
	bool readIsset(int sock) { return FD_ISSET(sock, &read_tmp); }
	bool writeIsset(int sock) { return FD_ISSET(sock, &write_tmp); }
	
	void initSelect(int time=0);
	bool hasReceivedMsg(const char *msg);
	/* [KDE1 Revival 2026-12] 把一条消息读全（见 net.cpp 的 fillMessage） */
	int fillMessage(int i, int want, bool untilNul = FALSE, int waitMs = 0);
	bool fillError(int r, int i, const char *died, const char *cancel, QString& serror);
	void consumeMessage(int i, int used);
	
	int port, timeout, mode;
	
	/* tmp variables */
	/* [2026-12] 由 long 改为 in_addr_t（32 位，与 struct in_addr 等长）：原来 checkParam 用
	 * *(long *)host->h_addr 读 8 字节（越界读 4 字节），dialogTimeout 又把 sizeof(long)=8
	 * 当地址长度传给 gethostbyaddr（IPv4 只认 4） */
	in_addr_t netaddr;
	struct sockaddr_in sin;
	int nb_b, new_sock;
	KSIZE_T addrlen;
	char buff[MAX_BUFF], name[NAME_LENGTH];
	QString addr;
	Player **new_pl;
	struct hostent *host;
	NamesMessage names_msg;
	bool firstTime;
	_ClientMessage c_msg;
	ServerMessage s_msg;
	
	int max_fd;
	fd_set read_set, write_set, read_tmp, write_tmp;
	struct timeval tv;
	
	/* number of players minus 1 */
	int nb_pl;
    Player **pl;
};

class ClientNetObject : public NetObject
{
 public:
	ClientNetObject( const char *address = 0,
					const char *name = 0, const char *port = 0 );
	bool connectSocket( QString& serror );
	bool dialogTimeout( QString& serror );
	bool initGame( QString& serror );
	bool playTimeout( QString& serror );
};

class ServerNetObject : public NetObject
{
 public:
	ServerNetObject( const char *address = 0,
					const char *name = 0, const char *port = 0 );
	bool connectSocket( QString& serror );
	bool dialogTimeout( QString& serror );
	bool initGame( QString& serror );
	bool playTimeout( QString& serror );
	void endClientConnection();
	
 private:
	bool isConnected;
};


#endif
