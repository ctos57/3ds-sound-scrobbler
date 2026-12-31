/* Scrobbler para Nintendo 3DS Sound (EUR). Solo LEE la memoria del reproductor; no modifica la aplicacion. */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tags.h"
#include "tracker.h"
#include "queue.h"
#include "net.h"
#include "timer.h"
#include "apagado.h"
#include "ui.h"
#ifdef DISCOTECA_START
#include "salto.h"
#endif
#include "version.h"
#include "idioma.h"

#ifndef PLAYER_PTR
#define PLAYER_PTR   0x003723EC /* puntero global al reproductor */
#endif
#define P_PATH       0x48       /* u16[0x106] */
#define P_POS        0x20       /* ms */
#define P_DUR        0x2C       /* ms */
#define P_OPEN       0x538      /* 1 = cancion abierta (0x53E no vale: se apaga al empezar a sonar) */
#define P_SOURCE     0x54C      /* 0 = archivo */
#ifndef CHECK_ADDR
#define CHECK_ADDR   0x00232E00 /* bl 0x245148: comprueba que es la version conocida */
#endif
#define CHECK_WORD   0xEB0048D0

#define DIR   "/3ds/3ds-sound-scrobbler"
#ifndef RETRY_MS
#define RETRY_MS 60000
#endif
#define QMAX  (200*1024)

typedef struct { u32 magic, version, heapVA, heapSize, exeSize; } PluginHeader;
#define HDR ((volatile PluginHeader*)0x07000000)

/* Dos hilos: worker (canciones y red) y vigila (botones, panel y temporizador; no espera nunca a la red). */
#define PRIO_WORKER 0x3F
#define PRIO_VIGILA 0x3E
#define ESPERA_ENVIO 25000 /* ms para el ultimo envio antes de apagar */

/* Lo que normalmente pone el arranque de libctru */
char *fake_heap_start, *fake_heap_end;
void *__service_ptr; const char *__system_arglist; u32 __apt_appid, __system_runflags;
extern void __system_initSyscalls(void); extern Result __sync_init(void);

static u8 stack[0xA000] __attribute__((aligned(8)));
static FS_Archive sd;
static char token[64], status[8]="--", lastnow[900];
static int queued, sent, untagged, last_http; static int64_t offset; static int have_token, full;
static Tracker trk;
static Timer tmr; static int motivo_panel; static Handle m_sd; static volatile int cerrando, listo;

static int64_t wall(void){ return (int64_t)(osGetTime()/1000)-2208988800LL; }
static u64 mono(void){ return svcGetSystemTick()/CPU_TICKS_PER_MSEC; }

/* --- SD --- */
/* Quien tiene m_sd puede escribir. Al apagar se coge y no se suelta: nada queda a medias. */
static void sd_coge(void){ svcWaitSynchronization(m_sd,U64_MAX); }
static void sd_suelta(void){ svcReleaseMutex(m_sd); }
static int rd_file(const char *p, char *b, int max){
    Handle h; u32 n=0;
    if (R_FAILED(FSUSER_OpenFile(&h,sd,fsMakePath(PATH_ASCII,p),FS_OPEN_READ,0))) return -1;
    if (R_FAILED(FSFILE_Read(h,&n,0,b,max-1))) n=0;
    FSFILE_Close(h); b[n]=0; return n;
}
static int wr_file(const char *p, const char *b, u32 len, int append){
    Handle h; u64 size=0; u32 w=0;
    sd_coge();
    if (R_FAILED(FSUSER_OpenFile(&h,sd,fsMakePath(PATH_ASCII,p),FS_OPEN_WRITE|FS_OPEN_CREATE,0))){ sd_suelta(); return 0; }
    if (append) FSFILE_GetSize(h,&size); else FSFILE_SetSize(h,0);
    Result r = len ? FSFILE_Write(h,&w,size,b,len,FS_WRITE_FLUSH) : 0;
    FSFILE_Close(h); sd_suelta();
    return R_SUCCEEDED(r) && w==len;
}
static void logline(const char *s){
    static char b[160]; static int fresh=1;
    sd_coge();
    int n=snprintf(b,sizeof b,"%lld %s\n",(long long)wall(),s);
    wr_file(DIR "/log.txt",b,n,!fresh); fresh=0;
    sd_suelta();
}
static uint32_t rd_at(void *c, uint32_t off, void *b, uint32_t len){ u32 n=0; return R_FAILED(FSFILE_Read(*(Handle*)c,&n,off,b,len))?0:n; }
static int song_tags(const uint16_t *full_path, Tags *t){
    const uint16_t *p=full_path; int i=0;
    while (p[i] && !(p[i]==':' && p[i+1]=='/')) i++;
    if (!p[i]) return 0;
    Handle h; u64 size=0;
    if (R_FAILED(FSUSER_OpenFile(&h,sd,fsMakePath(PATH_UTF16,p+i+1),FS_OPEN_READ,0))) return 0;
    FSFILE_GetSize(h,&size);
    int r=size<0xFFFFFFFFu && tags_read(rd_at,&h,size,t);
    FSFILE_Close(h); return r;
}

