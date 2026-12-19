# Contribuindo com o Rabiska

O Rabiska é uma folha eterna de digitação. Antes de propor uma funcionalidade, confira se ela preserva:

- captura sem classificação obrigatória;
- um único registro, sem duplicação entre visões;
- Hoje, Mês, Futuro, Índice, Busca e Coleção como consultas;
- uso local e offline;
- dados exportáveis em Markdown;
- sensação de página, não de sistema.

Mudanças que adicionem etapas antes da captura ou manutenção constante precisam de uma justificativa clara.

## Desenvolvimento

Requisitos: CMake 3.21+, Ninja, compilador C++20, Qt 6.4+ com Quick, Sql e Test, plugin SQL SQLite e módulos QML usados pela interface.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

O smoke da interface pode ser executado em ambiente gráfico offscreen com `QT_QPA_PLATFORM=offscreen RABISKA_CI_SMOKE=1 ./build/rabiska`. O smoke isola HOME, diretórios XDG, banco e configurações em uma pasta temporária.

## Pull requests

- Explique o problema antes da solução.
- Mantenha a mudança pequena e testável.
- Inclua ou atualize testes para regras de captura, migração, visões, concorrência e importação/exportação quando afetadas.
- Atualize `docs/specification.md` quando o comportamento observável mudar e `docs/decisions.md` quando uma decisão técnica ou de produto mudar.
- Não altere silenciosamente o formato Markdown, o schema ou a sintaxe de captura.

Até que o PR consolidado da Etapa 6 seja integrado à `main`, a branch base de desenvolvimento é `perf/qml-cache-keyboard-accessibility`. Novas branches de trabalho relacionadas devem partir dela; a branch `docs/linux-install-distribution` é a branch de entrega desta etapa. Depois do merge, use `main` como base.

