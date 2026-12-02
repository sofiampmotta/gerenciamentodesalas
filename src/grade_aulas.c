#include "grade_aulas.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "alocacao.h"

/* ------------------------------------------------------------------ datas */

static Data somar_dias(Data base, int dias) {
    struct tm t = {0};
    t.tm_mday = base.dia + dias;
    t.tm_mon = base.mes - 1;
    t.tm_year = base.ano - 1900;
    t.tm_hour = 12;       /* meio-dia: evita problema com horario de verao */
    t.tm_isdst = -1;
    mktime(&t);           /* normaliza (virada de mes e de ano) */
    Data r = { t.tm_mday, t.tm_mon + 1, t.tm_year + 1900 };
    return r;
}

Data grade_segunda_da_semana(Data qualquer_dia) {
    return somar_dias(qualquer_dia, -(int) diaDaSemana(qualquer_dia));   /* SEG = 0 */
}

/* ------------------------------------------------------------------ filtro */

GradeFiltro grade_filtro_padrao(void) {
    GradeFiltro f;
    memset(&f, 0, sizeof f);
    for (int d = SEG; d <= SAB; d++) f.dia[d] = true;
    return f;
}

/* ------------------------------------------------------------------ textos */

static void aparar(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '*')) s[--n] = '\0';
    size_t ini = 0;
    while (s[ini] == ' ' || s[ini] == '\t') ini++;
    if (ini > 0) memmove(s, s + ini, strlen(s + ini) + 1);
}

/*
 * Separa o campo responsavel ("A*; B*") em nomes individuais, sem espacos nas pontas e sem o
 * asterisco do SIGA. Retorna quantos nomes foram gravados (ate 'max').
 */
static int separar_professores(const char *responsavel, char nomes[][80], int max) {
    int n = 0;
    const char *p = responsavel;
    while (*p && n < max) {
        const char *fim = strchr(p, ';');
        size_t len = fim ? (size_t) (fim - p) : strlen(p);
        if (len >= 80) len = 79;
        memcpy(nomes[n], p, len);
        nomes[n][len] = '\0';
        aparar(nomes[n]);
        if (nomes[n][0]) n++;
        if (!fim) break;
        p = fim + 1;
    }
    return n;
}

/*
 * As aulas importadas do SIGA guardam a descricao como "COMPONENTE - TURMA". Para atividade AULA,
 * separa pelo ultimo " - " quando o que vem depois parece um codigo de turma (ate 15 caracteres, sem
 * espacos). Nos demais casos a turma fica vazia e a descricao inteira vira a disciplina.
 */
static void separar_turma(const Reserva *r, char *disciplina, size_t cap_disc, char *turma, size_t cap_turma) {
    turma[0] = '\0';
    snprintf(disciplina, cap_disc, "%s", r->descricao);
    if (r->atividade != AULA) return;

    const char *ultimo = NULL;
    for (const char *p = r->descricao; (p = strstr(p, " - ")) != NULL; p += 3) ultimo = p;
    if (!ultimo) return;

    const char *cod = ultimo + 3;
    size_t len = strlen(cod);
    if (len == 0 || len > 15 || strchr(cod, ' ') != NULL) return;

    snprintf(turma, cap_turma, "%s", cod);
    size_t esq = (size_t) (ultimo - r->descricao);
    if (esq >= cap_disc) esq = cap_disc - 1;
    memcpy(disciplina, r->descricao, esq);
    disciplina[esq] = '\0';
}

static const char *nome_atividade(Atividade a) {
    switch (a) {
        case AULA:      return "Aula";
        case MONITORIA: return "Monitoria";
        case EXTENSAO:  return "Extensão";
        case EVENTO:    return "Evento";
        default:        return "Outro";
    }
}

static const Sala *achar_sala(const Aplicacao *app, int id) {
    for (size_t i = 0; i < app->quantidadeSalas; i++)
        if (app->salas[i].id == id) return &app->salas[i];
    return NULL;
}

/* ------------------------------------------------------------------ montagem */

typedef struct {
    AulaPDF *v;
    size_t n, cap;
} Lista;

