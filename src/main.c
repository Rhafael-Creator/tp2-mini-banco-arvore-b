#include "../include/banco.h"
#include "../include/btree.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    ArquivoDados dados;
    ArvoreB indice;
} Banco;

void fechar_banco(Banco *banco)
{
    btree_fechar(&banco->indice);
    dados_fechar(&banco->dados);
}

bool abrir_banco(Banco *atual, const char *nome, bool criar)
{
    char dat[69], idx[69];
    size_t tamanho = strlen(nome);
    if (tamanho == 0 || tamanho > 63 ||
        strspn(nome, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != tamanho)
        return false;

    snprintf(dat, sizeof dat, "%s.dat", nome);
    snprintf(idx, sizeof idx, "%s.idx", nome);
    Banco novo = {0};

    if (criar) {
        novo.dados.arquivo = fopen(dat, "w+bx");
        if (!novo.dados.arquivo)
            return false;
        if (!btree_criar(idx, &novo.indice)) {
            dados_fechar(&novo.dados);
            remove(dat);
            return false;
        }
    } else {
        if (!dados_abrir(dat, &novo.dados))
            return false;
        if (!btree_abrir(idx, &novo.indice)) {
            dados_fechar(&novo.dados);
            return false;
        }
    }

    fechar_banco(atual);
    *atual = novo;
    return true;
}

char *pular_espacos(char *p)
{
    while (isspace((unsigned char)*p))
        p++;
    return p;
}

char *ler_palavra(char **linha)
{
    char *inicio = pular_espacos(*linha);
    char *p = inicio;
    while (*p && !isspace((unsigned char)*p))
        p++;
    if (*p)
        *p++ = '\0';
    *linha = p;
    return inicio;
}

bool ler_id(char **linha, int *id)
{
    char *inicio = ler_palavra(linha);
    char *fim;
    errno = 0;
    long valor = strtol(inicio, &fim, 10);
    if (fim == inicio || *fim || errno == ERANGE || valor < INT_MIN || valor > INT_MAX)
        return false;
    *id = (int)valor;
    return true;
}

bool ler_texto(char **linha, char *destino, size_t capacidade)
{
    char *inicio = pular_espacos(*linha);
    if (*inicio != '"')
        return false;
    inicio++;
    char *fim = strchr(inicio, '"');
    if (!fim || fim == inicio || (size_t)(fim - inicio) >= capacidade ||
        (fim[1] && !isspace((unsigned char)fim[1])))
        return false;
    memcpy(destino, inicio, (size_t)(fim - inicio));
    destino[fim - inicio] = '\0';
    *linha = fim + 1;
    return true;
}

bool executar_registro(Banco *banco, char *linha, const char *comando)
{
    bool inserir = strcmp(comando, "INSERT") == 0;
    bool atualizar = strcmp(comando, "UPDATE") == 0;
    Registro novo = {0};
    if (!ler_id(&linha, &novo.id) ||
        ((inserir || atualizar) &&
         (!ler_texto(&linha, novo.nome, sizeof novo.nome) ||
          !ler_texto(&linha, novo.curso, sizeof novo.curso))) ||
        *pular_espacos(linha)) {
        printf("Sintaxe invalida.\n");
        return true;
    }

    int64_t offset;
    bool achou = btree_buscar(&banco->indice, novo.id, &offset);
    if (inserir) {
        if (achou) {
            printf("ID ja cadastrado.\n");
            return true;
        }
        novo.ativo = 1;
        if (!dados_inserir(&banco->dados, &novo, &offset))
            return false;
        if (!btree_inserir(&banco->indice, novo.id, offset)) {
            novo.ativo = 0;
            dados_gravar(&banco->dados, offset, &novo);
            return false;
        }
        printf("Registro inserido.\n");
        return true;
    }

    if (!achou) {
        printf("ID nao encontrado.\n");
        return true;
    }

    Registro registro;
    if (!dados_ler(&banco->dados, offset, &registro) ||
        !registro.ativo || registro.id != novo.id)
        return false;

    if (atualizar) {
        novo.ativo = registro.ativo;
        if (!dados_gravar(&banco->dados, offset, &novo))
            return false;
        printf("Registro atualizado.\n");
    } else if (strcmp(comando, "DELETE") == 0) {
        if (!btree_remover(&banco->indice, registro.id))
            return false;
        registro.ativo = 0;
        if (!dados_gravar(&banco->dados, offset, &registro))
            return false;
        printf("Registro removido.\n");
    } else {
        printf("ID: %d | Nome: %s | Curso: %s\n",
               registro.id, registro.nome, registro.curso);
    }
    return true;
}

int main(int argc, char **argv)
{
    Banco banco = {0};
    if (argc > 2 || (argc == 2 && !abrir_banco(&banco, argv[1], false))) {
        fprintf(stderr, "Uso: %s [nome_de_um_banco_existente]\n", argv[0]);
        return EXIT_FAILURE;
    }

    char linha[256];
    int resultado = EXIT_SUCCESS;
    while (fgets(linha, sizeof linha, stdin)) {
        if (!strchr(linha, '\n') && !feof(stdin)) {
            int c;
            while ((c = getchar()) != '\n' && c != EOF) {}
            printf("Linha muito longa.\n");
            continue;
        }

        char *args = linha;
        char *comando = ler_palavra(&args);
        if (!*comando)
            continue;
        if (strcmp(comando, "EXIT") == 0 && !*pular_espacos(args))
            break;

        bool criar = strcmp(comando, "CREATE") == 0;
        if (criar || strcmp(comando, "OPEN") == 0) {
            char *nome = ler_palavra(&args);
            if (*pular_espacos(args) || !abrir_banco(&banco, nome, criar))
                printf("Falha ao %s banco.\n", criar ? "criar" : "abrir");
            else
                printf("Banco %s.\n", criar ? "criado" : "aberto");
        } else if (!banco.dados.arquivo) {
            printf("Use CREATE <nome> ou OPEN <nome>.\n");
        } else if (strcmp(comando, "LIST") == 0 && !*pular_espacos(args)) {
            dados_listar(&banco.dados);
        } else if (strcmp(comando, "SHOW") == 0 &&
                   strcmp(ler_palavra(&args), "INDEX") == 0 && !*pular_espacos(args)) {
            btree_imprimir(&banco.indice);
        } else if (strcmp(comando, "SELECT") == 0 || strcmp(comando, "INSERT") == 0 ||
                   strcmp(comando, "UPDATE") == 0 || strcmp(comando, "DELETE") == 0) {
            if (!executar_registro(&banco, args, comando)) {
                fprintf(stderr, "Falha de dados ou indice. Sessao encerrada.\n");
                resultado = EXIT_FAILURE;
                break;
            }
        } else {
            printf("Comando invalido.\n");
        }
    }
    fechar_banco(&banco);
    return resultado;
}