/* --- Pantalla de Luma --- */
static void message(const char *body){
    Handle p; const char *title="3DS Sound Scrobbler";
    if (R_FAILED(svcConnectToPort(&p,"plg:ldr"))) return;
    u32 *c=getThreadCommandBuffer();
    c[0]=IPC_MakeHeader(6,0,4);
    c[1]=IPC_Desc_Buffer(strlen(title)+1,IPC_BUFFER_R); c[2]=(u32)title;
    c[3]=IPC_Desc_Buffer(strlen(body)+1,IPC_BUFFER_R); c[4]=(u32)body;
    svcSendSyncRequest(p); svcCloseHandle(p);
}

/* --- Memoria del reproductor --- */
static int readable(u32 a, u32 len){
    MemInfo m; PageInfo p;
    return R_SUCCEEDED(svcQueryMemory(&m,&p,a)) && (m.perm&MEMPERM_READ) && a+len<=m.base_addr+m.size;
}
static int why; /* motivo de no ver cancion: 1 sin reproductor, 2 memoria, 3 nada abierto, 4 no es archivo, 5 ruta, 6 cambiando */
static int grab(u32 g, Sample *s){
    if (!*(volatile u8*)(g+P_OPEN)) return 3;
    if (*(volatile u8*)(g+P_SOURCE)) return 4;
    for (int i=0;i<PATH_LEN;i++) s->path[i]=((volatile u16*)(g+P_PATH))[i];
    s->path[PATH_LEN-1]=0;
    s->dur=*(volatile u32*)(g+P_DUR); s->pos=*(volatile u32*)(g+P_POS);
    if (s->path[0]!='$') return 5;
    return s->dur ? 0 : 6;
}
static int sample(Sample *s){
    static u32 okptr; static Sample chk;
    u32 g=*(volatile u32*)PLAYER_PTR;
    if (!g || g&3){ why=1; return 0; }
    if (g!=okptr){ if (!readable(g,0x900)){ why=2; return 0; } okptr=g; }
    /* Dos lecturas iguales: descarta las tomadas a mitad de un cambio de cancion */
    if ((why=grab(g,&chk)) || (why=grab(g,s))) return 0;
    if (chk.dur!=s->dur || memcmp(chk.path,s->path,sizeof s->path) || *(volatile u32*)PLAYER_PTR!=g){ why=6; return 0; }
    return 1;
}

