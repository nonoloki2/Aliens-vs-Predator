/* [Claude 17/12/2026] Co-op (branch claude/switch-coop): rede de verdade no lugar do stub.
 *
 * O jogo original usava o DirectPlay do Windows. O pldnet.c (Rebellion) continua igual: monta um
 * pacote por quadro e chama DpExtSend para "todos"; le com DpExtRecv, inclusive as mensagens de
 * sistema (jogador entrou/saiu). Aqui isso e feito com UDP (net_sock.c), igual no Switch e no PC:
 *
 *  - Host: abre a porta AVPNET_PORT, responde as buscas (broadcast na rede local ou IP digitado),
 *    aceita jogadores, da um ID para cada um e repassa os pacotes de jogo entre eles (estrela).
 *  - Cliente: procura sessoes, pede para entrar, manda e recebe tudo pelo host.
 *  - Pacotes de jogo nao sao confirmados, como no original (o pldnet reenvia os estados sozinho).
 *  - Sem noticias por AVPNET_TIMEOUT ms: o host tira o jogador; o cliente perde a sessao.
 *
 * Todo pacote leva AVPNET_MAGIC e uma assinatura dos tamanhos das mensagens do pldnet.h: versoes
 * com formatos diferentes (por exemplo, compiladas com outro alinhamento) nao se misturam. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>

#include "fixer.h"

#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "stratdef.h"
#include "equipmnt.h"

#include "pldnet.h"
#include "net.h"
#include "net_sock.h"
#include "diag.h"
#include "avp_menus.h"
#include "coop_campaign.h"

#define AVPNET_PORT        47110
#define AVPNET_MAGIC       0x4E505641u /* "AVPN" */
#define AVPNET_TIMEOUT     60000 /* filme de abertura + carregamento da fase passam de 20 s sem rede */
#define AVPNET_KEEPALIVE   1000
#define AVP_MULTIPLAYER_VERSION 101 /* 101: sessoes da campanha em co-op */

enum {
	PK_DISCOVER = 1,
	PK_SESSION,
	PK_JOIN,
	PK_JOINED,
	PK_REFUSED,
	PK_GAME,
	PK_LEAVE,
	PK_PING,
	PK_COOP     /* evento do co-op da campanha (coop_campaign.c) */
};

typedef struct {
	uint32_t magic;
	uint32_t layout;   /* assinatura dos formatos das mensagens do jogo */
	uint8_t  type;
	uint8_t  pad[3];
	int32_t  from;
	int32_t  to;
} AVPNET_HDR;

typedef struct {
	int32_t guid;
	int32_t user2;     /* (estilo << 8) | fase, como no DirectPlay original */
	int32_t version;
	int32_t players;
	int32_t maxPlayers;
	char name[40];
	char customLevel[40];
	int32_t campaign;  /* 1: fase da campanha em co-op */
	int32_t species;   /* especie da campanha: todos jogam com ela */
	int32_t episode;
	int32_t difficulty;
} AVPNET_SESSION;

typedef struct {
	int32_t ev;
	int32_t arg;
} AVPNET_COOPEV;

typedef struct {
	int32_t id;
	int32_t hostId;
} AVPNET_JOINED;

#define AVPNET_MAXPACKET (sizeof(AVPNET_HDR) + NET_MESSAGEBUFFERSIZE + 64)

/* ---- estado exposto ao jogo (como no stub original) ---- */
DPID AVPDPNetID;
int QuickStartMultiplayer=1;
DPNAME AVPDPplayerName;
int glpDP; /* "objeto" DirectPlay: 1 = rede aberta */

extern char IPAddressString[];
extern unsigned char DebouncedKeyboardInput[];
extern int GetLocalMultiplayerLevelIndex(int index,char* customLevelName,int gameType);
extern char* GetCustomMultiplayerLevelName(int index,int gameType);
extern void InitAVPNetGameForHost(int species, int gamestyle, int level);
extern void InitAVPNetGameForJoin(void);
extern void MinimalNetCollectMessages(void);

/* ---- estado da rede ---- */
typedef struct {
	int used;
	DPID id;
	unsigned int ip;
	unsigned short port;
	unsigned int lastHeard;
	char name[40];
} AVPNET_PEER;

static int netIsHost = 0;
static AVPNET_PEER peers[NET_MAXPLAYERS];   /* host: os outros jogadores */
static unsigned int hostIp;                 /* cliente: endereco do host */
static unsigned short hostPort;
static DPID hostId;
static unsigned int hostLastHeard;
static unsigned int lastKeepAlive;
static AVPNET_SESSION hostSession;          /* host: o que responde nas buscas */
static unsigned int layoutSig;

/* estatisticas para o log (a cada 5 s) */
static unsigned int statSent, statSentBytes, statRecv, statRecvBytes, statLast;

