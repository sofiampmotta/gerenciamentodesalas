/*
 * test_persistencia.c - Testes do modulo de persistencia.
 * Compilar e rodar:  make test   (roda dentro da pasta build/)
 */

#include "alocacao.h"
#include "aplicacao.h"
#include "historico.h"
#include "persistencia.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define CRIAR_PASTA(p) _mkdir(p)
#define REMOVER_PASTA(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define CRIAR_PASTA(p) mkdir(p, 0700)
#define REMOVER_PASTA(p) rmdir(p)
#endif

/* Pasta com os dados reais da planilha 2026.2 (relativa a build/). */
#ifndef DADOS_DIR
#define DADOS_DIR "../dados_exemplo/"
#endif

static int total = 0, falhas = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    total++;                                                                   \
    if (!(cond)) {                                                             \
      falhas++;                                                                \
      fprintf(stderr, "    FALHOU (linha %d): %s\n", __LINE__, #cond);         \
    }                                                                          \
  } while (0)

#define ARQ_SAL "teste_salas.csv"
#define ARQ_RES "teste_reservas.csv"

/* ---------------------------------------------------------------- helpers */

static void limpar(const char *caminho) {
  char p[PERS_CAMINHO_MAX];
  remove(caminho);
  snprintf(p, sizeof p, "%s.tmp", caminho);
  remove(p);
  snprintf(p, sizeof p, "%s.bak", caminho);
  remove(p);
}

static void escrever_texto(const char *caminho, const char *conteudo) {
  FILE *f = fopen(caminho, "wb");
  if (f) {
    fputs(conteudo, f);
    fclose(f);
  }
}

static int ler_texto(const char *caminho, char *conteudo, size_t capacidade) {
  FILE *f = fopen(caminho, "rb");
  if (!f || capacidade == 0)
    return 0;
  size_t lidos = fread(conteudo, 1, capacidade - 1, f);
  int ok = !ferror(f) && feof(f);
  fclose(f);
  conteudo[lidos] = '\0';
  return ok;
}

static int existe(const char *caminho) {
  FILE *f = fopen(caminho, "rb");
  if (f) {
    fclose(f);
    return 1;
  }
  return 0;
}

static Sala sala(int id, const char *nome) {
  Sala s;
  memset(&s, 0, sizeof s);
  s.id = id;
  strcpy(s.nome, nome);
  s.capacidade = 40;
  s.isAcessivel = true;
  s.hasProjetor = true;
  s.hasTelevisao = false;
  s.computador = 0;
  strcpy(s.local, "Bloco teste");
  return s;
}

/* Aula semanal, como as da planilha de horarios. */
static Reserva aula(int id, int id_sala, Dia dia, int comeco, int fim) {
  Reserva r;
  memset(&r, 0, sizeof r);
  r.id = id;
  r.idSala = id_sala;
  r.atividade = AULA;
  strcpy(r.descricao, "DEB CÁLCULO 1 (TC)");
  strcpy(r.responsavel, "LENIN ALEXANDRE DE ALMEIDA BEZERRA");
  r.isRecorrente = true;
  static const int datas[] = {20261116, 20261117, 20261118, 20261119,
                              20261120, 20261114, 20261115};
  int inicio = (unsigned)dia < 7 ? datas[dia] : 0;
  r.data = (Data){inicio % 100, (inicio / 100) % 100, inicio / 10000};
  r.dataFim = (Data){31, 12, 2026};
  r.horario.dia = dia;
  r.horario.comeco = comeco;
  r.horario.fim = fim;
  return r;
}

/* Reserva unica, numa data (prova, evento...). */
static Reserva evento(int id, int id_sala, int dia, int mes, int ano, Dia dsem,
                      int comeco, int fim) {
  Reserva r = aula(id, id_sala, dsem, comeco, fim);
  r.atividade = EVENTO;
  r.isRecorrente = false;
  r.dataFim = (Data){0};
  r.data.dia = dia;
  r.data.mes = mes;
  r.data.ano = ano;
  strcpy(r.descricao, "Semana de Engenharia");
  strcpy(r.responsavel, "Coordenação");
  return r;
}

static int salas_iguais(const Sala *a, const Sala *b) {
  return a->id == b->id && strcmp(a->nome, b->nome) == 0 &&
         a->capacidade == b->capacidade && a->isAcessivel == b->isAcessivel &&
         a->hasProjetor == b->hasProjetor &&
         a->hasTelevisao == b->hasTelevisao && a->computador == b->computador &&
         strcmp(a->local, b->local) == 0;
}

static int reservas_iguais(const Reserva *a, const Reserva *b) {
  return a->id == b->id && a->idSala == b->idSala &&
         a->atividade == b->atividade &&
         strcmp(a->descricao, b->descricao) == 0 &&
         strcmp(a->responsavel, b->responsavel) == 0 &&
         a->isRecorrente == b->isRecorrente && a->data.dia == b->data.dia &&
         a->data.mes == b->data.mes && a->data.ano == b->data.ano &&
         a->dataFim.dia == b->dataFim.dia && a->dataFim.mes == b->dataFim.mes &&
         a->dataFim.ano == b->dataFim.ano && a->horario.dia == b->horario.dia &&
         a->horario.comeco == b->horario.comeco &&
         a->horario.fim == b->horario.fim;
}

#define H(h, m) ((h) * 60 + (m))

/* ------------------------------------------------------------------ testes */

static void test_salas_ida_e_volta(void) {
  Sala v[3], *lidos = NULL;
  size_t n = 0, i;
  PersRelatorio rel;
  int ok = 1;

  v[0] = sala(1, "I-03");
  v[1] = sala(2, "LAB. MECT"); /* espaco e ponto no nome  */
  v[1].computador = 25;
  v[1].hasTelevisao = true;
  v[2] = sala(3, "Auditório"); /* acento (UTF-8)          */
  v[2].capacidade = 0;
  v[2].isAcessivel = false;

  limpar(ARQ_SAL);
  CHECK(pers_salvar_salas(ARQ_SAL, v, 3) == PERS_OK);
  CHECK(pers_carregar_salas(ARQ_SAL, &lidos, &n, &rel) == PERS_OK);
  CHECK(n == 3);
  CHECK(rel.registros_lidos == 3 && rel.linhas_invalidas == 0 &&
        !rel.arquivo_ausente);
  for (i = 0; lidos && i < n && i < 3; i++)
    ok = ok && salas_iguais(&lidos[i], &v[i]);
  CHECK(lidos != NULL && ok);
  pers_liberar(lidos);
  limpar(ARQ_SAL);
}