/* --- Envio --- */
static void setst(const char *s){ snprintf(status,sizeof status,"%s",s); }
static char *slurp(int *len){
    static char p[]=DIR "/queue.tsv"; char *q=malloc(QMAX+2048); if (!q) return NULL;
    *len=rd_file(p,q,QMAX+2048); if (*len<0) *len=0;
    return q;
}
static int count_lines(const char *q,int n){ int c=0; for (int i=0;i<n;i++) c+=q[i]=='\n'; return c; }
static int save_queue(const char *q,int n){
    /* Primero la copia y luego el cambio de nombre: un corte no pierde escuchas */
    int ok; sd_coge();
    if ((ok=wr_file(DIR "/queue.new",q,n,0))){
        FSUSER_DeleteFile(sd,fsMakePath(PATH_ASCII,DIR "/queue.tsv"));
        ok=R_SUCCEEDED(FSUSER_RenameFile(sd,fsMakePath(PATH_ASCII,DIR "/queue.new"),sd,fsMakePath(PATH_ASCII,DIR "/queue.tsv")));
    }
    sd_suelta(); return ok;
}
static int flush(void){
    char line[64]; int ok=0, len=0, batch=20;
    char *json=malloc(20000), *resp=malloc(4096), *q=slurp(&len); Net *n=NULL;
    if (!json||!resp||!q){ setst("M"); goto end; }
    if (!(n=net_open())){ snprintf(status,sizeof status,"%c%X",net_err,net_code&0xFFFFF); goto end; }
    last_http=net_request(n,"GET","/1/validate-token",token,NULL,0,resp,4096);
    if (last_http!=200){ setst(last_http?"V":"R"); goto end; }
    if (!strstr(resp,"\"valid\":true") && !strstr(resp,"\"valid\": true")){ setst("T"); goto end; }
    int64_t real=http_date(resp); if (real) offset=real-wall();
    while (len>0){
        int used,c, jl=queue_json(q,len,offset,0,batch,json,20000,&used,&c);
        if (jl){
            last_http=net_request(n,"POST","/1/submit-listens",token,json,jl,resp,4096);
            if (last_http==400){
                if (c>1){ batch=1; continue; }             /* aisla la que no gusta */
                wr_file(DIR "/rejected.tsv",q,used,1);
            } else if (last_http!=200){ setst(last_http?"P":"R"); goto end; }
            else sent+=c;
        }
        if (used<=0) break;
        len-=used; memmove(q,q+used,len);
        if (!save_queue(q,len)){ setst("G"); goto end; }
        queued=count_lines(q,len); full=0;
    }
    if (*lastnow){
        int u,c,jl=queue_json(lastnow,strlen(lastnow),0,1,1,json,20000,&u,&c);
        if (jl) net_request(n,"POST","/1/submit-listens",token,json,jl,resp,4096);
        *lastnow=0;
    }
    setst("OK"); ok=1;
end:
    net_close(n); free(q); free(json); free(resp);
    snprintf(line,sizeof line,"%s H%d Q%d N%d",status,last_http,queued,sent); logline(line);
    return ok;
}
static void load_token(void){
    char b[128]; int j=0, n=rd_file(DIR "/token.txt",b,sizeof b);
    for (int i=0;i<n && j<(int)sizeof token-1;i++) if ((b[i]>='0'&&b[i]<='9')||((b[i]|32)>='a'&&(b[i]|32)<='z')||b[i]=='-') token[j++]=b[i];
    token[j]=0; have_token=j>=30;
}

