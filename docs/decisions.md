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

## Decisões de implementação

- A pilha de desfazer guarda os IDs dos eventos de histórico da sessão. O histórico permanece no SQLite; a pilha de ações não é restaurada após reiniciar.
- Os blocos cercados como `yaml` no Markdown usam objetos JSON, que são um subconjunto válido de YAML 1.2. Isso mantém o formato legível e permite validar/importar sem adicionar uma dependência YAML.
- A importação remapeia `sort_order` quando necessário e aplica o mesmo remapeamento aos snapshots do histórico. Reimportar o mesmo arquivo continua idempotente.
- A interface QML é incorporada como recurso Qt explícito para manter o carregamento consistente nas versões Qt 6 usadas no Linux.
- O repositório usa objetos Git SHA-256. A CI usa `actions/checkout@v7`, com checkout Git nativo, sem conversão de hash ou download TAR.
- Monthly, Future, Index e busca são consultas diretas ao conjunto único de Entries. A busca simples usa `QString::contains` sem FTS5; a coleção é filtrada por igualdade sem distinção de maiúsculas/minúsculas.
- O Index é derivado dos registros ativos e agrupa meses e coleções com contagem. Não existe tabela nem manutenção manual de índices.

## Decisão de rapid logging

- 2026-12-19: a sintaxe oficial é exclusivamente ASCII: `+` tarefa, `=` evento, `~` nota, `X` concluído, `*` prioridade, `!` inspiração, `#colecao` coleção e `>YYYY-MM` ou `>YYYY-MM-DD` para destinos válidos. Não há aliases para `•`, `○` ou `–`.
- Marcadores de tipo são tokens isolados e só um tipo pode ser aplicado por linha; repetições ou conflitos permanecem literais. `X` e `!` só são metadados na sequência inicial, antes do texto comum. `*` só é aplicado quando ocorre uma vez como token isolado.
- A linha composta apenas por marcadores de tipo/status/prioridade/inspiração e espaços permanece integralmente literal, sem metadados.
- A primeira hashtag válida é a coleção; as seguintes ficam no texto. Hashtag pode ser seguida por pontuação, que permanece no texto. O nome aceita letras/números Unicode, `_` e `-`.
- Destinos são contados depois da validação calendárica: destino inválido fica literal; um destino válido é aplicado mesmo com destinos inválidos presentes; dois ou mais válidos permanecem todos literais.
- O parser remove somente o intervalo do token reconhecido, nunca outras ocorrências iguais ou texto comum.
