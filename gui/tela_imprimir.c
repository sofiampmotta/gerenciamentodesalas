#include "icones.h"
#include "impressao.h"
#include <string.h>

static const char *DIAS_NOME[7] = {
    "Segunda-feira", "Terça-feira", "Quarta-feira", "Quinta-feira",
    "Sexta-feira",   "Sábado",      "Domingo"};
static const char *DIAS_ABREV[7] = {"Seg", "Ter", "Qua", "Qui",
                                    "Sex", "Sáb", "Dom"};

typedef struct {
  Estado *e;
  GtkWidget *notebook;
  GtkWidget *semana; /* seletor de data */
  GtkWidget *chk_dia[7];
  GtkWidget *chk_todos;
  GtkWidget *sala; /* dropdown */
  GtkWidget *chk_aulas;
  GtkWidget *busca;      /* entry de professor */
  GtkWidget *sugestoes;  /* GtkListBox */
  GtkWidget *chips;      /* GtkFlowBox */
  GtkWidget *preview;    /* GtkBox */
  GPtrArray *todos_prof; /* char* */
  GPtrArray *sel_prof;   /* char* */
  gboolean ajustando;
  gboolean encerrando;
  guint atualizacao_pendente;
} TelaImp;

static void estilo_imprimir(void) {
  static gboolean feito = FALSE;
  if (feito)
    return;
  feito = TRUE;
  GtkCssProvider *p = gtk_css_provider_new();
  gtk_css_provider_load_from_string(
      p,
      "window .prev-papel { background: #ffffff; border: 1px solid #dce2ea; "
      "border-radius: 6px; padding: 22px 26px; }"
      "window .prev-papel label { color: #111827; }"
      "window .prev-papel.prev-escuro { background: #162033; border-color: "
      "#263449; }"
      "window .prev-papel.prev-escuro label { color: #f1f5f9; }"
      "window .prev-papel.prev-escuro label.secao { color: #f1f5f9; }"
      "window .prev-papel.prev-escuro label.negrito { color: #f1f5f9; }"
      "window .prev-papel.prev-escuro label.subtitulo { color: #94a3b8; }"
      "window .prev-papel.prev-escuro label.prev-marca { color: #fb7185; }"
      "window .prev-papel.prev-escuro label.prev-rodape { color: #94a3b8; }"
      "window .prev-papel.prev-escuro .prev-linha { border-bottom-color: "
      "#263449; }"
      "window .prev-marca { font-weight: 800; letter-spacing: 1px; color: "
      "#9f1d24; }"
      "window .prev-dia { font-weight: 800; font-size: 16px; padding-top: "
      "12px; }"
      "window .prev-linha { border-bottom: 1px solid #edf1f5; padding: 5px "
      "0; }"
      "window .prev-hora { font-weight: 700; }"
      "window .prev-rodape { font-size: 12.5px; color: #64748b; }"
      "window .chip { border-radius: 99px; padding: 3px 12px; }"
      "notebook > header > tabs > tab { background: alpha(currentColor, 0.06); "
      "border: 2px solid alpha(currentColor, 0.18); border-radius: 10px; "
      "padding: 10px 16px; margin: 4px 6px 4px 0; }"
      "notebook > header > tabs > tab:checked { border-color: #e11d48; "
      "background: alpha(#e11d48, 0.16); }"
      "notebook > header > tabs > tab label { font-weight: 600; color: "
      "inherit; }"
      "notebook > header > tabs { border-bottom: none; }"
      "window .botao-imprimir-grande { padding: 11px 32px; border-radius: "
      "999px; font-size: 14px; font-weight: 700; min-width: 180px; }");
  gtk_style_context_add_provider_for_display(gdk_display_get_default(),
                                             GTK_STYLE_PROVIDER(p),
                                             GTK_STYLE_PROVIDER_PRIORITY_USER + 2);
  g_object_unref(p);
}

/* ---------- utilitários ---------- */

