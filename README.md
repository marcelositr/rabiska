# Rabiska

Uma folha eterna de digitação.

O Rabiska é um caderno digital de captura rápida: você abre, escreve na próxima linha e fecha. Sem escolher módulo, sem classificar antes de capturar e sem administrar o sistema.

Por dentro, existe um único registro, o `Entry`. Daily, Monthly, Future e Index não são lugares onde os dados moram; são apenas janelas para olhar os mesmos registros.

## Princípios

- Captura primeiro: abrir e escrever em até 2 segundos.
- Nenhuma classificação obrigatória.
- Um registro só, sem duplicação entre visões.
- Local-first e offline, sem conta ou nuvem obrigatória.
- Dados do usuário são do usuário: exportação completa em Markdown.
- Página, não sistema.

## Estado

A Fatia 1 está preservada no branch `work/phase-1`. A Fatia 2 está implementada no branch `work/phase-2`, partindo do mesmo commit validado da Fatia 1. As visões Monthly, Future, Index e busca estão acessíveis pela interface; coleções são derivadas dos registros, e o histórico de migração é exibido como marcador visual sem duplicar Entries. Build, testes automatizados e smoke test da interface passaram na CI do branch.

A Fatia 2 acrescenta Monthly, Future, Index e busca textual simples como consultas sobre os mesmos registros SQLite. Coleções são descobertas automaticamente e podem ser abertas pelo Index ou encontradas pela busca. Não há cópias de registros nem uma camada de cadastro de coleções.

A especificação consolidada está em [`docs/specification.md`](docs/specification.md). As decisões estão em [`docs/decisions.md`](docs/decisions.md).

## Sintaxe de captura

Os marcadores são opcionais. Texto sem marcador continua sendo uma linha válida.

| Marcador | Significado |
| --- | --- |
| `+` | Tarefa |
| `=` | Evento |
| `~` | Nota |
| `X` | Concluído |
| `*` | Prioridade |
| `!` | Inspiração |
| `#nome` | Coleção |
| `>2027-02` | Agendar para um mês |
| `>2027-02-15` | Agendar para um dia |

Exemplos:

```text
anotar consumo de energia
+ comprar cabo
X * revisar antena
~ ! ideia para o projeto
= consulta às 14h
+ * comprar conector #radio >2027-02-15
```

Regras importantes: marcadores de tipo precisam ser tokens isolados e somente um pode ser aplicado por linha. `X` e `!` só são reconhecidos na sequência inicial de metadados, antes do texto comum; no meio de frases permanecem texto. Uma linha formada apenas por marcadores e espaços não recebe metadados. A primeira hashtag válida vira coleção, hashtags seguintes ficam no texto e pontuação depois da hashtag é preservada. Destinos inválidos ficam literais; um único destino válido é aplicado mesmo acompanhado de destinos inválidos, enquanto dois destinos válidos permanecem literais. Não há aliases para `•`, `○` ou `–`.

Aperte Enter para persistir a linha e preparar a próxima captura.

## Teclado

- **Ctrl+L**: voltar o foco para a captura.
- **Ctrl+F**: abrir a Busca e focar o campo de pesquisa.
- **Ctrl+Z**: desfazer a última alteração persistida do registro, mesmo com foco na captura, na Busca ou no editor da linha. Não desfaz texto digitado nesses campos. Em diálogos modais, o atalho permanece com o campo do diálogo.
- **Enter** no diálogo de agendamento: confirmar o destino.
- **Esc** no diálogo: cancelar sem gravar.

## Stack

- C++20
- Qt 6 / QML
- SQLite
- CMake
- Qt Test

Linux primeiro; Android depois.

## Build

Requer CMake, Ninja, um compilador C++20 e Qt 6 com Quick, Sql e os módulos QML usados pela interface.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/rabiska
```

Testes:

```sh
ctest --test-dir build --output-on-failure
```

## Licença

GPL-3.0. Veja [`LICENSE`](LICENSE).
