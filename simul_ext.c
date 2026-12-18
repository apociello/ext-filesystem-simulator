#include<stdio.h>
#include<string.h>
#include<ctype.h>
#include "cabeceras.h"

#define LONGITUD_COMANDO 100
#define BLOQUE_SUPERBLOQUE 0
#define BLOQUE_BYTEMAPS    1
#define BLOQUE_INODOS      2
#define BLOQUE_DIRECTORIO  3
#define NUM_BLOQUES_BYTEMAP 25   // elementos del bytemap de bloques que muestra "bytemaps"
#define INODO_RAIZ 2             // inodo del directorio "."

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
static void EscribeEnParticion(FILE *fich, long nbloque, const void *datos, size_t nbytes);
static int LeerComando(char *comando);
static int NumBloquesFichero(EXT_SIMPLE_INODE *inodo);
static int NombreValido(const char *nombre);
static int BloqueValido(unsigned short nbloque);
static int BuscaEntradaLibre(EXT_ENTRADA_DIR *directorio);
static int BuscaInodoLibre(EXT_BYTE_MAPS *ext_bytemaps);
static int BuscaBloqueLibre(EXT_BYTE_MAPS *ext_bytemaps);
static int CuentaBloquesLibres(EXT_BYTE_MAPS *ext_bytemaps);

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
   int leido;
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
         printf(">> ");
         fflush(stdout);
         leido = LeerComando(comando);
         if (leido < 0) {            // fin de la entrada (Ctrl+D): se sale guardando
            printf("\n");
            strcpy(comando, "salir");
         } else if (leido > 0) {     // linea demasiado larga
            printf("ERROR: comando demasiado largo (maximo %d caracteres)\n", LONGITUD_COMANDO - 2);
            comando[0] = '\0';
         }
      } while (ComprobarComando(comando, orden, argumento1, argumento2) != 0);
      
      // Comandos de solo lectura: no hay que grabar nada
      if (strcmp(orden, "info") == 0) {
         LeeSuperBloque(&ext_superblock);
         continue;
      }
      if (strcmp(orden, "bytemaps") == 0) {
         Printbytemaps(&ext_bytemaps);
         continue;
      }

      if (strcmp(orden, "dir") == 0) {
         Directorio(directorio, &ext_blq_inodos);
         continue;
      }

      if (strcmp(orden, "imprimir") == 0) {
         Imprimir(directorio, &ext_blq_inodos, memdatos, argumento1);
         continue;
      }

      if (strcmp(orden, "rename") == 0) {
         if (Renombrar(directorio, &ext_blq_inodos, argumento1, argumento2) != 0)
            continue;
      } else if (strcmp(orden, "remove") == 0) {
         if (Borrar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock, argumento1, fent) != 0)
            continue;
      } else if (strcmp(orden, "copy") == 0) {
         if (Copiar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock,
                    memdatos, argumento1, argumento2, fent) != 0)
            continue;
         grabardatos = 1;
      } else if (strcmp(orden, "salir") != 0) {
         printf("Comando %s pendiente de implementar\n", orden);
         continue;
      }
      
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
   int leidos, nargs;

   orden[0] = argumento1[0] = argumento2[0] = '\0';
   leidos = sscanf(strcomando, "%99s %99s %99s %99s", orden, argumento1, argumento2, sobrante);
   if (leidos <= 0)
      return 1;                     /* linea vacia: se vuelve a pedir sin mensaje */

   for (int i = 0; orden[i] != '\0'; i++)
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

static void EscribeEnParticion(FILE *fich, long nbloque, const void *datos, size_t nbytes) {
   if (fseek(fich, nbloque * SIZE_BLOQUE, SEEK_SET) != 0 || fwrite(datos, 1, nbytes, fich) != nbytes) {
      printf("ERROR: no se pudo escribir el bloque %ld en particion.bin\n", nbloque);
   }
}