static void test_reservas_ida_e_volta(void) {
  Reserva v[4], *lidos = NULL;
  size_t n = 0, i;
  int ok = 1;

  v[0] = aula(1, 1, SEG, H(7, 10), H(8, 50));
  v[1] = aula(2, 2, SAB, H(8, 50), H(12, 10));
  strcpy(v[1].responsavel, "STELA FUCALE / ANTONIO CARLOS COSTA");
  v[2] = evento(3, 1, 29, 2, 2028, TER, H(19, 0), H(22, 0)); /* ano bissexto */
  v[3] = aula(4, 3, DOM, H(0, 0), H(23, 59));                /* extremos     */
  v[3].atividade = MONITORIA;
  v[3].data.dia = 2;
  v[3].data.mes = 8;
  v[3].data.ano = 2026; /* recorrente c/ data de inicio */

  limpar(ARQ_RES);
  CHECK(pers_salvar_reservas(ARQ_RES, v, 4) == PERS_OK);
  CHECK(pers_carregar_reservas(ARQ_RES, &lidos, &n, NULL) == PERS_OK);
  CHECK(n == 4);
  for (i = 0; lidos && i < n && i < 4; i++)
    ok = ok && reservas_iguais(&lidos[i], &v[i]);
  CHECK(lidos != NULL && ok);
  pers_liberar(lidos);
  limpar(ARQ_RES);
}

/* Simula fechar e reabrir o programa varias vezes, com alteracoes no meio. */
static void test_preserva_entre_execucoes(void) {
  Sala v[2], *lidos = NULL;
  size_t n = 0;

  limpar(ARQ_SAL);
  v[0] = sala(1, "I-03");
  CHECK(pers_salvar_salas(ARQ_SAL, v, 1) == PERS_OK);

  /* "reabre": carrega, adiciona uma, salva */
  CHECK(pers_carregar_salas(ARQ_SAL, &lidos, &n, NULL) == PERS_OK && n == 1);
  if (lidos)
    v[0] = lidos[0];
  v[1] = sala(2, "I-06");
  pers_liberar(lidos);
  CHECK(pers_salvar_salas(ARQ_SAL, v, 2) == PERS_OK);

  /* "reabre" de novo */
  CHECK(pers_carregar_salas(ARQ_SAL, &lidos, &n, NULL) == PERS_OK);
  CHECK(n == 2 && strcmp(lidos[1].nome, "I-06") == 0);
  pers_liberar(lidos);

  /* remove todas e confirma que a lista vazia tambem persiste */
  CHECK(pers_salvar_salas(ARQ_SAL, NULL, 0) == PERS_OK);
  CHECK(pers_carregar_salas(ARQ_SAL, &lidos, &n, NULL) == PERS_OK);
  CHECK(n == 0 && lidos == NULL);
  limpar(ARQ_SAL);
}

static void test_arquivo_ausente(void) {
  Sala *s = (Sala *)1; /* lixo: a funcao deve zerar */
  Reserva *r = (Reserva *)1;
  size_t n = 99;
  PersRelatorio rel;

  limpar(ARQ_SAL);
  limpar(ARQ_RES);
  CHECK(pers_carregar_salas(ARQ_SAL, &s, &n, &rel) == PERS_OK);
  CHECK(s == NULL && n == 0 && rel.arquivo_ausente == 1);
  n = 99;
  CHECK(pers_carregar_reservas(ARQ_RES, &r, &n, &rel) == PERS_OK);
  CHECK(r == NULL && n == 0 && rel.arquivo_ausente == 1);
}

static void test_arquivo_vazio(void) {
  Sala *s = NULL;
  size_t n = 99;
  PersRelatorio rel;

  escrever_texto(ARQ_SAL, "");
  CHECK(pers_carregar_salas(ARQ_SAL, &s, &n, &rel) == PERS_OK);
  CHECK(s == NULL && n == 0 && rel.arquivo_ausente == 0);

  escrever_texto(ARQ_SAL, "\n\n\r\n");
  CHECK(pers_carregar_salas(ARQ_SAL, &s, &n, &rel) == PERS_OK && n == 0);

  escrever_texto(ARQ_SAL, "#POLI-SALAS;SALAS;v1\n"); /* so cabecalho */
  CHECK(pers_carregar_salas(ARQ_SAL, &s, &n, &rel) == PERS_OK && n == 0);
  limpar(ARQ_SAL);
}

static void test_cabecalho_invalido(void) {
  Sala *s = NULL;
  Reserva *r = NULL;
  size_t n = 0;

  escrever_texto(ARQ_SAL, "1;I-03;40;1;1;0;0\n"); /* sem cabecalho */
  CHECK(pers_carregar_salas(ARQ_SAL, &s, &n, NULL) == PERS_ERRO_FORMATO);
  CHECK(s == NULL && n == 0);

  escrever_texto(ARQ_SAL, "#POLI-SALAS;SALAS;v9\n"); /* versao errada */
  CHECK(pers_carregar_salas(ARQ_SAL, &s, &n, NULL) == PERS_ERRO_FORMATO);

  escrever_texto(ARQ_RES, "#POLI-SALAS;SALAS;v1\n"); /* arquivo trocado */
  CHECK(pers_carregar_reservas(ARQ_RES, &r, &n, NULL) == PERS_ERRO_FORMATO);

  /* reservas no formato antigo (v1, sem o id) */
  escrever_texto(ARQ_RES, "#POLI-SALAS;RESERVAS;v1\n"
                          "1;AULA;1;;SEG;07:10;08:50;QUIMICA (EM);Prof. A\n");
  CHECK(pers_carregar_reservas(ARQ_RES, &r, &n, NULL) == PERS_ERRO_FORMATO);

  escrever_texto(ARQ_SAL, "\x01\x02\xff\xfe lixo binario\n");
  CHECK(pers_carregar_salas(ARQ_SAL, &s, &n, NULL) == PERS_ERRO_FORMATO);
  limpar(ARQ_SAL);
  limpar(ARQ_RES);
}

static void test_linhas_invalidas_salas(void) {
  Sala *s = NULL;
  size_t n = 0;
  PersRelatorio rel;
  static char longa[1300], conteudo[4096];

  memset(longa, 'x', sizeof longa - 2);
  longa[sizeof longa - 2] = '\n';
  longa[sizeof longa - 1] = '\0';

  snprintf(
      conteudo, sizeof conteudo,
      "#POLI-SALAS;SALAS;v1\n"
      "1;I-03;40;1;1;0;0\n"   /* 2: ok                       */
      "2;I-06;40;1;1;0\n"     /* 3: falta campo              */
      "abc;I-07;40;1;1;0;0\n" /* 4: id nao numerico          */
      "4;I-08;-5;1;1;0;0\n"   /* 5: capacidade negativa      */
      "5;I-09;40;2;1;0;0\n"   /* 6: booleano invalido        */
      "1;I-10;40;1;1;0;0\n"   /* 7: id repetido              */
      "7;i-03;40;1;1;0;0\n"   /* 8: nome repetido (caixa)    */
      "8;;40;1;1;0;0\n"       /* 9: nome vazio               */
      "9;NOME-COM-MAIS-DE-19-BYTES;40;1;1;0;0\n" /* 10: nome grande demais    */
      "10;I-12;40;1;1;0;0;extra;extra\n"         /* 11: campo a mais        */
      "%s" /* 12: linha gigante           */
      "# comentario ignorado\n"
      "\n"
      "13;LIP-03;30;0;0;1;25\n", /* 15: ok                      */
      longa);
  escrever_texto(ARQ_SAL, conteudo);

  CHECK(pers_carregar_salas(ARQ_SAL, &s, &n, &rel) == PERS_OK);
  CHECK(n == 2);
  CHECK(rel.linhas_invalidas == 10);
  CHECK(rel.primeira_linha_invalida == 3);
  CHECK(s != NULL && s[0].id == 1 && s[1].id == 13 && s[1].computador == 25 &&
        s[1].hasTelevisao);
  pers_liberar(s);
  limpar(ARQ_SAL);
}