static void limpar(GtkWidget *box) {
  GtkWidget *f;
  while ((f = gtk_widget_get_first_child(box)))
    gtk_box_remove(GTK_BOX(box), f);
}

static GtkWidget *rotulo(const char *txt, const char *classe) {
  GtkWidget *l = gtk_label_new(txt);
  gtk_label_set_xalign(GTK_LABEL(l), 0);
  gtk_label_set_wrap(GTK_LABEL(l), TRUE);
  if (classe)
    gtk_widget_add_css_class(l, classe);
  return l;
}

/* AAAAMMDD da segunda-feira da semana de `base` + i dias */
static int data_semana(int base, int i) {
  GDate *g = g_date_new_dmy(base % 100, (base / 100) % 100, base / 10000);
  int atras = (int)g_date_get_weekday(g) - 1; /* seg=1 */
  g_date_subtract_days(g, atras);
  g_date_add_days(g, i);
  int r = g_date_get_year(g) * 10000 + g_date_get_month(g) * 100 +
          g_date_get_day(g);
  g_date_free(g);
  return r;
}

static void data_fmt(int d, char *buf, size_t n) {
  g_snprintf(buf, n, "%02d/%02d/%04d", d % 100, (d / 100) % 100, d / 10000);
}

static void limpar_nome(const char *src, char *dst, size_t n) {
  g_strlcpy(dst, src, n);
  g_strstrip(dst);
  size_t l = strlen(dst);
  while (l > 0 && dst[l - 1] == '*')
    dst[--l] = '\0';
  g_strstrip(dst);
}

static gboolean reserva_tem_prof(const ReservaVista *r, const char *nome) {
  gchar **partes = g_strsplit(r->responsavel, ";", -1);
  gboolean achou = FALSE;
  for (int i = 0; partes[i] && !achou; i++) {
    char n[80];
    limpar_nome(partes[i], n, sizeof n);
    achou = (strcmp(n, nome) == 0);
  }
  g_strfreev(partes);
  return achou;
}

static void montar_lista_prof(TelaImp *t) {
  g_ptr_array_set_size(t->todos_prof, 0);
  for (int i = 0; i < g_n_reservas; i++) {
    gchar **partes = g_strsplit(g_reservas[i].responsavel, ";", -1);
    for (int k = 0; partes[k]; k++) {
      char n[80];
      limpar_nome(partes[k], n, sizeof n);
      if (!n[0])
        continue;
      gboolean existe = FALSE;
      for (guint j = 0; j < t->todos_prof->len; j++)
        if (strcmp(g_ptr_array_index(t->todos_prof, j), n) == 0) {
          existe = TRUE;
          break;
        }
      if (!existe)
        g_ptr_array_add(t->todos_prof, g_strdup(n));
    }
    g_strfreev(partes);
  }
  g_ptr_array_sort_values(t->todos_prof, (GCompareFunc)g_utf8_collate);
}

/* ---------- pré-visualização ---------- */

static int cmp_res(gconstpointer a, gconstpointer b, gpointer u) {
  (void)u;
  const ReservaVista *x = &g_reservas[*(const int *)a];
  const ReservaVista *y = &g_reservas[*(const int *)b];
  if (x->ini != y->ini)
    return x->ini - y->ini;
  return g_utf8_collate(x->atividade, y->atividade);
}

static const char *sala_filtrada(TelaImp *t) {
  guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(t->sala));
  if (sel == 0 || (int)sel > g_n_salas)
    return NULL;
  return g_salas[sel - 1].nome;
}

static gboolean modo_prof(TelaImp *t) {
  return gtk_notebook_get_current_page(GTK_NOTEBOOK(t->notebook)) == 1;
}

