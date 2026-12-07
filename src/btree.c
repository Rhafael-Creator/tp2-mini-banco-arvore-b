#include "../include/btree.h"

#include <limits.h>
#include <string.h>

static long offset_pagina(long numero)
{
    long tamanho_cabecalho = sizeof(CabecalhoIndice);
    long tamanho_pagina = sizeof(PaginaB);
    if (numero > (LONG_MAX - tamanho_cabecalho) / tamanho_pagina) {
        return -1;
    }

    return tamanho_cabecalho + numero * tamanho_pagina;
}

static void pagina_inicializar(PaginaB *pagina, bool folha)
{
    memset(pagina, 0, sizeof(*pagina));
    pagina->folha = folha;

    for (int i = 0; i < MAX_CHAVES; i++) {
        pagina->offsets_dados[i] = -1;
    }

    for (int i = 0; i < MAX_FILHOS; i++) {
        pagina->filhos[i] = PAGINA_NULA;
    }
}

static bool salvar_cabecalho(ArvoreB *arvore)
{
    if (fseek(arvore->arquivo, 0, SEEK_SET) != 0) {
        return false;
    }

    if (fwrite(
        &arvore->cabecalho,
        sizeof(CabecalhoIndice),
        1,
        arvore->arquivo
    ) != 1) {
        return false;
    }

    return fflush(arvore->arquivo) == 0;
}

bool btree_criar(const char *nome_arquivo, ArvoreB *arvore)
{
    arvore->arquivo = fopen(nome_arquivo, "w+bx");

    if (arvore->arquivo == NULL) {
        return false;
    }

    arvore->cabecalho.raiz = PAGINA_NULA;
    arvore->cabecalho.proxima_pagina = 0;

    if (!salvar_cabecalho(arvore)) {
        fclose(arvore->arquivo);
        arvore->arquivo = NULL;
        return false;
    }

    return true;
}

bool btree_abrir(const char *nome_arquivo, ArvoreB *arvore)
{
    arvore->arquivo = fopen(nome_arquivo, "r+b");

    if (arvore->arquivo == NULL) {
        return false;
    }

    rewind(arvore->arquivo);

    if (fread(
        &arvore->cabecalho,
        sizeof(CabecalhoIndice),
        1,
        arvore->arquivo
    ) != 1) {
        fclose(arvore->arquivo);
        arvore->arquivo = NULL;
        return false;
    }

    return true;
}

void btree_fechar(ArvoreB *arvore)
{
    if (arvore != NULL && arvore->arquivo != NULL) {
        salvar_cabecalho(arvore);
        fclose(arvore->arquivo);
        arvore->arquivo = NULL;
    }
}

bool btree_ler_pagina(ArvoreB *arvore, int numero, PaginaB *pagina)
{
    if (
        arvore == NULL ||
        arvore->arquivo == NULL ||
        pagina == NULL ||
        numero < 0
    ) {
        return false;
    }

    long offset = offset_pagina(numero);
    if (offset < 0 || fseek(arvore->arquivo, offset, SEEK_SET) != 0) {
        return false;
    }

    return fread(pagina, sizeof(PaginaB), 1, arvore->arquivo) == 1 &&
           pagina->quantidade >= 0 && pagina->quantidade <= MAX_CHAVES;
}

bool btree_escrever_pagina(
    ArvoreB *arvore,
    int numero,
    const PaginaB *pagina
)
{
    if (
        arvore == NULL ||
        arvore->arquivo == NULL ||
        pagina == NULL ||
        numero < 0
    ) {
        return false;
    }

    long offset = offset_pagina(numero);
    if (offset < 0 || fseek(arvore->arquivo, offset, SEEK_SET) != 0) {
        return false;
    }

    if (fwrite(pagina, sizeof(PaginaB), 1, arvore->arquivo) != 1) {
        return false;
    }

    return fflush(arvore->arquivo) == 0;
}

int btree_alocar_pagina(ArvoreB *arvore, const PaginaB *pagina)
{
    if (arvore == NULL || arvore->arquivo == NULL || pagina == NULL) {
        return PAGINA_NULA;
    }

    int numero = arvore->cabecalho.proxima_pagina;
    if (numero == INT_MAX || !btree_escrever_pagina(arvore, numero, pagina)) {
        return PAGINA_NULA;
    }

    arvore->cabecalho.proxima_pagina++;
    if (!salvar_cabecalho(arvore)) {
        arvore->cabecalho.proxima_pagina = numero;
        return PAGINA_NULA;
    }

    return numero;
}

