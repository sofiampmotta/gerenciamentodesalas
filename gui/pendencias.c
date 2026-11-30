#include "../include/aplicacao.h"
#include "interface.h"

static const char *DIAS[] = {"seg", "ter", "qua", "qui", "sex", "sáb", "dom"};

typedef struct {
  Estado *estado;
  GtkWidget *janela;
  GtkWidget *lista;
  GtkWidget *resumo;
} PendenciasTela;

typedef struct {
  PendenciasTela *tela;
  int id;
  GtkWidget *salas;
  GArray *ids_salas;
} ResolverTela;

static void preencher(PendenciasTela *tela);

static const char *motivo_texto(MotivoPendencia motivo) {
  switch (motivo) {
  case PEND_CONFLITO:
    return "Conflito de horário";
  case PEND_SEM_SALA:
    return "Sala não cadastrada";
  case PEND_SALA_VAZIA:
    return "Sala não informada";
  default:
    return "Motivo desconhecido";
  }
}

static GtkWidget *rotulo(const char *texto, const char *classe) {
  GtkWidget *label = gtk_label_new(texto);
  gtk_label_set_xalign(GTK_LABEL(label), 0);
  gtk_label_set_wrap(GTK_LABEL(label), TRUE);
  if (classe)
    gtk_widget_add_css_class(label, classe);
  return label;
}

static void liberar_resolver(gpointer dados) {
  ResolverTela *resolver = dados;
  if (resolver->ids_salas)
    g_array_unref(resolver->ids_salas);
  g_free(resolver);
}

static void ao_fechar_resolver(GtkButton *botao, gpointer dados) {
  (void)botao;
  gtk_window_destroy(GTK_WINDOW(dados));
}

static void ao_salvar_resolver(GtkButton *botao, gpointer dados) {
  (void)botao;
  ResolverTela *resolver = dados;
  guint indice = gtk_drop_down_get_selected(GTK_DROP_DOWN(resolver->salas));
  if (indice >= resolver->ids_salas->len)
    return;

  int id_sala = g_array_index(resolver->ids_salas, int, indice);
  Aplicacao *app = aplicacao_padrao();
  int resultado = aplicacao_resolver_pendencia(app, resolver->id, id_sala);
  if (resultado == 0) {
    interface_mensagem(resolver->tela->estado,
                       "Não foi possível reservar a aula nessa sala.", TRUE);
    return;
  }

  dados_recarregar();
  interface_mensagem(
      resolver->tela->estado,
      resultado < 0
          ? "A reserva foi criada, mas a pendência não pôde ser removida."
          : "Pendência resolvida: a aula foi reservada.",
      resultado < 0);
  preencher(resolver->tela);
  gtk_window_destroy(GTK_WINDOW(
      g_object_get_data(G_OBJECT(resolver->salas), "janela-resolver")));
}

