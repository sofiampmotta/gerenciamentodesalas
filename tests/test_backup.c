/* test_backup.c - Compilar a partir da raiz do projeto:
 *   gcc -std=c99 -Wall -Wextra -Iinclude src/backup.c tests/test_backup.c -o build/test_backup
 * (roda numa pasta temporaria e nao mexe nos dados reais) */
#include "backup.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void escrever(const char *caminho, const char *texto) {
  FILE *f = fopen(caminho, "wb");
  assert(f != NULL);
  fputs(texto, f);
  fclose(f);
}

static void ler(const char *caminho, char *buf, size_t tam) {
  FILE *f = fopen(caminho, "rb");
  assert(f != NULL);
  size_t n = fread(buf, 1, tam - 1, f);
  buf[n] = '\0';
  fclose(f);
}

int main(void) {
  Aplicacao app;
  char pasta[512], caminho[600], buf[128];
  memset(&app, 0, sizeof app);

  /* pasta "dados_teste_bk" criada pelo proprio teste */
  snprintf(app.caminhoSalas, sizeof app.caminhoSalas, "dados_teste_bk/salas.csv");
  snprintf(app.caminhoReservas, sizeof app.caminhoReservas,
           "dados_teste_bk/reservas.csv");
  snprintf(app.caminhoPendencias, sizeof app.caminhoPendencias,
           "dados_teste_bk/pendencias.csv");

  /* 1) pasta de dados ainda nao existe: backup nao pode quebrar */
  assert(backup_criar(&app, "importacao", pasta, sizeof pasta) == 0);

  /* 2) com arquivos: copia o conteudo */
  escrever("dados_teste_bk/reservas.csv", "RESERVAS-ORIGINAIS");
  escrever("dados_teste_bk/salas.csv", "SALAS-ORIGINAIS");
  assert(backup_criar(&app, "importa cao!", pasta, sizeof pasta) == 0);
  assert(strstr(pasta, "dados_teste_bk/backups/") == pasta);
  assert(strstr(pasta, "_importacao") != NULL); /* espaco e '!' removidos */

  snprintf(caminho, sizeof caminho, "%s/reservas.csv", pasta);
  ler(caminho, buf, sizeof buf);
  assert(strcmp(buf, "RESERVAS-ORIGINAIS") == 0);
  snprintf(caminho, sizeof caminho, "%s/salas.csv", pasta);
  ler(caminho, buf, sizeof buf);
  assert(strcmp(buf, "SALAS-ORIGINAIS") == 0);

  /* 3) alterar o original depois nao muda o backup */
  escrever("dados_teste_bk/reservas.csv", "MUDOU");
  snprintf(caminho, sizeof caminho, "%s/reservas.csv", pasta);
  ler(caminho, buf, sizeof buf);
  assert(strcmp(buf, "RESERVAS-ORIGINAIS") == 0);

  /* 4) parametro invalido */
  assert(backup_criar(NULL, "x", NULL, 0) == -1);

  puts("test_backup: OK");
  return 0;
}