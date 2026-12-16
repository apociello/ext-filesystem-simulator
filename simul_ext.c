#include<stdio.h>
#include<string.h>
#include<ctype.h>
#include "cabeceras.h"

#define LONGITUD_COMANDO 100

// PROTOTYPES
void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps);
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2);
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup);
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, 
              char *nombre);
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos);
int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, 
              char *nombreantiguo, char *nombrenuevo);
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, 
             EXT_DATOS *memdatos, char *nombre);
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre,  FILE *fich);
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino,  FILE *fich);
void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich);
void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich);
void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich);
void GrabarDatos(EXT_DATOS *memdatos, FILE *fich);

int main() {
   char comando[LONGITUD_COMANDO];
   char orden[LONGITUD_COMANDO];
   char argumento1[LONGITUD_COMANDO];
   char argumento2[LONGITUD_COMANDO];

   EXT_SIMPLE_SUPERBLOCK ext_superblock;
   EXT_BYTE_MAPS ext_bytemaps;
   EXT_BLQ_INODOS ext_blq_inodos;
   EXT_ENTRADA_DIR directorio[MAX_FICHEROS];
   EXT_DATOS memdatos[MAX_BLOQUES_DATOS];
   EXT_DATOS datosfich[MAX_BLOQUES_PARTICION];
   int entradadir;
   int grabardatos = 0;
   FILE *fent;

   // Lectura del fichero completo de una sola vez
   fent = fopen("particion.bin","r+b");
   if (fent == NULL) {
      perror("ERROR: no se puede abrir particion.bin");
      return 1;
   }
   if (fread(datosfich, SIZE_BLOQUE, MAX_BLOQUES_PARTICION, fent) != MAX_BLOQUES_PARTICION) {
      printf("ERROR: particion.bin no tiene %d bloques\n", MAX_BLOQUES_PARTICION);
      fclose(fent);
      return 1;
   } 


   memcpy(&ext_superblock,(EXT_SIMPLE_SUPERBLOCK *)&datosfich[0], SIZE_BLOQUE);
   memcpy(&ext_bytemaps,(EXT_BYTE_MAPS *)&datosfich[1], SIZE_BLOQUE);
   memcpy(&ext_blq_inodos,(EXT_BLQ_INODOS *)&datosfich[2], SIZE_BLOQUE);
   memcpy(&directorio,(EXT_ENTRADA_DIR *)&datosfich[3], sizeof(directorio));
   memcpy(&memdatos,(EXT_DATOS *)&datosfich[4],MAX_BLOQUES_DATOS*SIZE_BLOQUE);

   // Buce de tratamiento de comandos
   for (;;){
      do {
      printf (">> ");
      fflush(stdout);
      fgets(comando, LONGITUD_COMANDO, stdin);
      } while (ComprobarComando(comando,orden,argumento1,argumento2) !=0);
      if (strcmp(orden,"dir")==0) {
         Directorio(directorio,&ext_blq_inodos);
         continue;
         }
      // ... PENDIENTE

      // Escritura de metadatos en comandos rename, remove, copy     
      Grabarinodosydirectorio(directorio,&ext_blq_inodos,fent);
      GrabarByteMaps(&ext_bytemaps,fent);
      GrabarSuperBloque(&ext_superblock,fent);
      if (grabardatos)
         GrabarDatos(memdatos,fent);
      grabardatos = 0;
      //Si el comando es salir se habrán escrito todos los metadatos
      //faltan los datos y cerrar
      if (strcmp(orden,"salir")==0){
         GrabarDatos(memdatos,fent);
         fclose(fent);
         return 0;
      }
     }
}

// FUNCTIONS
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2) {
   char sobrante[LONGITUD_COMANDO];
   int leidos, nargs, i;

   orden[0] = argumento1[0] = argumento2[0] = '\0';
   leidos = sscanf(strcomando, "%99s %99s %99s %99s", orden, argumento1, argumento2, sobrante);
   if (leidos <= 0)
      return 1;                     /* linea vacia: se vuelve a pedir sin mensaje */

   for (i = 0; orden[i] != '\0'; i++)
      orden[i] = (char) tolower((unsigned char) orden[i]);

   if (strcmp(orden, "info") == 0 || strcmp(orden, "bytemaps") == 0 ||
       strcmp(orden, "dir") == 0 || strcmp(orden, "salir") == 0) {
      nargs = 0;
   } else if (strcmp(orden, "imprimir") == 0 || strcmp(orden, "remove") == 0) {
      nargs = 1;
   } else if (strcmp(orden, "rename") == 0 || strcmp(orden, "copy") == 0) {
      nargs = 2;
   } else {
      printf("ERROR: Comando ilegal [bytemaps,copy,dir,info,imprimir,rename,remove,salir]\n");
      return 1;
   }

   if (leidos - 1 != nargs) {
      printf("ERROR: %s necesita %d argumento(s)\n", orden, nargs);
      return 1;
   }
   return 0;
}