static void atualizar_preview(TelaImp *t) {
  if (t->ajustando)
    return;
  limpar(t->preview);
  int base = seletor_data_get(t->semana);
  gboolean prof = modo_prof(t);
  const char *so_sala = prof ? NULL : sala_filtrada(t);
  gboolean so_aulas =
      gtk_check_button_get_active(GTK_CHECK_BUTTON(t->chk_aulas)) && !prof;

  GtkWidget *papel = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
  gtk_widget_add_css_class(papel, "prev-papel");
  gboolean escuro = FALSE;
  g_object_get(gtk_settings_get_default(), "gtk-application-prefer-dark-theme",
               &escuro, NULL);
  if (escuro)
    gtk_widget_add_css_class(papel, "prev-escuro");
  gtk_box_append(GTK_BOX(papel), rotulo("POLI · UPE", "prev-marca"));
  gtk_box_append(GTK_BOX(papel),
                 rotulo("Escola Politécnica de Pernambuco · DATP", NULL));

  char ini[16], fim[16], titulo[200], periodo[64];
  data_fmt(data_semana(base, 0), ini, sizeof ini);
  data_fmt(data_semana(base, 6), fim, sizeof fim);
  g_snprintf(periodo, sizeof periodo, "Semana de %s a %s", ini, fim);

  if (prof) {
    g_snprintf(titulo, sizeof titulo, "Horário do professor · %s", periodo);
    gtk_box_append(GTK_BOX(papel), rotulo(titulo, "secao"));
    if (t->sel_prof->len == 0)
      gtk_box_append(GTK_BOX(papel),
                     rotulo("Selecione um ou mais professores.", "subtitulo"));
  } else {
    g_snprintf(titulo, sizeof titulo, "Grade de ambientes · %s · %s", periodo,
               so_sala ? so_sala : "Todas as salas");
    gtk_box_append(GTK_BOX(papel), rotulo(titulo, "secao"));
  }

  int blocos = prof ? (int)t->sel_prof->len : 1;
  gboolean algum = FALSE;
  for (int b = 0; b < blocos; b++) {
    const char *nome = prof ? g_ptr_array_index(t->sel_prof, b) : NULL;
    if (prof)
      gtk_box_append(GTK_BOX(papel), rotulo(nome, "prev-dia"));

    for (int d = 0; d < 7; d++) {
      if (!gtk_check_button_get_active(GTK_CHECK_BUTTON(t->chk_dia[d])))
        continue;
      int data = data_semana(base, d);
      GArray *ix = g_array_new(FALSE, FALSE, sizeof(int));
      for (int i = 0; i < g_n_reservas; i++) {
        const ReservaVista *r = &g_reservas[i];
        if (!dados_reserva_ocorre_em(r, data))
          continue;
        if (so_sala && strcmp(r->sala, so_sala) != 0)
          continue;
        if (so_aulas && strcmp(r->tipo, "Aula") != 0)
          continue;
        if (prof && !reserva_tem_prof(r, nome))
          continue;
        g_array_append_val(ix, i);
      }
      if (ix->len == 0) {
        g_array_unref(ix);
        continue;
      }
      algum = TRUE;
      g_array_sort_with_data(ix, cmp_res, NULL);

      char df[16], cab[96];
      data_fmt(data, df, sizeof df);
      g_snprintf(cab, sizeof cab, "%s · %s", DIAS_NOME[d], df);
      gtk_box_append(GTK_BOX(papel),
                     rotulo(cab, prof ? "negrito" : "prev-dia"));

      guint limite = ix->len > 40 ? 40 : ix->len;
      for (guint k = 0; k < limite; k++) {
        const ReservaVista *r = &g_reservas[g_array_index(ix, int, k)];
        char h1[8], h2[8], hora[40], resto[300];
        dados_hora_texto(r->ini, h1, sizeof h1);
        dados_hora_texto(r->fim, h2, sizeof h2);
        g_snprintf(hora, sizeof hora, "HORÁRIO %s – %s", h1, h2);
        if (prof)
          g_snprintf(resto, sizeof resto, "%s  ·  %s", r->atividade, r->sala);
        else
          g_snprintf(resto, sizeof resto, "%s  ·  %s  ·  %s", r->atividade,
                     r->responsavel, r->sala);
        GtkWidget *linha = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
        gtk_widget_add_css_class(linha, "prev-linha");
        GtkWidget *lh = rotulo(hora, "prev-hora");
        gtk_widget_set_size_request(lh, 170, -1);
        GtkWidget *lr = rotulo(resto, NULL);
        gtk_widget_set_hexpand(lr, TRUE);
        gtk_box_append(GTK_BOX(linha), lh);
        gtk_box_append(GTK_BOX(linha), lr);
        gtk_box_append(GTK_BOX(papel), linha);
      }
      if (ix->len > limite) {
        char mais[48];
        g_snprintf(mais, sizeof mais, "… e mais %u aulas neste dia",
                   ix->len - limite);
        gtk_box_append(GTK_BOX(papel), rotulo(mais, "subtitulo"));
      }
      g_array_unref(ix);
    }
  }
  if (!algum && (!prof || t->sel_prof->len > 0))
    gtk_box_append(
        GTK_BOX(papel),
        rotulo("Nenhuma aula encontrada para esta seleção.", "subtitulo"));

  GDateTime *agora = g_date_time_new_now_local();
  char *quando = g_date_time_format(agora, "Gerado em %d/%m/%Y às %H:%M");
  gtk_box_append(GTK_BOX(papel), rotulo(quando, "prev-rodape"));
  g_free(quando);
  g_date_time_unref(agora);

  gtk_box_append(GTK_BOX(t->preview), papel);
}

