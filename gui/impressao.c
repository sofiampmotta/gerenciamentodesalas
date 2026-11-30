#include "impressao.h"
#include "dados.h"
#include "pdf_quadro.h"

#include <glib.h>
#include <glib/gstdio.h>
#include <stdio.h>
#include <string.h>

#define IMP_MAX_AULAS 4096

typedef struct {
  Estado *estado;
  ImpressaoPedido pedido;
} ImpressaoPendente;

static int data_semana(int base, int indice) {
  GDate *data = g_date_new_dmy(base % 100, (base / 100) % 100, base / 10000);
  if (!g_date_valid(data))
    return base;

  int atraso = (g_date_get_weekday(data) + 5) % 7;
  g_date_subtract_days(data, atraso);
  g_date_add_days(data, indice);

  int resultado = g_date_get_year(data) * 10000 + g_date_get_month(data) * 100 +
                  g_date_get_day(data);
  g_date_free(data);
  return resultado;
}

static char *caminho_com_extensao(const char *caminho) {
  if (!caminho)
    return NULL;

  size_t tamanho = strlen(caminho);
  if (tamanho >= 4 && g_ascii_strcasecmp(caminho + tamanho - 4, ".pdf") == 0)
    return g_strdup(caminho);

  return g_strconcat(caminho, ".pdf", NULL);
}

static void nome_seguro(const char *nome, char *saida, size_t tamanho) {
  g_strlcpy(saida, nome, tamanho);
  for (char *p = saida; *p; p++) {
    unsigned char c = (unsigned char)*p;
    if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' ||
        c == '<' || c == '>' || c == '|')
      *p = '-';
  }
  g_strstrip(saida);
  if (!saida[0])
    g_strlcpy(saida, "professor", tamanho);
}

static gboolean reserva_tem_professor(const ReservaVista *reserva,
                                      const char *professor) {
  gchar **nomes = g_strsplit(reserva->responsavel, ";", -1);
  gboolean encontrou = FALSE;

  for (int i = 0; nomes[i] && !encontrou; i++) {
    char nome[80];
    g_strlcpy(nome, nomes[i], sizeof nome);
    g_strstrip(nome);
    size_t tamanho = strlen(nome);
    while (tamanho > 0 && nome[tamanho - 1] == '*')
      nome[--tamanho] = '\0';
    g_strstrip(nome);
    encontrou = strcmp(nome, professor) == 0;
  }

  g_strfreev(nomes);
  return encontrou;
}

static int montar_aulas(const ImpressaoPedido *pedido, AulaPDF aulas[],
                        int capacidade) {
  int quantidade = 0;

  for (int dia = 0; dia < 7 && quantidade < capacidade; dia++) {
    if (!pedido->dia[dia])
      continue;

    int data = data_semana(pedido->data_base, dia);
    for (int i = 0; i < g_n_reservas && quantidade < capacidade; i++) {
      const ReservaVista *reserva = &g_reservas[i];
      if (!dados_reserva_ocorre_em(reserva, data))
        continue;
      if (pedido->somente_aulas && strcmp(reserva->tipo, "Aula") != 0)
        continue;
      if (pedido->tipo == IMP_AMBIENTES && pedido->sala[0] &&
          strcmp(reserva->sala, pedido->sala) != 0)
        continue;
      if (pedido->tipo == IMP_PROFESSORES)
        continue;

      AulaPDF *aula = &aulas[quantidade++];
      memset(aula, 0, sizeof *aula);
      aula->dia = dia;
      aula->ini = reserva->ini;
      aula->fim = reserva->fim;
      g_strlcpy(aula->disciplina, reserva->atividade, sizeof aula->disciplina);
      g_strlcpy(aula->professor, reserva->responsavel, sizeof aula->professor);
      g_strlcpy(aula->sala, reserva->sala, sizeof aula->sala);
    }
  }

  return quantidade;
}

