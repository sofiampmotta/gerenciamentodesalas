// impressao.c - liga a tela "Imprimir grades" a janela de impressao do sistema.
//
// Fluxo: tela -> ImpressaoPedido -> grade_aulas (le as reservas) -> pdf_quadro
// (desenha cada pagina) -> uma de duas saidas:
//   impressao_gerar()    gera um PDF temporario e abre no leitor de PDF do
//                        computador (pre-visualizacao; la a pessoa imprime
//                        com Ctrl+P ou salva);
//   impressao_imprimir() abre direto a janela de impressao do sistema.
// Nenhuma reserva e alterada.

#include "impressao.h"
#include "../include/aplicacao.h"
#include "../include/grade_aulas.h"
#include "../include/pdf_quadro.h"
#include <cairo-pdf.h>
#include <glib/gstdio.h>
#include <math.h>
#include <string.h>

/* Logo do cabecalho do PDF (caminho a partir da pasta onde o programa roda,
 * como o logo do menu). Se o arquivo nao existir, o PDF sai sem logo. */
#define LOGO_PDF "gui/assets/logo_origem.png"

typedef struct {
  Estado *e;
  ImpressaoTipo tipo;
  AulaPDF *aulas;
  int n;
  char periodo[96];
  char profs[IMP_MAX_PROF][80]; /* so os que tem aula na semana */
  int paginas_prof[IMP_MAX_PROF];
  int n_prof;
  int total; /* total de paginas do trabalho */
  int avisou;
} Trabalho;

static void liberar_trabalho(gpointer dados) {
  Trabalho *t = (Trabalho *)dados;
  if (!t)
    return;
  grade_liberar(t->aulas);
  g_free(t);
}

static Data data_de_codigo(int d) {
  Data data = {d % 100, (d / 100) % 100, d / 10000};
  return data;
}

static int id_da_sala(const Aplicacao *app, const char *nome) {
  for (size_t i = 0; i < app->quantidadeSalas; i++)
    if (strcmp(app->salas[i].nome, nome) == 0)
      return app->salas[i].id;
  return 0;
}

/* "Semana de 30/11/2026 a 06/12/2026" */
static void texto_periodo(Data qualquer_dia, char *buf, size_t tam) {
  Data seg = grade_segunda_da_semana(qualquer_dia);
  GDate *ini = g_date_new_dmy((GDateDay)seg.dia, (GDateMonth)seg.mes,
                              (GDateYear)seg.ano);
  GDate *fim = g_date_new_dmy((GDateDay)seg.dia, (GDateMonth)seg.mes,
                              (GDateYear)seg.ano);
  g_date_add_days(fim, 6);
  g_snprintf(buf, tam, "Semana de %02d/%02d/%04d a %02d/%02d/%04d",
             g_date_get_day(ini), g_date_get_month(ini), g_date_get_year(ini),
             g_date_get_day(fim), g_date_get_month(fim), g_date_get_year(fim));
  g_date_free(ini);
  g_date_free(fim);
}

/* ---------- desenho das paginas ---------- */

/* Desenha a pagina 'numero' (1..total) do trabalho, no tamanho natural
 * (842 x 595 pontos) */
static void desenhar_trabalho(cairo_t *cr, const Trabalho *t, int numero) {
  if (t->tipo == IMP_AMBIENTES) {
    pdf_quadro_dias_desenhar(cr, t->aulas, t->n, t->periodo, numero, t->total);
    return;
  }
  int antes = 0;
  for (int i = 0; i < t->n_prof; i++) {
    if (numero <= antes + t->paginas_prof[i]) {
      pdf_horario_professor_desenhar(cr, t->aulas, t->n, t->profs[i],
                                     t->periodo, numero - antes,
                                     t->paginas_prof[i]);
      return;
    }
    antes += t->paginas_prof[i];
  }
}

