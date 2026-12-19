<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# Especificação do Rabiska

Especificação funcional consolidada do comportamento implementado. O projeto é licenciado sob **GPL-3.0-or-later**; o texto integral está em [`../LICENSE`](../LICENSE). As decisões técnicas complementares estão em [`decisions.md`](decisions.md).

## Tese e princípios

Uma folha eterna de digitação por fora, um registro só por dentro, e os lugares são só janelas para olhar.

Hoje, Mês, Futuro, Índice, Busca e Coleção são consultas sobre o mesmo conjunto de registros. Não existem cópias sincronizadas entre módulos porque não existem módulos de dados separados.

1. Captura primeiro: abrir direto no fluxo de Hoje, cursor pronto, Enter cria a linha.
2. Nenhuma classificação obrigatória: texto comum é uma linha válida.
3. Um único `Entry`; mover altera campos do mesmo registro.
4. Local-first e offline, sem conta ou nuvem obrigatória.
5. SQLite é a fonte da verdade operacional.
6. Markdown é importação/exportação completa, não uma segunda fonte da verdade.
7. Interface com sensação de página, não de painel administrativo.

## Modelo de dados

Tabela principal: `entries`.

- `id`: UUID em texto, obrigatório.
- `text`: conteúdo sem marcadores de controle reconhecidos, obrigatório.
- `kind`: inteiro obrigatório; `0` linha comum, `1` tarefa, `2` evento, `3` nota.
- `status`: inteiro obrigatório; aberto, concluído ou descartado.
- `priority` e `inspiration`: booleanos persistidos.
- `created_at` e `updated_at`: epoch Unix em milissegundos UTC.
- `created_local_date`: data local de captura, imutável.
- `scheduled_date`: data local `YYYY-MM-DD`, opcional.
- `scheduled_month`: mês local `YYYY-MM`, opcional.
- `collection`: texto opcional, uma coleção por linha.
- `sort_order`: inteiro global crescente e único.

`scheduled_date` e `scheduled_month` são mutuamente exclusivos. O histórico `entry_history` guarda ação e snapshots completos `before`/`after`. Migrar atualiza o mesmo `Entry` e registra o evento, sem criar outro registro.

Agendado é condição derivada do destino. Migrado é evento histórico, não status permanente. Concluído e descartado influenciam a exibição.

## Localização e visões

A localização ativa de um registro segue esta precedência:

1. `scheduled_date`
2. `scheduled_month`
3. `created_local_date`

- **Hoje:** registros localizados no dia consultado e tarefas vencidas em seção própria.
- **Mês:** registros localizados no mês consultado, com calendário e lista cronológica.
- **Futuro:** registros com destino em mês posterior ao mês atual. Amanhã, ainda no mês atual, não entra em Futuro.
- **Índice:** meses e coleções derivados dos registros ativos; não há cadastro ou manutenção manual.
- **Busca:** pesquisa textual simples nos registros, sem campo de captura.
- **Coleção:** consulta dos registros associados à coleção selecionada.

A Busca abre com foco no campo de pesquisa. Quando não há termo, o estado vazio orienta a iniciar uma busca; quando há termo sem resultados, informa **Nada encontrado.**. Não há linha de captura na Busca. A captura continua disponível em Hoje, Mês, Futuro, Índice e Coleção.

Capturado hoje e agendado para fevereiro fica ativo só em fevereiro. Capturado em dezembro e migrado para fevereiro fica ativo só em fevereiro, restando no máximo o fantasma visual em dezembro.

### Visão Coleção: ordem, descartados e vencidos

A visão Coleção filtra por nome de coleção sem distinção entre maiúsculas e minúsculas e apresenta os registros em ordem crescente de `sort_order`, a ordem global de inserção. Ela não reordena os itens pela data agendada.

Registros descartados são sempre excluídos dessa visão. O controle para incluir descartados pertence somente à visão Hoje; a visão Coleção não oferece alternância para mostrá-los. Registros concluídos continuam visíveis.

Tarefas abertas vencidas que pertencem à coleção também permanecem visíveis, mas não são separadas em uma seção de vencidos nem recebem a indicação visual de vencimento nessa visão. Aparecem na ordem global normal, como os demais registros da coleção.

