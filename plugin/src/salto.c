/* El cambio de aplicacion normal del sistema (el mismo de aptSetChainloader): NS cierra esta, que se entera como
   si se cerrase desde el menu HOME, y abre la otra. */
#include "salto.h"
int salto_hay(void){
    AM_TitleEntry e; u64 id=DISCOTECA; int r=-1;
    if (R_SUCCEEDED(amInit())){ r=R_SUCCEEDED(AM_GetTitleInfo(MEDIATYPE_SD,1,&id,&e)); amExit(); }
    return r;
}
Result salto_pide(void){
    static u8 arg[0x300], hmac[0x20]; Handle turno=0; Result r;
    /* El turno de APT es de todos los hilos de la aplicacion: sin el, se cruzaria con sus ordenes */
    if (R_FAILED(r=APT_GetLockHandle(0,&turno))) return r;
    r=svcWaitSynchronization(turno,3000000000LL);
    if (r){ svcCloseHandle(turno); return r<0?r:-1; } /* tambien si se agota el tiempo */
    r=APT_PrepareToDoApplicationJump(0,DISCOTECA,MEDIATYPE_SD);
    if (R_SUCCEEDED(r)) r=APT_DoApplicationJump(arg,sizeof arg,hmac);
    svcReleaseMutex(turno); svcCloseHandle(turno);
    return r;
}
