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

A Fatia 1 está implementada no branch `work/phase-1`. Inclui captura imediata, persistência SQLite, classificação opcional, edição inline, conclusão, descarte consultável, desfazer, agendamento/migração sem duplicação e intercâmbio Markdown completo.

O GitHub Actions está verde: build Qt 6, 23 casos de teste automatizados e smoke test de inicialização QML. A próxima etapa é a validação de uso local. Monthly, Future, Index e busca pertencem à Fatia 2 e ainda não estão implementados.

A especificação consolidada está em [`docs/specification.md`](docs/specification.md). As decisões estão em [`docs/decisions.md`](docs/decisions.md).

## Sintaxe de captura

Os marcadores são opcionais. Texto sem marcador continua sendo uma linha válida.

| Marcador | Significado |
| --- | --- |
| `•` | Tarefa |
| `○` | Evento |
| `–` | Nota |
| `X` | Concluído |
| `*` | Prioridade |
| `!` | Inspiração |
| `#nome` | Coleção |
| `>2027-02` | Agendar para um mês |
| `>2027-02-15` | Agendar para um dia |

Exemplos:

```text
anotar consumo de energia
• comprar cabo
X * revisar antena
– ! ideia para o projeto
○ consulta às 14h
• * comprar conector #radio >2027-02-15
```

Aperte Enter para persistir a linha e preparar a próxima captura.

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
