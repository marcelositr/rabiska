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

## Schema SQLite e concorrência

- 2026-12-19: PRAGMA user_version passa a versionar o banco. A versão 1 é o primeiro schema versionado; bancos sem versão (0) são reconhecidos como o schema legado atual e migrados transacionalmente. Versões futuras são recusadas sem alteração.
- A migração 0→1 recria entries dentro da transação para aplicar CHECKs de texto, datas, booleanos e ordem. Antes da cópia, todos os registros legados são validados; qualquer violação aborta a migração inteira com o ID e o campo, preservando o banco original sem descarte automático.
- A inicialização executa PRAGMA quick_check e PRAGMA foreign_key_check. Corrupção ou referências inválidas impedem a abertura; não há recriação automática.
- O SQLite usa busy_timeout=2000 e tenta journal_mode=WAL. Se WAL não estiver disponível, usa journal_mode=DELETE; se ambos falharem, a abertura é recusada.
- Escritas usam BEGIN IMMEDIATE. Em SQLITE_BUSY/SQLITE_LOCKED, há no máximo três tentativas, com pausas de 100 ms e 250 ms entre elas; o esgotamento retorna erro, sem transação parcial.
- add calcula MAX(sort_order)+1 dentro da transação imediata. Edições com versão updated_at obsoleta são recusadas para impedir lost update. setStatus e schedule leem o estado atual já dentro da mesma transação.
- undo valida before_json e after_json, exige que o registro atual corresponda ao snapshot after e só remove a ação da pilha depois do commit. Divergência ou falha preserva a ação na pilha.

- O toggle de conclusão também lê o status atual dentro de `BEGIN IMMEDIATE`; duas instâncias alternando a mesma entrada aplicam transições sequenciais, sem decidir o novo estado a partir de uma leitura externa obsoleta.

## Rede de proteção e relógio

- 2026-12-19: CI executa em qualquer branch de push, mantém pull_request e workflow_dispatch, cancela execuções obsoletas do mesmo branch/PR, possui timeout de 15 minutos e checkout sem persistência de credenciais.
- O relógio é injetável no repositório e no controller por um provedor de QDate; por padrão, consulta a data local real do sistema em cada chamada. Testes usam datas fixas e TZ=UTC.
- O smoke só é ativado por RABISKA_CI_SMOKE=1. Antes da inicialização do Qt, isola HOME e os diretórios XDG em uma pasta temporária; banco e QSettings de tema/favoritos ficam no ambiente temporário.
- O smoke falha em QtWarningMsg e QtCriticalMsg e só termina com sucesso após confirmar janela, campo de captura, navegação Hoje/Índice, seções de índice renderizadas e abertura/fechamento do diálogo por condição observável com timeout.
- A exportação lê Entries e History em uma única transação de leitura SQLite antes de gravar o arquivo, garantindo snapshot consistente durante gravações concorrentes.

## Estrutura, cache e teclado

- 2026-12-19: CaptureController mantém snapshots em memória para entries, indexItems e monthCalendar. Os getters de propriedades não executam SQL; cache de Índice e calendário só é atualizado quando a visão correspondente está ativa, e os sinais só notificam diferenças efetivas.
- A busca atualiza o termo imediatamente e executa a consulta após debounce de 160 ms. As linhas do Índice são compostas somente enquanto Índice está ativo ou quando os favoritos mudam nessa visão.
- Ações por ID usam `entryById` para buscar um registro sem carregar a tabela inteira. A navegação e os dados visíveis são invalidados após mudanças confirmadas. As caches de Índice e calendário só consultam o SQLite quando sujas; a cache de linhas do Mês é compartilhada com o calendário para evitar repetir `entriesForMonth`.
- Captura usa a data do `TodayProvider` do repositório; o título Hoje usa o mesmo provedor. `Entry::create` e `EntryParser::parse` exigem a data explícita e não consultam outro relógio. A aplicação agenda atualização na próxima meia-noite local. Ao recuperar foco, recarrega a visão ativa para observar alterações feitas por outra instância; não há sincronização em tempo real enquanto a janela permanece inativa.
- A localidade de nomes de mês e dia é explicitamente pt-BR. Ctrl+Z desfaz a última alteração persistida do registro mesmo com foco na captura, na Busca ou no editor de linha; não desfaz a edição local de texto nesses campos. Com um diálogo modal aberto, o filtro global cede o atalho ao próprio campo do diálogo. Ctrl+L foca a captura e Ctrl+F abre/foca a busca. Enter confirma e Esc cancela o diálogo de agendamento.
- O diálogo só aceita destino válido; remover um agendamento exige a ação explícita rotulada. Mensagens de sucesso são temporárias e erros são limpos ao trocar de visão.
- Texto de linha usa editor multilinha com quebra e rolagem; metadados e títulos têm largura limitada/elipse. Controles navegáveis exibem foco azul-caneta; cores de erro são independentes do azul e mantêm contraste acima de 4,5:1.

- Mensagens de erro podem ser dispensadas explicitamente, e o fechamento do diálogo de agendamento limpa seu erro transitório.

- A medição de escala da Etapa 5 é um smoke em banco com 2.000 linhas: 30 leituras aquecidas de cada visão Hoje, Futuro, Mês (lista + calendário) e Índice, mais uma consulta de Busca com debounce e uma captura. Mede apenas getters/modelo C++; não mede custo de criação de delegates, layout ou renderização QML. Não é comparação antes/depois.

- 2026-12-19: Ctrl+Z é interceptado no nível da aplicação somente fora de janelas modais; nos campos de diálogos modais, a edição local de texto conserva o undo do Qt. O smoke envia Ctrl+Z ao editor de linha, à Busca e à captura com cada alvo em activeFocus, verificando três operações de histórico distintas.
- O comportamento com múltiplas instâncias é refresh ao reativar a janela: a visão ativa invalida e recarrega seus snapshots ao ganhar foco. Não há sincronização em tempo real enquanto duas janelas permanecem abertas e ativas simultaneamente.