/* --- Botones y temporizador --- */
static void diagnostico(void){
    static char msg[480]; char ap[40], cod[72]; int q=timer_quedan(&tmr);
    snprintf(ap,sizeof ap,"%s",T->off);
    if (q){ int h,m; timer_hora((int64_t)osGetTime()+tmr.left,&h,&m); snprintf(ap,sizeof ap,T->en,q,h,m); }
    snprintf(cod,sizeof cod,"%s-H%d-Q%d-N%d-U%d-P%d%s-R%d-A%d-G%d",status,last_http,queued,sent,untagged,trk.active,trk.done?"D":"",why,q,motivo_panel);
    int n=snprintf(msg,sizeof msg,T->diag,cod,queued,sent,(unsigned long)trk.listened/1000,(unsigned long)trk.cur.dur/1000,ap,have_token?"":T->falta);
    if (!have_token && n>0 && n<(int)sizeof msg) snprintf(msg+n,sizeof msg-n,DIR "/token.txt");
    logline("status"); message(msg);
}
/* Reserva sin panel. Luma detiene la aplicacion y la musica mientras se ve su mensaje. */
static void mensaje_timer(void){
    static char msg[240]; int h,m, cambia=timer_pulsa(&tmr,(int64_t)osGetTime(),mono()), q=timer_quedan(&tmr);
    timer_hora((int64_t)osGetTime()+tmr.left,&h,&m);
    if (!q) snprintf(msg,sizeof msg,"%s",T->t_off);
    else { int n=snprintf(msg,sizeof msg,cambia?T->t_nuevo:T->t_sigue,q,h,m); if (n>0 && n<(int)sizeof msg) snprintf(msg+n,sizeof msg-n,"%s",T->t_cambia); }
    message(msg); tmr.visto=mono();
}
/* Idioma de la consola: bloque 0xA0002 de cfg:u, el mismo servicio que usa la aplicacion. Si falla, ingles. */
static void idioma_lee(void){
    static u8 v; Handle h; Result r;
    srvSetBlockingPolicy(true); r=srvGetServiceHandle(&h,"cfg:u"); srvSetBlockingPolicy(false);
    if (R_SUCCEEDED(r)){
        u32 *c=getThreadCommandBuffer(); c[0]=IPC_MakeHeader(1,2,2); c[1]=1; c[2]=0xA0002; c[3]=IPC_Desc_Buffer(1,IPC_BUFFER_W); c[4]=(u32)&v;
        r=svcSendSyncRequest(h); if (R_SUCCEEDED(r)) r=(Result)c[1];
        svcCloseHandle(h);
    }
    if (R_SUCCEEDED(r)) T=&textos[idioma_de(v)];
    else { char b[32]; snprintf(b,sizeof b,"language %08lX",(u32)r); logline(b); }
}
static void apaga(void){
    logline("timer"); cerrando=1; /* worker guarda, envia lo pendiente y pone listo */
    for (u64 fin=mono()+ESPERA_ENVIO; !listo && mono()<fin;) svcSleepThread(50000000LL);
    logline(listo?"shutting down":"shutting down, sending not finished");
    svcWaitSynchronization(m_sd,10000000000LL); /* espera a que acabe cualquier escritura y no deja empezar otra */
    apagado_pide(logline);  /* si funciona, no vuelve */
    sd_suelta(); listo=0; cerrando=0;
}
#ifdef DISCOTECA_START
/* START: a Discoteca 3DS. La cola ya esta en la SD; se espera a que acabe lo que se este escribiendo. */
static void salta(void){
    static char b[48]; int hay=salto_hay(), panel=1; Result r;
    if (hay<0){ /* AM no contesta: vale si Discoteca se ha abierto alguna vez */
        Handle d; if (R_SUCCEEDED(FSUSER_OpenDirectory(&d,sd,fsMakePath(PATH_ASCII,"/3ds/discoteca")))){ FSDIR_Close(d); hay=1; }
    }
    if (hay<=0) return; /* sin Discoteca, START es solo de 3DS Sound */
#ifndef SIN_PANEL
    panel=ui_abre(&tmr,T->abriendo);
    if (panel==2) return; /* cerrandose o en el menu HOME */
#endif
    logline("to Discoteca");
    { int n=timer_guarda(&tmr,(int64_t)osGetTime(),b,sizeof b); if (n) wr_file(DIR "/temporizador.txt",b,n,0); }
    int mia=svcWaitSynchronization(m_sd,10000000000LL)==0;
    r=salto_pide();
    if (R_SUCCEEDED(r)){
        /* Aceptado. El sistema no abre la otra hasta que esta se cierra, y sola tarda mas de 15 s (visto en consola):
           se le da un momento y se cierra el proceso, como hace libctru tras el mismo salto. Con m_sd cogido no se
           corta ninguna escritura nuestra. */
        svcSleepThread(1200000000LL);
        svcExitProcess();
    }
#ifndef SIN_PANEL
    if (!panel) ui_cierra();
#endif
    if (mia) sd_suelta();
    FSUSER_DeleteFile(sd,fsMakePath(PATH_ASCII,DIR "/temporizador.txt"));
    snprintf(b,sizeof b,"jump %08lX",(u32)r); logline(b);
    { static char m[80]; snprintf(m,sizeof m,T->no_abre,(u32)r); message(m); }
}
#endif
static int en_home(void){ return (*(vu32*)0x1FF800F0&0xFFFF)==2; } /* PLG_CFG_INHOME de Luma */
static void vigila(void *arg){
    (void)arg; Selec sel={0};
#ifdef DISCOTECA_START
    Selec ini={.fase=SELEC_NULA}; /* START no cuenta hasta soltarlo una vez */
#endif
#ifndef SIN_PANEL
    int abierto=0;
#endif
    for (;;){
        svcSleepThread(20000000LL);
        int v=timer_step(&tmr,(int64_t)osGetTime(),mono());
        if (v==TM_CADUCA) logline("timer expired while asleep");
        if (v==TM_VENCE){
#ifndef SIN_PANEL
            ui_cierra(); abierto=0;
#endif
            apaga(); continue;
        }
        hidScanInput(); u32 k=hidKeysHeld(); touchPosition t; hidTouchRead(&t);
#ifndef SIN_PANEL
        if (abierto){ abierto=ui_paso(&tmr,hidKeysDown(),k,t)==UI_ABIERTO; sel.fase=SELEC_NULA;
#ifdef DISCOTECA_START
            ini.fase=SELEC_NULA;
#endif
            continue; }
#endif
        u32 lr=KEY_L|KEY_R;
        int e=selec_step(&sel,!!(k&KEY_SELECT),(k&lr)==lr,!!(k&(0xFFF|KEY_TOUCH)&~KEY_SELECT));
#ifdef DISCOTECA_START
        if (selec_step(&ini,!!(k&KEY_START),0,!!(k&(0xFFF|KEY_TOUCH)&~KEY_START))==SEL_SOLO && !en_home()){ salta(); continue; }
#endif
        if (e==SEL_DIAG) diagnostico();
        else if (e==SEL_SOLO && !en_home()){
#ifndef SIN_PANEL
            motivo_panel=ui_abre(&tmr,NULL); if (!motivo_panel){ abierto=1; continue; }
            if (motivo_panel==2) continue; /* cerrandose o en el menu HOME */
            { char b[24]; snprintf(b,sizeof b,"panel G%d",motivo_panel); logline(b); }
#endif
            mensaje_timer();
        }
    }
}

