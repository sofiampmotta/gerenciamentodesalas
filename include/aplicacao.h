#ifndef APLICACAO_H
#define APLICACAO_H

#include <stddef.h>
#include "salas.h"

typedef struct {
    Sala *salas;
    size_t quantidadeSalas;
    Reserva *reservas;
    size_t quantidadeReservas;
    Pendencia *pendencias;
    size_t quantidadePendencias;
    char caminhoSalas[512];
    char caminhoReservas[512];
    char caminhoPendencias[512];
} Aplicacao;

int aplicacao_iniciar(Aplicacao *app,
                      const char *caminhoSalas,
                      const char *caminhoReservas);
void aplicacao_finalizar(Aplicacao *app);

/* Aceita id 0 para sala nova e preenche o id gerado em caso de sucesso. */
int aplicacao_salvar_sala(Aplicacao *app, Sala *sala);
int aplicacao_editar_sala(Aplicacao *app, int id, Sala dadosNovos);
int aplicacao_excluir_sala(Aplicacao *app, int id);

int aplicacao_salvar_reserva(Aplicacao *app, Reserva reserva);
/* A persistencia é aplicada atomicamente, e os ids são atribidos posteriormente em caso de sucesso */
int aplicacao_salvar_reservas(Aplicacao *app, Reserva reservas[],
                              size_t quantidade);
int aplicacao_editar_reserva(Aplicacao *app, int id, Reserva dadosNovos);
int aplicacao_excluir_reserva(Aplicacao *app, int id);
/* Retorna 1 se houver conflito, 0 se estiver livre e -1 para argumentos
 * invalidos. */
int aplicacao_buscar_conflito_reserva(const Aplicacao *app,
                                      const Reserva *proposta, int ignorarId,
                                      Reserva *conflitante);

int aplicacao_adicionar_pendencias(Aplicacao *app, Pendencia novas[],
                                   size_t quantidade);
/* 1 = resolvida, 0 = nao foi possivel, -1 = reserva salva, pendencia mantida. */
int aplicacao_resolver_pendencia(Aplicacao *app, int id, int idSala);
int aplicacao_descartar_pendencia(Aplicacao *app, int id);

Sala *aplicacao_buscar_sala(Aplicacao *app, int id);
Reserva *aplicacao_buscar_reserva(Aplicacao *app, int id);

Aplicacao *aplicacao_padrao(void);
void aplicacao_padrao_finalizar(void);

#endif
