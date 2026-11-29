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

/* Retorna 0 em sucesso. Fase 1: apenas registra e avisa (simulado). */
int impressao_gerar(Estado *e, const ImpressaoPedido *p);

#endif