### Vencidos, descartados e fantasma de migração em outras visões

Em Hoje, vencido é apenas tarefa aberta com `scheduled_date` passada ou `scheduled_month` anterior ao mês atual. Notas, eventos e linhas comuns passados não viram pendência. Tarefas vencidas são exibidas em seção própria.

Nas consultas normais, registros descartados são omitidos. A visão Hoje pode incluí-los por meio do controle próprio; quando exibidos, aparecem esmaecidos.

A marca `>` na origem de uma migração é apenas visual e histórica. Não é um `Entry`, não conta, não entra em busca ativa nem no Índice. A origem vem do snapshot `before` do evento de migração. Clicar no fantasma abre o registro real.

## Índice e favoritos

O Índice apresenta seções nesta ordem: **Favoritos**, **Coleções**, **Meses**. Se uma seção não tiver itens, ela não é exibida.

Favoritos são aplicáveis somente a coleções. O usuário pode marcar ou desmarcar uma coleção no Índice. A ordem dos favoritos acompanha a ordem em que foram marcados; as demais coleções são ordenadas alfabeticamente sem distinção entre maiúsculas e minúsculas; os meses são ordenados cronologicamente.

A lista de favoritos é uma preferência local salva por `QSettings`. Ela não altera `entries`, não é sincronizada e não é incluída na exportação/importação Markdown. Se uma coleção favorita deixar de existir nos registros, ela não aparece na lista apresentada.

Cada linha do Índice mantém nome à esquerda, quantidade em coluna fixa alinhada à direita e, no extremo direito, uma coluna fixa para o botão de favorito. Meses reservam o mesmo espaço da estrela, sem botão visível, para que suas quantidades permaneçam alinhadas às das coleções. Clicar no nome abre a coleção ou o mês; clicar na estrela apenas alterna o favorito e mantém o Índice aberto.

## Aparência

A interface oferece tema claro e escuro, com preferência persistida localmente.

A identidade visual usa papel pautado e tinta azul-caneta: no tema claro, papel quente e linhas discretas com azul profundo; no escuro, papel marrom-escuro, tinta clara e azul mais suave. Erros usam cor distinta do azul e contraste legível. O tema não altera dados nem formato de exportação.

## Captura e rapid logging

Ao abrir, o app vai direto a Hoje, com cursor no campo de captura. Digitar e apertar Enter persiste a linha e deixa o campo pronto para a próxima.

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

Regras exatas:

- Marcadores de tipo (`+`, `=`, `~`) precisam ser tokens isolados por espaço em branco ou limite da linha. Exatamente um marcador de tipo é aplicado. Se houver dois ou mais, inclusive repetições, todos permanecem literais e nenhum tipo é aplicado.
- `X` e `!` são reconhecidos somente na sequência inicial de metadados, antes do primeiro texto comum. Ocorrências depois do início do texto são literais. Repetições na sequência inicial não são aplicadas nem removidas.
- `*` precisa ser token isolado. Uma ocorrência aplica prioridade; duas ou mais permanecem literais.
- Uma linha composta somente por tokens de marcador e espaços é preservada integralmente, sem aplicar metadados.
- A primeira hashtag válida é estrutural. Começa no início da linha ou depois de espaço, começa com letra ou número Unicode e pode continuar com letras, números, `_` ou `-`. Hashtags seguintes permanecem no texto.
- Hashtag seguida de pontuação é reconhecida: em `#radio, revisar`, a coleção é `radio` e a vírgula permanece no texto.
- Marcadores são removidos somente na posição exata reconhecida. Outras ocorrências permanecem intactas.
- Um destino começa no início da linha ou depois de espaço e termina em espaço ou no fim da linha. O formato deve ser `YYYY-MM` ou `YYYY-MM-DD` e a data precisa existir no calendário.
- Destinos inválidos permanecem literais. Exatamente um destino válido é aplicado mesmo com destinos inválidos presentes; dois ou mais destinos válidos permanecem todos literais.
- Marcadores colados em palavras ou tokens fora dos limites permanecem literais.
- Marcadores de tipo conflitantes deixam `kind = 0`; prioridade, inspiração, destino único válido e coleção continuam independentes quando reconhecidos.
- Renomear ou remover a coleção atualiza ou limpa `collection` na mesma transação, sem reexecutar o parser completo.
- Editar inline não reexecuta o parser sobre metadados, exceto a sincronização explícita da coleção.