static void ao_desenhar_pagina(GtkPrintOperation *op, GtkPrintContext *ctx,
                               int pagina, gpointer dados) {
  (void)op;
  Trabalho *t = (Trabalho *)dados;
  cairo_t *cr = gtk_print_context_get_cairo_context(ctx);
  double largura_papel = gtk_print_context_get_width(ctx);
  double altura_papel = gtk_print_context_get_height(ctx);
  double l = 0, a = 0;
  pdf_quadro_tamanho_pagina(&l, &a);

  /* ajusta o desenho (842 x 595) ao papel, sem distorcer */
  double escala = fmin(largura_papel / l, altura_papel / a);
  cairo_save(cr);
  cairo_scale(cr, escala, escala);
  desenhar_trabalho(cr, t, pagina + 1); /* o GTK conta a partir de 0 */
  cairo_restore(cr);
}

/* ---------- PDF temporario (pre-visualizacao) ---------- */

static cairo_status_t gravar_no_arquivo(void *f, const unsigned char *dados,
                                        unsigned int tam) {
  return fwrite(dados, 1, tam, (FILE *)f) == tam ? CAIRO_STATUS_SUCCESS
                                                 : CAIRO_STATUS_WRITE_ERROR;
}

/* Grava todas as paginas do trabalho num PDF. Retorna 1 se deu certo. */
static int exportar_pdf(const Trabalho *t, const char *caminho) {
  FILE *f = g_fopen(caminho, "wb"); /* aceita acentos no caminho (UTF-8) */
  if (f == NULL)
    return 0;
  double l = 0, a = 0;
  pdf_quadro_tamanho_pagina(&l, &a);

  cairo_surface_t *s = cairo_pdf_surface_create_for_stream(gravar_no_arquivo, f,
                                                           l, a);
  cairo_t *cr = cairo_create(s);
  for (int pg = 1; pg <= t->total; pg++) {
    cairo_save(cr);
    desenhar_trabalho(cr, t, pg);
    cairo_restore(cr);
    cairo_show_page(cr);
  }
  cairo_status_t st1 = cairo_status(cr);
  cairo_destroy(cr);
  cairo_surface_finish(s);
  cairo_status_t st2 = cairo_surface_status(s);
  cairo_surface_destroy(s);
  int fechou = fclose(f);
  return st1 == CAIRO_STATUS_SUCCESS && st2 == CAIRO_STATUS_SUCCESS &&
         fechou == 0;
}

static void ao_fim_impressao(GtkPrintOperation *op,
                             GtkPrintOperationResult resultado,
                             gpointer dados) {
  Trabalho *t = (Trabalho *)dados;
  if (resultado == GTK_PRINT_OPERATION_RESULT_APPLY) {
    acao_log("impressao_enviada paginas:%d", t->total);
    interface_mensagem(t->e, "Grade enviada para a impressora.", FALSE);
  } else if (resultado == GTK_PRINT_OPERATION_RESULT_ERROR) {
    GError *erro = NULL;
    gtk_print_operation_get_error(op, &erro);
    t->avisou = 1;
    interface_mensagem(t->e,
                       erro && erro->message ? erro->message
                                             : "Erro ao imprimir a grade.",
                       TRUE);
    g_clear_error(&erro);
  }
  /* CANCEL: a pessoa fechou a janela de impressao; nao e erro */
}

/* ---------- ponto de entrada ---------- */

/* Le as reservas e monta o trabalho. Retorna NULL (e ja avisou a pessoa) se
 * nao der para imprimir. */
