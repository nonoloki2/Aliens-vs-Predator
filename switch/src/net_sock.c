/* [Claude 17/12/2026] Co-op (branch claude/switch-coop): sockets UDP para a rede do jogo, iguais no
 * Switch (libnx, BSD) e no Windows (Winsock). Este arquivo nao inclui nada do jogo (os tipos
 * "Windows" do fixer.h colidem com o windows.h de verdade); o net.c conversa com ele por net_sock.h. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
typedef int socklen_t;
#define NS_CLOSE closesocket
#define NS_WOULDBLOCK() (WSAGetLastError() == WSAEWOULDBLOCK)
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#define NS_CLOSE close
#define NS_WOULDBLOCK() (errno == EAGAIN || errno == EWOULDBLOCK)
#if defined(__SWITCH__)
#include <switch.h>
#endif
#endif

#include "net_sock.h"
#include "diag.h"

#if defined(_WIN32)
static SOCKET ns_fd = INVALID_SOCKET;
#define NS_VALID (ns_fd != INVALID_SOCKET)
#else
static int ns_fd = -1;
#define NS_VALID (ns_fd >= 0)
#endif

static int ns_started = 0;

static int ns_startup(void)
{
    if (ns_started)
        return 1;
#if defined(_WIN32)
    {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
            avp_diag("rede: WSAStartup falhou");
            return 0;
        }
    }
#elif defined(__SWITCH__)
    {
        /* o setup_nxlink devolve os sockets quando nao ha nxlink; aqui eles voltam (uma vez) */
        Result rc = socketInitializeDefault();
        avp_diag("rede: socketInitializeDefault rc=0x%x (diferente de 0 = ja estavam ligados)", rc);
    }
#endif
    ns_started = 1;
    return 1;
}

int ns_open(unsigned short port)
{
    struct sockaddr_in a;
    int yes = 1;

    if (!ns_startup())
        return 0;
    ns_close();

    ns_fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (!NS_VALID) {
        avp_diag("rede: socket() falhou");
        return 0;
    }
    setsockopt(ns_fd, SOL_SOCKET, SO_BROADCAST, (const char *)&yes, sizeof(yes));
    setsockopt(ns_fd, SOL_SOCKET, SO_REUSEADDR, (const char *)&yes, sizeof(yes));

    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    a.sin_port = htons(port);
    if (bind(ns_fd, (struct sockaddr *)&a, sizeof(a)) != 0) {
        avp_diag("rede: bind na porta UDP %u falhou", (unsigned)port);
        ns_close();
        return 0;
    }

#if defined(_WIN32)
    {
        u_long nb = 1;
        ioctlsocket(ns_fd, FIONBIO, &nb);
    }
#else
    fcntl(ns_fd, F_SETFL, fcntl(ns_fd, F_GETFL, 0) | O_NONBLOCK);
#endif
    avp_diag("rede: socket UDP aberto na porta %u", (unsigned)port);
    return 1;
}

void ns_close(void)
{
    if (NS_VALID) {
        NS_CLOSE(ns_fd);
#if defined(_WIN32)
        ns_fd = INVALID_SOCKET;
#else
        ns_fd = -1;
#endif
    }
}

int ns_is_open(void)
{
    return NS_VALID ? 1 : 0;
}

int ns_send(unsigned int ip, unsigned short port, const void *data, int len)
{
    struct sockaddr_in a;
    if (!NS_VALID)
        return 0;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(ip);
    a.sin_port = htons(port);
    return sendto(ns_fd, (const char *)data, len, 0, (struct sockaddr *)&a, sizeof(a)) == len;
}

int ns_recv(void *buf, int cap, unsigned int *ip, unsigned short *port)
{
    struct sockaddr_in a;
    socklen_t al = sizeof(a);
    int n;
    if (!NS_VALID)
        return -1;
    n = recvfrom(ns_fd, (char *)buf, cap, 0, (struct sockaddr *)&a, &al);
    if (n < 0)
        return -1; /* nada (ou erro): o chamador tenta de novo no proximo quadro */
    if (ip) *ip = ntohl(a.sin_addr.s_addr);
    if (port) *port = ntohs(a.sin_port);
    return n;
}

unsigned int ns_parse_ip(const char *s)
{
    unsigned int b[4];
    if (!s || sscanf(s, "%u.%u.%u.%u", &b[0], &b[1], &b[2], &b[3]) != 4)
        return 0;
    if (b[0] > 255 || b[1] > 255 || b[2] > 255 || b[3] > 255)
        return 0;
    return (b[0] << 24) | (b[1] << 16) | (b[2] << 8) | b[3];
}

void ns_ip_to_str(unsigned int ip, char *out)
{
    sprintf(out, "%u.%u.%u.%u", (ip >> 24) & 255, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
}

/* IP desta maquina na rede local: "conecta" um socket UDP a um endereco externo (nao envia nada)
 * e le o endereco de origem que o sistema escolheu. */
unsigned int ns_local_ip(void)
{
    struct sockaddr_in a;
    socklen_t al = sizeof(a);
    unsigned int ip = 0;
#if defined(_WIN32)
    SOCKET s;
#else
    int s;
#endif
    if (!ns_startup())
        return 0;
#if defined(__SWITCH__)
    ip = ntohl(gethostid());
    if (ip)
        return ip;
#endif
    s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
#if defined(_WIN32)
    if (s == INVALID_SOCKET) return 0;
#else
    if (s < 0) return 0;
#endif
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(0x08080808);
    a.sin_port = htons(53);
    if (connect(s, (struct sockaddr *)&a, sizeof(a)) == 0 &&
        getsockname(s, (struct sockaddr *)&a, &al) == 0)
        ip = ntohl(a.sin_addr.s_addr);
    NS_CLOSE(s);
    return ip;
}

unsigned int ns_time_ms(void)
{
#if defined(_WIN32)
    return (unsigned int)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned int)(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u);
#endif
}

void ns_sleep_ms(int ms)
{
#if defined(_WIN32)
    Sleep(ms);
#elif defined(__SWITCH__)
    svcSleepThread((s64)ms * 1000000LL);
#else
    usleep(ms * 1000);
#endif
}
