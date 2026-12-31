#include "../src/tags.h"
#include "../src/tracker.h"
#include "../src/queue.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
#include <time.h>
static uint32_t rd(void*c,uint32_t o,void*b,uint32_t n){ FILE*f=c; if(fseek(f,o,0))return 0; return fread(b,1,n,f);}
static Sample S(const char*p,uint32_t d,uint32_t pos){Sample s;memset(&s,0,sizeof s);for(int i=0;p[i];i++)s.path[i]=p[i];s.dur=d;s.pos=pos;return s;}
static uint64_t now=1000; static Tracker T; static int nn,ns;
static void run(const char*p,uint32_t d,uint32_t a,uint32_t b,uint32_t step){for(uint32_t x=a;x<=b;x+=step){Sample s=S(p,d,x);int e=tracker_step(&T,&s,now,now/1000);nn+=e==EV_NOW;ns+=e==EV_SCROBBLE;now+=step;}}
#define CHK(N,Sx) do{ if(nn!=N||ns!=Sx){printf("FALLO linea %d: now=%d scrob=%d\n",__LINE__,nn,ns);return 1;} nn=ns=0;}while(0)
int main(int c,char**v){
  if(c>2&&!strcmp(v[1],"fuzz")){ /* muta un archivo real y comprueba que no se rompe (ASAN) */
    FILE*f=fopen(v[2],"rb");static uint8_t b[1<<20];size_t n=fread(b,1,sizeof b,f);fclose(f);srand(1);
    for(int i=0;i<4000;i++){FILE*t=tmpfile();static uint8_t m[1<<20];memcpy(m,b,n);for(int k=0;k<8;k++)m[rand()%(n<3000?n:3000)]=rand();fwrite(m,1,n,t);Tags g;tags_read(rd,t,n,&g);fclose(t);}puts("fuzz ok");return 0;}
  if(c>1){ for(int i=1;i<c;i++){FILE*f=fopen(v[i],"rb");fseek(f,0,2);long n=ftell(f);Tags t;int r=tags_read(rd,f,n,&t);printf("%d|%s|%s|%s|%d\n",r,t.artist,t.title,t.album,t.track);fclose(f);}return 0;}
  run("a",200000,0,99000,500);CHK(1,0); run("a",200000,99500,200000,500);CHK(0,1);
  run("a",200000,0,200000,500);CHK(1,1);          /* repetir una */
  run("b",200000,0,30000,500);CHK(1,0); run("b",200000,150000,200000,500);CHK(0,0); /* salto */
  run("c",20000,0,20000,500);CHK(1,0);            /* demasiado corta */
  run("d",1200000,0,239000,500);CHK(1,0);run("d",1200000,239500,1200000,500);CHK(0,1); /* regla 4 min, una sola */
  run("e",180000,0,180000,30000);CHK(1,1);        /* tapa cerrada: a trompicones */
  for(int i=0;i<100;i++){Sample s=S("f",200000,40000);int e=tracker_step(&T,&s,now,0);ns+=e==2;now+=500;}CHK(0,0); /* pausa */
  Tags t={"T\"\\ í","Art","Alb",3};char q[900],o[4000];int u,k;int n=queue_line(q,900,1000,5000,&t);
  strcpy(q+n,"basura\n");n+=7;n+=queue_line(q+n,400,2000,6000,&t);strcpy(q+n,"30");n+=2;
  assert(queue_json(q,n,-3600+100000,0,20,o,4000,&u,&k)&&k==2&&u==n);puts(o);
  assert(queue_json(q,n,0,0,20,o,450,&u,&k)&&k==1&&u<n);puts(o);
  assert(queue_json(q,n,0,1,1,o,4000,&u,&k)&&k==1);puts(o);
  assert(http_date("HTTP/1.1 200 OK\r\nServer: x\r\ndate: Wed, 30 Dec 2026 14:30:43 GMT\r\n")==1798641043);
  fprintf(stderr,"logica ok\n");return 0;}
