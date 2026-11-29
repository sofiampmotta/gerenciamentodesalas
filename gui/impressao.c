#include "impressao.h"

int impressao_gerar(Estado *e, const ImpressaoPedido *p) {
  if (!p)
    return -1;
  int dias = 0;
  for (int i = 0; i < 7; i++)
    dias += p->dia[i] ? 1 : 0;

  if (p->tipo == IMP_AMBIENTES) {
    acao_log("imprimir_ambientes semana:%d dias:%d sala:%s", p->data_base,
             dias, p->sala[0] ? p->sala : "(todas)");
  } else {
    acao_log("imprimir_professores semana:%d profs:%d", p->data_base,
             p->n_professores);
  }
  /* FASE 2: chamar grade_montar_semana() + pdf_quadro_por_dia() /
   * pdf_horario_professor() aqui. */
  interface_mensagem(e, "Geração de PDF ainda não conectada (pré-visualização "
                        "apenas).", FALSE);
  return 0;
}