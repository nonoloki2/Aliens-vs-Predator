/* [Claude 17/12/2026] Co-op: sockets UDP (ver net_sock.c). IPs em ordem de host (0xC0A80001 = 192.168.0.1). */
#ifndef AVP_NET_SOCK_H
#define AVP_NET_SOCK_H

#ifdef __cplusplus
extern "C" {
#endif

#define NS_BROADCAST 0xFFFFFFFFu

int ns_open(unsigned short port);   /* 0 = porta escolhida pelo sistema */
void ns_close(void);
int ns_is_open(void);
int ns_send(unsigned int ip, unsigned short port, const void *data, int len);
int ns_recv(void *buf, int cap, unsigned int *ip, unsigned short *port); /* -1 = nada */
unsigned int ns_parse_ip(const char *s);
void ns_ip_to_str(unsigned int ip, char *out); /* out com 16 bytes */
unsigned int ns_local_ip(void);
unsigned int ns_time_ms(void);
void ns_sleep_ms(int ms);

#ifdef __cplusplus
}
#endif

#endif
