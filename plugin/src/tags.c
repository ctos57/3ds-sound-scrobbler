#include "tags.h"
#include <string.h>
#include <stdlib.h>

static uint32_t be32(const uint8_t *p){ return (uint32_t)p[0]<<24|p[1]<<16|p[2]<<8|p[3]; }
static uint32_t ss32(const uint8_t *p){ return (uint32_t)(p[0]&127)<<21|(p[1]&127)<<14|(p[2]&127)<<7|(p[3]&127); }

static int put(uint32_t c, char *o, int n, int max){
    if (c < 32) c = ' ';
    int l = c<0x80?1:c<0x800?2:c<0x10000?3:4;
    if (n + l >= max) return -1;
    if (l==1) o[n]=c;
    else if (l==2){ o[n]=0xC0|c>>6; o[n+1]=0x80|(c&63); }
    else if (l==3){ o[n]=0xE0|c>>12; o[n+1]=0x80|(c>>6&63); o[n+2]=0x80|(c&63); }
    else { o[n]=0xF0|c>>18; o[n+1]=0x80|(c>>12&63); o[n+2]=0x80|(c>>6&63); o[n+3]=0x80|(c&63); }
    return n+l;
}
static void trim(char *s){
    int n = strlen(s), i = 0;
    while (n && s[n-1]==' ') s[--n]=0;
    while (s[i]==' ') i++;
    if (i) memmove(s, s+i, n-i+1);
}
int utf16_utf8(const uint8_t *s, uint32_t b, int big, char *o, int max){
    int n = 0;
    for (uint32_t i=0; i+1<b; i+=2){
        uint32_t c = big ? s[i]<<8|s[i+1] : s[i+1]<<8|s[i];
        if (!c) break;
        if (c>=0xD800 && c<0xDC00 && i+3<b){
            uint32_t d = big ? s[i+2]<<8|s[i+3] : s[i+3]<<8|s[i+2];
            if (d>=0xDC00 && d<0xE000){ c = 0x10000+((c-0xD800)<<10)+(d-0xDC00); i+=2; } else c = 0xFFFD;
        } else if (c>=0xD800 && c<0xE000) c = 0xFFFD;
        int m = put(c,o,n,max); if (m<0) break; n = m;
    }
    o[n]=0; return n;
}
static void latin1(const uint8_t *s, uint32_t b, char *o, int max){
    int n=0;
    for (uint32_t i=0;i<b && s[i];i++){ int m=put(s[i],o,n,max); if(m<0)break; n=m; }
    o[n]=0;
}
/* Copia UTF-8 descartando secuencias invalidas: ListenBrainz rechaza JSON mal codificado. */
static void utf8(const uint8_t *s, uint32_t b, char *o, int max){
    int n=0; uint32_t i=0;
    while (i<b && s[i]){
        uint32_t c=s[i]; int l = c<0x80?1:(c>=0xC2&&c<0xE0)?2:(c>=0xE0&&c<0xF0)?3:(c>=0xF0&&c<0xF5)?4:0;
        if (!l || i+l>b){ i++; continue; }
        if (l>1){
            c &= 0xFF>>(l+1); int ok=1;
            for (int k=1;k<l;k++){ if ((s[i+k]&0xC0)!=0x80){ok=0;break;} c=c<<6|(s[i+k]&63); }
            if (!ok || (l==3&&c<0x800) || (l==4&&c<0x10000) || c>0x10FFFF || (c>=0xD800&&c<0xE000)){ i++; continue; }
        }
        int m=put(c,o,n,max); if(m<0)break; n=m; i+=l;
    }
    o[n]=0;
}
static void id3text(const uint8_t *s, uint32_t b, char *o){
    if (!b) return;
    uint8_t e=*s++; b--;
    if (e==0) latin1(s,b,o,TAG_MAX);
    else if (e==3) utf8(s,b,o,TAG_MAX);
    else if (e<3){
        int big = e==2;
        if (b>=2 && s[0]==0xFF && s[1]==0xFE){ big=0; s+=2; b-=2; }
        else if (b>=2 && s[0]==0xFE && s[1]==0xFF){ big=1; s+=2; b-=2; }
        utf16_utf8(s,b,big,o,TAG_MAX);
    }
    trim(o);
}
static uint32_t unsync(uint8_t *p, uint32_t n){
    uint32_t j=0;
    for (uint32_t i=0;i<n;i++){ p[j++]=p[i]; if (p[i]==0xFF && i+1<n && p[i+1]==0) i++; }
    return j;
}
static uint32_t id3v2(tag_read_fn rd, void *c, Tags *t){
    uint8_t h[10], b[1100];
    if (rd(c,0,h,10)!=10 || memcmp(h,"ID3",3) || h[3]<2 || h[3]>4) return 0;
    int v=h[3]; uint32_t end=10+ss32(h+6), p=10;
    if (h[5]&0x40 && v>2){
        if (rd(c,p,b,4)!=4) return end;
        uint32_t x = v==4 ? ss32(b) : be32(b)+4;
        if (x>end) return end;
        p += x;
    }
    uint32_t hs = v==2?6:10;
    while (p+hs<=end && rd(c,p,h,hs)==hs && h[0]){
        uint32_t s = v==2 ? (uint32_t)h[3]<<16|h[4]<<8|h[5] : v==4 ? ss32(h+4) : be32(h+4);
        /* iTunes escribe a veces 2.4 con tamanos normales */
        if (v==4 && (h[4]|h[5]|h[6]|h[7])&0x80) s = be32(h+4);
        if (s > end-p-hs) break;
        char *o=0; char num[TAG_MAX]="";
        if (!memcmp(h,v==2?"TT2":"TIT2",v==2?3:4)) o=t->title;
        else if (!memcmp(h,v==2?"TP1":"TPE1",v==2?3:4)) o=t->artist;
        else if (!memcmp(h,v==2?"TAL":"TALB",v==2?3:4)) o=t->album;
        else if (!memcmp(h,v==2?"TRK":"TRCK",v==2?3:4)) o=num;
        int bad = v==3 ? h[9]&0xC0 : v==4 ? h[9]&0x0C : 0; /* comprimido o cifrado */
        if (o && !*o && !bad){
            uint32_t n = s<sizeof b ? s : sizeof b, skip = 0;
            n = rd(c,p+hs,b,n);
            if (v==4 && h[9]&0x01) skip=4;
            if (n>skip){
                n-=skip; memmove(b,b+skip,n);
                if (v==4 && h[9]&0x02) n=unsync(b,n);
                id3text(b,n,o);
                if (o==num) t->track=atoi(num);
            }
        }
        p += hs+s;
    }
    return end;
}
static void id3v1(tag_read_fn rd, void *c, uint32_t size, Tags *t){
    uint8_t b[128];
    if (size<128 || rd(c,size-128,b,128)!=128 || memcmp(b,"TAG",3)) return;
    if (!*t->title){ latin1(b+3,30,t->title,TAG_MAX); trim(t->title); }
    if (!*t->artist){ latin1(b+33,30,t->artist,TAG_MAX); trim(t->artist); }
    if (!*t->album){ latin1(b+63,30,t->album,TAG_MAX); trim(t->album); }
    if (!t->track && !b[125]) t->track=b[126];
}
/* Busca un atomo hijo en [p,end); deja en *a,*z su contenido. */
static int atom(tag_read_fn rd, void *c, uint32_t p, uint32_t end, const char *name, uint32_t *a, uint32_t *z){
    uint8_t h[16];
    while (p+8<=end && rd(c,p,h,8)==8){
        uint32_t s=be32(h), hd=8;
        if (s==1){ if (rd(c,p+8,h+8,8)!=8 || be32(h+8)) return 0; s=be32(h+12); hd=16; }
        else if (!s) s=end-p;
        if (s<hd || s>end-p) return 0;
        if (!memcmp(h+4,name,4)){ *a=p+hd; *z=p+s; return 1; }
        p+=s;
    }
    return 0;
}
static void mp4(tag_read_fn rd, void *c, uint32_t size, Tags *t){
    uint32_t a,z; uint8_t b[1100];
    if (!atom(rd,c,0,size,"moov",&a,&z) || !atom(rd,c,a,z,"udta",&a,&z) || !atom(rd,c,a,z,"meta",&a,&z)) return;
    a+=4;
    if (a>=z || !atom(rd,c,a,z,"ilst",&a,&z)) return;
    static const char *nm[4]={"\251nam","\251ART","\251alb","trkn"};
    char *o[3]={t->title,t->artist,t->album};
    for (int i=0;i<4;i++){
        uint32_t x,y;
        if (!atom(rd,c,a,z,nm[i],&x,&y) || !atom(rd,c,x,y,"data",&x,&y) || y-x<=8) continue;
        uint32_t n=y-x; if (n>sizeof b) n=sizeof b;
        n=rd(c,x,b,n); if (n<=8) continue;
        if (i==3){ if (n>=12) t->track=b[10]<<8|b[11]; }
        else { if (b[3]==2) utf16_utf8(b+8,n-8,1,o[i],TAG_MAX); else utf8(b+8,n-8,o[i],TAG_MAX); trim(o[i]); }
    }
}
int tags_read(tag_read_fn rd, void *c, uint32_t size, Tags *t){
    uint8_t h[8]; memset(t,0,sizeof *t);
    if (rd(c,0,h,8)!=8) return 0;
    if (!memcmp(h+4,"ftyp",4)) mp4(rd,c,size,t);
    else { id3v2(rd,c,t); id3v1(rd,c,size,t); }
    return *t->title && *t->artist;
}
