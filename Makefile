CC = gcc
CLANG_FORMAT = clang-format
TARGET = bin/programa
C_FILES = $(wildcard src/*.c gui/*.c tests/*.c)

CFLAGS = -Wall -Wextra -Iinclude -Igui $(shell pkg-config --cflags gtk4)
LDLIBS = $(shell pkg-config --libs gtk4)

SRC_GUI = $(wildcard gui/*.c)
SRC_CORE = $(filter-out src/main.c,$(wildcard src/*.c))
OBJ_GUI = $(SRC_GUI:gui/%.c=obj/gui/%.o)
OBJ_CORE = $(SRC_CORE:src/%.c=obj/src/%.o)
OBJ = $(OBJ_GUI) $(OBJ_CORE)

$(TARGET): $(OBJ)
	@mkdir -p bin
	$(CC) -o $@ $^ $(LDLIBS)

obj/gui/%.o: gui/%.c
	@mkdir -p obj/gui
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

obj/src/%.o: src/%.c
	@mkdir -p obj/src
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

clean:
	rm -rf obj bin/programa bin/programa.exe

# recompila quando um .h muda (arquivos .d gerados por -MMD)
-include $(OBJ:.o=.d)


# ---------------------------------------------------------------- Testes
# Testes de persistencia e exportacao.
# Rodam dentro de build/ para nao sujar a raiz do projeto.
TEST_BIN = build/test_persistencia
TEST_EXPORT_BIN = build/test_exportacao
TEST_PDF_BIN = build/test_pdf_quadro
TEST_LEITOR_BIN = build/test_leitor_pdf

$(TEST_BIN): src/persistencia.c src/alocacao.c src/aplicacao.c tests/test_persistencia.c include/persistencia.h include/salas.h include/alocacao.h include/aplicacao.h
	@mkdir -p build
	$(CC) -std=c99 -Wall -Wextra -Iinclude src/persistencia.c src/alocacao.c src/aplicacao.c tests/test_persistencia.c -o $@

$(TEST_EXPORT_BIN): src/exportacao.c tests/test_exportacao.c include/exportacao.h
	@mkdir -p build
	$(CC) -std=c99 -Wall -Wextra -Iinclude $(shell pkg-config --cflags gtk4) src/exportacao.c tests/test_exportacao.c -o $@ $(shell pkg-config --libs gtk4)

$(TEST_PDF_BIN): src/pdf_quadro.c tests/test_pdf_quadro.c include/pdf_quadro.h
	@mkdir -p build
	$(CC) -std=c99 -Wall -Wextra -Iinclude $(shell pkg-config --cflags cairo cairo-pdf) src/pdf_quadro.c tests/test_pdf_quadro.c -o $@ $(shell pkg-config --libs cairo cairo-pdf)

$(TEST_LEITOR_BIN): src/leitor_pdf.c src/persistencia.c src/alocacao.c src/aplicacao.c tests/test_leitor_pdf.c include/leitor_pdf.h include/persistencia.h include/aplicacao.h
	@mkdir -p build
	$(CC) -std=c99 -Wall -Wextra -Iinclude src/leitor_pdf.c src/persistencia.c src/alocacao.c src/aplicacao.c tests/test_leitor_pdf.c -o $@

test: $(TEST_BIN) $(TEST_EXPORT_BIN) $(TEST_PDF_BIN) $(TEST_LEITOR_BIN)
	cd build && ./test_persistencia && ./test_exportacao && ./test_pdf_quadro && ./test_leitor_pdf

format:
	$(CLANG_FORMAT) --style=LLVM -i $(C_FILES)

.PHONY: clean test format