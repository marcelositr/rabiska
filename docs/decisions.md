<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# Decisões do Rabiska

Este documento registra decisões de produto e implementação que continuam válidas. O projeto é licenciado sob **GPL-3.0-or-later**; o texto integral está em [`../LICENSE`](../LICENSE). O comportamento funcional está descrito em [`specification.md`](specification.md).

## Produto

- O Rabiska não é DayMark 2.0 nem refatoração do DayMark.
- A tese é a folha eterna: um rio único de linhas, um registro só e visões como consultas.
- O teste principal do produto é abrir e querer escrever.
- Nome do projeto: **Rabiska**.
- Captura não exige classificação; texto comum é uma linha válida.

## Stack e plataformas

- C++20 + Qt 6/QML + SQLite + CMake.
- **Linux primeiro, Android depois.** O suporte implementado nesta etapa é Linux desktop; Android permanece no planejamento futuro.
- Qt Test cobre regras e integração. A busca atual usa `QString::contains`, sem FTS5.
- Sem ORM, gerenciador de estado externo ou dependência sem justificativa concreta.

## Licenciamento

- O projeto e os fontes são licenciados sob GPL-3.0-or-later; `LICENSE` contém o texto integral da GPLv3.
- O arquivo AppStream declara `project_license` como GPL-3.0-or-later. O campo `metadata_license` permanece CC0-1.0 porque trata da licença dos metadados distribuídos pelos catálogos, não da licença do código do aplicativo.

## Dados e persistência

- SQLite é a fonte da verdade operacional.
- Markdown `.md` é importação/exportação, não sincronização automática.
- `kind = 0` representa linha comum.
- Apenas aberto, concluído e descartado são status persistidos.
- Agendado é derivado do destino; migrado é histórico.
- Uma coleção por linha.
- Sem arquivamento ou exclusão permanente no escopo atual.
- Preferências de aparência e favoritos são locais via `QSettings`; não são parte do banco nem da exportação.

## Segurança e backup

- Bloqueio e criptografia não fazem parte do escopo atual.
- Nenhuma senha entre o usuário e a linha de captura.
- Backup/restauração é feito por exportação/importação Markdown.
- O banco SQLite e os arquivos auxiliares WAL/SHM não devem ser copiados ou removidos enquanto o aplicativo estiver aberto.

## Implementação

- A pilha de desfazer guarda IDs dos eventos de histórico da sessão. O histórico permanece no SQLite; a pilha não é restaurada após reiniciar.
- Os blocos cercados como `yaml` no Markdown usam objetos JSON, subconjunto válido de YAML 1.2. Isso permite validar/importar sem adicionar dependência YAML.
- A importação remapeia `sort_order` quando necessário e aplica o mesmo remapeamento aos snapshots do histórico. Reimportar o mesmo arquivo continua idempotente.
- A interface QML é incorporada como recurso Qt explícito para manter o carregamento consistente no Linux.
- O CMake usa finalização manual do executável: builds Linux/Unix com Qt compartilhado deixam os plugins QML dinâmicos para o carregador em runtime e não executam a varredura destinada a vínculos estáticos; Qt estático e plataformas que exigem preparação específica (Android, Windows e macOS) continuam usando `qt_finalize_target`. O Debian pode omitir os targets CMake dos plugins QML dinâmicos, sem omitir os plugins carregados em runtime.
- `libxkbcommon-dev` é dependência de desenvolvimento Linux para os headers/biblioteca XKB que o Qt procura durante a configuração; não é dependência de runtime do Rabiska.
- Controles visuais novos devem nascer de um componente reutilizável existente; se não houver componente adequado, o componente deve ser criado antes do uso. Não copiar blocos visuais entre telas nem deixar valores de estilo soltos fora de `Theme.qml`.
- A geometria das linhas reserva colunas fixas para marcador e metadados de estado, mantendo o início do texto alinhado em Hoje e Mês. O editor declara explicitamente seu padding e só desenha a linha azul-caneta de foco quando está em edição; o separador inferior é contínuo por entrada.
- Configurações reúne tema, atalhos existentes, importação/exportação Markdown e informações do aplicativo. A preferência de tema continua persistida pela configuração local já existente; não cria novas preferências de produto. Os diálogos mantêm título, conteúdo e ações no mesmo eixo com padding uniforme; largura, raio, borda e dimensões de botões vêm de tokens do Theme.
- O repositório usa objetos Git SHA-256. A CI usa checkout Git nativo, sem conversão de hash ou download TAR.
- Hoje, Mês, Futuro, Índice, Busca e Coleção são consultas sobre o conjunto único de Entries.
- O Índice deriva meses e coleções dos registros ativos; não existe tabela nem manutenção manual de índices.
- Favoritos de coleção são guardados em `QSettings`, em ordem de marcação. O Índice os apresenta antes das demais coleções e dos meses.
- Linhas do Índice usam coluna de quantidade fixa e alinhada à direita, seguida de coluna fixa de favorito no extremo direito; meses mantêm a coluna vazia para conservar o alinhamento. Nome navega, estrela apenas alterna favorito.
- A Busca é consulta sem campo de captura. Ao entrar nela, o foco vai para o campo de pesquisa; Ctrl+L retorna a Hoje e foca a captura. A captura continua presente nas demais visões de escrita.
- A busca atualiza o termo imediatamente e executa a consulta após debounce de 160 ms. Linhas do Índice são compostas quando a visão está ativa ou quando os favoritos mudam nela.

## Rapid logging