static int lista_add(Lista *l, const AulaPDF *a) {
    if (l->n == l->cap) {
        size_t nova = l->cap ? l->cap * 2 : 64;
        AulaPDF *novo = realloc(l->v, nova * sizeof *novo);
        if (!novo) return 0;
        l->v = novo;
        l->cap = nova;
    }
    l->v[l->n++] = *a;
    return 1;
}

static bool professor_escolhido(const GradeFiltro *f, const char *nome) {
    for (int i = 0; i < f->nProfessores; i++)
        if (strcmp(f->professores[i], nome) == 0) return true;
    return false;
}

int grade_montar_semana(const Aplicacao *app, Data dia_na_semana, const GradeFiltro *filtro,
                        AulaPDF **saida, size_t *quantidade) {
    if (!app || !filtro || !saida || !quantidade) return 0;
    *saida = NULL;
    *quantidade = 0;

    Data segunda = grade_segunda_da_semana(dia_na_semana);
    Lista lista = {0};

    for (int d = SEG; d <= DOM; d++) {
        if (!filtro->dia[d]) continue;
        Data data = somar_dias(segunda, d);

        for (size_t i = 0; i < app->quantidadeReservas; i++) {
            const Reserva *r = &app->reservas[i];
            if (filtro->apenasAulas && r->atividade != AULA) continue;
            if (filtro->idSala != 0 && r->idSala != filtro->idSala) continue;
            if (!reservaOcorreEm(*r, data)) continue;

            AulaPDF base;
            memset(&base, 0, sizeof base);
            base.dia = d;
            base.ini = r->horario.comeco;
            base.fim = r->horario.fim;

            char disc[96];
            separar_turma(r, disc, sizeof disc, base.turma, sizeof base.turma);
            if (r->atividade == AULA) snprintf(base.disciplina, sizeof base.disciplina, "%s", disc);
            else snprintf(base.disciplina, sizeof base.disciplina, "%.80s (%s)", disc, nome_atividade(r->atividade));

            const Sala *sala = achar_sala(app, r->idSala);
            snprintf(base.sala, sizeof base.sala, "%s", sala ? sala->nome : "?");

            char nomes[8][80];
            int nn = separar_professores(r->responsavel, nomes, 8);

            if (filtro->nProfessores > 0) {
                /* uma linha para cada professor escolhido que da esta aula */
                for (int k = 0; k < nn; k++) {
                    if (!professor_escolhido(filtro, nomes[k])) continue;
                    AulaPDF a = base;
                    snprintf(a.professor, sizeof a.professor, "%s", nomes[k]);
                    if (!lista_add(&lista, &a)) { free(lista.v); return 0; }
                }
            } else {
                AulaPDF a = base;
                a.professor[0] = '\0';
                for (int k = 0; k < nn; k++) {
                    size_t usado = strlen(a.professor);
                    snprintf(a.professor + usado, sizeof a.professor - usado, "%s%s", k ? "; " : "", nomes[k]);
                }
                if (!lista_add(&lista, &a)) { free(lista.v); return 0; }
            }
        }
    }

    *saida = lista.v;
    *quantidade = lista.n;
    return 1;
}

void grade_liberar(AulaPDF *aulas) { free(aulas); }

/* ------------------------------------------------------------------ professores */

/* ordem alfabetica sem diferenciar maiusculas de minusculas (letras acentuadas vao para o fim) */
static int cmp_nome(const void *a, const void *b) {
    const unsigned char *x = a, *y = b;
    while (*x && *y && tolower(*x) == tolower(*y)) { x++; y++; }
    return tolower(*x) - tolower(*y);
}

int grade_listar_professores(const Aplicacao *app, char nomes[][80], int max) {
    if (!app || !nomes || max <= 0) return 0;
    int total = 0;
    for (size_t i = 0; i < app->quantidadeReservas && total < max; i++) {
        char achados[8][80];
        int nn = separar_professores(app->reservas[i].responsavel, achados, 8);
        for (int k = 0; k < nn && total < max; k++) {
            bool existe = false;
            for (int j = 0; j < total; j++)
                if (strcmp(nomes[j], achados[k]) == 0) { existe = true; break; }
            if (!existe) {
                snprintf(nomes[total], 80, "%s", achados[k]);
                total++;
            }
        }
    }
    qsort(nomes, (size_t) total, 80, cmp_nome);
    return total;
}