/* ---------- sinais genéricos ---------- */

static void ao_mudar_generico(gpointer dados) {
  atualizar_preview((TelaImp *)dados);
}
static void atualizar_preview_adiado(gpointer dados) {
  TelaImp *t = (TelaImp *)dados;
  t->atualizacao_pendente = 0;
  if (!t->encerrando)
    atualizar_preview(t);
}
static void ao_toggle_generico(GtkCheckButton *c, gpointer d) {
  (void)c;
  atualizar_preview((TelaImp *)d);
}
static void ao_dropdown(GObject *o, GParamSpec *p, gpointer d) {
  (void)o;
  (void)p;
  atualizar_preview((TelaImp *)d);
}
static void ao_aba(GtkNotebook *n, GtkWidget *pg, guint i, gpointer d) {
  (void)n;
  (void)pg;
  (void)i;
  TelaImp *t = (TelaImp *)d;
  if (!t->encerrando && t->atualizacao_pendente == 0)
    t->atualizacao_pendente =
        g_idle_add_once(atualizar_preview_adiado, t);
}

static gboolean ao_fechar_janela(GtkWindow *janela, gpointer dados) {
  (void)janela;
  TelaImp *t = (TelaImp *)dados;
  t->encerrando = TRUE;
  if (t->atualizacao_pendente != 0) {
    g_source_remove(t->atualizacao_pendente);
    t->atualizacao_pendente = 0;
  }
  return FALSE;
}

static void ao_todos(GtkCheckButton *c, gpointer d) {
  TelaImp *t = (TelaImp *)d;
  if (t->ajustando)
    return;
  t->ajustando = TRUE;
  gboolean v = gtk_check_button_get_active(c);
  for (int i = 0; i < 7; i++)
    gtk_check_button_set_active(GTK_CHECK_BUTTON(t->chk_dia[i]), v);
  t->ajustando = FALSE;
  atualizar_preview(t);
}

static void ao_dia_marcado(GtkCheckButton *c, gpointer d) {
  TelaImp *t = (TelaImp *)d;
  (void)c;
  if (t->ajustando)
    return;
  gboolean todos = TRUE;
  for (int i = 0; i < 7; i++)
    if (!gtk_check_button_get_active(GTK_CHECK_BUTTON(t->chk_dia[i])))
      todos = FALSE;
  t->ajustando = TRUE;
  gtk_check_button_set_active(GTK_CHECK_BUTTON(t->chk_todos), todos);
  t->ajustando = FALSE;
  atualizar_preview(t);
}

/* ---------- professores: sugestões e chips ---------- */

static void reconstruir_chips(TelaImp *t);