void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich) {
   EscribeEnParticion(fich, BLOQUE_INODOS, inodos, SIZE_BLOQUE);
   EscribeEnParticion(fich, BLOQUE_DIRECTORIO, directorio, MAX_FICHEROS * sizeof(EXT_ENTRADA_DIR));
}

void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich) {
   EscribeEnParticion(fich, BLOQUE_BYTEMAPS, ext_bytemaps, SIZE_BLOQUE);
}

void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich) {
   EscribeEnParticion(fich, BLOQUE_SUPERBLOQUE, ext_superblock, SIZE_BLOQUE);
}

void GrabarDatos(EXT_DATOS *memdatos, FILE *fich) {
   EscribeEnParticion(fich, PRIM_BLOQUE_DATOS, memdatos, (size_t) MAX_BLOQUES_DATOS * SIZE_BLOQUE);
}

static int LeerComando(char *comando) {
   int c;

   if (fgets(comando, LONGITUD_COMANDO, stdin) == NULL)
      return -1;
   if (strchr(comando, '\n') == NULL && !feof(stdin)) {
      while ((c = getchar()) != '\n' && c != EOF)
         ;
      return 1;
   }
   return 0;
}

void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup) {
   printf("Bloque %u Bytes\n", psup->s_block_size);
   printf("inodos particion = %u\n", psup->s_inodes_count);
   printf("inodos libres = %u\n", psup->s_free_inodes_count);
   printf("Bloques particion = %u\n", psup->s_blocks_count);
   printf("Bloques libres = %u\n", psup->s_free_blocks_count);
   printf("Primer bloque de datos = %u\n", psup->s_first_data_block);
}

void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps) {
   printf("Inodos :");
   for (int i = 0; i < MAX_INODOS; i++)
      printf("%d ", ext_bytemaps->bmap_inodos[i]);
      
   printf("\nBloques [0-%d] :", NUM_BLOQUES_BYTEMAP - 1);
   for (int i = 0; i < NUM_BLOQUES_BYTEMAP; i++)
      printf("%d ", ext_bytemaps->bmap_bloques[i]);
   printf("\n");
}

void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos) {
   unsigned short ninodo;
   EXT_SIMPLE_INODE *inodo;

   for (int i = 0; i < MAX_FICHEROS; i++) {
      ninodo = directorio[i].dir_inodo;
      if (ninodo == NULL_INODO || ninodo == INODO_RAIZ || ninodo >= MAX_INODOS)
         continue;

      inodo = &inodos->blq_inodos[ninodo];
      printf("%.*s\ttamaño:%u\tinodo:%u bloques:", LEN_NFICH, directorio[i].dir_nfich, inodo->size_fichero, ninodo);

      int nbloques = NumBloquesFichero(inodo);
      for (int j = 0; j < nbloques; j++)
         printf(" %u", inodo->i_nbloque[j]);
      printf("\n");
   }
}

static int NumBloquesFichero(EXT_SIMPLE_INODE *inodo) {
   int n = 0;

   while (n < MAX_NUMS_BLOQUE_INODO && inodo->i_nbloque[n] != NULL_BLOQUE)
      n++;
   return n;
}

int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombre) {
   unsigned short ninodo;

   (void) inodos;   // no hace falta: el nombre esta en el directorio
   for (int i = 0; i < MAX_FICHEROS; i++) {
      ninodo = directorio[i].dir_inodo;
      if (ninodo == NULL_INODO || ninodo == INODO_RAIZ || ninodo >= MAX_INODOS)
         continue;
      if (strncmp(directorio[i].dir_nfich, nombre, LEN_NFICH) == 0)
         return i;
   }
   return -1;
}

static int NombreValido(const char *nombre) {
   if (strlen(nombre) >= LEN_NFICH) {
      printf("ERROR: el nombre %s es demasiado largo (maximo %d caracteres)\n", nombre, LEN_NFICH - 1);
      return 0;
   }
   if (strcmp(nombre, ".") == 0 || strcmp(nombre, "..") == 0) {
      printf("ERROR: el nombre %s esta reservado\n", nombre);
      return 0;
   }
   return 1;
}