/* sessoes achadas pelo cliente (mesma ordem de SessionData) */
static unsigned int sessionIp[MAX_NO_OF_SESSIONS];
static unsigned short sessionPort[MAX_NO_OF_SESSIONS];
static unsigned int sessionSeen[MAX_NO_OF_SESSIONS];
static AVPNET_SESSION sessionInfo[MAX_NO_OF_SESSIONS];
static unsigned int lastDiscover;
static unsigned int lastAnnounce;
static unsigned int lastDiscoverFrom; /* so para o log: ultimo IP que procurou a sessao */
#define AVPNET_ANNOUNCE_PORT (AVPNET_PORT + 1) /* clientes escutam aqui os anuncios dos hosts */

/* fila de mensagens para o DpExtRecv */
typedef struct NETQ {
	struct NETQ *next;
	DPID from;
	unsigned int size;
	unsigned char data[1];
} NETQ;
static NETQ *qHead, *qTail;
static NETQ *qCurrent; /* a ultima entregue: o jogo le msgP ate a proxima chamada */

/* nomes guardados para as mensagens de sistema (o jogo guarda o ponteiro do nome) */
static char sysNames[NET_MAXPLAYERS * 2][40];
static int sysNameNext;

static unsigned int LayoutSignature(void)
{
	static const unsigned int sizes[] = {
		sizeof(NETMESSAGEHEADER), sizeof(NETMESSAGE_GAMEDESCRIPTION), sizeof(NETMESSAGE_PLAYERDESCRIPTION),
		sizeof(NETMESSAGE_PLAYERSTATE), sizeof(NETMESSAGE_PLAYERSTATE_MINIMAL), sizeof(NETMESSAGE_PLAYERSTATE_MEDIUM),
		sizeof(NETMESSAGE_FRAMETIMER), sizeof(NETMESSAGE_PLAYERKILLED), sizeof(NETMESSAGE_CORPSEDEATHANIM),
		sizeof(NETMESSAGE_ALLGAMESCORES), sizeof(NETMESSAGE_SPECIESSCORES), sizeof(NETMESSAGE_PLAYERSCORES),
		sizeof(NETMESSAGE_SCORECHANGE), sizeof(NETMESSAGE_LOCALRICOCHET), sizeof(NETMESSAGE_LOBSTATE),
		sizeof(NETMESSAGE_LOBDAMAGED_HEADER), sizeof(NETMESSAGE_GHOSTHIERARCHYDAMAGED_HEADER),
		sizeof(NETMESSAGE_INANIMATEDAMAGED_HEADER), sizeof(NETMESSAGE_DAMAGE_PROFILE), sizeof(NETMESSAGE_DAMAGE_MULTIPLE),
		sizeof(NETMESSAGE_DAMAGE_SECTION), sizeof(NETMESSAGE_DAMAGE_DELTA), sizeof(NETMESSAGE_DAMAGE_DIRECTION),
		sizeof(NETMESSAGE_LOBDESTROYED_REQUEST), sizeof(NETMESSAGE_LOBDESTROYED), sizeof(NETMESSAGE_OBJECTPICKEDUP),
		sizeof(NETMESSAGE_INANIMATEDAMAGED), sizeof(NETMESSAGE_INANIMATEDESTROYED), sizeof(NETMESSAGE_LOSREQUESTBINARYSWITCH),
		sizeof(NETMESSAGE_PLATFORMLIFTSTATE), sizeof(NETMESSAGE_REQUESTPLATFORMLIFTACTIVATE), sizeof(NETMESSAGE_AGUNSTATE),
		sizeof(NETMESSAGE_MAKEDECAL), sizeof(NETMESSAGE_MAKEEXPLOSION), sizeof(NETMESSAGE_MAKEFLECHETTEEXPLOSION),
		sizeof(NETMESSAGE_MAKEPLASMAEXPLOSION), sizeof(NETMESSAGE_PREDATORSIGHTS), sizeof(NETMESSAGE_LOBONFIRE),
		sizeof(NETMESSAGE_ALIENAISTATE), sizeof(NETMESSAGE_ALIENSEQUENCECHANGE), sizeof(NETMESSAGE_ALIENAIKILLED),
		sizeof(NETMESSAGE_FARALIENPOSITION), sizeof(NETMESSAGE_GIBBING), sizeof(NETMESSAGE_SPOTALIENSOUND),
		sizeof(NETMESSAGE_CREATEWEAPON), sizeof(NETMESSAGE_FRAGMENTALOBJECTSSTATUS), sizeof(NETMESSAGE_STRATEGYSYNCH),
		sizeof(NETMESSAGE_PLAYERID), sizeof(NETMESSAGE_LMS_RESTART), sizeof(NETMESSAGE_RESTARTGAME),
		sizeof(NETMESSAGE_LMS_RESTARTTIMER), sizeof(NETMESSAGE_SPOTOTHERSOUND)
	};
	unsigned int h = 2166136261u, i;
	for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
		h ^= sizes[i];
		h *= 16777619u;
	}
	return h;
}

