#ifndef BANCO_H
#define BANCO_H
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
typedef struct
{
    int id;
    char nome[60];
    char curso[40];
    int ativo;
} Registro;
typedef struct
{
    FILE *arquivo;
} ArquivoDados;
bool dados_abrir(const char *, ArquivoDados *);
void dados_fechar(ArquivoDados *);
bool dados_inserir(ArquivoDados *, const Registro *, int64_t *);
bool dados_ler(ArquivoDados *, int64_t, Registro *);
bool dados_gravar(ArquivoDados *, int64_t, const Registro *);
void dados_listar(ArquivoDados *);
#endif