Não há aliases Unicode para os antigos símbolos `•`, `○` e `–`.

## Reconstrução visual e edição

Ordem de exibição: `status/tipo → prioridade → inspiração → texto → coleção → destino`.

`X` substitui visualmente o marcador de tarefa aberta. Coleção e destino aparecem como metadados após o texto, sem duplicar a hashtag estrutural. O texto da linha usa editor multilinha com quebra e rolagem. A edição inline não reinterpreta os marcadores de captura.

Ações disponíveis: concluir/reabrir, descartar, editar inline, agendar/migrar e desfazer. Descartar é explícito e pode ser desfeito. Desfazer atua sobre alterações persistidas do registro; a pilha é da sessão e não é restaurada após reiniciar. Refazer, arquivamento e exclusão permanente não fazem parte do escopo atual.

## Teclado

- **Ctrl+L**: focar a captura; na Busca, retornar para Hoje e focar a captura.
- **Ctrl+F**: abrir a Busca e focar o campo de pesquisa.
- **Ctrl+Z**: desfazer a última alteração persistida do registro, inclusive com foco na captura, Busca ou editor da linha. Não desfaz texto ainda não persistido nesses campos. Com diálogo modal aberto, o undo local do campo do diálogo é preservado.
- **Enter** no diálogo de agendamento: confirmar destino.
- **Esc** no diálogo: cancelar sem gravar.

## Feedback e atualização

A captura, importação e exportação apresentam feedback de sucesso ou erro na interface. Mensagens de sucesso são temporárias; erros podem ser dispensados e são limpos ao trocar de visão. A validação de destino inválido permanece no diálogo de agendamento.

A aplicação agenda atualização para a próxima meia-noite local, para que Hoje e os estados derivados acompanhem a mudança de data. Ao recuperar foco, a janela recarrega a visão ativa para observar alterações feitas por outra instância. Não há sincronização em tempo real enquanto duas janelas permanecem abertas e ativas simultaneamente. O SQLite coordena as escritas concorrentes e pode retornar erro se os bloqueios não forem resolvidos dentro das tentativas configuradas.

## Markdown: backup e restauração

O arquivo `.md` usa UTF-8 e front matter YAML com `format_id: entry-stream`, `format_version: 1` e `exported_at`. Depois vêm as seções Entries e History, cada uma com marcador HTML e blocos cercados como `yaml`; o conteúdo desses blocos é JSON, subconjunto válido de YAML 1.2.

Na reimportação:

- IDs, datas, status, ordem, metadados e histórico são preservados.
- Registro idêntico é reconhecido.
- Mesmo ID divergente gera conflito explícito, sem sobrescrita silenciosa.
- IDs repetidos divergentes no arquivo geram conflito.
- A importação ocorre em transação única, com rollback total em falha.
- `format_version` desconhecida ou `format_id` incompatível rejeita o arquivo inteiro.
- IDs novos preservam `sort_order` se estiver livre; em colisão, recebem o próximo valor global disponível após o maior existente, em ordem crescente e na ordem do arquivo.
- Texto igual não deduplica registros.

A exportação representa os registros e o histórico. Preferências locais, como tema e favoritos, não fazem parte do arquivo. Markdown é backup/restauração, não sincronização. Não copie nem remova o banco ou seus arquivos `-wal`/`-shm` enquanto o aplicativo estiver aberto.

## Plataforma e escopo

Linux primeiro, Android depois. O alvo implementado e suportado nesta versão é Linux desktop; Android permanece como plataforma futura, sem suporte distribuído nesta etapa.

Não fazem parte do escopo atual: importadores do DayMark e do bulletjournal, FTS5, estatísticas, trackers, notificações, sincronização, contas, anexos, criptografia/bloqueio, refazer, arquivamento e exclusão permanente.