int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombreantiguo, char *nombrenuevo) {
   int pos = BuscaFich(directorio, inodos, nombreantiguo);

   if (pos < 0) {
      printf("ERROR: Fichero %s no encontrado\n", nombreantiguo);
      return -1;
   }
   if (BuscaFich(directorio, inodos, nombrenuevo) >= 0) {
      printf("ERROR: El fichero %s ya existe\n", nombrenuevo);
      return -1;
   }
   if (!NombreValido(nombrenuevo))
      return -1;

   memset(directorio[pos].dir_nfich, 0, LEN_NFICH);
   strcpy(directorio[pos].dir_nfich, nombrenuevo);
   return 0;
}

static int BloqueValido(unsigned short nbloque) {
   return nbloque >= PRIM_BLOQUE_DATOS && nbloque < MAX_BLOQUES_PARTICION;
}

int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, EXT_DATOS *memdatos, char *nombre) {
   unsigned char texto[MAX_NUMS_BLOQUE_INODO * SIZE_BLOQUE] = {0};
   unsigned int copiados = 0;
   int pos = BuscaFich(directorio, inodos, nombre);

   if (pos < 0) {
      printf("ERROR: Fichero %s no encontrado\n", nombre);
      return -1;
   }

   EXT_SIMPLE_INODE *inodo = &inodos->blq_inodos[directorio[pos].dir_inodo];
   int nbloques = NumBloquesFichero(inodo);

   for (int j = 0; j < nbloques; j++) {
      unsigned short nbloque = inodo->i_nbloque[j];
      if (!BloqueValido(nbloque)) {
         printf("ERROR: el inodo de %s apunta al bloque %u, que no es de datos\n", nombre, nbloque);
         return -1;
      }
      memcpy(&texto[copiados], memdatos[nbloque - PRIM_BLOQUE_DATOS].dato, SIZE_BLOQUE);
      copiados += SIZE_BLOQUE;
   }

   // El ultimo bloque puede estar a medias: solo se muestran size_fichero bytes
   unsigned int tamano = inodo->size_fichero;
   if (tamano > copiados)
      tamano = copiados;
   fwrite(texto, 1, tamano, stdout);
   if (tamano == 0 || texto[tamano - 1] != '\n')
      printf("\n");
   return 0;
}

int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre, FILE *fich) {
   (void) fich;   // se graba en main despues del comando

   int pos = BuscaFich(directorio, inodos, nombre);
   if (pos < 0) {
      printf("ERROR: Fichero %s no encontrado\n", nombre);
      return -1;
   }

   unsigned short ninodo = directorio[pos].dir_inodo;
   EXT_SIMPLE_INODE *inodo = &inodos->blq_inodos[ninodo];

   // 1. Liberar los bloques de datos
   for (int j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
      unsigned short nbloque = inodo->i_nbloque[j];
      if (BloqueValido(nbloque) && ext_bytemaps->bmap_bloques[nbloque] != 0) {
         ext_bytemaps->bmap_bloques[nbloque] = 0;
         ext_superblock->s_free_blocks_count++;
      }
      inodo->i_nbloque[j] = NULL_BLOQUE;
   }

   // 2. Liberar el inodo
   inodo->size_fichero = 0;
   if (ext_bytemaps->bmap_inodos[ninodo] != 0) {
      ext_bytemaps->bmap_inodos[ninodo] = 0;
      ext_superblock->s_free_inodes_count++;
   }

   // 3. Vaciar la entrada del directorio
   memset(directorio[pos].dir_nfich, 0, LEN_NFICH);
   directorio[pos].dir_inodo = NULL_INODO;
   return 0;
}

static int BuscaEntradaLibre(EXT_ENTRADA_DIR *directorio) {
   for (int i = 1; i < MAX_FICHEROS; i++)
      if (directorio[i].dir_inodo == NULL_INODO)
         return i;
   return -1;
}