- A sintaxe oficial é exclusivamente ASCII: `+` tarefa, `=` evento, `~` nota, `X` concluído, `*` prioridade, `!` inspiração, `#colecao` coleção e `>YYYY-MM` ou `>YYYY-MM-DD` para destinos válidos.
- Não há aliases para `•`, `○` ou `–`.
- Marcadores de tipo são tokens isolados e só um tipo pode ser aplicado por linha; repetições ou conflitos permanecem literais.
- `X` e `!` só são metadados na sequência inicial, antes do texto comum. `*` só é aplicado quando ocorre uma vez como token isolado.
- Linha composta apenas por marcadores e espaços permanece integralmente literal.
- A primeira hashtag válida é a coleção; as seguintes ficam no texto. Pontuação após hashtag permanece no texto. O nome aceita letras/números Unicode, `_` e `-`.
- Destino inválido fica literal; um destino válido é aplicado mesmo com destinos inválidos presentes; dois ou mais destinos válidos permanecem todos literais.
- O parser remove somente o intervalo do token reconhecido, nunca outras ocorrências iguais ou texto comum.

## Schema SQLite e concorrência

- `PRAGMA user_version` versiona o banco. A versão 1 é o primeiro schema versionado; bancos sem versão (0) são reconhecidos como o schema legado atual e migrados transacionalmente. Versões futuras são recusadas sem alteração.
- A migração 0→1 recria `entries` dentro da transação para aplicar CHECKs de texto, datas, booleanos e ordem. Todos os registros legados são validados antes da cópia; qualquer violação aborta a migração inteira com ID e campo, preservando o banco original.
- A inicialização executa `PRAGMA quick_check` e `PRAGMA foreign_key_check`. Corrupção ou referências inválidas impedem a abertura; não há recriação automática.
- O SQLite usa `busy_timeout=2000` e tenta `journal_mode=WAL`. Se WAL não estiver disponível, usa `journal_mode=DELETE`; se ambos falharem, a abertura é recusada.
- Escritas usam `BEGIN IMMEDIATE`. Em `SQLITE_BUSY`/`SQLITE_LOCKED`, há no máximo três tentativas, com pausas de 100 ms e 250 ms; o esgotamento retorna erro, sem transação parcial.
- `add` calcula `MAX(sort_order)+1` dentro da transação imediata. Edições com versão `updated_at` obsoleta são recusadas para impedir lost update. `setStatus` e `schedule` leem o estado atual dentro da mesma transação.
- `undo` valida snapshots `before_json` e `after_json`, exige que o registro atual corresponda ao snapshot `after` e só remove a ação da pilha depois do commit.
- Toggle de conclusão também lê o status atual dentro de `BEGIN IMMEDIATE`; duas instâncias alternando a mesma entrada aplicam transições sequenciais.

## Relógio, instâncias e interface

- O relógio é injetável no repositório e no controller por um provedor de `QDate`; por padrão, consulta a data local real do sistema. Testes usam datas fixas e `TZ=UTC`.
- A aplicação agenda atualização na próxima meia-noite local. Ao recuperar foco, recarrega a visão ativa para observar alterações feitas por outra instância. Não há sincronização em tempo real enquanto duas janelas permanecem abertas e ativas.
- A localidade de nomes de mês e dia é explicitamente pt-BR.
- Ctrl+Z desfaz a última alteração persistida do registro mesmo com foco na captura, Busca ou editor de linha; não desfaz edição local de texto nesses campos. Com diálogo modal aberto, o filtro global cede o atalho ao undo local do Qt.
- Ctrl+L foca a captura; na Busca, retorna a Hoje e foca a captura. Ctrl+F abre/foca Busca; Enter confirma e Esc cancela o diálogo de agendamento.
- O diálogo só aceita destino válido; remover agendamento exige ação explícita. Mensagens de sucesso são temporárias; erros podem ser dispensados e são limpos ao trocar de visão.
- Texto de linha usa editor multilinha com quebra e rolagem; metadados e títulos têm largura limitada/elipse. Controles navegáveis exibem foco azul-caneta; cores de erro são independentes do azul e mantêm contraste acima de 4,5:1.
- O smoke de QML só é ativado por `RABISKA_CI_SMOKE=1`. Antes da inicialização do Qt, isola HOME e diretórios XDG em pasta temporária; banco e QSettings de tema/favoritos ficam no ambiente temporário.
- O smoke falha em QtWarningMsg e QtCriticalMsg e verifica janela, captura, navegação, seções do Índice, temas, diálogo e atalhos com condições observáveis e timeout.
- O smoke de QML usa `activeEntryEditor` para focar o editor real de uma linha via objeto QML e `renderedIndexSectionCount` para confirmar delegates de seção renderizados. São pontos de observação restritos ao smoke, não recursos de depuração interativos; a antiga função de foco e a propriedade de texto de diagnóstico foram removidas.
- A exportação lê Entries e History em uma única transação de leitura SQLite antes de gravar o arquivo, garantindo snapshot consistente durante gravações concorrentes.

## CI e desempenho

- CI executa em push de qualquer branch, pull request para `main` e `workflow_dispatch`; cancela execuções obsoletas do mesmo branch/PR, tem timeout de 15 minutos e checkout sem persistência de credenciais.
- O smoke de escala usa banco com 2.000 linhas: 30 leituras aquecidas de Hoje, Futuro, Mês (lista + calendário) e Índice, mais Busca com debounce e captura. Mede getters/modelo C++; não mede delegates, layout ou renderização QML. Não é comparação antes/depois.