static void test_linhas_invalidas_reservas(void) {
  Reserva *r = NULL;
  size_t n = 0;
  PersRelatorio rel;

  escrever_texto(
      ARQ_RES,
      "#POLI-SALAS;RESERVAS;v2\n"
      /* ok */
      "1;1;AULA;1;;SEG;07:10;08:50;QUÍMICA (EM);Prof. A\n"
      /* atividade inexistente */
      "2;1;PALESTRA;1;;SEG;07:10;08:50;QUÍMICA (EM);Prof. A\n"
      /* dia em minusculas */
      "3;1;AULA;1;;seg;07:10;08:50;QUÍMICA (EM);Prof. A\n"
      /* dia inexistente */
      "4;1;AULA;1;;XYZ;07:10;08:50;QUÍMICA (EM);Prof. A\n"
      /* recorrente nao e 0 ou 1 */
      "5;1;AULA;sim;;SEG;07:10;08:50;QUÍMICA (EM);Prof. A\n"
      /* unica sem data */
      "6;1;EVENTO;0;;SEG;07:10;08:50;Palestra;Prof. A\n"
      /* 30 de fevereiro */
      "7;1;EVENTO;0;2026-02-30;SEG;07:10;08:50;Palestra;Prof. A\n"
      /* 2027 nao e bissexto */
      "8;1;EVENTO;0;2027-02-29;SEG;07:10;08:50;Palestra;Prof. A\n"
      /* data no formato errado */
      "9;1;EVENTO;0;03/11/2026;SEG;07:10;08:50;Palestra;Prof. A\n"
      /* fim antes do inicio */
      "10;1;AULA;1;;TER;10:30;08:50;QUÍMICA (EM);Prof. A\n"
      /* duracao zero */
      "11;1;AULA;1;;TER;10:30;10:30;QUÍMICA (EM);Prof. A\n"
      /* hora inexistente */
      "12;1;AULA;1;;TER;24:00;25:00;QUÍMICA (EM);Prof. A\n"
      /* hora sem o zero */
      "13;1;AULA;1;;TER;7:10;08:50;QUÍMICA (EM);Prof. A\n"
      /* sala invalida */
      "14;0;AULA;1;;TER;07:10;08:50;QUÍMICA (EM);Prof. A\n"
      /* sem descricao */
      "15;1;AULA;1;;TER;07:10;08:50;;Prof. A\n"
      /* sem responsavel */
      "16;1;AULA;1;;TER;07:10;08:50;QUÍMICA (EM);\n"
      /* descricao maior que o limite */
      "17;1;AULA;1;;TER;07:10;08:50;UMA DESCRICAO QUE PASSA DO LIMITE DE 49 "
      "BYTES - TEXTO EXTRA;Prof\n"
      /* id da reserva zero */
      "0;1;AULA;1;;QUA;07:10;08:50;QUÍMICA (EM);Prof. A\n"
      /* id da reserva repetido (o 1 ja existe) */
      "1;1;AULA;1;;QUA;07:10;08:50;QUÍMICA (EM);Prof. A\n"
      /* linha no formato antigo, sem o id */
      "1;AULA;1;;QUA;07:10;08:50;QUÍMICA (EM);Prof. A\n"
      /* ok (sabado) */
      "20;3;MONITORIA;1;;SAB;08:50;12:10;Monitoria de Cálculo;Laura\n"
      /* ok (com data) */
      "21;2;EVENTO;0;2026-12-01;TER;14:00;15:40;Defesa de TCC;Coord.\n"
      /* data recorrente impossivel */
      "22;2;AULA;1;2026-99-99;SEG;07:10;08:50;Aula;Prof. A\n");

  CHECK(pers_carregar_reservas(ARQ_RES, &r, &n, &rel) == PERS_OK);
  CHECK(n == 3);
  CHECK(rel.linhas_invalidas == 20);
  CHECK(r != NULL && r[0].idSala == 1 && r[1].idSala == 3 && r[2].idSala == 2);
  CHECK(r != NULL && r[0].id == 1 && r[1].id == 20 && r[2].id == 21);
  CHECK(r != NULL && r[1].horario.dia == SAB && r[1].atividade == MONITORIA);
  CHECK(r != NULL && r[0].data.dia == 16 && r[0].data.mes == 11 &&
        r[0].data.ano == 2026 && r[0].dataFim.dia == 31 &&
        r[0].dataFim.mes == 12 && r[0].dataFim.ano == 2026);
  CHECK(r != NULL && !r[2].isRecorrente && r[2].data.dia == 1 &&
        r[2].data.mes == 12 && r[2].data.ano == 2026 &&
        r[2].horario.comeco == H(14, 0));
  pers_liberar(r);
  limpar(ARQ_RES);
}

static void test_recorrencia_v3(void) {
  Reserva *r = NULL;
  size_t n = 0;
  PersRelatorio rel;

  escrever_texto(ARQ_RES, "#POLI-SALAS;RESERVAS;v3\n"
                          /* fim antes do inicio */
                          "1;1;AULA;1;2026-11-16;2026-11-10;SEG;07:10;08:50;"
                          "QUÍMICA (EM);Prof. A\n"
                          /* ok: termina em 31/12 */
                          "2;1;AULA;1;2026-11-16;2026-12-31;SEG;07:10;08:50;"
                          "QUÍMICA (EM);Prof. A\n"
                          /* inicio nao cai numa segunda */
                          "3;1;AULA;1;2026-11-17;2026-12-31;SEG;07:10;08:50;"
                          "QUÍMICA (EM);Prof. A\n"
                          /* ok: semestre que termina no ano seguinte */
                          "4;1;AULA;1;2026-11-16;2027-03-05;SEG;10:30;12:10;"
                          "QUÍMICA (EM);Prof. A\n");
  CHECK(pers_carregar_reservas(ARQ_RES, &r, &n, &rel) == PERS_OK);
  CHECK(n == 2 && rel.linhas_invalidas == 2);
  CHECK(r != NULL && r[0].id == 2 && r[0].data.dia == 16 &&
        r[0].dataFim.dia == 31);
  CHECK(r != NULL && r[1].id == 4 && r[1].dataFim.dia == 5 &&
        r[1].dataFim.mes == 3 && r[1].dataFim.ano == 2027);
  pers_liberar(r);
  limpar(ARQ_RES);
}