static void abrir_resolver(PendenciasTela *tela, int id) {
  Aplicacao *app = aplicacao_padrao();
  if (!app)
    return;

  const Pendencia *pendencia = NULL;
  for (size_t i = 0; i < app->quantidadePendencias; i++)
    if (app->pendencias[i].id == id) {
      pendencia = &app->pendencias[i];
      break;
    }
  if (!pendencia)
    return;

  GtkStringList *nomes = gtk_string_list_new(NULL);
  ResolverTela *resolver = g_new0(ResolverTela, 1);
  resolver->tela = tela;
  resolver->id = id;
  resolver->ids_salas = g_array_new(FALSE, FALSE, sizeof(int));

  for (size_t i = 0; i < app->quantidadeSalas; i++) {
    Reserva teste = pendencia->reserva;
    teste.idSala = app->salas[i].id;
    if (aplicacao_buscar_conflito_reserva(app, &teste, 0, NULL) != 0)
      continue;
    gtk_string_list_append(nomes, app->salas[i].nome);
    g_array_append_val(resolver->ids_salas, app->salas[i].id);
  }

  GtkWidget *janela = gtk_window_new();
  gtk_window_set_title(GTK_WINDOW(janela), "Resolver pendência");
  gtk_window_set_modal(GTK_WINDOW(janela), TRUE);
  gtk_window_set_transient_for(GTK_WINDOW(janela), GTK_WINDOW(tela->janela));
  gtk_window_set_default_size(GTK_WINDOW(janela), 420, -1);
  g_object_set_data_full(G_OBJECT(janela), "resolver", resolver,
                         liberar_resolver);

  GtkWidget *caixa = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
  gtk_widget_set_margin_top(caixa, 20);
  gtk_widget_set_margin_bottom(caixa, 20);
  gtk_widget_set_margin_start(caixa, 22);
  gtk_widget_set_margin_end(caixa, 22);
  gtk_box_append(GTK_BOX(caixa),
                 rotulo(pendencia->reserva.descricao, "negrito"));
  gtk_box_append(GTK_BOX(caixa), rotulo(pendencia->reserva.responsavel, NULL));

  char horario[96];
  const Reserva *aula = &pendencia->reserva;
  g_snprintf(horario, sizeof horario,
             "%s %02d:%02d–%02d:%02d · de %02d/%02d/%04d até %02d/%02d/%04d",
             DIAS[aula->horario.dia], aula->horario.comeco / 60,
             aula->horario.comeco % 60, aula->horario.fim / 60,
             aula->horario.fim % 60, aula->data.dia, aula->data.mes,
             aula->data.ano, aula->dataFim.dia, aula->dataFim.mes,
             aula->dataFim.ano);
  gtk_box_append(GTK_BOX(caixa), rotulo(horario, "subtitulo"));

  if (resolver->ids_salas->len == 0) {
    gtk_box_append(
        GTK_BOX(caixa),
        rotulo("Nenhuma sala cadastrada está livre nesse horário.", NULL));
  } else {
    resolver->salas = gtk_drop_down_new(G_LIST_MODEL(nomes), NULL);
    g_object_set_data(G_OBJECT(resolver->salas), "janela-resolver", janela);
    gtk_box_append(GTK_BOX(caixa), resolver->salas);
  }

  GtkWidget *botoes = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_widget_set_halign(botoes, GTK_ALIGN_END);
  GtkWidget *cancelar = gtk_button_new_with_label("Fechar");
  g_signal_connect(cancelar, "clicked", G_CALLBACK(ao_fechar_resolver), janela);
  gtk_box_append(GTK_BOX(botoes), cancelar);
  if (resolver->ids_salas->len > 0) {
    GtkWidget *salvar = gtk_button_new_with_label("Reservar nessa sala");
    gtk_widget_add_css_class(salvar, "primario");
    g_signal_connect(salvar, "clicked", G_CALLBACK(ao_salvar_resolver),
                     resolver);
    gtk_box_append(GTK_BOX(botoes), salvar);
  }
  gtk_box_append(GTK_BOX(caixa), botoes);
  gtk_window_set_child(GTK_WINDOW(janela), caixa);
  gtk_window_present(GTK_WINDOW(janela));
}

static void ao_resolver(GtkButton *botao, gpointer dados) {
  int id = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(botao), "id"));
  abrir_resolver(dados, id);
}

static void ao_descartar(GtkButton *botao, gpointer dados) {
  PendenciasTela *tela = dados;
  int id = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(botao), "id"));
  if (!aplicacao_descartar_pendencia(aplicacao_padrao(), id)) {
    interface_mensagem(tela->estado, "Não foi possível descartar a pendência.",
                       TRUE);
    return;
  }
  preencher(tela);
}

