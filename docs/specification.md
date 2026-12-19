# Especificação do Rabiska

Versão consolidada: 0.2 + adendos 0.2-A e 0.2-B.

## Tese

Uma folha eterna de digitação por fora, um registro só por dentro, e os lugares são só janelas para olhar.

Daily, Monthly, Future e Index são consultas sobre o mesmo conjunto de registros. Não existem cópias sincronizadas entre módulos porque não existem módulos de dados separados.

## Princípios

1. Captura primeiro: abrir direto no fluxo de hoje, cursor pronto, Enter cria a linha.
2. Nenhuma classificação obrigatória: texto comum é uma linha válida.
3. Um único `Entry`; mover altera campos do mesmo registro.
4. Local-first e offline, sem conta ou nuvem obrigatória.
5. SQLite é a fonte da verdade operacional.
6. Markdown é importação/exportação completa, não uma segunda fonte da verdade.
7. Interface com sensação de página, não de painel administrativo.

## Modelo de dados

Tabela principal: `entries`.

Campos:

- `id`: UUID em texto, obrigatório.
- `text`: conteúdo sem marcadores de controle reconhecidos, obrigatório.
- `kind`: inteiro obrigatório; `0` linha comum, `1` tarefa, `2` evento, `3` nota.
- `status`: inteiro obrigatório; apenas aberto, concluído e descartado são persistidos.
- `priority`: inteiro, padrão `0`.
- `inspiration`: inteiro, padrão `0`.
- `created_at`: epoch Unix em milissegundos UTC, obrigatório.
- `created_local_date`: data local de captura persistida na criação, imutável.
- `updated_at`: epoch Unix em milissegundos UTC, obrigatório.
- `scheduled_date`: data local `YYYY-MM-DD`, opcional.
- `scheduled_month`: mês local `YYYY-MM`, opcional.
- `collection`: texto opcional, uma coleção por linha.
- `sort_order`: inteiro global crescente e único.

`scheduled_date` e `scheduled_month` são mutuamente exclusivos por constraint.

Histórico: `entry_history`, ligado por `entry_id`, com ação e snapshots completos `before`/`after`. Na criação, `before` é nulo. Migrar atualiza o mesmo `Entry` e registra o evento; não cria outro registro.

Status derivados:

- Agendado é condição derivada de destino futuro.
- Migrado é evento histórico, não status permanente.
- Concluído e descartado mandam na exibição.

## Localização ativa e visões

A localização ativa de um registro é única, nesta precedência:

1. `scheduled_date`
2. `scheduled_month`
3. `created_local_date`

Daily, Monthly, Future e Index são consultas sobre `entries`.

- **Daily:** registros cuja localização ativa é o dia consultado, mais pendências vencidas em seção discreta quando aplicável.
- **Monthly:** registros cuja localização ativa pertence ao mês consultado, em calendário simples e lista cronológica.
- **Future:** registros com destino em mês posterior ao mês atual. Amanhã, ainda neste mês, não é Future.
- **Index:** calculado automaticamente a partir de coleções e meses com registros. Sem cadastro nem manutenção manual.

Capturado hoje e agendado para fevereiro fica ativo só em fevereiro. Capturado em dezembro e migrado para fevereiro fica ativo só em fevereiro, restando no máximo o fantasma visual em dezembro.

## Vencidos

Vencido é apenas tarefa aberta com `scheduled_date` passada ou `scheduled_month` anterior ao mês atual.

Nota, evento e linha comum passados não viram pendência.

## Fantasma de migração

A marca `>` na origem é apenas visual e histórica. Não é um `Entry`, não conta, não entra em busca ativa nem no Index e não aparece como item ativo.

A origem vem do `before` do evento de migração: mês de `before.scheduled_date`, senão `before.scheduled_month`, senão mês de `created_local_date`. Origem apenas mensal aparece naquele mês, não no mês de captura. Clicar no fantasma abre o registro real.

## Captura e rapid logging

Ao abrir, o app vai direto ao Daily, com cursor no campo de captura. Digitar e apertar Enter persiste a linha e deixa o campo pronto para a próxima.

Sintaxe oficial, opcional e exclusivamente ASCII:

- `+`: tarefa.
- `=`: evento.
- `~`: nota.
- `X`: concluído.
- `*`: prioridade.
- `!`: inspiração.
- `#colecao`: coleção.
- `>YYYY-MM`: destino para um mês válido.
- `>YYYY-MM-DD`: destino para um dia válido.

Regras exatas de reconhecimento:

