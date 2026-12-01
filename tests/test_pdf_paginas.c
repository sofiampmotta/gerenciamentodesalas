/* test_pdf_paginas.c - confere o desenho pagina a pagina (usado pela janela de impressao).
 * Compilar: gcc -std=c11 -Wall -Wextra -Iinclude $(pkg-config --cflags cairo) src/pdf_quadro.c \
 *           tests/test_pdf_paginas.c -o build/test_pdf_paginas $(pkg-config --libs cairo) -lm */
 #include "pdf_quadro.h"
 #include <assert.h>
 #include <cairo.h>
 #include <stdio.h>
 #include <string.h>
 
 static long pixels_usados(cairo_surface_t *s) {
   cairo_surface_flush(s);
   const unsigned char *d = cairo_image_surface_get_data(s);
   int w = cairo_image_surface_get_width(s), h = cairo_image_surface_get_height(s);
   int st = cairo_image_surface_get_stride(s);
   long n = 0;
   for (int y = 0; y < h; y++)
     for (int x = 0; x < w; x++)
       if (d[y * st + x * 4 + 3] != 0) n++;
   return n;
 }
 
 static long desenhar(int tipo, const AulaPDF *a, int n, int pag, int total, unsigned long *hash) {
   cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 842, 595);
   cairo_t *cr = cairo_create(s);
   int ok = tipo == 0 ? pdf_quadro_dias_desenhar(cr, a, n, "Semana teste", pag, total)
                      : pdf_horario_professor_desenhar(cr, a, n, "PROF 1", "Semana teste", pag, total);
   assert(ok == 1);
   long u = pixels_usados(s);
   const unsigned char *d = cairo_image_surface_get_data(s);
   unsigned long h = 5381;
   for (int i = 0; i < 595 * cairo_image_surface_get_stride(s); i++) h = h * 33 + d[i];
   *hash = h;
   cairo_destroy(cr);
   cairo_surface_destroy(s);
   return u;
 }
 
 int main(void) {
   static AulaPDF a[200];
   int n = 0;
   for (int i = 0; i < 120; i++) { /* muitas aulas na segunda: ocupa varias paginas */
     AulaPDF *x = &a[n++];
     memset(x, 0, sizeof *x);
     x->dia = i < 100 ? 0 : 1;
     x->ini = 430 + (i % 4) * 100;
     x->fim = x->ini + 100;
     snprintf(x->disciplina, sizeof x->disciplina, "DISCIPLINA %d", i);
     snprintf(x->professor, sizeof x->professor, "PROF %d", i % 3 + 1);
     snprintf(x->turma, sizeof x->turma, "T%d", i % 7);
     snprintf(x->sala, sizeof x->sala, "I-%02d", i % 20);
   }
 
   double l = 0, h = 0;
   pdf_quadro_tamanho_pagina(&l, &h);
   assert(l == 842.0 && h == 595.0);
 
   /* quadro por dia */
   int total = pdf_quadro_dias_paginas(a, n, "Semana teste");
   printf("quadro por dia: %d paginas\n", total);
   assert(total >= 3);
   unsigned long hs[64];
   for (int p = 1; p <= total; p++) {
     long u = desenhar(0, a, n, p, total, &hs[p]);
     assert(u > 1000); /* a pagina tem conteudo */
     for (int q = 1; q < p; q++) assert(hs[p] != hs[q]); /* e e diferente das outras */
   }
   unsigned long h0;
   cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 842, 595);
   cairo_t *cr = cairo_create(s);
   assert(pdf_quadro_dias_desenhar(cr, a, n, "x", 0, total) == 0);       /* pagina invalida */
   assert(pdf_quadro_dias_desenhar(cr, a, n, "x", total + 1, total) == 0);
   cairo_destroy(cr);
   cairo_surface_destroy(s);
   (void)h0;
 
   /* o PDF normal continua igual depois de usar o modo por pagina */
   assert(pdf_quadro_por_dia(a, n, "Semana teste", NULL, "build/teste_paginas.pdf") == PDF_OK);
 
   /* horario do professor */
   int tp = pdf_horario_professor_paginas(a, n, "PROF 1", "Semana teste");
   printf("professor: %d pagina(s)\n", tp);
   assert(tp >= 1);
   for (int p = 1; p <= tp; p++) {
     unsigned long hh;
     assert(desenhar(1, a, n, p, tp, &hh) > 500);
   }
   assert(pdf_horario_professor_paginas(a, n, "NAO EXISTE", "x") == 0);
   assert(pdf_horario_professor_paginas(NULL, 0, "PROF 1", "x") == 0);
 
   puts("test_pdf_paginas: OK");
   return 0;
 }