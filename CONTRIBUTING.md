# Contribuindo com o Rabiska

O Rabiska é uma folha eterna de digitação. Antes de propor uma funcionalidade, confira se ela preserva os princípios do projeto:

- captura sem classificação obrigatória;
- um único registro, sem duplicação entre visões;
- Daily, Monthly, Future e Index como consultas;
- local-first, offline e sem conta obrigatória;
- dados exportáveis em Markdown;
- sensação de página, não de sistema.

Funcionalidade que exige formulário, classificação antes de capturar ou manutenção constante provavelmente está errada para este produto.

## Desenvolvimento

Requer CMake, compilador C++20 e Qt 6 com Quick, Sql e Test.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## Pull requests

- Explique o problema antes da solução.
- Mantenha a mudança pequena e testável.
- Inclua testes para regras de captura, migração, visões e importação/exportação quando elas forem afetadas.
- Registre decisões novas em `docs/decisions.md`.
