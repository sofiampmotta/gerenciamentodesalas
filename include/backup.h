#ifndef BACKUP_H
#define BACKUP_H

#include "aplicacao.h"
#include <stddef.h>

/* Copia salas, reservas e pendencias para uma subpasta datada, por exemplo
 *   data/backups/20261201-064500_importacao/
 * 'motivo' entra no nome da pasta (ex.: "importacao"; so letras e numeros).
 * Arquivos que ainda nao existem sao simplesmente pulados.
 * Se 'pasta_saida' nao for NULL, recebe o caminho da pasta criada.
 * Retorna 0 em sucesso e -1 em erro (nada do original e alterado). */
int backup_criar(const Aplicacao *app, const char *motivo, char *pasta_saida,
                 size_t tam);

#endif