static void test_servico_aplicacao(void) {
  Aplicacao app;
  Sala novaSala = sala(0, "Sala serviço");
  Reserva semanal = aula(0, 0, SEG, H(14, 0), H(16, 0));
  Reserva pontual = {0}, conflito;

  limpar(ARQ_SAL);
  limpar(ARQ_RES);
  memset(&app, 0, sizeof app);
  if (!aplicacao_iniciar(&app, ARQ_SAL, ARQ_RES)) {
    CHECK(0);
    return;
  }
  CHECK(1);
  CHECK(aplicacao_salvar_sala(&app, &novaSala));
  CHECK(novaSala.id == 1 && app.quantidadeSalas == 1);

  semanal.idSala = novaSala.id;
  CHECK(aplicacao_salvar_reserva(&app, semanal));
  CHECK(app.quantidadeReservas == 1 && app.reservas[0].dataFim.dia == 31 &&
        app.reservas[0].dataFim.mes == 12);

  pontual.idSala = novaSala.id;
  pontual.atividade = EVENTO;
  pontual.data = (Data){7, 12, 2026};
  pontual.horario.dia = SEG;
  pontual.horario.comeco = H(15, 0);
  pontual.horario.fim = H(16, 0);
  CHECK(aplicacao_buscar_conflito_reserva(&app, &pontual, 0, &conflito) == 1);
  CHECK(conflito.id == app.reservas[0].id);

  pontual.data = (Data){4, 1, 2027};
  CHECK(aplicacao_buscar_conflito_reserva(&app, &pontual, 0, NULL) == 0);

  aplicacao_finalizar(&app);
  limpar(ARQ_SAL);
  limpar(ARQ_RES);
}

static void test_caminho_padrao_data(void) {
  Aplicacao app;
  Sala antiga = sala(1, "Sala migrada");
  Sala novaSala = sala(0, "Sala padrao");
  Reserva reservaAntiga = aula(1, 1, SEG, H(8, 0), H(10, 0));
  Reserva semanal = aula(0, 0, TER, H(14, 0), H(16, 0));
  static const char *const arquivos[] = {"salas.csv",
                                         "reservas.csv",
                                         "historico.csv",
                                         "perfil.txt",
                                         "cancelamentos.csv",
                                         "pendencias.csv",
                                         "tutorial_visto.txt",
                                         "salas.csv.bak",
                                         "reservas.csv.bak",
                                         "cancelamentos.csv.bak",
                                         "pendencias.csv.bak",
                                         "data/salas.csv",
                                         "data/reservas.csv",
                                         "data/historico.csv",
                                         "data/perfil.txt",
                                         "data/cancelamentos.csv",
                                         "data/pendencias.csv",
                                         "data/tutorial_visto.txt",
                                         "data/salas.csv.bak",
                                         "data/reservas.csv.bak",
                                         "data/cancelamentos.csv.bak",
                                         "data/pendencias.csv.bak"};

  for (size_t i = 0; i < sizeof arquivos / sizeof arquivos[0]; i++)
    limpar(arquivos[i]);
  CHECK(pers_salvar_salas("salas.csv", &antiga, 1) == PERS_OK);
  CHECK(pers_salvar_reservas("reservas.csv", &reservaAntiga, 1) == PERS_OK);
  CHECK(aplicacao_iniciar(&app, NULL, NULL));
  CHECK(strcmp(app.caminhoSalas, "data/salas.csv") == 0);
  CHECK(strcmp(app.caminhoReservas, "data/reservas.csv") == 0);
  CHECK(app.quantidadeSalas == 1 && app.quantidadeReservas == 1);
  CHECK(strcmp(app.salas[0].nome, "Sala migrada") == 0);
  CHECK(aplicacao_salvar_sala(&app, &novaSala));
  semanal.idSala = novaSala.id;
  CHECK(aplicacao_salvar_reserva(&app, semanal));
  CHECK(existe("data/salas.csv") && existe("data/reservas.csv"));
  aplicacao_finalizar(&app);
  for (size_t i = 0; i < sizeof arquivos / sizeof arquivos[0]; i++)
    limpar(arquivos[i]);
  limpar("data/historico.csv");
  CHECK(REMOVER_PASTA("data") == 0);
}

/* "A-03", "A03", "a 03" e "A.03" contam como a mesma sala. */
static void test_nome_de_sala_parecido(void) {
  Aplicacao app;
  Sala a03 = sala(0, "A-03");
  Sala a04 = sala(0, "A-04");

  limpar(ARQ_SAL);
  limpar(ARQ_RES);
  memset(&app, 0, sizeof app);
  if (!aplicacao_iniciar(&app, ARQ_SAL, ARQ_RES)) {
    CHECK(0);
    return;
  }
  CHECK(aplicacao_salvar_sala(&app, &a03));
  CHECK(aplicacao_salvar_sala(&app, &a04));

  /* escritas diferentes da mesma sala sao recusadas */
  Sala repetida = sala(0, "A03");
  CHECK(!aplicacao_salvar_sala(&app, &repetida));
  repetida = sala(0, "a 03");
  CHECK(!aplicacao_salvar_sala(&app, &repetida));
  repetida = sala(0, "A.03");
  CHECK(!aplicacao_salvar_sala(&app, &repetida));
  CHECK(app.quantidadeSalas == 2);

  /* a busca encontra a sala original */
  Sala *achada = aplicacao_buscar_sala_por_nome(&app, "a03", 0);
  CHECK(achada != NULL && strcmp(achada->nome, "A-03") == 0);
  CHECK(aplicacao_buscar_sala_por_nome(&app, "A-05", 0) == NULL);

  /* editar: nao pode virar o nome de outra sala, mas pode manter o proprio */
  Sala editada = a04;
  strcpy(editada.nome, "a03");
  CHECK(!aplicacao_editar_sala(&app, a04.id, editada));
  strcpy(editada.nome, "A04");
  editada.capacidade = 50;
  CHECK(aplicacao_editar_sala(&app, a04.id, editada));
  CHECK(aplicacao_buscar_sala(&app, a04.id)->capacidade == 50);

  aplicacao_finalizar(&app);
  limpar(ARQ_SAL);
  limpar(ARQ_RES);
}