static Trabalho *montar_trabalho(Estado *e, const ImpressaoPedido *p) {
  if (e == NULL || p == NULL)
    return NULL;

  pdf_quadro_definir_logo(LOGO_PDF);

  Aplicacao *app = aplicacao_padrao();
  if (app == NULL) {
    interface_mensagem(e, "Não foi possível carregar os dados.", TRUE);
    return NULL;
  }

  /* 1) filtro a partir do que a tela escolheu */
  GradeFiltro f = grade_filtro_padrao();
  for (int i = 0; i < 7; i++)
    f.dia[i] = p->dia[i] != 0;

  if (p->tipo == IMP_AMBIENTES) {
    f.apenasAulas = p->somente_aulas != 0;
    if (p->sala[0] != '\0') {
      f.idSala = id_da_sala(app, p->sala);
      if (f.idSala == 0) {
        interface_mensagem(e, "Sala não encontrada. Atualize a tela.", TRUE);
        return NULL;
      }
    }
  } else {
    f.apenasAulas = false;
    f.nProfessores = 0;
    for (int i = 0; i < p->n_professores && i < GRADE_MAX_PROFESSORES; i++)
      g_strlcpy(f.professores[f.nProfessores++], p->professores[i],
                sizeof f.professores[0]);
  }

  /* 2) reservas da semana -> aulas */
  Trabalho *t = g_new0(Trabalho, 1);
  t->e = e;
  t->tipo = p->tipo;
  Data base = data_de_codigo(p->data_base);
  texto_periodo(base, t->periodo, sizeof t->periodo);

  size_t qtd = 0;
  if (!grade_montar_semana(app, base, &f, &t->aulas, &qtd)) {
    liberar_trabalho(t);
    interface_mensagem(e, "Não foi possível montar a grade.", TRUE);
    return NULL;
  }
  t->n = (int)qtd;

  /* 3) quantas paginas? */
  if (p->tipo == IMP_AMBIENTES) {
    t->total = pdf_quadro_dias_paginas(t->aulas, t->n, t->periodo);
  } else {
    for (int i = 0; i < p->n_professores && t->n_prof < IMP_MAX_PROF; i++) {
      int pg = pdf_horario_professor_paginas(t->aulas, t->n, p->professores[i],
                                             t->periodo);
      if (pg <= 0)
        continue; /* professor sem aula nesta semana */
      g_strlcpy(t->profs[t->n_prof], p->professores[i], sizeof t->profs[0]);
      t->paginas_prof[t->n_prof++] = pg;
      t->total += pg;
    }
  }
  if (t->total <= 0) {
    liberar_trabalho(t);
    interface_mensagem(e, "Nenhuma aula encontrada para imprimir com esta "
                          "seleção.",
                       TRUE);
    return NULL;
  }
  return t;
}

/* Abre o PDF no leitor do computador. Tenta primeiro o jeito do GLib; se o
 * sistema nao tiver o programa auxiliar ou um leitor padrao, tenta o comando
 * proprio de cada sistema. Retorna TRUE se algum deu certo. */
static gboolean abrir_pdf(const char *caminho, const char *uri) {
  GError *erro = NULL;
  if (g_app_info_launch_default_for_uri(uri, NULL, &erro))
    return TRUE;
  g_clear_error(&erro);

#ifdef _WIN32
  const char *argv_win[] = {"cmd", "/c", "start", "", caminho, NULL};
  if (g_spawn_async(NULL, (char **)argv_win, NULL,
                    G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD, NULL, NULL,
                    NULL, &erro))
    return TRUE;
  g_clear_error(&erro);
#else
  const char *programas[] = {"xdg-open", "gio", "open", NULL};
  for (int i = 0; programas[i]; i++) {
    char *achado = g_find_program_in_path(programas[i]);
    if (!achado)
      continue;
    g_free(achado);
    const char *argv_gio[] = {"gio", "open", caminho, NULL};
    const char *argv_um[] = {programas[i], caminho, NULL};
    char **argv = strcmp(programas[i], "gio") == 0 ? (char **)argv_gio
                                                   : (char **)argv_um;
    if (g_spawn_async(NULL, argv, NULL,
                      G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL |
                          G_SPAWN_STDERR_TO_DEV_NULL,
                      NULL, NULL, NULL, &erro))
      return TRUE;
    g_clear_error(&erro);
  }
#endif
  return FALSE;
}

/* Opcao A: pre-visualizacao. Gera um PDF temporario e abre no leitor de PDF
 * do computador; de la a pessoa confere, imprime (Ctrl+P) ou salva. */
