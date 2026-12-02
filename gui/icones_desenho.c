#include "icones_desenho.h"
#include <math.h>
#include <string.h>

/* Todos os ícones são desenhados numa grade de 24 x 24 e escalados. */

static void retangulo_arredondado(cairo_t *cr, double x, double y, double w,
                                  double h, double r) {
  cairo_new_sub_path(cr);
  cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0);
  cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
  cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI);
  cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
  cairo_close_path(cr);
}

static void linha(cairo_t *cr, double x1, double y1, double x2, double y2) {
  cairo_move_to(cr, x1, y1);
  cairo_line_to(cr, x2, y2);
  cairo_stroke(cr);
}

/* lupa */
static void icone_visao(cairo_t *cr) {
  cairo_arc(cr, 10.5, 10.5, 6.5, 0, 2 * M_PI);
  cairo_stroke(cr);
  linha(cr, 15.4, 15.4, 20.8, 20.8);
}

/* calendário com "+" */
static void icone_busca(cairo_t *cr) {
  retangulo_arredondado(cr, 3.5, 5.0, 17.0, 15.5, 2.5);
  cairo_stroke(cr);
  linha(cr, 3.5, 10.0, 20.5, 10.0);
  linha(cr, 8.0, 3.0, 8.0, 7.0);
  linha(cr, 16.0, 3.0, 16.0, 7.0);
  linha(cr, 12.0, 12.6, 12.0, 17.6);
  linha(cr, 9.5, 15.1, 14.5, 15.1);
}

/* lista com lápis */
static void icone_reservas(cairo_t *cr) {
  linha(cr, 3.5, 6.0, 12.5, 6.0);
  linha(cr, 3.5, 11.0, 10.0, 11.0);
  linha(cr, 3.5, 16.0, 8.0, 16.0);
  /* lápis na diagonal: ponta embaixo à esquerda */
  cairo_save(cr);
  cairo_translate(cr, 16.2, 15.4);
  cairo_rotate(cr, -M_PI / 4);
  cairo_move_to(cr, -6.0, 0.0);
  cairo_line_to(cr, -3.2, -2.3);
  cairo_line_to(cr, 5.5, -2.3);
  cairo_line_to(cr, 5.5, 2.3);
  cairo_line_to(cr, -3.2, 2.3);
  cairo_close_path(cr);
  cairo_stroke(cr);
  linha(cr, -3.2, -2.3, -3.2, 2.3);
  cairo_restore(cr);
}

/* impressora */
static void icone_imprimir(cairo_t *cr) {
  retangulo_arredondado(cr, 7.0, 3.5, 10.0, 5.0, 1.0);
  cairo_stroke(cr);
  retangulo_arredondado(cr, 3.0, 8.5, 18.0, 8.5, 2.5);
  cairo_stroke(cr);
  retangulo_arredondado(cr, 7.0, 13.5, 10.0, 7.0, 1.0);
  cairo_stroke(cr);
  cairo_arc(cr, 17.6, 11.6, 0.9, 0, 2 * M_PI);
  cairo_fill(cr);
}

/* seta para baixo dentro de uma bandeja (salvar arquivo) */
static void icone_salvar(cairo_t *cr) {
  linha(cr, 12.0, 3.5, 12.0, 14.5);
  cairo_move_to(cr, 7.5, 10.0);
  cairo_line_to(cr, 12.0, 14.5);
  cairo_line_to(cr, 16.5, 10.0);
  cairo_stroke(cr);
  cairo_move_to(cr, 4.0, 15.5);
  cairo_line_to(cr, 4.0, 20.0);
  cairo_line_to(cr, 20.0, 20.0);
  cairo_line_to(cr, 20.0, 15.5);
  cairo_stroke(cr);
}

int icones_desenhar(cairo_t *cr, const char *nome, double largura,
                    double altura) {
  void (*desenho)(cairo_t *) = NULL;
  if (strcmp(nome, "visao") == 0)
    desenho = icone_visao;
  else if (strcmp(nome, "busca") == 0)
    desenho = icone_busca;
  else if (strcmp(nome, "reservas") == 0)
    desenho = icone_reservas;
  else if (strcmp(nome, "imprimir") == 0)
    desenho = icone_imprimir;
  else if (strcmp(nome, "salvar") == 0)
    desenho = icone_salvar;
  if (desenho == NULL)
    return 0;

  cairo_save(cr);
  cairo_scale(cr, largura / 24.0, altura / 24.0);
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.92);
  cairo_set_line_width(cr, 1.9);
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
  cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
  desenho(cr);
  cairo_restore(cr);
  return 1;
}