static void test_crlf_e_bom(void) {
  Sala *s = NULL;
  size_t n = 0;

  /* Arquivo editado no Bloco de Notas do Windows: BOM + CRLF, sem \n final */
  escrever_texto(ARQ_SAL, "\xEF\xBB\xBF#POLI-SALAS;SALAS;v1\r\n"
                          "1;I-03;40;1;1;0;0\r\n"
                          "2;I-06;20;0;0;0;0");
  CHECK(pers_carregar_salas(ARQ_SAL, &s, &n, NULL) == PERS_OK);
  CHECK(n == 2 && s != NULL && strcmp(s[0].nome, "I-03") == 0 &&
        s[1].capacidade == 20 && s[0].local[0] == '\0');
  pers_liberar(s);
  limpar(ARQ_SAL);
}

static void test_salvar_dado_invalido_nao_altera_arquivo(void) {
  Sala v[2], *lidos = NULL;
  Reserva x[2];
  size_t n = 0;

  limpar(ARQ_SAL);
  limpar(ARQ_RES);
  v[0] = sala(1, "Original");
  CHECK(pers_salvar_salas(ARQ_SAL, v, 1) == PERS_OK);

  v[1] = sala(2, "Sala;5"); /* separador no texto */
  CHECK(pers_salvar_salas(ARQ_SAL, v, 2) == PERS_ERRO_DADO_INVALIDO);

  v[1] = sala(2, "Sala\n5"); /* quebra de linha */
  CHECK(pers_salvar_salas(ARQ_SAL, v, 2) == PERS_ERRO_DADO_INVALIDO);

  v[1] = sala(1, "Outra"); /* id repetido */
  CHECK(pers_salvar_salas(ARQ_SAL, v, 2) == PERS_ERRO_DADO_INVALIDO);

  v[1] = sala(2, "ORIGINAL"); /* nome repetido */
  CHECK(pers_salvar_salas(ARQ_SAL, v, 2) == PERS_ERRO_DADO_INVALIDO);

  v[1] = sala(2, "Outra");
  memset(v[1].nome, 'z', sizeof v[1].nome); /* string sem '\0' */
  CHECK(pers_salvar_salas(ARQ_SAL, v, 2) == PERS_ERRO_DADO_INVALIDO);

  v[1] = sala(2, "Outra");
  v[1].computador = -1; /* negativo */
  CHECK(pers_salvar_salas(ARQ_SAL, v, 2) == PERS_ERRO_DADO_INVALIDO);

  v[1] = sala(2, "Outra");
  strcpy(v[1].local, "Bloco;5");
  CHECK(pers_salvar_salas(ARQ_SAL, v, 2) == PERS_ERRO_DADO_INVALIDO);

  CHECK(pers_carregar_salas(ARQ_SAL, &lidos, &n, NULL) == PERS_OK);
  CHECK(n == 1 && strcmp(lidos[0].nome, "Original") == 0);
  pers_liberar(lidos);

  x[0] = aula(1, 1, SEG, H(10, 0), H(9, 0)); /* fim antes do inicio */
  CHECK(pers_salvar_reservas(ARQ_RES, x, 1) == PERS_ERRO_DADO_INVALIDO);
  x[0] = aula(1, 1, (Dia)9, H(7, 10), H(8, 50)); /* dia fora do enum */
  CHECK(pers_salvar_reservas(ARQ_RES, x, 1) == PERS_ERRO_DADO_INVALIDO);
  x[0] = aula(1, 1, SEG, H(7, 10), H(8, 50));
  x[0].atividade = (Atividade)42; /* atividade fora do enum */
  CHECK(pers_salvar_reservas(ARQ_RES, x, 1) == PERS_ERRO_DADO_INVALIDO);
  x[0] = evento(1, 1, 0, 0, 0, SEG, H(7, 10), H(8, 50)); /* unica sem data */
  CHECK(pers_salvar_reservas(ARQ_RES, x, 1) == PERS_ERRO_DADO_INVALIDO);
  x[0] = aula(1, 1, SEG, H(7, 10), 1440); /* passa de 23:59 */
  CHECK(pers_salvar_reservas(ARQ_RES, x, 1) == PERS_ERRO_DADO_INVALIDO);
  x[0] = aula(0, 1, SEG, H(7, 10), H(8, 50)); /* reserva sem id */
  CHECK(pers_salvar_reservas(ARQ_RES, x, 1) == PERS_ERRO_DADO_INVALIDO);
  x[0] = aula(5, 1, SEG, H(7, 10), H(8, 50));
  x[1] = aula(5, 2, TER, H(7, 10), H(8, 50)); /* id de reserva repetido */
  CHECK(pers_salvar_reservas(ARQ_RES, x, 2) == PERS_ERRO_DADO_INVALIDO);
  CHECK(!existe(ARQ_RES));
  limpar(ARQ_SAL);
}

static void test_gravacao_segura_backup(void) {
  Sala v[1], *lidos = NULL;
  size_t n = 0;

  limpar(ARQ_SAL);
  v[0] = sala(1, "Versao 1");
  CHECK(pers_salvar_salas(ARQ_SAL, v, 1) == PERS_OK);
  strcpy(v[0].nome, "Versao 2");
  CHECK(pers_salvar_salas(ARQ_SAL, v, 1) == PERS_OK);

  CHECK(!existe(ARQ_SAL ".tmp")); /* nao sobra temporario */
  CHECK(pers_carregar_salas(ARQ_SAL ".bak", &lidos, &n, NULL) == PERS_OK);
  CHECK(n == 1 && strcmp(lidos[0].nome, "Versao 1") == 0);
  pers_liberar(lidos);

  /* Arquivo principal corrompido -> restaura do backup */
  escrever_texto(ARQ_SAL, "conteudo corrompido");
  CHECK(pers_carregar_salas(ARQ_SAL, &lidos, &n, NULL) == PERS_ERRO_FORMATO);
  CHECK(pers_restaurar_backup(ARQ_SAL) == PERS_OK);
  CHECK(pers_carregar_salas(ARQ_SAL, &lidos, &n, NULL) == PERS_OK);
  CHECK(n == 1 && strcmp(lidos[0].nome, "Versao 1") == 0);
  pers_liberar(lidos);

  limpar(ARQ_SAL);
  CHECK(pers_restaurar_backup(ARQ_SAL) == PERS_ERRO_SEM_BACKUP);
}

/* Se a gravacao falha (aqui: o .tmp nao pode ser criado), o original fica
 * intacto. */
static void test_falha_na_escrita_preserva_original(void) {
  Sala v[1], *lidos = NULL;
  size_t n = 0;

  limpar(ARQ_SAL);
  REMOVER_PASTA(ARQ_SAL ".tmp"); /* sobra de execucao anterior */
  v[0] = sala(1, "Intacto");
  CHECK(pers_salvar_salas(ARQ_SAL, v, 1) == PERS_OK);

  CHECK(CRIAR_PASTA(ARQ_SAL ".tmp") ==
        0); /* bloqueia a criacao do temporario */
  strcpy(v[0].nome, "Nao deveria");
  CHECK(pers_salvar_salas(ARQ_SAL, v, 1) == PERS_ERRO_ABRIR);
  CHECK(REMOVER_PASTA(ARQ_SAL ".tmp") == 0);

  CHECK(pers_carregar_salas(ARQ_SAL, &lidos, &n, NULL) == PERS_OK);
  CHECK(n == 1 && strcmp(lidos[0].nome, "Intacto") == 0);
  pers_liberar(lidos);
  limpar(ARQ_SAL);
}

