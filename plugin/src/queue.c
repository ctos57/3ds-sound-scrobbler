#include "queue.h"
#include "version.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int queue_line(char *o, int max, int64_t ts, uint32_t dur, const Tags *t){
    int n=snprintf(o,max,"%lld\t%lu\t%d\t%s\t%s\t%s\n",(long long)ts,(unsigned long)dur,t->track,t->artist,t->title,t->album);
    return n<max?n:0;
}
static int esc(char *o, int n, int max, const char *s, int l){
    for (int i=0;i<l;i++){
        unsigned char c=s[i];
        if (n+3>=max) return -1;
        if (c=='"'||c=='\\') o[n++]='\\';
        o[n++]=c<32?' ':c;
    }
    return n;
}
#define ADD(...) do{ int k_=snprintf(o+n,max-n,__VA_ARGS__); if (k_<0||k_>=max-n) goto full; n+=k_; }while(0)
#define ESC(i) do{ n=esc(o,n,max,f[i],l[i]); if (n<0) goto full; }while(0)
int queue_json(const char *q, int len, int64_t off, int now, int items, char *o, int max, int *used, int *count){
    int n=0, p=0, c=0, good=0, goodp=0;
    char *kind; *used=*count=0;
    max-=4; /* sitio para cerrar */
    ADD("{\"listen_type\":\"%s\",\"payload\":[", now?"playing_now":"import"); kind=o; (void)kind; good=n;
    while (p<len && c<items){
        const char *e=memchr(q+p,'\n',len-p); if (!e) { goodp=len; break; } /* linea a medias: se descarta */
        const char *f[6]; int l[6], k=0; const char *s=q+p;
        while (k<6){ const char *t=memchr(s,'\t',e-s); if (!t||k==5) t=e; f[k]=s; l[k++]=t-s; if (t==e) break; s=t+1; }
        p=e+1-q;
        if (k<5 || !l[3] || !l[4]){ goodp=p; continue; } /* linea estropeada */
        if (c) ADD(",");
        ADD("{");
        if (!now) ADD("\"listened_at\":%lld,",(long long)(atoll(f[0])+off));
        ADD("\"track_metadata\":{\"artist_name\":\""); ESC(3);
        ADD("\",\"track_name\":\""); ESC(4); ADD("\"");
        if (k>5 && l[5]){ ADD(",\"release_name\":\""); ESC(5); ADD("\""); }
        ADD(",\"additional_info\":{\"media_player\":\"Nintendo 3DS Sound\",\"submission_client\":\"3ds-sound-scrobbler\",\"submission_client_version\":\"" VERSION "\",\"duration_ms\":%lu",strtoul(f[1],0,10));
        if (atoi(f[2])>0) ADD(",\"tracknumber\":%d",atoi(f[2]));
        ADD("}}}");
        c++; good=n; goodp=p;
    }
full:
    max+=4; *used=goodp; *count=c;
    if (!c) return 0;
    memcpy(o+good,"]}",3);
    return good+2;
}
int64_t civil_unix(int y,int m,int d,int hh,int mm,int ss){
    y-=m<=2; int era=y/400; unsigned yoe=y-era*400, doy=(153*(m+(m>2?-3:9))+2)/5+d-1, doe=yoe*365+yoe/4-yoe/100+doy;
    return ((int64_t)era*146097+doe-719468)*86400+hh*3600+mm*60+ss;
}
int64_t http_date(const char *h){
    for (const char *p=h; (p=strchr(p,'\n')); ){
        p++;
        if ((p[0]|32)=='d'&&(p[1]|32)=='a'&&(p[2]|32)=='t'&&(p[3]|32)=='e'&&p[4]==':'){
            char mon[4]=""; int d,y,a,b,c;
            const char *q=strchr(p,','); if (!q) return 0;
            if (sscanf(q+1," %d %3s %d %d:%d:%d",&d,mon,&y,&a,&b,&c)!=6) return 0;
            const char *ms="JanFebMarAprMayJunJulAugSepOctNovDec", *m=strstr(ms,mon);
            return m ? civil_unix(y,(m-ms)/3+1,d,a,b,c) : 0;
        }
    }
    return 0;
}