static int encontrar_posicao(const PaginaB *pagina, int chave)
{
    int posicao = 0;

    while (posicao < pagina->quantidade && pagina->chaves[posicao] < chave) {
        posicao++;
    }

    return posicao;
}

static bool inserir_na_pagina_sem_overflow(
    PaginaB *pagina,
    int posicao,
    int chave,
    int64_t offset_dados,
    int filho_direito
)
{
    if (pagina->quantidade == MAX_CHAVES) {
        return false;
    }

    for (int i = pagina->quantidade; i > posicao; i--) {
        pagina->chaves[i] = pagina->chaves[i - 1];
        pagina->offsets_dados[i] = pagina->offsets_dados[i - 1];
        pagina->filhos[i + 1] = pagina->filhos[i];
    }

    pagina->chaves[posicao] = chave;
    pagina->offsets_dados[posicao] = offset_dados;
    pagina->filhos[posicao + 1] = filho_direito;
    pagina->quantidade++;

    return true;
}

static bool dividir_e_inserir(
    ArvoreB *arvore,
    int numero_pagina,
    PaginaB *pagina,
    int posicao,
    int chave,
    int64_t offset_dados,
    int filho_direito,
    Promocao *resultado
)
{
    int chaves[MAX_CHAVES + 1];
    int64_t offsets[MAX_CHAVES + 1];
    int filhos[MAX_FILHOS + 1];

    memcpy(chaves, pagina->chaves, sizeof(pagina->chaves));
    memcpy(offsets, pagina->offsets_dados, sizeof(pagina->offsets_dados));
    memcpy(filhos, pagina->filhos, sizeof(pagina->filhos));

    for (int i = MAX_CHAVES; i > posicao; i--) {
        chaves[i] = chaves[i - 1];
        offsets[i] = offsets[i - 1];
        filhos[i + 1] = filhos[i];
    }
    chaves[posicao] = chave;
    offsets[posicao] = offset_dados;
    filhos[posicao + 1] = filho_direito;

    PaginaB esquerda, direita;
    pagina_inicializar(&esquerda, pagina->folha);
    pagina_inicializar(&direita, pagina->folha);
    esquerda.quantidade = ORDEM;
    direita.quantidade = ORDEM;

    for (int i = 0; i < ORDEM; i++) {
        esquerda.chaves[i] = chaves[i];
        esquerda.offsets_dados[i] = offsets[i];
        direita.chaves[i] = chaves[ORDEM + 1 + i];
        direita.offsets_dados[i] = offsets[ORDEM + 1 + i];
    }

    if (!pagina->folha) {
        for (int i = 0; i <= ORDEM; i++) {
            esquerda.filhos[i] = filhos[i];
            direita.filhos[i] = filhos[ORDEM + 1 + i];
        }
    }

    int numero_direita = btree_alocar_pagina(arvore, &direita);
    if (numero_direita == PAGINA_NULA ||
        !btree_escrever_pagina(arvore, numero_pagina, &esquerda)) {
        return false;
    }

    *resultado = (Promocao){true, chaves[ORDEM], offsets[ORDEM], numero_direita};
    return true;
}

static bool inserir_recursivo(
    ArvoreB *arvore,
    int numero_pagina,
    int chave,
    int64_t offset_dados,
    Promocao *resultado
)
{
    resultado->promoveu = false;

    PaginaB pagina;
    if (!btree_ler_pagina(arvore, numero_pagina, &pagina)) {
        return false;
    }

    int posicao = encontrar_posicao(&pagina, chave);
    if (posicao < pagina.quantidade && pagina.chaves[posicao] == chave) {
        return false;
    }

    int filho_direito = PAGINA_NULA;
    if (!pagina.folha) {
        Promocao promocao;
        if (!inserir_recursivo(arvore, pagina.filhos[posicao], chave,
                              offset_dados, &promocao)) {
            return false;
        }

        if (!promocao.promoveu) {
            return true;
        }

        chave = promocao.chave;
        offset_dados = promocao.offset_dados;
        filho_direito = promocao.nova_pagina_direita;
    }

    if (inserir_na_pagina_sem_overflow(&pagina, posicao, chave, offset_dados,
                                     filho_direito)) {
        return btree_escrever_pagina(arvore, numero_pagina, &pagina);
    }

    return dividir_e_inserir(arvore, numero_pagina, &pagina, posicao,
                            chave, offset_dados, filho_direito, resultado);
}

