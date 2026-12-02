#ifndef PDF_QUADRO_H
#define PDF_QUADRO_H

/*
 * pdf_quadro - gera os PDFs de impressao do quadro de aulas.
 *
 * Nao depende de GTK nem das structs do projeto (Reserva, Sala...).
 * Quem chama converte os seus dados para AulaPDF e entrega o vetor.
 */

typedef struct {
    int  dia;              /* 0=SEG 1=TER 2=QUA 3=QUI 4=SEX 5=SAB 6=DOM */
    int  ini;              /* inicio em minutos desde 00:00 (8h50 = 530) */
    int  fim;              /* fim em minutos (10h30 = 630) */
    char disciplina[96];   /* ex.: "Algebra Linear" */
    char professor[80];    /* ex.: "Claudio Maciel" */
    char turma[32];        /* ex.: "TM" (pode ficar vazio) */
    char sala[32];         /* ex.: "B04" */
} AulaPDF;

/* Codigos de retorno das funcoes que geram PDF */
#define PDF_OK            1   /* PDF gerado */
#define PDF_SEM_AULAS     0   /* nao ha nada para imprimir (nenhum PDF criado) */
#define PDF_ERRO_ARQUIVO -1   /* nao foi possivel gravar (arquivo aberto em outro programa? pasta sem permissao?) */

/*
 * Quadro por dia da semana (A4 deitado): uma secao por faixa de horario (07:10 - 08:50, 08:50 - 09:40...),
 * na ordem do dia, manha/tarde/noite. Dentro de cada faixa as aulas ficam ordenadas por turma, com as
 * colunas Turma, Disciplina, Professor e Sala. Quando o dia nao cabe numa pagina, continua na seguinte.
 *   periodo    - texto do cabecalho, ex.: "Semestre 2026.2" (pode ser NULL)
 *   gerado_por - nao e impresso no PDF; pode passar NULL (o parametro fica por compatibilidade)
 *   arquivo    - caminho do PDF, em UTF-8
 */
int pdf_quadro_por_dia(const AulaPDF *aulas, int n, const char *periodo,
                       const char *gerado_por, const char *arquivo);

/*
 * Horario semanal de UM professor, no estilo horario de escola:
 * dias nas colunas, faixas de horario nas linhas, e em cada celula a disciplina, a turma e a sala.
 * O nome tem que ser igual ao que esta em AulaPDF.professor.
 */
int pdf_horario_professor(const AulaPDF *aulas, int n, const char *professor,
                          const char *periodo, const char *gerado_por, const char *arquivo);

/*
 * Logo no cabecalho: arquivo PNG (de preferencia com fundo transparente), desenhado no canto
 * esquerdo de cada pagina, com 40 pontos de altura. NULL ou arquivo que nao existe = sem logo
 * (o PDF sai so com texto, sem erro). Vale para todos os PDFs e para a impressao direta.
 */
void pdf_quadro_definir_logo(const char *arquivo_png);

/*
 * Impressao direta (janela de impressao do GTK): em vez de gravar um PDF, desenha UMA pagina por vez
 * num contexto cairo que o chamador entrega. As paginas sao numeradas a partir de 1.
 * O tamanho da pagina e o mesmo dos PDFs (A4 deitado, 842 x 595 pontos).
 *   *_paginas  - quantas paginas o documento tem (0 = nao ha nada para imprimir)
 *   *_desenhar - desenha a pagina 'pagina' (1..total) e retorna 1; retorna 0 se o pedido for invalido
 */
typedef struct _cairo cairo_t;

void pdf_quadro_tamanho_pagina(double *largura, double *altura);

int pdf_quadro_dias_paginas(const AulaPDF *aulas, int n, const char *periodo);
int pdf_quadro_dias_desenhar(cairo_t *cr, const AulaPDF *aulas, int n, const char *periodo,
                             int pagina, int total);

int pdf_horario_professor_paginas(const AulaPDF *aulas, int n, const char *professor,
                                  const char *periodo);
int pdf_horario_professor_desenhar(cairo_t *cr, const AulaPDF *aulas, int n, const char *professor,
                                   const char *periodo, int pagina, int total);

/*
 * Preenche 'nomes' com os professores que aparecem em 'aulas', sem repetir e em ordem alfabetica.
 * Serve para montar a lista de escolha na tela. Retorna quantos nomes foram gravados (ate 'max').
 */
int pdf_listar_professores(const AulaPDF *aulas, int n, char nomes[][80], int max);

#endif