int impressao_gerar(Estado *e, const ImpressaoPedido *p) {
  Trabalho *t = montar_trabalho(e, p);
  if (t == NULL)
    return 0; /* ja avisou (sem aulas / erro de dados) */

  GDateTime *agora = g_date_time_new_now_local();
  char *quando = g_date_time_format(agora, "%Y%m%d-%H%M%S");
  char *nome = g_strdup_printf("POLI-grade-%s.pdf", quando);
  char *caminho = g_build_filename(g_get_tmp_dir(), nome, NULL);
  g_free(quando);
  g_free(nome);
  g_date_time_unref(agora);

  int resultado = -1;
  if (!exportar_pdf(t, caminho)) {
    interface_mensagem(e, "Não foi possível criar o PDF temporário.", TRUE);
  } else {
    GFile *arquivo = g_file_new_for_path(caminho);
    char *uri = g_file_get_uri(arquivo);
    if (abrir_pdf(caminho, uri)) {
      acao_log("preview_grade %s paginas:%d", caminho, t->total);
      interface_mensagem(e,
                         "Pré-visualização aberta. Para imprimir, use Ctrl+P "
                         "no leitor de PDF.",
                         FALSE);
      resultado = 0;
    } else {
      char msg[600];
      g_snprintf(msg, sizeof msg,
                 "Não foi possível abrir o leitor de PDF. O arquivo foi salvo "
                 "em: %s",
                 caminho);
      interface_mensagem(e, msg, TRUE);
    }
    g_free(uri);
    g_object_unref(arquivo);
  }
  g_free(caminho);
  liberar_trabalho(t);
  return resultado;
}

/* Opcao C: salvar o PDF onde a pessoa escolher. */
static void salvar_em(Trabalho *t, const char *escolhido) {
  char *caminho = g_str_has_suffix(escolhido, ".pdf")
                      ? g_strdup(escolhido)
                      : g_strconcat(escolhido, ".pdf", NULL);
  if (exportar_pdf(t, caminho)) {
    acao_log("pdf_salvo %s paginas:%d", caminho, t->total);
    char msg[700];
    g_snprintf(msg, sizeof msg, "PDF salvo em: %s", caminho);
    interface_mensagem(t->e, msg, FALSE);
  } else {
    interface_mensagem(t->e,
                       "Não foi possível salvar o PDF nesse local. Escolha "
                       "outra pasta.",
                       TRUE);
  }
  g_free(caminho);
}

#if GTK_CHECK_VERSION(4, 10, 0)
static void ao_escolher_arquivo(GObject *origem, GAsyncResult *res,
                                gpointer dados) {
  Trabalho *t = (Trabalho *)dados;
  GError *erro = NULL;
  GFile *arq =
      gtk_file_dialog_save_finish(GTK_FILE_DIALOG(origem), res, &erro);
  if (arq != NULL) {
    char *caminho = g_file_get_path(arq);
    if (caminho != NULL)
      salvar_em(t, caminho);
    else
      interface_mensagem(t->e, "Local inválido para salvar o PDF.", TRUE);
    g_free(caminho);
    g_object_unref(arq);
  }
  g_clear_error(&erro); /* cancelar a janela nao e erro */
  liberar_trabalho(t);
}
#else
static void ao_resposta_arquivo(GtkNativeDialog *dlg, int resposta,
                                gpointer dados) {
  Trabalho *t = (Trabalho *)dados;
  if (resposta == GTK_RESPONSE_ACCEPT) {
    GFile *arq = gtk_file_chooser_get_file(GTK_FILE_CHOOSER(dlg));
    if (arq != NULL) {
      char *caminho = g_file_get_path(arq);
      if (caminho != NULL)
        salvar_em(t, caminho);
      g_free(caminho);
      g_object_unref(arq);
    }
  }
  liberar_trabalho(t);
  g_object_unref(dlg);
}
#endif