static void NetLogStart(const char *what)
{
	char ip[16];
	if (!layoutSig) {
		layoutSig = LayoutSignature();
		avp_diag("rede: assinatura dos formatos 0x%08x (GAMEDESCRIPTION %u, PLAYERSTATE %u, ALIENAISTATE %u bytes)",
		         layoutSig, (unsigned)sizeof(NETMESSAGE_GAMEDESCRIPTION), (unsigned)sizeof(NETMESSAGE_PLAYERSTATE),
		         (unsigned)sizeof(NETMESSAGE_ALIENAISTATE));
	}
	ns_ip_to_str(ns_local_ip(), ip);
	avp_diag("rede: %s, IP desta maquina %s, porta UDP %d", what, ip, AVPNET_PORT);
}

/* ---- fila ---- */
static void QueuePush(DPID from, const void *data, unsigned int size)
{
	NETQ *e = (NETQ *)malloc(sizeof(NETQ) + size);
	if (!e) return;
	e->next = NULL;
	e->from = from;
	e->size = size;
	memcpy(e->data, data, size);
	if (qTail) qTail->next = e; else qHead = e;
	qTail = e;
}

static void QueueClear(void)
{
	while (qHead) {
		NETQ *n = qHead->next;
		free(qHead);
		qHead = n;
	}
	qTail = NULL;
	if (qCurrent) { free(qCurrent); qCurrent = NULL; }
}

static void QueueSysCreate(DPID id, const char *name)
{
	DPMSG_CREATEPLAYERORGROUP m;
	char *stored = sysNames[sysNameNext++ % (NET_MAXPLAYERS * 2)];
	strncpy(stored, name, 39);
	stored[39] = 0;
	memset(&m, 0, sizeof(m));
	m.dwType = DPSYS_CREATEPLAYERORGROUP;
	m.dpId = id;
	m.dwPlayerType = DPPLAYERTYPE_PLAYER;
	m.dpnName.dwSize = sizeof(DPNAME);
	m.dpnName.lpszShortNameA = stored;
	m.dpnName.lpszLongNameA = stored;
	QueuePush(DPID_SYSMSG, &m, sizeof(m));
}

static void QueueSysDestroy(DPID id)
{
	DPMSG_DESTROYPLAYERORGROUP m;
	memset(&m, 0, sizeof(m));
	m.dwType = DPSYS_DESTROYPLAYERORGROUP;
	m.dpId = id;
	m.dwPlayerType = DPPLAYERTYPE_PLAYER;
	QueuePush(DPID_SYSMSG, &m, sizeof(m));
}

static void QueueSysSimple(int type)
{
	DPMSG_GENERIC m;
	m.dwType = type;
	QueuePush(DPID_SYSMSG, &m, sizeof(m));
}

/* ---- envio ---- */
static void SendPacket(unsigned int ip, unsigned short port, int type, DPID from, DPID to,
                       const void *payload, int size)
{
	unsigned char buf[AVPNET_MAXPACKET];
	AVPNET_HDR *h = (AVPNET_HDR *)buf;
	if (size < 0 || sizeof(AVPNET_HDR) + (unsigned)size > sizeof(buf))
		return;
	memset(h, 0, sizeof(*h));
	h->magic = AVPNET_MAGIC;
	h->layout = layoutSig;
	h->type = (uint8_t)type;
	h->from = from;
	h->to = to;
	if (size > 0)
		memcpy(buf + sizeof(AVPNET_HDR), payload, size);
	if (type == PK_GAME) { statSent++; statSentBytes += size; }
	ns_send(ip, port, buf, (int)sizeof(AVPNET_HDR) + size);
}

static int PeerCount(void)
{
	int i, n = 0;
	for (i = 0; i < NET_MAXPLAYERS; i++)
		if (peers[i].used) n++;
	return n;
}

static AVPNET_PEER *PeerByAddr(unsigned int ip, unsigned short port)
{
	int i;
	for (i = 0; i < NET_MAXPLAYERS; i++)
		if (peers[i].used && peers[i].ip == ip && peers[i].port == port) return &peers[i];
	return NULL;
}

static void HostRemovePeer(AVPNET_PEER *p, const char *why)
{
	char ip[16];
	ns_ip_to_str(p->ip, ip);
	avp_diag("rede: jogador %d (%s, %s) saiu: %s", (int)p->id, p->name, ip, why);
	QueueSysDestroy(p->id);
	p->used = 0;
}

