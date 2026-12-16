/* Unity Transport opens a nonblocking IPv4 datagram socket even for one
 * local Host player. Bionic uses Linux socket layouts and option numbers,
 * while libounce uses BSD ones. Keep this mode on loopback. */
#include <switch.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include "libc_shim.h"
#include "util.h"

typedef struct {
    uint16_t family, port;
    uint32_t address;
    uint8_t pad[8];
} AndroidIPv4;
_Static_assert(sizeof(AndroidIPv4)==16, "IPv4 sockaddr ABI");

static int network_error(int host) {
    switch(host) {
        case EAGAIN: errno=11; break;
        case EADDRINUSE: errno=98; break;
        case EADDRNOTAVAIL: errno=99; break;
        case ECONNREFUSED: errno=111; break;
        case EMSGSIZE: errno=90; break;
        case EAFNOSUPPORT: errno=97; break;
        case ENOBUFS: errno=105; break;
        case ENETUNREACH: errno=101; break;
        default: errno=host; break;
    }
    return -1;
}
static int to_native(const void *p, unsigned n, struct sockaddr_in *dst, int binding) {
    AndroidIPv4 a;
    if(!p || n<sizeof a) return network_error(EINVAL);
    memcpy(&a,p,sizeof a);
    if(a.family!=2) return network_error(EAFNOSUPPORT);
    if(a.address!=htonl(INADDR_LOOPBACK) && !(binding && !a.address)) return network_error(EACCES);
    *dst=(struct sockaddr_in){.sin_len=sizeof *dst,.sin_family=AF_INET,
        .sin_port=a.port,.sin_addr={.s_addr=htonl(INADDR_LOOPBACK)}};
    return 0;
}
static void to_android(const struct sockaddr_in *src, void *dst, void *len) {
    if(!dst || !len) return;
    AndroidIPv4 a={.family=2,.port=src->sin_port,.address=src->sin_addr.s_addr};
    unsigned n;
    memcpy(&n,len,sizeof n);
    memcpy(dst,&a,n<sizeof a?n:sizeof a);
    n=sizeof a;
    memcpy(len,&n,sizeof n);
}
int socket_fake(int domain,int type,int protocol) {
    if(domain!=2 || (type&15)!=2 || (protocol!=0 && protocol!=IPPROTO_UDP))
        return network_error(EAFNOSUPPORT);
    int s=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if(s<0) return network_error(errno);
    if(fcntl(s,F_SETFL,O_NONBLOCK)<0) {
        int e=errno;
        close(s);
        return network_error(e);
    }
    return s;
}
int bind_fake(int s,const void *addr,unsigned n) {
    struct sockaddr_in dst;
    if(to_native(addr,n,&dst,1)) return -1;
    int rc=bind(s,(struct sockaddr*)&dst,sizeof dst),err=errno;
    debugPrintf("[host] local UDP port=%u bind=%d err=%d\n",ntohs(dst.sin_port),rc,rc<0?err:0);
    return rc<0?network_error(err):0;
}
int getsockname_fake(int s,void *addr,void *len) {
    struct sockaddr_in local={0};
    socklen_t size=sizeof local;
    if(!addr || !len) return network_error(EINVAL);
    if(getsockname(s,(struct sockaddr*)&local,&size)<0) return network_error(errno);
    to_android(&local,addr,len);
    return 0;
}
long sendto_fake(int s,const void *buf,size_t len,int flags,const void *addr,unsigned n) {
    (void)flags;
    struct sockaddr_in dst;
    if(to_native(addr,n,&dst,0)) return -1;
    long sent=sendto(s,buf,len,MSG_DONTWAIT,(struct sockaddr*)&dst,sizeof dst);
    return sent<0?network_error(errno):sent;
}
long recvfrom_fake(int s,void *buf,size_t len,int flags,void *addr,void *n) {
    struct sockaddr_in peer={0};
    socklen_t size=sizeof peer;
    int f=MSG_DONTWAIT | ((flags&2)?MSG_PEEK:0);
    long got=recvfrom(s,buf,len,f,(struct sockaddr*)&peer,&size);
    if(got<0) return network_error(errno);
    to_android(&peer,addr,n);
    return got;
}
static int socket_option(int level,int key) {
    if(level!=1) return -1;
    switch(key) {
        case 2: return SO_REUSEADDR;
        case 4: return SO_ERROR;
        case 7: return SO_SNDBUF;
        case 8: return SO_RCVBUF;
        case 15: return SO_REUSEPORT;
        default: return -1;
    }
}
int setsockopt_fake(int s,int level,int key,const void *value,unsigned n) {
    int opt=socket_option(level,key);
    if(opt<0) { errno=92; return -1; }
    if(setsockopt(s,SOL_SOCKET,opt,value,n)==0) return 0;
    /* Eglantine lacks SO_REUSEPORT. The single local host only needs
       rebinding after close. Require the supported option to succeed. */
    if(opt==SO_REUSEPORT && (errno==ENOPROTOOPT || errno==EOPNOTSUPP || errno==95))
        return setsockopt(s,SOL_SOCKET,SO_REUSEADDR,value,n)<0?network_error(errno):0;
    return network_error(errno);
}
int getsockopt_fake(int s,int level,int key,void *value,void *len) {
    int opt=socket_option(level,key);
    if(opt<0) { errno=92; return -1; }
    return getsockopt(s,SOL_SOCKET,opt,value,(socklen_t*)len)<0?network_error(errno):0;
}