static void worker(void *arg){
    (void)arg;
    fake_heap_start=(char*)HDR->heapVA; fake_heap_end=fake_heap_start+HDR->heapSize;
    __system_initSyscalls(); __sync_init(); /* lo segundo, para los cerrojos de malloc entre hilos */
    if (!readable(PLAYER_PTR,4) || *(volatile u32*)CHECK_ADDR!=CHECK_WORD) goto out; /* otra version */
    if (R_FAILED(svcCreateMutex(&m_sd,false))) goto out;
    svcSleepThread(3000000000LL); /* dejar arrancar a la aplicacion */
    if (R_FAILED(srvInit()) || R_FAILED(fsInit()) || R_FAILED(FSUSER_OpenArchive(&sd,ARCHIVE_SDMC,fsMakePath(PATH_EMPTY,"")))) goto out;
    /* Al final de la zona compartida, lejos de lo que use la aplicacion */
    mappableInit(OS_MAP_AREA_END-0x100000,OS_MAP_AREA_END);
    Result hidr=hidInit(); int hid=R_SUCCEEDED(hidr);
    FSUSER_CreateDirectory(sd,fsMakePath(PATH_ASCII,"/3ds"),0); FSUSER_CreateDirectory(sd,fsMakePath(PATH_ASCII,DIR),0);
    load_token(); idioma_lee();
    { int n; char *q;
      Handle h; /* recupera un cambio de nombre a medias */
      if (R_SUCCEEDED(FSUSER_OpenFile(&h,sd,fsMakePath(PATH_ASCII,DIR "/queue.tsv"),FS_OPEN_READ,0))){ FSFILE_Close(h); }
      else FSUSER_RenameFile(sd,fsMakePath(PATH_ASCII,DIR "/queue.new"),sd,fsMakePath(PATH_ASCII,DIR "/queue.tsv"));
      if ((q=slurp(&n))){ queued=count_lines(q,n); full=n>QMAX; free(q); } }
    setst(have_token?"0":"K");
    logline(have_token?"start " VERSION:"start " VERSION " no token");

    { char b[48]; if (rd_file(DIR "/temporizador.txt",b,sizeof b)>0){
        FSUSER_DeleteFile(sd,fsMakePath(PATH_ASCII,DIR "/temporizador.txt"));
        if (timer_lee(&tmr,b,(int64_t)osGetTime(),mono())) logline("timer restored"); } }
    if (!hid){ char b[32]; snprintf(b,sizeof b,"buttons %08lX",(u32)hidr); logline(b); }
    else if (!threadCreate(vigila,NULL,0x4000,PRIO_VIGILA,-2,true)) logline("no button thread");
    int tick=0;
    static Sample s; static Tags t; static char line[900];
    u64 next=mono()+5000, wait=RETRY_MS; int pend=queued>0;
    for (;;){
        svcSleepThread(100000000LL); tick=(tick+1)%5;
        int ev = !tick && sample(&s) ? tracker_step(&trk,&s,mono(),wall()) : EV_NONE;
        if (ev){
            if (!song_tags(s.path,&t)){ if (ev==EV_SCROBBLE){ untagged++; logline("no tags"); } }
            else {
                int n=queue_line(line,sizeof line,trk.started,s.dur,&t);
                if (ev==EV_NOW){ if (n) memcpy(lastnow,line,n+1); }
                else {
                    *lastnow=0;
                    if (n && !full && wr_file(DIR "/queue.tsv",line,n,1)) queued++; else logline("not saved");
                }
                if (!pend){ pend=1; next=mono(); wait=RETRY_MS; }
            }
        }
        if (cerrando){ /* la cola ya esta en la SD: se guarda al contar cada cancion */
            if (!listo){ if (queued>0 && have_token) flush(); listo=1; }
            continue;
        }
        if (pend && have_token && mono()>=next){
            if (flush()) pend=0;
            else { next=mono()+wait; if (wait<900000) wait*=2; }
        }
    }
out:
    svcExitThread();
}

void plugin_main(void){
    Handle h;
    if (R_SUCCEEDED(svcCreateThread(&h,worker,0,(u32*)(stack+sizeof stack),PRIO_WORKER,-2))) svcCloseHandle(h);
}