/* ---- recepcao: le todos os pacotes que chegaram ---- */
static void HandleSessionInfo(unsigned int ip, unsigned short port, const AVPNET_SESSION *s)
{
	int i, slot = -1;
	int gamestyle = (s->user2 >> 8) & 0xff;
	int level = s->user2 & 0xff;
	char customLevel[40];
	char ipstr[16];

	for (i = 0; i < NumberOfSessionsFound; i++)
		if (sessionIp[i] == ip && sessionPort[i] == port && SessionData[i].Guid == s->guid) {
			slot = i;
			break;
		}
	if (slot < 0) {
		if (NumberOfSessionsFound >= MAX_NO_OF_SESSIONS) return;
		slot = NumberOfSessionsFound;
	}

	memcpy(customLevel, s->customLevel, sizeof(customLevel));
	customLevel[39] = 0;
	ns_ip_to_str(ip, ipstr);

	/* co-op da campanha: so aparece para quem procura pela mesma especie; as partidas comuns
	 * nao aparecem nessa busca (e vice-versa) */
	if (CoopCampaign.mode == COOP_MODE_JOIN) {
		if (!s->campaign || s->species != CoopCampaign.species) return;
		if (slot == NumberOfSessionsFound && NumberOfSessionsFound >= MAX_NO_OF_SESSIONS) return;
		SessionData[slot].levelIndex = (char)s->episode;
		SessionData[slot].Guid = s->guid;
		SessionData[slot].AllowedToJoin = (s->players < s->maxPlayers) && s->version == AVP_MULTIPLAYER_VERSION;
		snprintf(SessionData[slot].Name, sizeof(SessionData[slot].Name), "%.13s - %s %d (%d/%d) %s",
		         s->name, CoopCampaign_SpeciesName(s->species), (int)s->episode + 1,
		         (int)s->players, (int)s->maxPlayers, ipstr);
		sessionIp[slot] = ip;
		sessionPort[slot] = port;
		sessionSeen[slot] = ns_time_ms();
		sessionInfo[slot] = *s;
		if (slot == NumberOfSessionsFound) {
			NumberOfSessionsFound++;
			avp_diag("rede: campanha encontrada: \"%s\" em %s (%s, fase %d, dificuldade %d)", s->name, ipstr,
			         CoopCampaign_SpeciesName(s->species), (int)s->episode, (int)s->difficulty);
		}
		return;
	}
	if (s->campaign) return;

	{
		int local = GetLocalMultiplayerLevelIndex(level, customLevel, gamestyle);
		if (local < 0) {
			avp_diag("rede: sessao em %s ignorada: fase %d/%s nao existe aqui", ipstr, level, customLevel);
			return;
		}
		SessionData[slot].levelIndex = (char)local;
	}
	SessionData[slot].Guid = s->guid;
	SessionData[slot].AllowedToJoin = (s->players < s->maxPlayers) && s->version == AVP_MULTIPLAYER_VERSION;
	snprintf(SessionData[slot].Name, sizeof(SessionData[slot].Name), "%.18s (%d/%d) %s",
	         s->name, (int)s->players, (int)s->maxPlayers, ipstr);
	sessionIp[slot] = ip;
	sessionPort[slot] = port;
	sessionSeen[slot] = ns_time_ms();
	sessionInfo[slot] = *s;
	if (slot == NumberOfSessionsFound) {
		NumberOfSessionsFound++;
		avp_diag("rede: sessao encontrada: \"%s\" em %s (estilo %d, fase %d)", s->name, ipstr, gamestyle, level);
	}
}

/* [Claude 18/12/2026] Alguns roteadores (ex.: mesh) nao repassam o broadcast 255.255.255.255 entre
 * aparelhos. Manda tambem para o broadcast da sub-rede; sem saber a mascara, tenta as comuns
 * (/24, /23, /22 dos roteadores mesh, /16). */
static void SendToLan(unsigned short port, int type, const void *data, int len)
{
	static const unsigned int masks[] = { 0xFFFFFF00u, 0xFFFFFE00u, 0xFFFFFC00u, 0xFFFF0000u };
	static unsigned int me, meAt;
	int i;
	if (!me || ns_time_ms() - meAt > 10000) {
		me = ns_local_ip();
		meAt = ns_time_ms();
	}
	SendPacket(NS_BROADCAST, port, type, AVPDPNetID, 0, data, len);
	if (me)
		for (i = 0; i < 4; i++)
			SendPacket((me & masks[i]) | ~masks[i], port, type, AVPDPNetID, 0, data, len);
}