static void ao_remover_chip(GtkButton *b, gpointer d) {
  TelaImp *t = (TelaImp *)d;
  const char *nome = g_object_get_data(G_OBJECT(b), "nome");
  for (guint i = 0; i < t->sel_prof->len; i++)
    if (strcmp(g_ptr_array_index(t->sel_prof, i), nome) == 0) {
      g_ptr_array_remove_index(t->sel_prof, i);
      break;
    }
  reconstruir_chips(t);
  atualizar_preview(t);
}

static void reconstruir_chips(TelaImp *t) {
  GtkWidget *f;
  while ((f = gtk_widget_get_first_child(t->chips)))
    gtk_flow_box_remove(GTK_FLOW_BOX(t->chips), f);
  for (guint i = 0; i < t->sel_prof->len; i++) {
    char *nome = g_ptr_array_index(t->sel_prof, i);
    char txt[120];
    g_snprintf(txt, sizeof txt, "%s  ✕", nome);
    GtkWidget *b = gtk_button_new_with_label(txt);
    gtk_widget_add_css_class(b, "secundario");
    gtk_widget_add_css_class(b, "chip");
    g_object_set_data_full(G_OBJECT(b), "nome", g_strdup(nome), g_free);
    g_signal_connect(b, "clicked", G_CALLBACK(ao_remover_chip), t);
    gtk_flow_box_append(GTK_FLOW_BOX(t->chips), b);
  }
}

static void ao_escolher_prof(GtkListBox *lb, GtkListBoxRow *row, gpointer d) {
  (void)lb;
  TelaImp *t = (TelaImp *)d;
  const char *nome = g_object_get_data(G_OBJECT(row), "nome");
  if (!nome || t->sel_prof->len >= IMP_MAX_PROF)
    return;
  for (guint i = 0; i < t->sel_prof->len; i++)
    if (strcmp(g_ptr_array_index(t->sel_prof, i), nome) == 0)
      return;
  g_ptr_array_add(t->sel_prof, g_strdup(nome));
  reconstruir_chips(t);
  gtk_editable_set_text(GTK_EDITABLE(t->busca), "");
  atualizar_preview(t);
}

static void ao_digitar(GtkEditable *ed, gpointer d) {
  TelaImp *t = (TelaImp *)d;
  GtkWidget *f;
  while ((f = gtk_widget_get_first_child(t->sugestoes)))
    gtk_list_box_remove(GTK_LIST_BOX(t->sugestoes), f);

  const char *txt = gtk_editable_get_text(ed);
  if (!txt || !txt[0]) {
    gtk_widget_set_visible(t->sugestoes, FALSE);
    return;
  }
  char *q = g_utf8_casefold(txt, -1);
  int mostrados = 0;
  for (guint i = 0; i < t->todos_prof->len && mostrados < 8; i++) {
    const char *nome = g_ptr_array_index(t->todos_prof, i);
    char *c = g_utf8_casefold(nome, -1);
    if (strstr(c, q)) {
      GtkWidget *row = gtk_list_box_row_new();
      gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), rotulo(nome, NULL));
      g_object_set_data_full(G_OBJECT(row), "nome", g_strdup(nome), g_free);
      gtk_list_box_append(GTK_LIST_BOX(t->sugestoes), row);
      mostrados++;
    }
    g_free(c);
  }
  g_free(q);
  gtk_widget_set_visible(t->sugestoes, mostrados > 0);
}

/* ---------- gerar ---------- */

/* o que o botao faz: ver o PDF, imprimir direto ou salvar o PDF */
enum { ACAO_VISUALIZAR, ACAO_IMPRIMIR, ACAO_SALVAR };