- Marcadores de tipo (`+`, `=` e `~`) precisam ser tokens isolados por espaço em branco ou limite da linha. Exatamente um marcador de tipo na linha é aplicado. Se houver dois ou mais, inclusive repetições do mesmo símbolo, todos permanecem literais e nenhum tipo é aplicado.
- `X` e `!` são reconhecidos somente na sequência inicial de metadados, antes do primeiro texto comum. Essa sequência pode conter outros marcadores estruturais isolados. Ocorrências depois do início do texto são literais. Se o mesmo marcador aparecer mais de uma vez na sequência inicial, nenhuma ocorrência dele é aplicada ou removida.
- `*` precisa ser um token isolado. Uma única ocorrência aplica prioridade; duas ou mais permanecem todas literais.
- Uma linha composta somente por tokens de marcador (`+`, `=`, `~`, `X`, `*`, `!`) e espaços é preservada integralmente, sem aplicar metadados.
- A primeira hashtag válida é estrutural. Ela começa no início da linha ou depois de espaço, começa com letra ou número Unicode e pode continuar com letras, números, `_` ou `-`. Hashtags seguintes permanecem no texto.
- Hashtag seguida de pontuação é reconhecida: em `#radio, revisar`, a coleção é `radio` e a vírgula permanece no texto, cujo conteúdo resultante é `, revisar`.
- Marcadores estruturais são removidos somente na posição exata reconhecida. Outras ocorrências iguais, incluindo símbolos dentro de palavras ou no texto comum, permanecem intactas.
- Um destino precisa começar no início da linha ou depois de espaço, e terminar em espaço ou no fim da linha. O formato deve ser `YYYY-MM` ou `YYYY-MM-DD` e a data precisa existir no calendário.
- Destinos inválidos permanecem literais e não entram na contagem. Exatamente um destino válido é aplicado; destinos inválidos adjacentes permanecem no texto. Dois ou mais destinos válidos fazem com que todos permaneçam literais e nenhum seja aplicado.
- Marcador colado em palavra ou token que não satisfaça os limites acima permanece literal.
- Dois ou mais marcadores de tipo distintos deixam `kind = 0`; prioridade, inspiração, destino único válido e coleção continuam sendo atributos independentes quando reconhecidos pelas regras acima.
- Renomear ou remover a coleção atualiza/limpa `collection` na mesma transação, sem reexecutar o parser completo.
- Editar inline não reexecuta o parser sobre metadados, exceto a sincronização explícita da coleção.

Não há aliases Unicode para os antigos símbolos `•`, `○` e `–`.

## Reconstrução visual

Ordem de exibição:

`status/tipo → prioridade → inspiração → texto → coleção → destino`

`X` substitui visualmente o marcador de tarefa aberta. Coleção e destino aparecem como metadados após o texto, sem duplicar a hashtag estrutural.

Descartado consultado aparece esmaecido, fora das consultas normais.

## Ações

- Concluir alterna aberto/concluído pelo símbolo ou ação equivalente.
- Descartar é ação explícita, com desfazer.
- Editar é inline, sem tela separada para ajustes simples.
- Migrar/agendar pode ser feito por token no texto ou ação rápida por teclado/menu com seletor simples de dia/mês.
- Desfazer usa pilha de ações da sessão para concluir, descartar, migrar, reagendar e editar. Refazer fica fora do MVP.
- Sem arquivamento e sem exclusão permanente no MVP.

## Markdown

Arquivo `.md` em UTF-8, com front matter YAML:

- `format_id: entry-stream`
- `format_version: 1`
- `exported_at`

Depois vêm a seção de Entries, com marcador HTML e um bloco YAML por `Entry`, e a seção de History, com marcador HTML e um bloco YAML por evento, incluindo `before`/`after`.

Política de reimportação:

- IDs, datas, status, ordem, metadados e histórico são preservados.
- Registro idêntico é reconhecido.
- Mesmo ID divergente gera conflito explícito, sem sobrescrita silenciosa.
- IDs repetidos divergentes no arquivo geram conflito.
- Importação em transação única, com rollback total em falha.
- `format_version` desconhecida ou `format_id` incompatível rejeita o arquivo inteiro.
- IDs novos preservam `sort_order` se livre; em colisão, recebem o próximo valor global disponível após o maior existente, em ordem crescente e na ordem do arquivo.
- Texto igual não deduplica registros.

## MVP

### Fatia 1 — validar o hábito

- Captura imediata no fluxo/Daily com Enter.
- Um único `Entry` em SQLite.
- Linha comum, tarefa, evento e nota.
- Prioridade e inspiração persistidas.
- Concluir, descartar, editar inline e desfazer.
- Agendar/migrar por dia exato ou mês sem dia, sem duplicar.
- Histórico de migração.
- Exportação Markdown completa e reimportação sem perda.

### Fatia 2 — completar as janelas

- Monthly, Future e Index como consultas simples.
- Busca textual simples.
- Coleções opcionais expostas no Index e na busca.

### Fora do MVP

Importadores do DayMark e do bulletjornal, FTS5, estatísticas, trackers, notificações, sincronização, contas, anexos, temas elaborados, criptografia/bloqueio, refazer, arquivamento, exclusão permanente e benchmark cerimonial.

## Critérios de aceitação da Fatia 1

- Abrir com a primeira captura disponível em até 2 segundos.
- Capturar 20 linhas só digitando e apertando Enter.
- Salvar texto comum sem classificação.
- Salvar sintaxe inválida sem bloquear nem perder texto.
- Editar sem alterar metadados de forma surpreendente.
- Migrar para outro mês mantendo o mesmo ID e sem duplicar.
- Desfazer migração restaurando o agendamento anterior.
- Exportar e reimportar Markdown sem perda de metadados e histórico.
- Reiniciar sem perda de dados.