static void Pump(void)
{
	static unsigned char buf[AVPNET_MAXPACKET];
	unsigned int ip, now;
	unsigned short port;
	int n, i;

	if (!ns_is_open())
		return;

	while ((n = ns_recv(buf, sizeof(buf), &ip, &port)) >= 0) {
		AVPNET_HDR *h = (AVPNET_HDR *)buf;
		unsigned char *payload = buf + sizeof(AVPNET_HDR);
		int psize = n - (int)sizeof(AVPNET_HDR);
		if (n >= (int)sizeof(AVPNET_HDR) && h->type == PK_GAME) { statRecv++; statRecvBytes += psize; }

		if (n < (int)sizeof(AVPNET_HDR) || h->magic != AVPNET_MAGIC)
			continue;
		if (h->layout != layoutSig) {
			static int warned = 0;
			if (!warned++) {
				char s[16];
				ns_ip_to_str(ip, s);
				avp_diag("rede: pacote de %s com formato 0x%08x diferente do nosso 0x%08x: versao incompativel",
				         s, h->layout, layoutSig);
			}
			continue;
		}

		if (netIsHost) {
			AVPNET_PEER *p = PeerByAddr(ip, port);
			if (p) p->lastHeard = ns_time_ms();
			switch (h->type) {
				case PK_DISCOVER:
					if (ip != lastDiscoverFrom) {
						char s[16];
						ns_ip_to_str(ip, s);
						avp_diag("rede: %s procurou a sessao", s);
						lastDiscoverFrom = ip;
					}
					hostSession.players = 1 + PeerCount();
					SendPacket(ip, port, PK_SESSION, AVPDPNetID, 0, &hostSession, sizeof(hostSession));
					break;
				case PK_JOIN: {
					char name[40];
					char s[16];
					memset(name, 0, sizeof(name));
					if (psize > 0) memcpy(name, payload, psize < 39 ? psize : 39);
					ns_ip_to_str(ip, s);
					if (!p) {
						if (1 + PeerCount() >= hostSession.maxPlayers) {
							SendPacket(ip, port, PK_REFUSED, AVPDPNetID, 0, NULL, 0);
							avp_diag("rede: %s (%s) recusado: sessao cheia", name, s);
							break;
						}
						for (i = 0; i < NET_MAXPLAYERS; i++)
							if (!peers[i].used) break;
						if (i >= NET_MAXPLAYERS) break;
						p = &peers[i];
						memset(p, 0, sizeof(*p));
						p->used = 1;
						p->ip = ip;
						p->port = port;
						p->lastHeard = ns_time_ms();
						p->id = AVPDPNetID + 1 + i;
						strcpy(p->name, name);
						QueueSysCreate(p->id, p->name);
						avp_diag("rede: jogador %d entrou: %s (%s)", (int)p->id, p->name, s);
					}
					/* responde de novo se o JOINED anterior se perdeu */
					{
						AVPNET_JOINED j;
						j.id = p->id;
						j.hostId = AVPDPNetID;
						SendPacket(ip, port, PK_JOINED, AVPDPNetID, p->id, &j, sizeof(j));
					}
					break;
				}
				case PK_GAME:
					if (!p || psize <= 0) break;
					QueuePush(p->id, payload, psize);
					/* repassa aos outros jogadores */
					for (i = 0; i < NET_MAXPLAYERS; i++)
						if (peers[i].used && &peers[i] != p)
							SendPacket(peers[i].ip, peers[i].port, PK_GAME, p->id, DPID_ALLPLAYERS, payload, psize);
					break;
				case PK_LEAVE:
					if (p) HostRemovePeer(p, "saiu do jogo");
					break;
				case PK_COOP:
					if (!p || psize < (int)sizeof(AVPNET_COOPEV)) break;
					for (i = 0; i < NET_MAXPLAYERS; i++)
						if (peers[i].used && &peers[i] != p)
							SendPacket(peers[i].ip, peers[i].port, PK_COOP, p->id, DPID_ALLPLAYERS, payload, psize);
					CoopCampaign_OnEvent(((AVPNET_COOPEV *)payload)->ev, ((AVPNET_COOPEV *)payload)->arg);
					break;
				default:
					break;
			}
		} else {
			switch (h->type) {
				case PK_SESSION:
					if (psize >= (int)sizeof(AVPNET_SESSION))
						HandleSessionInfo(ip, port, (const AVPNET_SESSION *)payload);
					break;
				case PK_JOINED:
					if (psize >= (int)sizeof(AVPNET_JOINED) && !AVPDPNetID && ip == hostIp) {
						const AVPNET_JOINED *j = (const AVPNET_JOINED *)payload;
						AVPDPNetID = j->id;
						hostId = j->hostId;
						hostPort = port;
						hostLastHeard = ns_time_ms();
					}
					break;
				case PK_REFUSED:
					if (ip == hostIp && !AVPDPNetID) {
						avp_diag("rede: o host recusou a entrada (sessao cheia)");
						hostId = -1;
					}
					break;
				case PK_GAME:
					if (ip == hostIp && port == hostPort && psize > 0) {
						hostLastHeard = ns_time_ms();
						QueuePush(h->from, payload, psize);
					}
					break;
				case PK_PING:
					if (ip == hostIp && port == hostPort) hostLastHeard = ns_time_ms();
					break;
				case PK_COOP:
					if (ip == hostIp && port == hostPort && psize >= (int)sizeof(AVPNET_COOPEV)) {
						hostLastHeard = ns_time_ms();
						CoopCampaign_OnEvent(((AVPNET_COOPEV *)payload)->ev, ((AVPNET_COOPEV *)payload)->arg);
					}
					break;
				case PK_LEAVE:
					if (ip == hostIp && port == hostPort && AVPDPNetID) {
						avp_diag("rede: o host encerrou a sessao");
						QueueSysSimple(DPSYS_SESSIONLOST);
						hostIp = 0;
					}
					break;
				default:
					break;
			}
		}
	}

	/* sinal de vida e tempos limite */
	now = ns_time_ms();
	if (netIsHost && now - lastAnnounce >= 1000) {
		/* o host se anuncia: quem procura acha mesmo se o pedido de busca nao chegar aqui */
		lastAnnounce = now;
		hostSession.players = 1 + PeerCount();
		SendToLan(AVPNET_ANNOUNCE_PORT, PK_SESSION, &hostSession, sizeof(hostSession));
	}
	if (now - statLast >= 5000) {
		statLast = now;
		avp_diag("rede: 5 s: jogo enviados %u (%u bytes), recebidos %u (%u bytes); %s, outros jogadores %d, rede=%d, estado=%d",
		         statSent, statSentBytes, statRecv, statRecvBytes, netIsHost ? "host" : "cliente",
		         netIsHost ? PeerCount() : (hostIp ? 1 : 0), (int)AvP.Network, (int)netGameData.myGameState);
		statSent = statSentBytes = statRecv = statRecvBytes = 0;
	}
	if (now - lastKeepAlive >= AVPNET_KEEPALIVE) {
		lastKeepAlive = now;
		if (netIsHost) {
			for (i = 0; i < NET_MAXPLAYERS; i++) {
				if (!peers[i].used) continue;
				SendPacket(peers[i].ip, peers[i].port, PK_PING, AVPDPNetID, peers[i].id, NULL, 0);
				if (now - peers[i].lastHeard > AVPNET_TIMEOUT)
					HostRemovePeer(&peers[i], "sem resposta");
			}
		} else if (hostIp && AVPDPNetID) {
			SendPacket(hostIp, hostPort, PK_PING, AVPDPNetID, hostId, NULL, 0);
			if (now - hostLastHeard > AVPNET_TIMEOUT) {
				avp_diag("rede: o host parou de responder");
				QueueSysSimple(DPSYS_SESSIONLOST);
				hostIp = 0;
			}
		}
	}
}

