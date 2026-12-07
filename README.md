# Trabalho Prático 2 — Mini Banco de Dados com Árvore B

CCF 212 · Algoritmos e Estruturas de Dados II · UFV Campus Florestal

O programa armazena registros de alunos e usa uma Árvore B persistente para localizar cada ID. A base é a prática de Árvore B da disciplina. A aplicação reaproveita a representação das páginas, a busca e a inserção da prática e acrescenta remoção, atualização e comandos textuais.

## Compilar e executar

Execute na raiz do repositório, com GCC e C11.

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic src/*.c -o minibanco
./minibanco
```

Para reabrir diretamente um banco já criado, use `./minibanco alunos` no mesmo diretório onde estão os arquivos.

## Arquivos

| Arquivo | Função |
| --- | --- |
| `src/main.c` | Interpreta os comandos e coordena dados e índice. |
| `src/banco.c`, `include/banco.h` | Declaram o registro e implementam a leitura e a escrita no arquivo de dados. |
| `src/btree.c`, `include/btree.h` | Definem as páginas e implementam busca, inserção, remoção e visualização da Árvore B. |
| `<nome>.dat` | Guarda os registros completos, incluindo a marca de registro ativo. |
| `<nome>.idx` | Guarda o cabeçalho com a raiz e as páginas com chaves, offsets e filhos. |

## Comandos

| Comando | Operação |
| --- | --- |
| `CREATE alunos` | Cria e seleciona um banco. Preserva os arquivos de um banco já existente. |
| `OPEN alunos` | Reabre os dois arquivos do banco existente. |
| `INSERT 10 "Ana Silva" "Computacao"` | Insere um registro. IDs ativos são únicos. |
| `SELECT 10` | Localiza o registro pelo índice. |
| `UPDATE 10 "Ana Souza" "Sistemas de Informacao"` | Atualiza nome e curso no mesmo offset. |
| `DELETE 10` | Remove a chave do índice e marca o registro como inativo. |
| `LIST` | Exibe registros ativos na ordem do arquivo de dados. |
| `SHOW INDEX` | Exibe as páginas alcançáveis a partir da raiz. |
| `EXIT` | Fecha o banco e encerra a sessão. |

Escreva os comandos em maiúsculas. Use aspas duplas em nomes e cursos. Os limites são 59 bytes para nome e 39 bytes para curso. O nome do banco aceita até 63 caracteres entre letras ASCII, dígitos, hífen e sublinhado.

## Demonstração

Use um nome de banco novo. As cinco primeiras inserções promovem 30 para uma nova raiz. A inserção de 60 seguida da remoção de 10 faz o irmão direito emprestar uma chave. Ao remover 20, as folhas se fundem e a altura diminui.

```text
CREATE alunos
INSERT 10 "Ana" "Computacao"
INSERT 20 "Bruno" "Computacao"
INSERT 30 "Carlos" "Engenharia"
INSERT 40 "Daniela" "Matematica"
INSERT 50 "Elisa" "Computacao"
SHOW INDEX
INSERT 60 "Fabio" "Computacao"
DELETE 10
SHOW INDEX
DELETE 20
SHOW INDEX
SELECT 40
UPDATE 40 "Daniela Silva" "Computacao"
SELECT 999
LIST
EXIT
```

Em uma nova execução, use `OPEN alunos` e `SELECT 40`. O resultado deve mostrar Daniela Silva. `SELECT 20` deve indicar que o ID não foi encontrado.

As páginas e os registros são escritos como estruturas binárias nativas. Reabra os arquivos com uma compilação compatível. A sessão pressupõe acesso exclusivo ao par de arquivos. A implementação grava cada página modificada e fecha os arquivos ao sair. Uma falha de E/S ou queda de energia durante uma operação que modifica várias páginas pode exigir recuperação manual. Páginas liberadas e registros inativos continuam ocupando espaço.

## Relatório técnico

[Relatório do TP2 em PDF](docs/Relatorio_Tecnico_TP2_Arvore_B.pdf)
