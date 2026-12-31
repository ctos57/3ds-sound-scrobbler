#include "idioma.h"
const Textos textos[3]={
 [ID_EN]={"Sleep timer","min","Turn off the console","On","Off",
  "%d minute left: off at %d:%02d","%d minutes left: off at %d:%02d","Choose how long until it turns off","Back","Opening Discoteca...",
  "Code: %s\n\nWaiting to be sent: %d\nSent this session: %d\nCurrent song: %lu of %lu s played\nSleep timer: %s\n%s",
  "off","%d min left (%d:%02d)","\nToken missing. Save it in\n",
  "Sleep timer: off","The console will turn off in %d min, at %d:%02d.","Already running: %d min left, off at %d:%02d.",
  "\n\nPress SELECT again to change it:\n15, 30, 45, 60, 90 or off.","Could not open Discoteca.\nS%08lX"},
 [ID_ES]={"Temporizador de apagado","min","Apagar la consola","Sí","No",
  "Queda %d minuto: a las %d:%02d","Quedan %d minutos: a las %d:%02d","Elige cuánto falta para que se apague","Volver","Abriendo Discoteca...",
  "Codigo: %s\n\nPendientes: %d\nEnviadas en esta sesion: %d\nCancion actual: %lu de %lu s escuchados\nApagado: %s\n%s",
  "desactivado","en %d min (%d:%02d)","\nFalta el token. Guardalo en\n",
  "Temporizador de apagado: desactivado","La consola se apagara en %d min, a las %d:%02d.","Ya esta en marcha: quedan %d min, a las %d:%02d.",
  "\n\nSELECT otra vez para cambiarlo:\n15, 30, 45, 60, 90 o desactivado.","No se pudo abrir Discoteca.\nS%08lX"},
 [ID_FR]={"Minuterie d'arrêt","min","Éteindre la console","Oui","Non",
  "Encore %d minute : arrêt à %d:%02d","Encore %d minutes : arrêt à %d:%02d","Choisissez le délai avant l'arrêt","Retour","Ouverture de Discoteca...",
  "Code : %s\n\nEn attente : %d\nEnvoyes pendant cette session : %d\nMorceau actuel : %lu s sur %lu ecoutees\nArret : %s\n%s",
  "desactive","dans %d min (%d:%02d)","\nJeton absent. Enregistrez-le dans\n",
  "Minuterie d'arret : desactivee","La console s'eteindra dans %d min, a %d:%02d.","Deja en marche : encore %d min, arret a %d:%02d.",
  "\n\nSELECT a nouveau pour changer :\n15, 30, 45, 60, 90 ou desactivee.","Impossible d'ouvrir Discoteca.\nS%08lX"},
};
const Textos *T=&textos[ID_EN];
int idioma_de(int cfg){ return cfg==5?ID_ES:cfg==2?ID_FR:ID_EN; } /* CFG_LANGUAGE_ES, CFG_LANGUAGE_FR */
