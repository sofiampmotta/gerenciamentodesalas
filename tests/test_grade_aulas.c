#include "grade_aulas.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

/* ---- dados de teste (nao usam arquivo nenhum) ---- */

static Sala salas[3];
static Reserva reservas[8];
static Aplicacao app;

static Reserva aula(int id, int idSala, const char *desc, const char *resp, Dia dia, int ini, int fim) {
    Reserva r;
    memset(&r, 0, sizeof r);
    r.id = id; r.idSala = idSala; r.atividade = AULA; r.isRecorrente = true;
    snprintf(r.descricao, sizeof r.descricao, "%s", desc);
    snprintf(r.responsavel, sizeof r.responsavel, "%s", resp);
    r.horario.dia = dia; r.horario.comeco = ini; r.horario.fim = fim;
    r.data = (Data) {17, 8, 2026};     /* periodo 17/08/2026 a 18/12/2026 */
    r.dataFim = (Data) {18, 12, 2026};
    return r;
}

static void preparar(void) {
    memset(salas, 0, sizeof salas);
    salas[0] = (Sala) {.id = 1, .nome = "B02"};
    salas[1] = (Sala) {.id = 2, .nome = "K03"};
    salas[2] = (Sala) {.id = 3, .nome = "Auditório"};

    int n = 0;
    /* importadas do SIGA: "COMPONENTE - TURMA", professor com asterisco */
    reservas[n++] = aula(1, 1, "MATM0001 - ALGEBRA LINEAR - 2C", "JOSE CLAUDIO MACIEL FREIRE*", QUI, 430, 530);
    reservas[n++] = aula(2, 2, "MATM0001 - ALGEBRA LINEAR - CM", "JOSE CLAUDIO MACIEL FREIRE*", QUI, 630, 730);
    /* dois professores na mesma aula */
    reservas[n++] = aula(3, 1, "FISI0001 - FISICA GERAL - ME", "ANA SOUZA*; JOSE CLAUDIO MACIEL FREIRE*", SEG, 480, 580);
    /* aula manual, sem turma no nome */
    reservas[n++] = aula(4, 2, "Reposição de Cálculo", "ANA SOUZA", SEX, 840, 940);
    /* monitoria: o hifen NAO e turma */
    reservas[n] = aula(5, 1, "Monitoria - GA", "Monitor de GA", QUA, 840, 960);
    reservas[n++].atividade = MONITORIA;
    /* evento pontual em 02/12/2026 (quarta) */
    reservas[n] = aula(6, 3, "Seminário de Inovação", "Direção", QUA, 840, 1020);
    reservas[n].atividade = EVENTO;
    reservas[n].isRecorrente = false;
    reservas[n].data = (Data) {2, 12, 2026};
    memset(&reservas[n].dataFim, 0, sizeof reservas[n].dataFim);
    n++;

    memset(&app, 0, sizeof app);
    app.salas = salas;       app.quantidadeSalas = 3;
    app.reservas = reservas; app.quantidadeReservas = (size_t) n;
}

static int achar(const AulaPDF *v, size_t n, const char *trecho_disc) {
    for (size_t i = 0; i < n; i++)
        if (strstr(v[i].disciplina, trecho_disc)) return (int) i;
    return -1;
}

