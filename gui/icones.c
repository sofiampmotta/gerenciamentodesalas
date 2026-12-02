#include "icones.h"
#include "icones_desenho.h"

#define ICONE_TAMANHO 22

static void desenhar(GtkDrawingArea *area, cairo_t *cr, int largura,
                     int altura, gpointer dados) {
  (void)area;
  icones_desenhar(cr, (const char *)dados, largura, altura);
}

GtkWidget *icone_menu_criar(const char *nome) {
  GtkWidget *area = gtk_drawing_area_new();
  gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(area), ICONE_TAMANHO);
  gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(area), ICONE_TAMANHO);
  gtk_widget_set_valign(area, GTK_ALIGN_CENTER);
  /* `nome` precisa ser um texto fixo (as constantes NOMES[] de interface.c) */
  gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(area), desenhar,
                                 (gpointer)nome, NULL);
  return area;
}