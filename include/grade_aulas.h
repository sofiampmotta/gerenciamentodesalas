#ifndef GRADE_AULAS_H
#define GRADE_AULAS_H

/*
 * grade_aulas - prepara os dados das grades impressas (ambientes e professores).
 *
 * Le as reservas reais do projeto (Aplicacao) e devolve um vetor de AulaPDF, que o modulo
 * pdf_quadro sabe desenhar. Nao depende de GTK nem escreve nada em arquivo: so le e converte.
 * Nao altera nenhuma reserva nem sala.
 */

#include <stdbool.h>
#include <stddef.h>

#include "aplicacao.h"
#include "pdf_quadro.h"

#define GRADE_MAX_PROFESSORES 32

typedef struct {
    bool dia[7];                                  /* dias que entram na grade: SEG..DOM */
    int  idSala;                                  /* 0 = todos os ambientes */
    bool apenasAulas;                             /* true = so atividade AULA; false = todas */
    char professores[GRADE_MAX_PROFESSORES][80];  /* nomes escolhidos (iguais aos de grade_listar_professores) */
    int  nProfessores;                            /* 0 = sem filtro por professor */
} GradeFiltro;

/* Segunda a sabado marcados, todos os ambientes, todas as atividades, sem filtro de professor. */
GradeFiltro grade_filtro_padrao(void);

/* Segunda-feira da semana que contem a data informada (a semana vai de segunda a domingo). */
Data grade_segunda_da_semana(Data qualquer_dia);

/*
 * Monta as aulas da semana que contem 'dia_na_semana'.
 * Para cada dia marcado no filtro, entram as reservas que ocorrem naquela data (recorrentes dentro do
 * periodo e eventos pontuais), respeitando os filtros de sala, atividade e professor.
 *
 * Com filtro de professor, cada professor escolhido gera a sua propria linha (uma aula dada por dois
 * professores aparece nos dois horarios). Sem filtro, cada reserva gera uma linha e o campo professor
 * traz todos os nomes separados por "; ".
 *
 * Retorna 1 (sucesso; *saida pode ficar NULL com *quantidade = 0 se nao houver aulas) ou 0 (argumento
 * invalido ou falta de memoria). Quem chama libera *saida com grade_liberar.
 */
int grade_montar_semana(const Aplicacao *app, Data dia_na_semana, const GradeFiltro *filtro,
                        AulaPDF **saida, size_t *quantidade);

void grade_liberar(AulaPDF *aulas);

/*
 * Lista os professores que aparecem nas reservas, sem repetir e em ordem alfabetica, para a caixa de
 * busca da tela. Uma reserva com varios professores ("A; B") conta cada um separadamente, e o
 * asterisco que o SIGA poe no fim do nome e removido.
 * Retorna quantos nomes foram gravados (ate 'max').
 */
int grade_listar_professores(const Aplicacao *app, char nomes[][80], int max);

#endif