static int montar_aulas_professor(const ImpressaoPedido *pedido,
                                  const char *professor, AulaPDF aulas[],
                                  int capacidade) {
  int quantidade = 0;

  for (int dia = 0; dia < 7 && quantidade < capacidade; dia++) {
    if (!pedido->dia[dia])
      continue;

    int data = data_semana(pedido->data_base, dia);
    for (int i = 0; i < g_n_reservas && quantidade < capacidade; i++) {
      const ReservaVista *reserva = &g_reservas[i];
      if (!dados_reserva_ocorre_em(reserva, data))
        continue;
      if (!reserva_tem_professor(reserva, professor))
        continue;
      if (pedido->somente_aulas && strcmp(reserva->tipo, "Aula") != 0)
        continue;

      AulaPDF *aula = &aulas[quantidade++];
      memset(aula, 0, sizeof *aula);
      aula->dia = dia;
      aula->ini = reserva->ini;
      aula->fim = reserva->fim;
      g_strlcpy(aula->disciplina, reserva->atividade, sizeof aula->disciplina);
      g_strlcpy(aula->professor, professor, sizeof aula->professor);
      g_strlcpy(aula->sala, reserva->sala, sizeof aula->sala);
    }
  }

  return quantidade;
}

static char *periodo_semana(const ImpressaoPedido *pedido) {
  char inicio[16];
  char fim[16];
  dados_data_texto(data_semana(pedido->data_base, 0), inicio, sizeof inicio);
  dados_data_texto(data_semana(pedido->data_base, 6), fim, sizeof fim);
  return g_strdup_printf("Semana de %s a %s", inicio, fim);
}

static void ao_selecionar_arquivo(GtkNativeDialog *dialog, int resposta,
                                  gpointer dados) {
  ImpressaoPendente *pendente = dados;

  if (resposta == GTK_RESPONSE_ACCEPT) {
    GFile *arquivo = gtk_file_chooser_get_file(GTK_FILE_CHOOSER(dialog));
    char *caminho = arquivo ? g_file_get_path(arquivo) : NULL;

    if (!caminho) {
      interface_mensagem(pendente->estado,
                         "Não foi possível obter o caminho do arquivo.", TRUE);
    } else {
      char *destino = caminho_com_extensao(caminho);
      char *periodo = periodo_semana(&pendente->pedido);
      int gerados = 0;

      if (pendente->pedido.tipo == IMP_AMBIENTES) {
        AulaPDF aulas[IMP_MAX_AULAS];
        int quantidade = montar_aulas(&pendente->pedido, aulas, IMP_MAX_AULAS);
        int resultado =
            pdf_quadro_por_dia(aulas, quantidade, periodo, NULL, destino);
        if (resultado == PDF_OK)
          gerados = 1;
        else if (resultado == PDF_SEM_AULAS) {
          interface_mensagem(pendente->estado,
                             "Não há reservas para os filtros selecionados.",
                             TRUE);
        } else {
          interface_mensagem(pendente->estado,
                             "Não foi possível criar o arquivo PDF.", TRUE);
        }
      } else {
        size_t diretorio_tamanho = strlen(destino) + 1;
        char *diretorio = g_strdup(destino);
        char *barra = strrchr(diretorio, G_DIR_SEPARATOR);
        if (barra)
          *barra = '\0';
        else
          g_strlcpy(diretorio, ".", diretorio_tamanho);

        for (int i = 0; i < pendente->pedido.n_professores; i++) {
          AulaPDF aulas[IMP_MAX_AULAS];
          int quantidade = montar_aulas_professor(
              &pendente->pedido, pendente->pedido.professores[i], aulas,
              IMP_MAX_AULAS);
          if (quantidade == 0)
            continue;

          char nome_seguro_prof[80];
          nome_seguro(pendente->pedido.professores[i], nome_seguro_prof,
                      sizeof nome_seguro_prof);
          char nome_base[128];
          const char *nome_extensao = strrchr(destino, G_DIR_SEPARATOR);
          nome_extensao = nome_extensao ? nome_extensao + 1 : destino;
          size_t base_tamanho = strlen(nome_extensao) >= 4
                                    ? strlen(nome_extensao) - 4
                                    : strlen(nome_extensao);
          g_strlcpy(nome_base, nome_extensao,
                    base_tamanho + 1 < sizeof nome_base ? base_tamanho + 1
                                                        : sizeof nome_base);

          char *arquivo_prof =
              g_strdup_printf("%s%c%s-%s.pdf", diretorio, G_DIR_SEPARATOR,
                              nome_base, nome_seguro_prof);
          int resultado = pdf_horario_professor(aulas, quantidade,
                                                pendente->pedido.professores[i],
                                                periodo, NULL, arquivo_prof);
          if (resultado == PDF_OK)
            gerados++;
          g_free(arquivo_prof);
        }
        g_free(diretorio);

        if (gerados == 0) {
          interface_mensagem(pendente->estado,
                             "Não há aulas para os professores selecionados.",
                             TRUE);
        }
      }

      if (gerados > 0) {
        char mensagem[256];
        if (pendente->pedido.tipo == IMP_PROFESSORES && gerados > 1)
          g_snprintf(mensagem, sizeof mensagem,
                     "%d arquivos PDF gerados na pasta selecionada.", gerados);
        else
          g_snprintf(mensagem, sizeof mensagem, "Arquivo PDF gerado: %s",
                     destino);
        interface_mensagem(pendente->estado, mensagem, FALSE);
      }

      g_free(periodo);
      g_free(destino);
      g_free(caminho);
    }
    if (arquivo)
      g_object_unref(arquivo);
  }

  gtk_native_dialog_destroy(GTK_NATIVE_DIALOG(dialog));
  g_object_unref(dialog);
  g_free(pendente);
}

