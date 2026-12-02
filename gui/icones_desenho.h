#ifndef ICONES_DESENHO_H
#define ICONES_DESENHO_H
#include <cairo.h>

/* Desenha o ícone `nome` ("visao", "busca", "reservas", "imprimir") em branco,
 * numa área de largura x altura. Retorna 1 se o nome existe, 0 se não. */
int icones_desenhar(cairo_t *cr, const char *nome, double largura,
                    double altura);

#endif