#include "net.h"
#include "roots.h"
#include "version.h"
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <netdb.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <mbedtls/ssl.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/error.h>
#ifndef LB_HOST
#define LB_HOST "api.listenbrainz.org"
#define LB_PORT "443"
#endif
#ifdef TEST_CA
#include TEST_CA
#define ROOTS TEST_ROOTS
#endif
#define SOC_SIZE 0x20000
#define TIMEOUT 20000
struct Net {
    int fd, ac, ps, soc; u32 *socbuf;
    mbedtls_ssl_context ssl; mbedtls_ssl_config conf; mbedtls_x509_crt ca; mbedtls_ctr_drbg_context rng;
};
char net_err; int net_code;
static Net *fail(Net *n, char e, int c){ net_err=e; net_code=c; net_close(n); return NULL; }

static int entropy(void *c, unsigned char *b, size_t len){ (void)c; return R_FAILED(PS_GenerateRandomBytes(b,len)) ? -1 : 0; }
/* Reintenta hasta TIMEOUT aunque poll() avise antes de tiempo, cosa que la consola real hace */
static int io(int fd, unsigned char *b, size_t l, int out){
    u64 end=osGetTime()+TIMEOUT;
    for (;;){
        int r=out?send(fd,b,l,0):recv(fd,b,l,0);
        if (r>=0) return r;
        int e=errno;
        if ((e!=EAGAIN && e!=EWOULDBLOCK && e!=EINPROGRESS) || osGetTime()>=end){ net_code=e; return MBEDTLS_ERR_SSL_INTERNAL_ERROR; }
        struct pollfd p={fd,out?POLLOUT:POLLIN,0};
        poll(&p,1,500); svcSleepThread(5000000LL);
    }
}
static int bsend(void *c, const unsigned char *b, size_t l){ return io(*(int*)c,(unsigned char*)b,l,1); }
static int brecv(void *c, unsigned char *b, size_t l){ return io(*(int*)c,b,l,0); }
static int wifi(void){
    u32 st=0;
    if (R_SUCCEEDED(ACU_GetWifiStatus(&st)) && st) return 1;
    static acuConfig cfg; Handle ev;
    if (R_FAILED(ACU_CreateDefaultConfig(&cfg)) || R_FAILED(svcCreateEvent(&ev,RESET_ONESHOT))) return 0;
    if (R_SUCCEEDED(ACU_ConnectAsync(&cfg,ev))) svcWaitSynchronization(ev,15000000000LL);
    svcCloseHandle(ev);
    return R_SUCCEEDED(ACU_GetWifiStatus(&st)) && st;
}
Net *net_open(void){
    net_err=0; net_code=0;
    Net *n=calloc(1,sizeof *n); if (!n){ net_err='M'; return NULL; }
    n->fd=-1;
    mbedtls_ssl_init(&n->ssl); mbedtls_ssl_config_init(&n->conf); mbedtls_x509_crt_init(&n->ca); mbedtls_ctr_drbg_init(&n->rng);
    Result r=acInit(); if (R_FAILED(r)) return fail(n,'W',r);
    n->ac=1;
    if (!wifi()) return fail(n,'W',0);
    if (R_FAILED(r=psInit())) return fail(n,'A',r);
    n->ps=1;
    if (!(n->socbuf=memalign(0x1000,SOC_SIZE))) return fail(n,'M',0);
    if (R_FAILED(r=socInit(n->socbuf,SOC_SIZE))) return fail(n,'S',r);
    n->soc=1;
    struct addrinfo hint={0}, *ai=NULL; hint.ai_family=AF_INET; hint.ai_socktype=SOCK_STREAM;
    int e=getaddrinfo(LB_HOST,LB_PORT,&hint,&ai); if (e||!ai) return fail(n,'D',e);
    n->fd=socket(AF_INET,SOCK_STREAM,0);
    if (n->fd<0){ freeaddrinfo(ai); return fail(n,'S',errno); }
    /* connect() bloqueante: en la consola, poll()+SO_ERROR da EINPROGRESS (-26) antes de conectar */
    e=connect(n->fd,ai->ai_addr,ai->ai_addrlen); int er=errno; freeaddrinfo(ai);
    if (e<0) return fail(n,'C',er);
    fcntl(n->fd,F_SETFL,fcntl(n->fd,F_GETFL,0)|O_NONBLOCK);
    if ((e=mbedtls_ctr_drbg_seed(&n->rng,entropy,NULL,(const unsigned char*)"3dsscrob",8))) return fail(n,'A',-e);
    if ((e=mbedtls_x509_crt_parse(&n->ca,(const unsigned char*)ROOTS,sizeof ROOTS))) return fail(n,'X',-e);
    if ((e=mbedtls_ssl_config_defaults(&n->conf,MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT))) return fail(n,'H',-e);
    mbedtls_ssl_conf_min_version(&n->conf,MBEDTLS_SSL_MAJOR_VERSION_3,MBEDTLS_SSL_MINOR_VERSION_3);
    mbedtls_ssl_conf_authmode(&n->conf,MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&n->conf,&n->ca,NULL);
    mbedtls_ssl_conf_rng(&n->conf,mbedtls_ctr_drbg_random,&n->rng);
    if ((e=mbedtls_ssl_setup(&n->ssl,&n->conf)) || (e=mbedtls_ssl_set_hostname(&n->ssl,LB_HOST))) return fail(n,'H',-e);
    mbedtls_ssl_set_bio(&n->ssl,&n->fd,bsend,brecv,NULL);
    if ((e=mbedtls_ssl_handshake(&n->ssl))) return e==MBEDTLS_ERR_X509_CERT_VERIFY_FAILED ? fail(n,'X',mbedtls_ssl_get_verify_result(&n->ssl)) : fail(n,'H',-e);
    return n;
}
void net_close(Net *n){
    if (!n) return;
    if (n->fd>=0) close(n->fd);
    mbedtls_ssl_free(&n->ssl); mbedtls_ssl_config_free(&n->conf); mbedtls_x509_crt_free(&n->ca); mbedtls_ctr_drbg_free(&n->rng);
    if (n->soc) socExit();
    free(n->socbuf);
    if (n->ps) psExit();
    if (n->ac) acExit();
    free(n);
}
static int wr(Net *n, const char *b, int l){
    while (l>0){ int r=mbedtls_ssl_write(&n->ssl,(const unsigned char*)b,l); if (r<=0){ net_err='R'; net_code=-r; return 0; } b+=r; l-=r; }
    return 1;
}
int net_request(Net *n, const char *m, const char *path, const char *tok, const char *body, int bl, char *resp, int max){
    char h[512];
    int k=snprintf(h,sizeof h,"%s %s HTTP/1.1\r\nHost: " LB_HOST "\r\nUser-Agent: 3ds-sound-scrobbler/" VERSION "\r\nAuthorization: Token %s\r\nAccept: application/json\r\n",m,path,tok);
    if (body) k+=snprintf(h+k,sizeof h-k,"Content-Type: application/json\r\nContent-Length: %d\r\n",bl);
    k+=snprintf(h+k,sizeof h-k,"\r\n");
    if (!wr(n,h,k) || (body && !wr(n,body,bl))) return 0;
    int got=0, need=-1;
    while (got<max-1 && (need<0 || got<need)){
        int r=mbedtls_ssl_read(&n->ssl,(unsigned char*)resp+got,max-1-got);
        if (r==0 || r==MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) break;
        if (r<0){ net_err='R'; net_code=-r; return 0; }
        got+=r; resp[got]=0;
        if (need<0){
            char *e=strstr(resp,"\r\n\r\n");
            if (e){
                need=e+4-resp; char *c=strcasestr(resp,"\r\nContent-Length:");
                if (c && c<e) need+=atoi(c+17);
                else if ((c=strcasestr(resp,"\r\nTransfer-Encoding:")) && c<e) need = -2;
            }
        }
        if (need<0 && got>=5 && !strcmp(resp+got-5,"0\r\n\r\n") && strcasestr(resp,"chunked")) break;
    }
    resp[got]=0;
    int code=0; if (sscanf(resp,"HTTP/1.%*d %d",&code)!=1){ net_err='R'; net_code=2; return 0; }
    return code;
}