static void test_erros_de_parametro_e_caminho(void) {
  Sala v[1], *s = NULL;
  size_t n = 0;
  char caminho_longo[PERS_CAMINHO_MAX + 10];

  v[0] = sala(1, "I-03");
  CHECK(pers_salvar_salas(NULL, v, 1) == PERS_ERRO_PARAMETRO);
  CHECK(pers_salvar_salas(ARQ_SAL, NULL, 1) == PERS_ERRO_PARAMETRO);
  CHECK(pers_carregar_salas(NULL, &s, &n, NULL) == PERS_ERRO_PARAMETRO);
  CHECK(pers_carregar_salas(ARQ_SAL, NULL, &n, NULL) == PERS_ERRO_PARAMETRO);
  CHECK(pers_carregar_salas(ARQ_SAL, &s, NULL, NULL) == PERS_ERRO_PARAMETRO);
  CHECK(pers_restaurar_backup(NULL) == PERS_ERRO_PARAMETRO);

  CHECK(pers_salvar_salas("pasta_que_nao_existe/salas.csv", v, 1) ==
        PERS_ERRO_ABRIR);

  memset(caminho_longo, 'a', sizeof caminho_longo - 1);
  caminho_longo[sizeof caminho_longo - 1] = '\0';
  CHECK(pers_salvar_salas(caminho_longo, v, 1) == PERS_ERRO_PARAMETRO);

  CHECK(strlen(pers_mensagem(PERS_ERRO_ESCRITA)) > 0);
  CHECK(pers_mensagem((PersStatus)999) != NULL);
}

static void test_muitos_registros(void) {
  enum { QTD = 5000 };
  Reserva *v = malloc(QTD * sizeof *v), *lidos = NULL;
  size_t n = 0, i;
  int ok = 1;

  CHECK(v != NULL);
  if (!v)
    return;
  for (i = 0; i < QTD; i++)
    v[i] =
        aula((int)i + 1, (int)(i % 42) + 1, (Dia)(i % 7), H(7, 10), H(8, 50));

  limpar(ARQ_RES);
  CHECK(pers_salvar_reservas(ARQ_RES, v, QTD) == PERS_OK);
  CHECK(pers_carregar_reservas(ARQ_RES, &lidos, &n, NULL) == PERS_OK);
  CHECK(n == QTD);
  for (i = 0; lidos && i < n; i++)
    ok = ok && reservas_iguais(&lidos[i], &v[i]);
  CHECK(ok);
  pers_liberar(lidos);
  free(v);
  limpar(ARQ_RES);
}

/* Carrega as salas reais de 2026.2 e confere que nada se perde.
   (As aulas nao ficam mais em dados_exemplo: entram pela importacao do PDF.) */
static void test_dados_reais_2026_2(void) {
  Sala *s = NULL, *s2 = NULL;
  size_t ns = 0, ns2 = 0, i;
  PersRelatorio rel;
  int iguais = 1;

  CHECK(pers_carregar_salas(DADOS_DIR "salas.csv", &s, &ns, &rel) == PERS_OK);
  CHECK(!rel.arquivo_ausente && rel.linhas_invalidas == 0 && ns == 42);

  /* salvar e carregar de novo devolve exatamente as mesmas salas */
  limpar(ARQ_SAL);
  CHECK(pers_salvar_salas(ARQ_SAL, s, ns) == PERS_OK);
  CHECK(pers_carregar_salas(ARQ_SAL, &s2, &ns2, NULL) == PERS_OK && ns2 == ns);
  for (i = 0; s2 && i < ns2 && i < ns; i++)
    iguais = iguais && salas_iguais(&s[i], &s2[i]);
  CHECK(iguais);

  pers_liberar(s);
  pers_liberar(s2);
  limpar(ARQ_SAL);
}

static void test_migrar_txt_para_csv(void) {
  const char *salasTxt = "#POLI-SALAS;SALAS;v2\n"
                         "1;A-03;45;1;1;0;0;Bloco A\n";
  const char *reservasTxt =
      "#POLI-SALAS;RESERVAS;v3\n"
      "1;1;AULA;1;2026-11-16;2026-12-31;SEG;07:10;08:50;Calculo 1;Prof. A\n";
  const char *caminhoSalas = "migracao_salas.csv";
  const char *caminhoReservas = "migracao_reservas.csv";
  char conteudo[512];
  Aplicacao app;

  limpar(caminhoSalas);
  limpar(caminhoReservas);
  limpar("migracao_salas.txt");
  limpar("migracao_reservas.txt");
  escrever_texto("migracao_salas.txt", salasTxt);
  escrever_texto("migracao_reservas.txt", reservasTxt);

  CHECK(aplicacao_iniciar(&app, caminhoSalas, caminhoReservas));
  CHECK(app.quantidadeSalas == 1 && app.salas[0].id == 1);
  CHECK(app.quantidadeReservas == 1 && app.reservas[0].id == 1);
  CHECK(existe(caminhoSalas) && existe(caminhoReservas));
  CHECK(ler_texto("migracao_salas.txt", conteudo, sizeof conteudo) &&
        strcmp(conteudo, salasTxt) == 0);
  CHECK(ler_texto("migracao_reservas.txt", conteudo, sizeof conteudo) &&
        strcmp(conteudo, reservasTxt) == 0);
  CHECK(ler_texto(caminhoSalas, conteudo, sizeof conteudo) &&
        strstr(conteudo, "#POLI-SALAS;SALAS;v2") != NULL);
  CHECK(ler_texto(caminhoReservas, conteudo, sizeof conteudo) &&
        strstr(conteudo, "#POLI-SALAS;RESERVAS;v3") != NULL);

  aplicacao_finalizar(&app);
  limpar(caminhoSalas);
  limpar(caminhoReservas);
  limpar("migracao_salas.txt");
  limpar("migracao_reservas.txt");

  escrever_texto("migracao_salas.txt", "#POLI-SALAS;SALAS;v2\n"
                                       "1;A-03;45;1;1;0;0;Bloco A\n"
                                       "linha invalida\n");
  CHECK(!aplicacao_iniciar(&app, caminhoSalas, caminhoReservas));
  CHECK(!existe(caminhoSalas));
  CHECK(existe("migracao_salas.txt"));
  limpar("migracao_salas.txt");
}

/* ------------------------------------------------------------------- main */