static GtkWidget *linha_pendencia(PendenciasTela *tela,
                                  const Pendencia *pendencia) {
  GtkWidget *linha = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
  gtk_widget_set_margin_top(linha, 8);
  gtk_widget_set_margin_bottom(linha, 8);

  GtkWidget *detalhes = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
  gtk_widget_set_hexpand(detalhes, TRUE);
  gtk_box_append(GTK_BOX(detalhes),
                 rotulo(pendencia->reserva.descricao, "negrito"));
  gtk_box_append(GTK_BOX(detalhes),
                 rotulo(pendencia->reserva.responsavel, NULL));
  gtk_box_append(GTK_BOX(detalhes),
                 rotulo(motivo_texto(pendencia->motivo), "subtitulo"));

  char horario[64];
  const Reserva *aula = &pendencia->reserva;
  g_snprintf(horario, sizeof horario, "%s %02d:%02d–%02d:%02d",
             DIAS[aula->horario.dia], aula->horario.comeco / 60,
             aula->horario.comeco % 60, aula->horario.fim / 60,
             aula->horario.fim % 60);
  gtk_box_append(GTK_BOX(linha), detalhes);
  gtk_box_append(GTK_BOX(linha), rotulo(horario, NULL));

  const char *info = pendencia->motivo == PEND_CONFLITO ? pendencia->detalhe
                                                        : pendencia->salaPDF;
  gtk_box_append(GTK_BOX(linha), rotulo(info, "subtitulo"));

  GtkWidget *resolver = gtk_button_new_with_label("Resolver");
  gtk_widget_add_css_class(resolver, "primario");
  g_object_set_data(G_OBJECT(resolver), "id", GINT_TO_POINTER(pendencia->id));
  g_signal_connect(resolver, "clicked", G_CALLBACK(ao_resolver), tela);
  gtk_box_append(GTK_BOX(linha), resolver);

  GtkWidget *descartar = gtk_button_new_with_label("Descartar");
  g_object_set_data(G_OBJECT(descartar), "id", GINT_TO_POINTER(pendencia->id));
  g_signal_connect(descartar, "clicked", G_CALLBACK(ao_descartar), tela);
  gtk_box_append(GTK_BOX(linha), descartar);
  return linha;
}

static void preencher(PendenciasTela *tela) {
  GtkWidget *filho;
  while ((filho = gtk_widget_get_first_child(tela->lista)) != NULL)
    gtk_box_remove(GTK_BOX(tela->lista), filho);

  Aplicacao *app = aplicacao_padrao();
  size_t quantidade = app ? app->quantidadePendencias : 0;
  for (size_t i = 0; app && i < quantidade; i++) {
    if (i)
      gtk_box_append(GTK_BOX(tela->lista),
                     gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    gtk_box_append(GTK_BOX(tela->lista),
                   linha_pendencia(tela, &app->pendencias[i]));
  }
  char *texto = g_strdup_printf("%zu %s", quantidade,
                                quantidade == 1 ? "pendência" : "pendências");
  gtk_label_set_text(GTK_LABEL(tela->resumo), texto);
  g_free(texto);
}

static void liberar_tela(gpointer dados) { g_free(dados); }

GtkWidget *pendencias_abrir(Estado *estado) {
  PendenciasTela *tela = g_new0(PendenciasTela, 1);
  tela->estado = estado;
  tela->janela = gtk_window_new();
  gtk_window_set_title(GTK_WINDOW(tela->janela), "Pendências da importação");
  gtk_window_set_modal(GTK_WINDOW(tela->janela), TRUE);
  gtk_window_set_transient_for(GTK_WINDOW(tela->janela),
                               GTK_WINDOW(estado->janela));
  gtk_window_set_default_size(GTK_WINDOW(tela->janela), 900, 560);
  g_object_set_data_full(G_OBJECT(tela->janela), "pendencias", tela,
                         liberar_tela);

  GtkWidget *caixa = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
  gtk_widget_set_margin_top(caixa, 18);
  gtk_widget_set_margin_bottom(caixa, 18);
  gtk_widget_set_margin_start(caixa, 22);
  gtk_widget_set_margin_end(caixa, 22);
  gtk_box_append(
      GTK_BOX(caixa),
      rotulo("Aulas do PDF que aguardam uma sala. Resolva cada "
             "conflito escolhendo uma sala livre ou descarte a aula.",
             "subtitulo"));

  tela->lista = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
  GtkWidget *rolagem = gtk_scrolled_window_new();
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(rolagem), tela->lista);
  gtk_widget_set_vexpand(rolagem, TRUE);
  gtk_box_append(GTK_BOX(caixa), rolagem);

  GtkWidget *rodape = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  tela->resumo = rotulo("", "subtitulo");
  gtk_widget_set_hexpand(tela->resumo, TRUE);
  GtkWidget *fechar = gtk_button_new_with_label("Fechar");
  g_signal_connect_swapped(fechar, "clicked", G_CALLBACK(gtk_window_destroy),
                           tela->janela);
  gtk_box_append(GTK_BOX(rodape), tela->resumo);
  gtk_box_append(GTK_BOX(rodape), fechar);
  gtk_box_append(GTK_BOX(caixa), rodape);

  gtk_window_set_child(GTK_WINDOW(tela->janela), caixa);
  preencher(tela);
  gtk_window_present(GTK_WINDOW(tela->janela));
  return tela->janela;
}