static void executar(TelaImp *t, int acao) {
  ImpressaoPedido p;
  memset(&p, 0, sizeof p);
  p.tipo = modo_prof(t) ? IMP_PROFESSORES : IMP_AMBIENTES;
  p.data_base = seletor_data_get(t->semana);
  for (int i = 0; i < 7; i++)
    p.dia[i] =
        gtk_check_button_get_active(GTK_CHECK_BUTTON(t->chk_dia[i])) ? 1 : 0;
  const char *s = sala_filtrada(t);
  if (s)
    g_strlcpy(p.sala, s, sizeof p.sala);
  p.somente_aulas =
      gtk_check_button_get_active(GTK_CHECK_BUTTON(t->chk_aulas)) ? 1 : 0;
  for (guint i = 0; i < t->sel_prof->len && i < IMP_MAX_PROF; i++)
    g_strlcpy(p.professores[p.n_professores++],
              g_ptr_array_index(t->sel_prof, i), 80);

  if (p.tipo == IMP_PROFESSORES && p.n_professores == 0) {
    interface_mensagem(t->e, "Selecione pelo menos um professor.", TRUE);
    return;
  }
  int dias = 0;
  for (int i = 0; i < 7; i++)
    dias += p.dia[i];
  if (p.tipo == IMP_AMBIENTES && dias == 0) {
    interface_mensagem(t->e, "Marque pelo menos um dia da semana.", TRUE);
    return;
  }
  if (acao == ACAO_IMPRIMIR)
    impressao_imprimir(t->e, &p);
  else if (acao == ACAO_SALVAR)
    impressao_salvar(t->e, &p);
  else
    impressao_gerar(t->e, &p);
}

/* botão vermelho grande: ícone branco + texto */
static GtkWidget *botao_grande(const char *icone, const char *texto) {
  GtkWidget *caixa = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
  gtk_widget_set_halign(caixa, GTK_ALIGN_CENTER);
  gtk_box_append(GTK_BOX(caixa), icone_menu_criar(icone));
  gtk_box_append(GTK_BOX(caixa), gtk_label_new(texto));
  GtkWidget *b = gtk_button_new();
  gtk_button_set_child(GTK_BUTTON(b), caixa);
  gtk_widget_add_css_class(b, "primario");
  gtk_widget_add_css_class(b, "botao-imprimir-grande");
  return b;
}

static void ao_visualizar(GtkButton *b, gpointer d) {
  (void)b;
  executar((TelaImp *)d, ACAO_VISUALIZAR);
}

static void ao_salvar(GtkButton *b, gpointer d) {
  (void)b;
  executar((TelaImp *)d, ACAO_SALVAR);
}

static void ao_imprimir(GtkButton *b, gpointer d) {
  (void)b;
  executar((TelaImp *)d, ACAO_IMPRIMIR);
}

static void ao_mostrar(GtkWidget *w, gpointer d) {
  (void)w;
  TelaImp *t = (TelaImp *)d;
  montar_lista_prof(t);
  /* recarrega as salas no dropdown */
  GtkStringList *lista = gtk_string_list_new(NULL);
  gtk_string_list_append(lista, "Todas as salas");
  for (int i = 0; i < g_n_salas; i++)
    gtk_string_list_append(lista, g_salas[i].nome);
  t->ajustando = TRUE;
  gtk_drop_down_set_model(GTK_DROP_DOWN(t->sala), G_LIST_MODEL(lista));
  gtk_drop_down_set_selected(GTK_DROP_DOWN(t->sala), 0);
  t->ajustando = FALSE;
  g_object_unref(lista);
  atualizar_preview(t);
}

static GtkWidget *aba_rotulo(const char *icone, const char *texto) {
  GtkWidget *caixa = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  GtkWidget *img = gtk_image_new_from_icon_name(icone);
  gtk_image_set_pixel_size(GTK_IMAGE(img), 18);
  GtkWidget *lbl = gtk_label_new(texto);
  gtk_box_append(GTK_BOX(caixa), img);
  gtk_box_append(GTK_BOX(caixa), lbl);
  return caixa;
}

/* ---------- construção ---------- */

static GtkWidget *coluna(const char *titulo, GtkWidget *campo) {
  GtkWidget *c = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
  GtkWidget *l = rotulo(titulo, "subtitulo");
  gtk_box_append(GTK_BOX(c), l);
  gtk_box_append(GTK_BOX(c), campo);
  return c;
}

