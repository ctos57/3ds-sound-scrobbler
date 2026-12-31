/* Apagado normal: PTM -> PM avisa a todos los procesos (0x100), espera, los cierra y el MCU corta la corriente.
   Es lo mismo que hace NS al apagar (NSS:ShutdownAsync llama a PTM:ShutdownAsync con 14 s). */
#include "apagado.h"
#include <3ds.h>
#include <stdio.h>
#ifndef SEGUIMOS_VIVOS
#define SEGUIMOS_VIVOS 30000000000LL
#endif
#define ESPERA_NS 14000000000ULL
static Result ns_apaga(void){
    Handle h; Result r=srvGetServiceHandle(&h,"ns:s"); if (R_FAILED(r)) return r;
    u32 *c=getThreadCommandBuffer(); c[0]=IPC_MakeHeader(0xE,0,0);
    r=svcSendSyncRequest(h); if (R_SUCCEEDED(r)) r=(Result)c[1];
    svcCloseHandle(h); return r;
}
void apagado_pide(void (*log)(const char *)){
    char b[40]; Result r;
    srvSetBlockingPolicy(true); /* sin esperar si el servicio no tiene sitio: se pasa al siguiente */
    for (int i=0;i<3;i++){
        if (i==0){ if (R_SUCCEEDED(r=ptmSysmInit())){ r=PTMSYSM_ShutdownAsync(ESPERA_NS); ptmSysmExit(); } }
        else if (i==1) r=srvPublishToSubscriber(0x203,0); /* lo que hace «Power off» de Rosalina */
        else r=ns_apaga();
        /* Aceptado: nada mas de escribir en la SD. Si a los 30 s seguimos vivos, no era verdad. */
        if (R_SUCCEEDED(r)) svcSleepThread(SEGUIMOS_VIVOS);
        snprintf(b,sizeof b,"shutdown %d %08lX",i+1,(u32)r); log(b);
    }
    srvSetBlockingPolicy(false);
}