static void ResetNetState(void)
{
	memset(peers, 0, sizeof(peers));
	hostIp = 0;
	hostPort = 0;
	hostId = 0;
	netIsHost = 0;
	QueueClear();
}

/* ======================= interface usada pelo jogo ======================= */

BOOL DpExtInit(DWORD cGrntdBufs, DWORD cBytesPerBuf, BOOL bErrChcks)
{
	return TRUE;
}

void DpExtUnInit()
{
}

HRESULT DpExtRecv(int lpDP2A, void *lpidFrom, void *lpidTo, DWORD dwFlags, void *lplpData, LPDWORD lpdwDataSize)
{
	if (qCurrent) {
		free(qCurrent);
		qCurrent = NULL;
	}
	Pump();
	if (!qHead)
		return 1; /* nenhuma mensagem */
	qCurrent = qHead;
	qHead = qHead->next;
	if (!qHead) qTail = NULL;

	if (lpidFrom) *(DPID *)lpidFrom = qCurrent->from;
	if (lpidTo) *(DPID *)lpidTo = AVPDPNetID;
	*(unsigned char **)lplpData = qCurrent->data;
	*lpdwDataSize = qCurrent->size;
	return DP_OK;
}

HRESULT DpExtSend(int lpDP2A, DPID idFrom, DPID idTo, DWORD dwFlags, void *lpData, DWORD dwDataSize)
{
	int i;
	if (!ns_is_open() || !AVPDPNetID)
		return DPERR_CONNECTIONLOST;
	if (netIsHost) {
		for (i = 0; i < NET_MAXPLAYERS; i++)
			if (peers[i].used && (idTo == DPID_ALLPLAYERS || idTo == peers[i].id))
				SendPacket(peers[i].ip, peers[i].port, PK_GAME, AVPDPNetID, idTo, lpData, (int)dwDataSize);
	} else if (hostIp) {
		SendPacket(hostIp, hostPort, PK_GAME, AVPDPNetID, idTo, lpData, (int)dwDataSize);
	} else {
		return DPERR_CONNECTIONLOST;
	}
	return DP_OK;
}

int DirectPlay_ConnectingToLobbiedGame(char* playerName)
{
	return 0;
}

/* chamado pelo menu enquanto o cliente espera a descricao do jogo vinda do host */
int DirectPlay_ConnectingToSession()
{
	if (DebouncedKeyboardInput[KEY_ESCAPE]) {
		avp_diag("rede: entrada cancelada pelo jogador");
		DirectPlay_Disconnect();
		AvP.Network = I_No_Network;
		return 0;
	}
	MinimalNetCollectMessages();
	if (!netGameData.needGameDescription)
		return AVPMENU_MULTIPLAYER_CONFIG_JOIN;
	return 1;
}

