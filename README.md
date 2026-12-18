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

Projeto em início de implementação da Fatia 1: captura imediata, persistência local em SQLite, concluir/descartar/editar/desfazer, agendar/migrar sem duplicar e exportar/reimportar Markdown.

A especificação consolidada está em [`docs/specification.md`](docs/specification.md). As decisões já fechadas estão em [`docs/decisions.md`](docs/decisions.md).

## Stack

- C++20
- Qt 6 / QML
- SQLite
- CMake
- Qt Test

Linux primeiro; Android depois.

## Build

Requer CMake, um compilador C++20 e Qt 6 com os módulos Quick e Sql.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/rabiska
```

## Licença

GPL-3.0. Veja [`LICENSE`](LICENSE).