bool btree_buscar(
    ArvoreB *arvore,
    int chave,
    int64_t *offset_dados
)
{
    if (arvore == NULL || arvore->arquivo == NULL) {
        return false;
    }

    int numero_pagina = arvore->cabecalho.raiz;
    while (numero_pagina != PAGINA_NULA) {
        PaginaB pagina;
        if (!btree_ler_pagina(arvore, numero_pagina, &pagina)) {
            return false;
        }

        int posicao = encontrar_posicao(&pagina, chave);
        if (posicao < pagina.quantidade && pagina.chaves[posicao] == chave) {
            if (offset_dados != NULL) {
                *offset_dados = pagina.offsets_dados[posicao];
            }
            return true;
        }

        if (pagina.folha) {
            return false;
        }

        numero_pagina = pagina.filhos[posicao];
    }

    return false;
}

bool btree_inserir(
    ArvoreB *arvore,
    int chave,
    int64_t offset_dados
)
{
    if (arvore == NULL || arvore->arquivo == NULL) {
        return false;
    }

    int raiz_antiga = arvore->cabecalho.raiz;
    PaginaB nova_raiz;
    if (raiz_antiga == PAGINA_NULA) {
        pagina_inicializar(&nova_raiz, true);
        inserir_na_pagina_sem_overflow(&nova_raiz, 0, chave, offset_dados,
                                     PAGINA_NULA);
    } else {
        Promocao promocao;
        if (!inserir_recursivo(arvore, raiz_antiga, chave, offset_dados,
                              &promocao)) {
            return false;
        }

        if (!promocao.promoveu) {
            return true;
        }

        pagina_inicializar(&nova_raiz, false);
        nova_raiz.filhos[0] = raiz_antiga;
        inserir_na_pagina_sem_overflow(&nova_raiz, 0, promocao.chave,
                                     promocao.offset_dados,
                                     promocao.nova_pagina_direita);
    }

    int numero_raiz = btree_alocar_pagina(arvore, &nova_raiz);
    if (numero_raiz == PAGINA_NULA) {
        return false;
    }

    arvore->cabecalho.raiz = numero_raiz;
    if (!salvar_cabecalho(arvore)) {
        arvore->cabecalho.raiz = raiz_antiga;
        return false;
    }

    return true;
}

static void copiar_entrada(PaginaB *destino, int d, const PaginaB *origem, int o)
{
    destino->chaves[d] = origem->chaves[o];
    destino->offsets_dados[d] = origem->offsets_dados[o];
}

static void retirar_entrada(PaginaB *pagina, int pos)
{
    for (int i = pos; i + 1 < pagina->quantidade; i++) {
        copiar_entrada(pagina, i, pagina, i + 1);
        pagina->filhos[i + 1] = pagina->filhos[i + 2];
    }
    pagina->quantidade--;
}

static bool reparar_filho(ArvoreB *arvore, PaginaB *pai, int pos)
{
    PaginaB filho, esquerda, direita;
    int numero = pai->filhos[pos];
    int numero_esq = pos > 0 ? pai->filhos[pos - 1] : PAGINA_NULA;
    int numero_dir = pos < pai->quantidade ? pai->filhos[pos + 1] : PAGINA_NULA;

    if (!btree_ler_pagina(arvore, numero, &filho))
        return false;
    if (filho.quantidade >= ORDEM)
        return true;

    if (numero_esq != PAGINA_NULA) {
        if (!btree_ler_pagina(arvore, numero_esq, &esquerda))
            return false;
        if (esquerda.quantidade > ORDEM) {
            int separador = pos - 1;
            int ultimo = esquerda.quantidade - 1;
            inserir_na_pagina_sem_overflow(&filho, 0, pai->chaves[separador],
                pai->offsets_dados[separador], filho.filhos[0]);
            filho.filhos[0] = esquerda.filhos[ultimo + 1];
            copiar_entrada(pai, separador, &esquerda, ultimo);
            esquerda.quantidade--;
            return btree_escrever_pagina(arvore, numero_esq, &esquerda) &&
                   btree_escrever_pagina(arvore, numero, &filho);
        }
    }

    if (numero_dir != PAGINA_NULA) {
        if (!btree_ler_pagina(arvore, numero_dir, &direita))
            return false;
        if (direita.quantidade > ORDEM) {
            inserir_na_pagina_sem_overflow(&filho, filho.quantidade,
                pai->chaves[pos], pai->offsets_dados[pos], direita.filhos[0]);
            copiar_entrada(pai, pos, &direita, 0);
            direita.filhos[0] = direita.filhos[1];
            retirar_entrada(&direita, 0);
            return btree_escrever_pagina(arvore, numero_dir, &direita) &&
                   btree_escrever_pagina(arvore, numero, &filho);
        }
    }

    /* Funde duas páginas vizinhas usando o separador do pai. */
    int separador = pos;
    if (numero_esq != PAGINA_NULA) {
        direita = filho;
        numero = numero_esq;
        separador--;
    } else {
        esquerda = filho;
    }

    inserir_na_pagina_sem_overflow(&esquerda, esquerda.quantidade,
        pai->chaves[separador], pai->offsets_dados[separador], direita.filhos[0]);
    for (int i = 0; i < direita.quantidade; i++) {
        inserir_na_pagina_sem_overflow(&esquerda, esquerda.quantidade,
            direita.chaves[i], direita.offsets_dados[i], direita.filhos[i + 1]);
    }
    retirar_entrada(pai, separador);
    return btree_escrever_pagina(arvore, numero, &esquerda);
}