static void SendDiscover(void)
{
	unsigned int ip = ns_parse_ip(IPAddressString);
	SendToLan(AVPNET_PORT, PK_DISCOVER, NULL, 0);
	if (ip)
		SendPacket(ip, AVPNET_PORT, PK_DISCOVER, 0, 0, NULL, 0);
	/* [Claude 18/12/2026] e direto para os hosts ja conhecidos: a resposta direta chega mesmo
	 * quando o broadcast falha, e a partida nao pisca na lista */
	{
		int i;
		for (i = 0; i < NumberOfSessionsFound; i++)
			if (sessionIp[i] != ip)
				SendPacket(sessionIp[i], sessionPort[i], PK_DISCOVER, 0, 0, NULL, 0);
	}
	lastDiscover = ns_time_ms();
}

/* lista sessoes (o menu chama ao entrar na tela de busca): espera um pouco pelas respostas */
int DirectPlay_JoinGame()
{
	unsigned int t0;
	ResetNetState();
	AVPDPNetID = 0;
	glpDP = 0;
	NumberOfSessionsFound = 0;
	if (!ns_open(AVPNET_ANNOUNCE_PORT) && !ns_open(0))
		return 0;
	NetLogStart(IPAddressString[0] ? "procurando sessoes (rede local e IP digitado)" : "procurando sessoes na rede local");
	if (IPAddressString[0])
		avp_diag("rede: IP digitado: %s", IPAddressString);
	SendDiscover();
	t0 = ns_time_ms();
	while (ns_time_ms() - t0 < 800) {
		Pump();
		ns_sleep_ms(20);
	}
	avp_diag("rede: %d sessao(oes) encontrada(s)", NumberOfSessionsFound);
	return NumberOfSessionsFound;
}

BOOL DirectPlay_UpdateSessionList(int *SelectedItem)
{
	int before = NumberOfSessionsFound;
	int i, j;
	unsigned int now = ns_time_ms();

	if (now - lastDiscover > 1000)
		SendDiscover();
	Pump();

	/* tira as que sumiram (sem resposta ha 15 s: no Wi-Fi o broadcast se perde muito) */
	for (i = 0; i < NumberOfSessionsFound; ) {
		if (now - sessionSeen[i] > 15000) {
			for (j = i; j < NumberOfSessionsFound - 1; j++) {
				SessionData[j] = SessionData[j + 1];
				sessionIp[j] = sessionIp[j + 1];
				sessionPort[j] = sessionPort[j + 1];
				sessionSeen[j] = sessionSeen[j + 1];
				sessionInfo[j] = sessionInfo[j + 1];
			}
			NumberOfSessionsFound--;
			if (SelectedItem && *SelectedItem >= NumberOfSessionsFound && *SelectedItem > 0)
				(*SelectedItem)--;
			before = -1;
		} else {
			i++;
		}
	}
	return NumberOfSessionsFound != before;
}

int DirectPlay_HostGame(char *playerName, char *sessionName,int species,int gamestyle,int level)
{
	extern int DetermineAvailableCharacterTypes(int);

	int maxPlayers=DetermineAvailableCharacterTypes(FALSE);
	if(maxPlayers<1) maxPlayers=1;
	if(maxPlayers>8) maxPlayers=8;

	memset(&AVPDPplayerName, 0, sizeof(AVPDPplayerName));
	AVPDPplayerName.dwSize = sizeof(DPNAME);
	AVPDPplayerName.lpszShortNameA  = playerName;
	AVPDPplayerName.lpszLongNameA = playerName;

	if(!netGameData.skirmishMode) {
		ResetNetState();
		if (!ns_open(AVPNET_PORT)) {
			avp_diag("rede: nao consegui abrir a porta %d para hospedar", AVPNET_PORT);
			return 0;
		}
		netIsHost = 1;
		/* IDs: o host fica com um numero alto e os jogadores com os seguintes */
		AVPDPNetID = 1000 + (int)(ns_time_ms() % 20000) * 8;
		glpDP = 1;
		lastKeepAlive = ns_time_ms();

		memset(&hostSession, 0, sizeof(hostSession));
		hostSession.guid = (int32_t)(ns_time_ms() ^ ns_local_ip());
		hostSession.version = AVP_MULTIPLAYER_VERSION;
		hostSession.maxPlayers = maxPlayers;
		hostSession.players = 1;
		if (CoopCampaign.active) {
			if (maxPlayers > 4) maxPlayers = 4;
			hostSession.maxPlayers = maxPlayers;
			hostSession.user2 = (gamestyle << 8) | (level & 0xff);
			hostSession.campaign = 1;
			hostSession.species = CoopCampaign.species;
			hostSession.episode = CoopCampaign.episode;
			hostSession.difficulty = CoopCampaign.difficulty;
		} else {
			char *custom = GetCustomMultiplayerLevelName(level, gamestyle);
			if (custom && custom[0]) {
				strncpy(hostSession.customLevel, custom, 39);
				hostSession.user2 = (gamestyle << 8) | 100;
			} else {
				hostSession.user2 = (gamestyle << 8) | level;
			}
		}
		strncpy(hostSession.name, sessionName ? sessionName : "AvP", 39);
		NetLogStart("hospedando");
		avp_diag("rede: sessao \"%s\", estilo %d, fase %d, ate %d jogadores, meu ID %d",
		         hostSession.name, gamestyle, level, maxPlayers, (int)AVPDPNetID);
	} else {
		//fake multiplayer
		//need to set the id to an non zero value
		AVPDPNetID=100;
	}

	InitAVPNetGameForHost(species,gamestyle,level);

	return 1;
}