static GtkWidget *cartao(void) {
  GtkWidget *c = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
  gtk_widget_add_css_class(c, "card-visao");
  return c;
}

GtkWidget *tela_imprimir_criar(Estado *e) {
  TelaImp *t = g_new0(TelaImp, 1);
  t->e = e;
  t->todos_prof = g_ptr_array_new_with_free_func(g_free);
  t->sel_prof = g_ptr_array_new_with_free_func(g_free);
  t->ajustando = TRUE; /* evita pré-visualizar durante a montagem */
  g_signal_connect(e->janela, "close-request",
                   G_CALLBACK(ao_fechar_janela), t);
  estilo_imprimir();

  GtkWidget *pagina = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
  gtk_widget_set_margin_top(pagina, 28);
  gtk_widget_set_margin_bottom(pagina, 24);
  gtk_widget_set_margin_start(pagina, 32);
  gtk_widget_set_margin_end(pagina, 32);

  /* topo */
  GtkWidget *topo = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
  GtkWidget *textos = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
  gtk_widget_set_hexpand(textos, TRUE);
  gtk_box_append(GTK_BOX(textos), rotulo("Imprimir grades", "titulo"));
  gtk_box_append(GTK_BOX(textos),
                 rotulo("Gere as grades semanais de ambientes ou o horário de "
                        "professores para impressão.",
                        "subtitulo"));
  gtk_box_append(GTK_BOX(topo), textos);
  gtk_box_append(GTK_BOX(pagina), topo);

  /* semana (comum às duas abas) */
  t->semana = seletor_data_criar(dados_data_hoje(), ao_mudar_generico, t);
  GtkWidget *linha_sem = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 18);
  gtk_widget_add_css_class(linha_sem, "card-visao");
  gtk_box_append(GTK_BOX(linha_sem), coluna("Semana", t->semana));

  /* dias */
  GtkWidget *dias = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
  t->chk_todos = gtk_check_button_new_with_label("Todos");
  gtk_check_button_set_active(GTK_CHECK_BUTTON(t->chk_todos), FALSE);
  g_signal_connect(t->chk_todos, "toggled", G_CALLBACK(ao_todos), t);
  gtk_box_append(GTK_BOX(dias), t->chk_todos);
  for (int i = 0; i < 7; i++) {
    t->chk_dia[i] = gtk_check_button_new_with_label(DIAS_ABREV[i]);
    gtk_check_button_set_active(GTK_CHECK_BUTTON(t->chk_dia[i]), i < 5);
    g_signal_connect(t->chk_dia[i], "toggled", G_CALLBACK(ao_dia_marcado), t);
    gtk_box_append(GTK_BOX(dias), t->chk_dia[i]);
  }
  gtk_box_append(GTK_BOX(linha_sem), coluna("Dias da semana", dias));
  gtk_box_append(GTK_BOX(pagina), linha_sem);

  /* aba 1: ambientes */
  GtkWidget *p1 = cartao();
  const char *so_todas[] = {"Todas as salas", NULL};
  t->sala = gtk_drop_down_new_from_strings(so_todas);
  gtk_drop_down_set_enable_search(GTK_DROP_DOWN(t->sala), TRUE);
  g_signal_connect(t->sala, "notify::selected", G_CALLBACK(ao_dropdown), t);
  t->chk_aulas = gtk_check_button_new_with_label("Somente aulas");
  gtk_check_button_set_active(GTK_CHECK_BUTTON(t->chk_aulas), TRUE);
  g_signal_connect(t->chk_aulas, "toggled", G_CALLBACK(ao_toggle_generico), t);
  GtkWidget *l1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 18);
  gtk_widget_set_hexpand(t->sala, TRUE);
  gtk_box_append(GTK_BOX(l1), coluna("Sala/ambiente", t->sala));
  gtk_box_append(GTK_BOX(l1), t->chk_aulas);
  gtk_widget_set_valign(t->chk_aulas, GTK_ALIGN_END);
  gtk_box_append(GTK_BOX(p1), l1);

  /* aba 2: professores */
  GtkWidget *p2 = cartao();
  t->busca = gtk_search_entry_new();
  gtk_widget_set_hexpand(t->busca, TRUE);
  g_signal_connect(t->busca, "search-changed", G_CALLBACK(ao_digitar), t);
  t->sugestoes = gtk_list_box_new();
  gtk_list_box_set_selection_mode(GTK_LIST_BOX(t->sugestoes),
                                  GTK_SELECTION_NONE);
  gtk_widget_add_css_class(t->sugestoes, "tab-reservas");
  gtk_widget_set_visible(t->sugestoes, FALSE);
  g_signal_connect(t->sugestoes, "row-activated", G_CALLBACK(ao_escolher_prof),
                   t);
  t->chips = gtk_flow_box_new();
  gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(t->chips), GTK_SELECTION_NONE);
  gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(t->chips), 6);
  gtk_box_append(GTK_BOX(p2), coluna("Buscar professor", t->busca));
  gtk_box_append(GTK_BOX(p2), t->sugestoes);
  gtk_box_append(GTK_BOX(p2), coluna("Selecionados", t->chips));

  GtkWidget *sep1 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
  gtk_widget_set_margin_top(sep1, 6);
  gtk_widget_set_margin_bottom(sep1, 6);
  gtk_box_append(GTK_BOX(pagina), sep1);

  t->notebook = gtk_notebook_new();
  gtk_notebook_append_page(GTK_NOTEBOOK(t->notebook), p1,
                           aba_rotulo("folder-symbolic", "Grade de ambientes"));
  gtk_notebook_append_page(
      GTK_NOTEBOOK(t->notebook), p2,
      aba_rotulo("avatar-default-symbolic", "Grade de professores"));
  g_signal_connect(t->notebook, "switch-page", G_CALLBACK(ao_aba), t);
  gtk_box_append(GTK_BOX(pagina), t->notebook);

  /* pré-visualização */
  GtkWidget *sep2 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
  gtk_widget_set_margin_top(sep2, 6);
  gtk_widget_set_margin_bottom(sep2, 6);
  gtk_box_append(GTK_BOX(pagina), sep2);

  gtk_box_append(GTK_BOX(pagina), rotulo("Pré-visualização", "secao"));
  t->preview = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
  gtk_box_append(GTK_BOX(pagina), t->preview);

  /* três botões vermelhos grandes, lado a lado, com ícone branco desenhado
   * por código (icones.c): igual em qualquer PC, não depende do tema */
  GtkWidget *botoes = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
  gtk_widget_set_halign(botoes, GTK_ALIGN_CENTER);
  gtk_widget_set_margin_top(botoes, 20);

  GtkWidget *btn_ver = botao_grande("visao", "Visualizar PDF");
  g_signal_connect(btn_ver, "clicked", G_CALLBACK(ao_visualizar), t);
  gtk_box_append(GTK_BOX(botoes), btn_ver);

  GtkWidget *btn_imp = botao_grande("imprimir", "Imprimir direto");
  g_signal_connect(btn_imp, "clicked", G_CALLBACK(ao_imprimir), t);
  gtk_box_append(GTK_BOX(botoes), btn_imp);

  GtkWidget *btn_sal = botao_grande("salvar", "Salvar PDF");
  g_signal_connect(btn_sal, "clicked", G_CALLBACK(ao_salvar), t);
  gtk_box_append(GTK_BOX(botoes), btn_sal);

  gtk_box_append(GTK_BOX(pagina), botoes);

  g_signal_connect(gtk_settings_get_default(),
  "notify::gtk-application-prefer-dark-theme",
  G_CALLBACK(ao_dropdown), t);
  
  g_signal_connect(pagina, "map", G_CALLBACK(ao_mostrar), t);
  t->ajustando = FALSE;

  GtkWidget *rolagem = gtk_scrolled_window_new();
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(rolagem), GTK_POLICY_NEVER,
                                 GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(rolagem), pagina);
  return rolagem;
}