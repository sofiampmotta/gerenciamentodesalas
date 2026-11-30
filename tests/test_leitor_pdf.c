#include "aplicacao.h"
#include "leitor_pdf.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SALAS "leitor_salas.csv"
#define RESERVAS "leitor_reservas.csv"
#define PENDENCIAS "pendencias.csv"
#define RELATORIO "leitor_relatorio.txt"

static int verificacoes;
static int falhas;

#define CHECK(condicao)                                                        \
  do {                                                                         \
    verificacoes++;                                                            \
    if (!(condicao)) {                                                         \
      fprintf(stderr, "Falhou linha %d: %s\n", __LINE__, #condicao);           \
      falhas++;                                                                \
    }                                                                          \
  } while (0)

static void limpar(void) {
  const char *arquivos[] = {SALAS, RESERVAS, PENDENCIAS, RELATORIO};
  for (size_t i = 0; i < sizeof arquivos / sizeof arquivos[0]; i++) {
    char caminho[128];
    remove(arquivos[i]);
    snprintf(caminho, sizeof caminho, "%s.bak", arquivos[i]);
    remove(caminho);
    snprintf(caminho, sizeof caminho, "%s.tmp", arquivos[i]);
    remove(caminho);
  }
}

static int preparar(Aplicacao *app) {
  limpar();
  if (!aplicacao_iniciar(app, SALAS, RESERVAS))
    return 0;
  const char *nomes[] = {"I-03", "I-05"};
  for (size_t i = 0; i < sizeof nomes / sizeof nomes[0]; i++) {
    Sala sala = {0};
    snprintf(sala.nome, sizeof sala.nome, "%s", nomes[i]);
    sala.capacidade = 40;
    if (!aplicacao_salvar_sala(app, &sala))
      return 0;
  }
  return 1;
}

static void escrever_relatorio(void) {
  static const char conteudo[] = "TURMA VAGAS COMPONENTE CURRICULAR\n"
                                 "TC 30 MAT0001 - CÁLCULO I\n"
                                 "PROFESSOR (ES) CARGA HORÁRIA MINISTRADA\n"
                                 "PROFESSOR CONFLITANTE* 60\n"
                                 "DIA DA SEMANA SALA HORÁRIO\n"
                                 "SEG I-03 08:00-08:50\n"
                                 "TURMA VAGAS COMPONENTE CURRICULAR\n"
                                 "CM 30 MAT0002 - GEOMETRIA\n"
                                 "PROFESSOR CH\n"
                                 "PROFESSOR SEM SALA 60\n"
                                 "DIA DA SEMANA SALA HORÁRIO\n"
                                 "TER X-99 09:00-09:50\n"
                                 "TURMA VAGAS COMPONENTE CURRICULAR\n"
                                 "AA 30 MAT0003 - ARQUITETURA\n"
                                 "PROFESSOR (ES) CARGA HORÁRIA MINISTRADA\n"
                                 "PROFESSORA UM* 30\n"
                                 "PROFESSOR DOIS 30\n"
                                 "DIA DA SEMANA SALA HORÁRIO\n"
                                 "QUI I05 - SALA DE\n"
                                 "DESENHO\n"
                                 "10:30-11:20\n";
  FILE *arquivo = fopen(RELATORIO, "wb");
  if (arquivo) {
    fputs(conteudo, arquivo);
    fclose(arquivo);
  }
}

static void test_importacao_pendencias(void) {
  Aplicacao app = {0};
  CHECK(preparar(&app));

  Reserva existente = {0};
  existente.idSala = app.salas[0].id;
  existente.atividade = AULA;
  existente.isRecorrente = true;
  existente.data = (Data){16, 11, 2026};
  existente.dataFim = (Data){5, 3, 2027};
  existente.horario = (Horario){SEG, 8 * 60, 8 * 60 + 50};
  snprintf(existente.descricao, sizeof existente.descricao, "AULA EXISTENTE");
  snprintf(existente.responsavel, sizeof existente.responsavel, "Docente");
  CHECK(aplicacao_salvar_reserva(&app, existente));

  escrever_relatorio();
  ResumoImportacao resumo;
  Data inicio = {16, 11, 2026};
  Data fim = {5, 3, 2027};
  CHECK(importarPDF(&app, RELATORIO, inicio, fim, &resumo) == LEITOR_OK);
  CHECK(resumo.importadas == 1);
  CHECK(resumo.conflitos == 1);
  CHECK(resumo.semSala == 1);
  CHECK(resumo.pendentes == 2);
  CHECK(app.quantidadeReservas == 2);
  CHECK(app.quantidadePendencias == 2);

  int id_sala_desconhecida = 0;
  int id_conflito = 0;
  for (size_t i = 0; i < app.quantidadePendencias; i++) {
    const Pendencia *pendencia = &app.pendencias[i];
    if (pendencia->motivo == PEND_SEM_SALA)
      id_sala_desconhecida = pendencia->id;
    if (pendencia->motivo == PEND_CONFLITO)
      id_conflito = pendencia->id;
  }
  CHECK(id_sala_desconhecida > 0 && id_conflito > 0);

  int achou_professores = 0;
  int achou_laboratorio = 0;
  for (size_t i = 0; i < app.quantidadeReservas; i++) {
    const Reserva *reserva = &app.reservas[i];
    if (strstr(reserva->descricao, "- AA")) {
      achou_professores =
          strcmp(reserva->responsavel, "PROFESSORA UM / PROFESSOR DOIS") == 0;
      Sala *sala = aplicacao_buscar_sala(&app, reserva->idSala);
      achou_laboratorio = sala && strcmp(sala->nome, "I-05") == 0;
    }
  }
  CHECK(achou_professores);
  CHECK(achou_laboratorio);

  aplicacao_finalizar(&app);
  CHECK(aplicacao_iniciar(&app, SALAS, RESERVAS));
  CHECK(app.quantidadePendencias == 2);

  int id_i05 = 0;
  for (size_t i = 0; i < app.quantidadeSalas; i++)
    if (strcmp(app.salas[i].nome, "I-05") == 0)
      id_i05 = app.salas[i].id;
  CHECK(id_i05 > 0);
  CHECK(aplicacao_resolver_pendencia(&app, id_sala_desconhecida, id_i05));
  CHECK(app.quantidadePendencias == 1);
  CHECK(!aplicacao_resolver_pendencia(&app, id_conflito, app.salas[0].id));
  CHECK(app.quantidadePendencias == 1);
  CHECK(aplicacao_descartar_pendencia(&app, id_conflito));
  CHECK(app.quantidadePendencias == 0);

  aplicacao_finalizar(&app);
  limpar();
}

int main(void) {
  test_importacao_pendencias();
  printf("%d verificações, %d falha(s)\n", verificacoes, falhas);
  return falhas == 0 ? 0 : 1;
}