static bool remover_recursivo(ArvoreB *arvore, int numero, int chave)
{
    PaginaB pagina;
    if (!btree_ler_pagina(arvore, numero, &pagina))
        return false;

    int pos = encontrar_posicao(&pagina, chave);
    bool achou = pos < pagina.quantidade && pagina.chaves[pos] == chave;
    if (pagina.folha) {
        if (!achou)
            return false;
        retirar_entrada(&pagina, pos);
    } else {
        if (achou) {
            /* O maior valor da subárvore esquerda substitui a chave interna. */
            PaginaB anterior;
            int descendente = pagina.filhos[pos];
            do {
                if (!btree_ler_pagina(arvore, descendente, &anterior) ||
                    anterior.quantidade == 0)
                    return false;
                descendente = anterior.filhos[anterior.quantidade];
            } while (!anterior.folha);

            copiar_entrada(&pagina, pos, &anterior, anterior.quantidade - 1);
            chave = pagina.chaves[pos];
        }
        if (!remover_recursivo(arvore, pagina.filhos[pos], chave) ||
            !reparar_filho(arvore, &pagina, pos))
            return false;
    }

    return btree_escrever_pagina(arvore, numero, &pagina);
}

bool btree_remover(ArvoreB *arvore, int chave)
{
    int numero = arvore->cabecalho.raiz;
    PaginaB raiz;
    if (numero == PAGINA_NULA || !remover_recursivo(arvore, numero, chave) ||
        !btree_ler_pagina(arvore, numero, &raiz))
        return false;

    if (raiz.quantidade == 0) {
        arvore->cabecalho.raiz = raiz.folha ? PAGINA_NULA : raiz.filhos[0];
        return salvar_cabecalho(arvore);
    }
    return true;
}

static void imprimir_recursivo(
    ArvoreB *arvore,
    int numero_pagina,
    int nivel
)
{
    if (numero_pagina == PAGINA_NULA) {
        return;
    }

    PaginaB pagina;

    if (!btree_ler_pagina(arvore, numero_pagina, &pagina)) {
        return;
    }

    for (int i = 0; i < nivel; i++) {
        printf("  ");
    }

    printf("Pagina %d (%d chaves): [", numero_pagina, pagina.quantidade);

    for (int i = 0; i < pagina.quantidade; i++) {
        if (i > 0) {
            printf(" | ");
        }

        printf("%d", pagina.chaves[i]);
    }

    printf("]");

    if (pagina.folha) {
        printf(" (folha)");
    } else {
        printf(" Filhos: [");
        for (int i = 0; i <= pagina.quantidade; i++)
            printf("%s%d", i == 0 ? "" : " ", pagina.filhos[i]);
        printf("]");
    }

    printf("\n");

    if (!pagina.folha) {
        for (int i = 0; i <= pagina.quantidade; i++) {
            imprimir_recursivo(
                arvore,
                pagina.filhos[i],
                nivel + 1
            );
        }
    }
}

void btree_imprimir(ArvoreB *arvore)
{
    if (arvore->cabecalho.raiz == PAGINA_NULA) {
        printf("(arvore vazia)\n");
        return;
    }

    imprimir_recursivo(
        arvore,
        arvore->cabecalho.raiz,
        0
    );
}