int DirectPlay_ConnectToSession(int sessionNumber, char *playerName)
{
	unsigned int t0, lastJoin = 0;
	char ip[16];

	if (sessionNumber < 0 || sessionNumber >= NumberOfSessionsFound)
		return 0;

	memset(&AVPDPplayerName, 0, sizeof(AVPDPplayerName));
	AVPDPplayerName.dwSize = sizeof(DPNAME);
	AVPDPplayerName.lpszShortNameA  = playerName;
	AVPDPplayerName.lpszLongNameA = playerName;

	AVPDPNetID = 0;
	hostId = 0;
	hostIp = sessionIp[sessionNumber];
	hostPort = sessionPort[sessionNumber];
	ns_ip_to_str(hostIp, ip);
	avp_diag("rede: entrando na sessao %d em %s como \"%s\"", sessionNumber, ip, playerName);

	/* pede para entrar ate o host responder (3 s) */
	t0 = ns_time_ms();
	while (!AVPDPNetID && hostId != -1 && ns_time_ms() - t0 < 3000) {
		if (ns_time_ms() - lastJoin > 300) {
			SendPacket(sessionIp[sessionNumber], sessionPort[sessionNumber], PK_JOIN, 0, 0,
			           playerName, (int)strlen(playerName) + 1);
			lastJoin = ns_time_ms();
		}
		Pump();
		ns_sleep_ms(10);
	}
	if (!AVPDPNetID) {
		avp_diag("rede: o host nao respondeu ao pedido de entrada");
		hostIp = 0;
		return 0;
	}
	avp_diag("rede: entrei com o ID %d (host %d)", (int)AVPDPNetID, (int)hostId);
	glpDP = 1;
	lastKeepAlive = ns_time_ms();

	if (sessionInfo[sessionNumber].campaign) {
		CoopCampaign.active = 1;
		CoopCampaign.wasHost = 0;
		CoopCampaign.species = sessionInfo[sessionNumber].species;
		CoopCampaign.episode = sessionInfo[sessionNumber].episode;
		CoopCampaign.difficulty = sessionInfo[sessionNumber].difficulty;
		CoopCampaign.nextHostIp = hostIp;
	}
	InitAVPNetGameForJoin();
	netGameData.levelNumber = SessionData[sessionNumber].levelIndex;
	netGameData.joiningGameStatus = JOINNETGAME_WAITFORDESC;
	return 1;
}

int DirectPlay_Disconnect()
{
	int i;
	if (ns_is_open()) {
		if (netIsHost) {
			for (i = 0; i < NET_MAXPLAYERS; i++)
				if (peers[i].used)
					SendPacket(peers[i].ip, peers[i].port, PK_LEAVE, AVPDPNetID, peers[i].id, NULL, 0);
		} else if (hostIp && AVPDPNetID) {
			SendPacket(hostIp, hostPort, PK_LEAVE, AVPDPNetID, hostId, NULL, 0);
		}
		avp_diag("rede: desconectado");
	}
	ns_close();
	ResetNetState();
	AVPDPNetID = 0;
	glpDP = 0;
	return 1;
}

HRESULT IDirectPlayX_GetPlayerName(int glpDP, DPID id, void *data, void *size)
{
	return 1;
}

void DirectPlay_EnumConnections()
{
	netGameData.tcpip_available = 1;
	netGameData.ipx_available = 0;
	netGameData.modem_available = 0;
	netGameData.serial_available = 0;
}

/* [Claude 18/12/2026] eventos do co-op da campanha: o cliente manda ao host, o host a todos */
void Net_SendCoopEvent(int ev, int arg)
{
	AVPNET_COOPEV e;
	int i;
	if (!ns_is_open() || !glpDP) return;
	e.ev = ev;
	e.arg = arg;
	if (netIsHost) {
		for (i = 0; i < NET_MAXPLAYERS; i++)
			if (peers[i].used)
				SendPacket(peers[i].ip, peers[i].port, PK_COOP, AVPDPNetID, peers[i].id, &e, sizeof(e));
	} else if (hostIp) {
		SendPacket(hostIp, hostPort, PK_COOP, AVPDPNetID, hostId, &e, sizeof(e));
	}
}

unsigned int Net_CurrentHostIp(void)
{
	return netIsHost ? 0 : hostIp;
}

/* para entrar sozinho na proxima fase do mesmo host */
unsigned int Net_SessionIp(int i)
{
	return (i >= 0 && i < NumberOfSessionsFound) ? sessionIp[i] : 0;
}