#define RODAR(t)                                                               \
  do {                                                                         \
    printf("- %s\n", #t);                                                      \
    t();                                                                       \
  } while (0)

/* Sala com reservas nao pode ser excluida; reserva excluida some do arquivo. */
static void test_excluir(void) {
  Aplicacao app;
  Sala i03 = sala(0, "I-03");
  Sala i04 = sala(0, "I-04");

  limpar(ARQ_SAL);
  limpar(ARQ_RES);
  memset(&app, 0, sizeof app);
  if (!aplicacao_iniciar(&app, ARQ_SAL, ARQ_RES)) {
    CHECK(0);
    return;
  }
  CHECK(aplicacao_salvar_sala(&app, &i03));
  CHECK(aplicacao_salvar_sala(&app, &i04));
  Reserva r = aula(0, i03.id, SEG, H(8, 0), H(10, 0));
  CHECK(aplicacao_salvar_reserva(&app, r));
  int idReserva = app.reservas[0].id;

  CHECK(aplicacao_contar_reservas_da_sala(&app, i03.id) == 1);
  CHECK(aplicacao_contar_reservas_da_sala(&app, i04.id) == 0);

  /* I-03 tem reserva: recusa e nao mexe em nada */
  CHECK(!aplicacao_excluir_sala(&app, i03.id));
  CHECK(app.quantidadeSalas == 2);

  /* I-04 esta livre: pode excluir */
  CHECK(aplicacao_excluir_sala(&app, i04.id));
  CHECK(app.quantidadeSalas == 1 &&
        aplicacao_buscar_sala(&app, i04.id) == NULL);

  /* excluindo a reserva, a I-03 fica livre para excluir */
  CHECK(aplicacao_excluir_reserva(&app, idReserva));
  CHECK(app.quantidadeReservas == 0);
  CHECK(aplicacao_excluir_sala(&app, i03.id));
  CHECK(!aplicacao_excluir_sala(&app, i03.id)); /* ja nao existe */
  aplicacao_finalizar(&app);

  /* confere que ficou gravado no arquivo */
  memset(&app, 0, sizeof app);
  CHECK(aplicacao_iniciar(&app, ARQ_SAL, ARQ_RES));
  CHECK(app.quantidadeSalas == 0 && app.quantidadeReservas == 0);
  aplicacao_finalizar(&app);
  limpar(ARQ_SAL);
  limpar(ARQ_RES);
}

/* Cada alteracao vira uma linha em historico.csv, com o nome do perfil. */
static void test_historico(void) {
  Aplicacao app;
  RegistroHistorico *h = NULL;
  size_t n = 0;

  limpar(ARQ_SAL);
  limpar(ARQ_RES);
  remove("historico.csv");
  remove("perfil.txt");

  memset(&app, 0, sizeof app);
  if (!aplicacao_iniciar(&app, ARQ_SAL, ARQ_RES)) {
    CHECK(0);
    return;
  }
  CHECK(strcmp(app.usuario, "Leidjane") == 0); /* sem perfil.txt */
  CHECK(aplicacao_definir_usuario(&app, "Heloísa", "DATP"));

  Sala i03 = sala(0, "I-03"), i04 = sala(0, "I-04");
  CHECK(aplicacao_salvar_sala(&app, &i03));
  CHECK(aplicacao_salvar_sala(&app, &i04));
  Sala maior = i03;
  maior.capacidade = 50;
  CHECK(aplicacao_editar_sala(&app, i03.id, maior));

  Reserva r = aula(0, i03.id, SEG, H(7, 30), H(9, 10));
  CHECK(aplicacao_salvar_reserva(&app, r));
  int id = app.reservas[0].id;
  Reserva mudada = app.reservas[0];
  mudada.idSala = i04.id;
  CHECK(aplicacao_editar_reserva(&app, id, mudada));
  CHECK(aplicacao_excluir_reserva(&app, id));
  aplicacao_finalizar(&app);

  CHECK(historico_carregar("historico.csv", &h, &n));
  CHECK(n == 6);
  if (n == 6) {
    CHECK(strcmp(h[0].acao, "Criou sala") == 0);
    CHECK(strcmp(h[2].acao, "Editou sala") == 0);
    CHECK(strcmp(h[2].detalhe, "I-03: lugares 40 → 50") == 0);
    CHECK(strcmp(h[3].acao, "Criou reserva") == 0);
    CHECK(strcmp(h[4].detalhe, "DEB CÁLCULO 1 (TC): sala I-03 → I-04") == 0);
    CHECK(strcmp(h[5].acao, "Excluiu reserva") == 0);
    CHECK(strcmp(h[5].quem, "Heloísa") == 0);
    CHECK(strlen(h[5].data) == 10 && strlen(h[5].hora) == 5);
  }
  historico_liberar(h);

  /* o nome continua salvo quando o sistema abre de novo */
  memset(&app, 0, sizeof app);
  CHECK(aplicacao_iniciar(&app, ARQ_SAL, ARQ_RES));
  CHECK(strcmp(app.usuario, "Heloísa") == 0 && strcmp(app.setor, "DATP") == 0);
  aplicacao_finalizar(&app);

  /* ';' e quebra de linha nao estragam o arquivo */
  CHECK(historico_registrar("historico.csv", "Ana", "Teste", "a;b\nc"));
  CHECK(historico_carregar("historico.csv", &h, &n));
  CHECK(n == 7 && strcmp(h[6].detalhe, "a,b c") == 0);
  historico_liberar(h);

  /* sem arquivo ainda: historico vazio, sem erro */
  remove("historico.csv");
  CHECK(historico_carregar("historico.csv", &h, &n) && n == 0 && h == NULL);

  limpar(ARQ_SAL);
  limpar(ARQ_RES);
  remove("perfil.txt");
}

/* Cancelar um dia de uma aula semanal libera a sala so naquele dia. */
static void test_cancelar_um_dia(void) {
  Aplicacao app;
  limpar(ARQ_SAL);
  limpar(ARQ_RES);
  remove("cancelamentos.csv");
  remove("historico.csv");

  memset(&app, 0, sizeof app);
  if (!aplicacao_iniciar(&app, ARQ_SAL, ARQ_RES)) {
    CHECK(0);
    return;
  }
  Sala i03 = sala(0, "I-03");
  CHECK(aplicacao_salvar_sala(&app, &i03));
  /* toda segunda, 07:30-09:10, de 16/11 a 31/12/2026 */
  CHECK(
      aplicacao_salvar_reserva(&app, aula(0, i03.id, SEG, H(7, 30), H(9, 10))));
  int id = app.reservas[0].id;

  Data seg30 = {30, 11, 2026}, ter01 = {1, 12, 2026}, seg07 = {7, 12, 2026};
  Data depois = {4, 1, 2027};

  CHECK(aplicacao_cancelar_dia(&app, id, seg30, "Feriado"));
  CHECK(aplicacao_dia_cancelado(&app, id, seg30));
  CHECK(!aplicacao_dia_cancelado(&app, id, seg07));
  CHECK(!aplicacao_cancelar_dia(&app, id, seg30, ""));  /* ja cancelado */
  CHECK(!aplicacao_cancelar_dia(&app, id, ter01, ""));  /* nao e segunda */
  CHECK(!aplicacao_cancelar_dia(&app, id, depois, "")); /* depois do fim */

  /* prova no dia 30/11 no mesmo horario: agora pode */
  Reserva prova = aula(0, i03.id, SEG, H(8, 0), H(9, 0));
  prova.isRecorrente = false;
  prova.data = seg30;
  prova.dataFim = (Data){0, 0, 0};
  CHECK(aplicacao_buscar_conflito_reserva(&app, &prova, 0, NULL) == 0);
  CHECK(aplicacao_salvar_reserva(&app, prova));
  int idProva = app.reservas[1].id;

  /* no dia 07/12 a aula continua, entao da conflito */
  prova.data = seg07;
  CHECK(aplicacao_buscar_conflito_reserva(&app, &prova, 0, NULL) == 1);

  /* com a prova marcada, nao da para desfazer o cancelamento do dia 30 */
  CHECK(!aplicacao_desfazer_cancelamento(&app, id, seg30));
  CHECK(aplicacao_excluir_reserva(&app, idProva));
  aplicacao_finalizar(&app);

  /* o cancelamento continua gravado quando o sistema abre de novo */
  memset(&app, 0, sizeof app);
  CHECK(aplicacao_iniciar(&app, ARQ_SAL, ARQ_RES));
  CHECK(app.quantidadeCancelamentos == 1);
  CHECK(aplicacao_dia_cancelado(&app, id, seg30));
  if (app.quantidadeCancelamentos == 1)
    CHECK(strcmp(app.cancelamentos[0].motivo, "Feriado") == 0);

  /* sem a prova, desfazer funciona */
  CHECK(aplicacao_desfazer_cancelamento(&app, id, seg30));
  CHECK(!aplicacao_dia_cancelado(&app, id, seg30));
  CHECK(!aplicacao_desfazer_cancelamento(&app, id, seg30));

  /* excluindo a reserva, os dias cancelados dela somem junto */
  CHECK(aplicacao_cancelar_dia(&app, id, seg07, ""));
  CHECK(aplicacao_excluir_reserva(&app, id));
  CHECK(app.quantidadeCancelamentos == 0);
  aplicacao_finalizar(&app);

  /* arquivo com linha estragada: so ela e pulada */
  FILE *f = fopen("cancelamentos.csv", "w");
  if (f != NULL) {
    fputs("#POLI-SALAS;CANCELAMENTOS;v1\n5;2026-11-30;Feriado\n"
          "x;2026-11-30;\n5;2026-02-30;\n5;2026-11-30;Repetido\n",
          f);
    fclose(f);
  }
  Cancelamento *lidos = NULL;
  size_t n = 0;
  PersRelatorio rel;
  CHECK(pers_carregar_cancelamentos("cancelamentos.csv", &lidos, &n, &rel) ==
        PERS_OK);
  CHECK(n == 1 && rel.linhas_invalidas == 3);
  pers_liberar(lidos);

  /* motivo com ';' nao e gravado */
  Cancelamento ruim = {5, {30, 11, 2026}, "a;b"};
  CHECK(pers_salvar_cancelamentos("cancelamentos.csv", &ruim, 1) ==
        PERS_ERRO_DADO_INVALIDO);

  limpar(ARQ_SAL);
  limpar(ARQ_RES);
  limpar("cancelamentos.csv");
  remove("historico.csv");
}

/* Arquivo de pendencias: grava, le de volta e recusa dado estragado. */
static void test_arquivo_pendencias(void) {
  Pendencia p[2];
  memset(p, 0, sizeof p);
  p[0].id = 1;
  p[0].motivo = PEND_SEM_SALA;
  p[0].reserva = aula(0, 0, SEG, H(18, 50), H(20, 30));
  strcpy(p[0].reserva.descricao, "DESENHO TECNICO - SN");
  strcpy(p[0].salaPDF, "G03-LIP 7");
  p[1] = p[0];
  p[1].id = 2;
  p[1].motivo = PEND_CONFLITO;
  p[1].reserva.idSala = 3;
  strcpy(p[1].detalhe, "I-03 já tem CÁLCULO 1 - TC");

  remove("pendencias_teste.csv");
  CHECK(pers_salvar_pendencias("pendencias_teste.csv", p, 2) == PERS_OK);

  Pendencia *lidas = NULL;
  size_t n = 0;
  CHECK(pers_carregar_pendencias("pendencias_teste.csv", &lidas, &n, NULL) ==
        PERS_OK);
  CHECK(n == 2);
  if (n == 2) {
    CHECK(lidas[0].motivo == PEND_SEM_SALA && lidas[0].reserva.idSala == 0);
    CHECK(strcmp(lidas[0].salaPDF, "G03-LIP 7") == 0);
    CHECK(lidas[0].reserva.horario.comeco == H(18, 50));
    CHECK(lidas[1].motivo == PEND_CONFLITO && lidas[1].reserva.idSala == 3);
    CHECK(strcmp(lidas[1].detalhe, "I-03 já tem CÁLCULO 1 - TC") == 0);
  }
  pers_liberar(lidas);

  /* ';' no nome da sala estragaria o arquivo: nada e gravado */
  strcpy(p[0].salaPDF, "G03;LIP");
  CHECK(pers_salvar_pendencias("pendencias_teste.csv", p, 2) ==
        PERS_ERRO_DADO_INVALIDO);

  remove("pendencias_teste.csv");
  remove("pendencias_teste.csv.bak");
}

int main(void) {
  printf("Testes do modulo de persistencia\n");
  RODAR(test_salas_ida_e_volta);
  RODAR(test_reservas_ida_e_volta);
  RODAR(test_preserva_entre_execucoes);
  RODAR(test_arquivo_ausente);
  RODAR(test_arquivo_vazio);
  RODAR(test_cabecalho_invalido);
  RODAR(test_linhas_invalidas_salas);
  RODAR(test_linhas_invalidas_reservas);
  RODAR(test_recorrencia_v3);
  RODAR(test_servico_aplicacao);
  RODAR(test_caminho_padrao_data);
  RODAR(test_nome_de_sala_parecido);
  RODAR(test_excluir);
  RODAR(test_historico);
  RODAR(test_cancelar_um_dia);
  RODAR(test_arquivo_pendencias);
  RODAR(test_crlf_e_bom);
  RODAR(test_salvar_dado_invalido_nao_altera_arquivo);
  RODAR(test_gravacao_segura_backup);
  RODAR(test_falha_na_escrita_preserva_original);
  RODAR(test_erros_de_parametro_e_caminho);
  RODAR(test_muitos_registros);
  RODAR(test_dados_reais_2026_2);
  RODAR(test_migrar_txt_para_csv);

  printf("\n%d verificacoes, %d falha(s)\n", total, falhas);
  return falhas == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