static int BuscaInodoLibre(EXT_BYTE_MAPS *ext_bytemaps) {
   for (int i = INODO_RAIZ + 1; i < MAX_INODOS; i++)
      if (ext_bytemaps->bmap_inodos[i] == 0)
         return i;
   return -1;
}

static int BuscaBloqueLibre(EXT_BYTE_MAPS *ext_bytemaps) {
   for (int b = PRIM_BLOQUE_DATOS; b < MAX_BLOQUES_PARTICION; b++)
      if (ext_bytemaps->bmap_bloques[b] == 0)
         return b;
   return -1;
}

static int CuentaBloquesLibres(EXT_BYTE_MAPS *ext_bytemaps) {
   int libres = 0;
   for (int b = PRIM_BLOQUE_DATOS; b < MAX_BLOQUES_PARTICION; b++)
      if (ext_bytemaps->bmap_bloques[b] == 0)
         libres++;
   return libres;
}

int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino, FILE *fich) {
   (void) fich;   // se graba en main despues del comando

   // --- Comprobaciones ---
   int posorigen = BuscaFich(directorio, inodos, nombreorigen);
   if (posorigen < 0) {
      printf("ERROR: Fichero %s no encontrado\n", nombreorigen);
      return -1;
   }
   if (BuscaFich(directorio, inodos, nombredestino) >= 0) {
      printf("ERROR: El fichero %s ya existe\n", nombredestino);
      return -1;
   }
   if (!NombreValido(nombredestino))
      return -1;

   int entrada = BuscaEntradaLibre(directorio);
   if (entrada < 0) {
      printf("ERROR: el directorio esta lleno\n");
      return -1;
   }
   int ninodo = BuscaInodoLibre(ext_bytemaps);
   if (ninodo < 0) {
      printf("ERROR: no quedan inodos libres\n");
      return -1;
   }

   EXT_SIMPLE_INODE *origen = &inodos->blq_inodos[directorio[posorigen].dir_inodo];
   int nbloques = NumBloquesFichero(origen);
   for (int j = 0; j < nbloques; j++) {
      if (!BloqueValido(origen->i_nbloque[j])) {
         printf("ERROR: el inodo de %s apunta al bloque %u, que no es de datos\n", nombreorigen, origen->i_nbloque[j]);
         return -1;
      }
   }

   if (CuentaBloquesLibres(ext_bytemaps) < nbloques) {
      printf("ERROR: no hay bloques libres suficientes (hacen falta %d)\n", nbloques);
      return -1;
   }

   // --- 1. Reservar el inodo y copiar el tamano ---
   ext_bytemaps->bmap_inodos[ninodo] = 1;
   ext_superblock->s_free_inodes_count--;
   EXT_SIMPLE_INODE *destino = &inodos->blq_inodos[ninodo];
   destino->size_fichero = origen->size_fichero;
   for (int j = 0; j < MAX_NUMS_BLOQUE_INODO; j++)
      destino->i_nbloque[j] = NULL_BLOQUE;

   // --- 2. Copiar cada bloque en el primer bloque libre ---
   for (int j = 0; j < nbloques; j++) {
      unsigned short borigen = origen->i_nbloque[j];
      unsigned short bdestino = (unsigned short) BuscaBloqueLibre(ext_bytemaps);
      memcpy(memdatos[bdestino - PRIM_BLOQUE_DATOS].dato, memdatos[borigen - PRIM_BLOQUE_DATOS].dato, SIZE_BLOQUE);
      ext_bytemaps->bmap_bloques[bdestino] = 1;
      ext_superblock->s_free_blocks_count--;
      destino->i_nbloque[j] = bdestino;
   }

   // --- 3. Entrada en el directorio ---
   memset(directorio[entrada].dir_nfich, 0, LEN_NFICH);
   strcpy(directorio[entrada].dir_nfich, nombredestino);
   directorio[entrada].dir_inodo = (unsigned short) ninodo;
   
   return 0;
}