int impressao_salvar(Estado *e, const ImpressaoPedido *p) {
  Trabalho *t = montar_trabalho(e, p);
  if (t == NULL)
    return 0;

  GDateTime *agora = g_date_time_new_now_local();
  char *quando = g_date_time_format(agora, "%Y%m%d");
  char *nome = g_strdup_printf("POLI-grade-%s.pdf", quando);
  g_free(quando);
  g_date_time_unref(agora);

  const char *docs = g_get_user_special_dir(G_USER_DIRECTORY_DOCUMENTS);
  GtkWindow *janela = e->janela ? GTK_WINDOW(e->janela) : NULL;

#if GTK_CHECK_VERSION(4, 10, 0)
  GtkFileDialog *dlg = gtk_file_dialog_new();
  gtk_file_dialog_set_title(dlg, "Salvar grade em PDF");
  gtk_file_dialog_set_initial_name(dlg, nome);
  if (docs != NULL) {
    GFile *pasta = g_file_new_for_path(docs);
    gtk_file_dialog_set_initial_folder(dlg, pasta);
    g_object_unref(pasta);
  }
  gtk_file_dialog_save(dlg, janela, NULL, ao_escolher_arquivo, t);
  g_object_unref(dlg);
#else
  GtkFileChooserNative *dlg = gtk_file_chooser_native_new(
      "Salvar grade em PDF", janela, GTK_FILE_CHOOSER_ACTION_SAVE, "Salvar",
      "Cancelar");
  gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dlg), nome);
  if (docs != NULL) {
    GFile *pasta = g_file_new_for_path(docs);
    gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dlg), pasta, NULL);
    g_object_unref(pasta);
  }
  g_signal_connect(dlg, "response", G_CALLBACK(ao_resposta_arquivo), t);
  gtk_native_dialog_show(GTK_NATIVE_DIALOG(dlg));
#endif
  g_free(nome);
  return 0;
}

/* Opcao B: abre direto a janela de impressao do sistema (A4 deitado). */
int impressao_imprimir(Estado *e, const ImpressaoPedido *p) {
  Trabalho *t = montar_trabalho(e, p);
  if (t == NULL)
    return 0;

  GtkPrintOperation *op = gtk_print_operation_new();
  GtkPageSetup *config = gtk_page_setup_new();
  GtkPaperSize *papel = gtk_paper_size_new(GTK_PAPER_NAME_A4);
  gtk_page_setup_set_paper_size(config, papel);
  gtk_page_setup_set_orientation(config, GTK_PAGE_ORIENTATION_LANDSCAPE);
  gtk_paper_size_free(papel);
  gtk_print_operation_set_default_page_setup(op, config);
  g_object_unref(config);

  gtk_print_operation_set_use_full_page(op, TRUE);
  gtk_print_operation_set_unit(op, GTK_UNIT_POINTS);
  gtk_print_operation_set_n_pages(op, t->total);
  gtk_print_operation_set_job_name(
      op, p->tipo == IMP_AMBIENTES ? "POLI - Grade de ambientes"
                                   : "POLI - Horario de professores");

  /* o trabalho acompanha a operacao e e liberado junto com ela */
  g_object_set_data_full(G_OBJECT(op), "trabalho", t, liberar_trabalho);
  g_signal_connect(op, "draw-page", G_CALLBACK(ao_desenhar_pagina), t);
  g_signal_connect(op, "done", G_CALLBACK(ao_fim_impressao), t);

  acao_log("imprimir %s semana:%d paginas:%d",
           p->tipo == IMP_AMBIENTES ? "ambientes" : "professores",
           p->data_base, t->total);

  GError *erro = NULL;
  GtkPrintOperationResult r = gtk_print_operation_run(
      op, GTK_PRINT_OPERATION_ACTION_PRINT_DIALOG, GTK_WINDOW(e->janela),
      &erro);
  if (r == GTK_PRINT_OPERATION_RESULT_ERROR && !t->avisou) {
    interface_mensagem(e,
                       erro && erro->message ? erro->message
                                             : "Erro ao abrir a impressão.",
                       TRUE);
  }
  g_clear_error(&erro);
  g_object_unref(op);
  return 0;
}