# Decisões do Rabiska

Decisões fechadas antes da implementação da Fatia 1.

## Produto

- O Rabiska não é DayMark 2.0 nem refatoração do DayMark.
- A tese é a folha eterna: um rio único de linhas, um registro só e visões como consultas.
- O teste principal do MVP é o usuário abrir e querer escrever.
- Nome do projeto: **Rabiska**.

## Stack e plataformas

- C++20 + Qt 6/QML + SQLite + CMake.
- Qt Test no início; FTS5 só se a busca simples não der conta.
- Sem ORM, sem gerenciador de estado externo e sem dependência sem justificativa concreta.
- Linux primeiro; Android depois.

## Dados

- SQLite é a fonte da verdade operacional.
- Markdown `.md` é importação/exportação, não sincronização automática.
- `kind = 0` representa linha comum e substitui a ideia anterior de `kind = NULL`.
- Apenas aberto, concluído e descartado são status persistidos.
- Agendado e migrado são derivados de destino e histórico.
- Uma coleção por linha no MVP.
- Sem `archived_at`, arquivamento ou exclusão permanente no MVP.

## Segurança

- Bloqueio e criptografia ficam fora do MVP.
- Nenhuma senha entre o usuário e a linha de captura.

## Processo

- Nada de looping de especificação.
- Dúvida menor durante a implementação se resolve pela opção mais simples que preserve captura sem classificação, um registro só e visões como consultas.
- Decisões tomadas durante a implementação devem ser registradas neste arquivo.
