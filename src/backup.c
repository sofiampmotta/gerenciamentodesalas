// backup.c - copia de seguranca datada dos arquivos de dados.

#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "../include/backup.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <direct.h>
#define BK_MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define BK_MKDIR(p) mkdir((p), 0755)
#endif

#define BK_CAMINHO_MAX 1024

static int criar_pasta(const char *caminho) {
  if (BK_MKDIR(caminho) == 0 || errno == EEXIST)
    return 0;
  return -1;
}

// Nome do arquivo sem a pasta ("data/reservas.csv" -> "reservas.csv")
static const char *nome_do_arquivo(const char *caminho) {
  const char *a = strrchr(caminho, '/');
  const char *b = strrchr(caminho, '\\');
  if (b != NULL && (a == NULL || b > a))
    a = b;
  return a ? a + 1 : caminho;
}

// Pasta do arquivo ("data/reservas.csv" -> "data"); vazio se nao tem pasta
static void pasta_do_arquivo(const char *caminho, char *dst, size_t tam) {
  const char *nome = nome_do_arquivo(caminho);
  size_t n = (size_t)(nome - caminho);
  if (n > 0)
    n--; // tira a barra
  if (n >= tam)
    n = tam - 1;
  memcpy(dst, caminho, n);
  dst[n] = '\0';
}

// 0 = copiou, 1 = origem nao existe (pulado), -1 = erro
static int copiar_arquivo(const char *origem, const char *destino) {
  char buf[4096];
  size_t lidos;
  int ok = 1;
  FILE *in = fopen(origem, "rb");
  if (in == NULL)
    return errno == ENOENT ? 1 : -1;
  FILE *out = fopen(destino, "wb");
  if (out == NULL) {
    fclose(in);
    return -1;
  }
  while ((lidos = fread(buf, 1, sizeof buf, in)) > 0) {
    if (fwrite(buf, 1, lidos, out) != lidos) {
      ok = 0;
      break;
    }
  }
  if (ferror(in))
    ok = 0;
  if (fclose(out) != 0)
    ok = 0;
  fclose(in);
  if (!ok)
    remove(destino);
  return ok ? 0 : -1;
}

int backup_criar(const Aplicacao *app, const char *motivo, char *pasta_saida,
                 size_t tam) {
  char dados[512], raiz[BK_CAMINHO_MAX], pasta[BK_CAMINHO_MAX];
  char etiqueta[32], limpo[24];
  size_t k = 0;

  if (app == NULL)
    return -1;

  // motivo so com letras e numeros (vai no nome da pasta)
  for (const char *p = motivo ? motivo : ""; *p && k < sizeof limpo - 1; p++)
    if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
        (*p >= '0' && *p <= '9'))
      limpo[k++] = *p;
  limpo[k] = '\0';

  time_t agora = time(NULL);
  struct tm *tm = localtime(&agora);
  if (tm == NULL || strftime(etiqueta, sizeof etiqueta, "%Y%m%d-%H%M%S", tm) == 0)
    return -1;

  pasta_do_arquivo(app->caminhoReservas, dados, sizeof dados);
  if (dados[0] != '\0') {
    if (criar_pasta(dados) != 0)
      return -1;
    snprintf(raiz, sizeof raiz, "%s/backups", dados);
  } else {
    snprintf(raiz, sizeof raiz, "backups");
  }
  if (criar_pasta(raiz) != 0)
    return -1;

  int n = snprintf(pasta, sizeof pasta, "%s/%s%s%s", raiz, etiqueta,
                   limpo[0] ? "_" : "", limpo);
  if (n < 0 || (size_t)n >= sizeof pasta || criar_pasta(pasta) != 0)
    return -1;

  const char *origens[3] = {app->caminhoSalas, app->caminhoReservas,
                            app->caminhoPendencias};
  for (int i = 0; i < 3; i++) {
    char destino[BK_CAMINHO_MAX];
    if (origens[i][0] == '\0')
      continue;
    n = snprintf(destino, sizeof destino, "%s/%s", pasta,
                 nome_do_arquivo(origens[i]));
    if (n < 0 || (size_t)n >= sizeof destino)
      return -1;
    if (copiar_arquivo(origens[i], destino) < 0)
      return -1;
  }

  if (pasta_saida != NULL && tam > 0)
    snprintf(pasta_saida, tam, "%s", pasta);
  return 0;
}