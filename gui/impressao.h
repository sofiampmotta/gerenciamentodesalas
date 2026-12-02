#ifndef IMPRESSAO_H
#define IMPRESSAO_H
#include "interface.h"

#define IMP_MAX_PROF 16

typedef enum { IMP_AMBIENTES = 0, IMP_PROFESSORES = 1 } ImpressaoTipo;

/* Pedido montado pela tela "Imprimir grades". A tela só preenche isto;
 * quem gera o PDF é impressao_gerar() (fase 2: grade_aulas + pdf_quadro). */
typedef struct {
  ImpressaoTipo tipo;
  int  data_base;                 /* AAAAMMDD de qualquer dia da semana */
  int  dia[7];                    /* 0=seg ... 6=dom (1 = incluir) */
  char sala[64];                  /* "" = todas as salas */
  int  somente_aulas;
  char professores[IMP_MAX_PROF][80];
  int  n_professores;
} ImpressaoPedido;

/* Pre-visualizacao: gera um PDF temporario e abre no leitor de PDF do
 * computador (de la a pessoa imprime com Ctrl+P ou salva). Retorna 0 em
 * sucesso ou quando nao ha nada para imprimir (a pessoa e avisada). */
int impressao_gerar(Estado *e, const ImpressaoPedido *p);

/* Abre direto a janela de impressao do sistema (sem pre-visualizacao). */
int impressao_imprimir(Estado *e, const ImpressaoPedido *p);

/* Salvar PDF: abre a janela "Salvar como" e grava o PDF onde a pessoa
 * escolher (nao depende de leitor de PDF nem de impressora). */
int impressao_salvar(Estado *e, const ImpressaoPedido *p);

#endif