int impressao_gerar(Estado *e, const ImpressaoPedido *p) {
  if (!p)
    return -1;
  int dias = 0;
  for (int i = 0; i < 7; i++)
    dias += p->dia[i] ? 1 : 0;

  if (p->tipo == IMP_AMBIENTES) {
    acao_log("imprimir_ambientes semana:%d dias:%d sala:%s", p->data_base, dias,
             p->sala[0] ? p->sala : "(todas)");
  } else {
    acao_log("imprimir_professores semana:%d profs:%d", p->data_base,
             p->n_professores);
  }

  ImpressaoPendente *pendente = g_new0(ImpressaoPendente, 1);
  pendente->estado = e;
  pendente->pedido = *p;

  char nome[96];
  if (p->tipo == IMP_PROFESSORES)
    g_snprintf(nome, sizeof nome, "horarios-semana-%04d-%02d-%02d.pdf",
               p->data_base / 10000, p->data_base / 100 % 100,
               p->data_base % 100);
  else
    g_snprintf(nome, sizeof nome, "grade-ambientes-%04d-%02d-%02d.pdf",
               p->data_base / 10000, p->data_base / 100 % 100,
               p->data_base % 100);

  GtkFileChooserNative *seletor = gtk_file_chooser_native_new(
      "Salvar grade em PDF", e && e->janela ? GTK_WINDOW(e->janela) : NULL,
      GTK_FILE_CHOOSER_ACTION_SAVE, "Salvar", "Cancelar");
  gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(seletor), nome);

  GtkFileFilter *filtro = gtk_file_filter_new();
  gtk_file_filter_set_name(filtro, "Arquivos PDF");
  gtk_file_filter_add_pattern(filtro, "*.pdf");
  gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(seletor), filtro);
  g_object_unref(filtro);

  g_signal_connect(seletor, "response", G_CALLBACK(ao_selecionar_arquivo),
                   pendente);
  gtk_native_dialog_show(GTK_NATIVE_DIALOG(seletor));
  return 0;
}