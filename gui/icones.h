#ifndef ICONES_H
#define ICONES_H
#include <gtk/gtk.h>

/* Ícone branco desenhado em Cairo (sem depender de tema de ícones do sistema).
 * `nome` é o mesmo nome da tela: "visao", "busca", "reservas", "imprimir". */
GtkWidget *icone_menu_criar(const char *nome);

#endif