int main(void) {
    preparar();

    /* ---- datas ---- */
    assert(grade_segunda_da_semana((Data) {26, 11, 2026}).dia == 23);        /* quinta -> segunda 23/11 */
    Data v = grade_segunda_da_semana((Data) {1, 1, 2027});                    /* sexta -> segunda 28/12/2026 */
    assert(v.dia == 28 && v.mes == 12 && v.ano == 2026);
    Data seg = grade_segunda_da_semana((Data) {23, 11, 2026});
    assert(seg.dia == 23 && seg.mes == 11);

    /* ---- semana de 23/11/2026 sem filtro ---- */
    GradeFiltro f = grade_filtro_padrao();
    AulaPDF *aulas = NULL;
    size_t n = 0;
    assert(grade_montar_semana(&app, (Data) {26, 11, 2026}, &f, &aulas, &n) == 1);
    assert(n == 5);                                   /* 2C, CM, FISICA, Reposicao, Monitoria (evento so em dezembro) */

    int i = achar(aulas, n, "ALGEBRA LINEAR");
    assert(i >= 0);
    assert(strcmp(aulas[i].turma, "2C") == 0 || strcmp(aulas[i].turma, "CM") == 0);
    assert(strchr(aulas[i].disciplina, '-') != NULL);                    /* mantem "MATM0001 - ALGEBRA LINEAR" */
    assert(strstr(aulas[i].disciplina, " - 2C") == NULL);                /* turma saiu do nome */
    assert(strcmp(aulas[i].professor, "JOSE CLAUDIO MACIEL FREIRE") == 0); /* sem asterisco */

    i = achar(aulas, n, "FISICA");
    assert(i >= 0 && aulas[i].dia == SEG && strcmp(aulas[i].turma, "ME") == 0);
    assert(strcmp(aulas[i].professor, "ANA SOUZA; JOSE CLAUDIO MACIEL FREIRE") == 0);

    i = achar(aulas, n, "Reposição");
    assert(i >= 0 && aulas[i].turma[0] == '\0');                         /* sem turma */

    i = achar(aulas, n, "Monitoria - GA");
    assert(i >= 0 && aulas[i].turma[0] == '\0');                         /* hifen de monitoria nao vira turma */
    assert(strstr(aulas[i].disciplina, "(Monitoria)") != NULL);
    assert(strcmp(aulas[i].sala, "B02") == 0);
    grade_liberar(aulas);

    /* ---- evento pontual so na semana de 30/11 a 06/12 ---- */
    assert(grade_montar_semana(&app, (Data) {2, 12, 2026}, &f, &aulas, &n) == 1);
    i = achar(aulas, n, "Seminário");
    assert(i >= 0 && aulas[i].dia == QUA && strstr(aulas[i].disciplina, "(Evento)") != NULL);
    assert(strcmp(aulas[i].sala, "Auditório") == 0);
    grade_liberar(aulas);

    /* ---- fora do periodo (antes de 17/08): nada das recorrentes ---- */
    assert(grade_montar_semana(&app, (Data) {1, 7, 2026}, &f, &aulas, &n) == 1);
    assert(n == 0 && aulas == NULL);

    /* ---- filtro de dias: so quinta ---- */
    GradeFiltro so_qui = grade_filtro_padrao();
    memset(so_qui.dia, 0, sizeof so_qui.dia);
    so_qui.dia[QUI] = true;
    assert(grade_montar_semana(&app, (Data) {23, 11, 2026}, &so_qui, &aulas, &n) == 1);
    assert(n == 2);
    for (size_t k = 0; k < n; k++) assert(aulas[k].dia == QUI);
    grade_liberar(aulas);

    /* ---- filtro de sala ---- */
    GradeFiltro so_k03 = grade_filtro_padrao();
    so_k03.idSala = 2;
    assert(grade_montar_semana(&app, (Data) {23, 11, 2026}, &so_k03, &aulas, &n) == 1);
    for (size_t k = 0; k < n; k++) assert(strcmp(aulas[k].sala, "K03") == 0);
    assert(n == 2);                                                      /* CM (quinta) e Reposicao (sexta) */
    grade_liberar(aulas);

    /* ---- apenas aulas ---- */
    GradeFiltro so_aulas = grade_filtro_padrao();
    so_aulas.apenasAulas = true;
    assert(grade_montar_semana(&app, (Data) {23, 11, 2026}, &so_aulas, &aulas, &n) == 1);
    assert(n == 4 && achar(aulas, n, "Monitoria") < 0);
    grade_liberar(aulas);

    /* ---- filtro de professor: a aula de dois professores aparece para cada um ---- */
    GradeFiltro fp = grade_filtro_padrao();
    snprintf(fp.professores[0], 80, "ANA SOUZA");
    fp.nProfessores = 1;
    assert(grade_montar_semana(&app, (Data) {23, 11, 2026}, &fp, &aulas, &n) == 1);
    assert(n == 2);                                                      /* Fisica + Reposicao */
    for (size_t k = 0; k < n; k++) assert(strcmp(aulas[k].professor, "ANA SOUZA") == 0);
    grade_liberar(aulas);

    snprintf(fp.professores[1], 80, "JOSE CLAUDIO MACIEL FREIRE");
    fp.nProfessores = 2;
    assert(grade_montar_semana(&app, (Data) {23, 11, 2026}, &fp, &aulas, &n) == 1);
    assert(n == 5);                      /* Ana: 2 | Jose Claudio: 2C, CM, Fisica (3) -> 5 linhas */
    grade_liberar(aulas);

    /* ---- lista de professores ---- */
    char nomes[10][80];
    int q = grade_listar_professores(&app, nomes, 10);
    assert(q == 4);
    assert(strcmp(nomes[0], "ANA SOUZA") == 0);
    assert(strcmp(nomes[1], "Direção") == 0 || strcmp(nomes[1], "JOSE CLAUDIO MACIEL FREIRE") == 0);
    assert(grade_listar_professores(&app, nomes, 2) == 2);               /* respeita o limite */

    /* ---- argumentos invalidos ---- */
    assert(grade_montar_semana(NULL, (Data) {1, 1, 2026}, &f, &aulas, &n) == 0);
    assert(grade_montar_semana(&app, (Data) {1, 1, 2026}, NULL, &aulas, &n) == 0);
    assert(grade_listar_professores(NULL, nomes, 10) == 0);

    printf("test_grade_aulas: todos os testes passaram.\n");
    return 0;
}