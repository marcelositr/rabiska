# Correção da Etapa 5

Data: 19/12/2026

Branch: `perf/qml-cache-keyboard-accessibility`

Commit funcional medido: `65e231c879d1b6a9b75c9935904a3c88e5ed3cc465615f095bd5c133f1502347`

CI da medição e validação funcional: [#147, sucesso](https://github.com/marcelositr/rabiska/actions/runs/50545721387)

## Correções da auditoria

- Ctrl+Z é tratado por um filtro global de eventos quando não há diálogo modal ativo. O smoke envia o atalho diretamente ao item focado e comprova: desfazer edição no editor da linha, desfazer agendamento com foco na Busca e reabrir uma tarefa concluída com foco na captura. Em diálogos modais, Ctrl+Z continua disponível para o undo local do campo.
- Capturas feitas em Hoje com destino `>AAAA-MM-DD` ou `>AAAA-MM` apresentam confirmação explícita com o destino salvo. Há testes cobrindo ambos.
- Os snapshots de Índice e calendário respeitam as flags dirty: navegar para fora e voltar sem alteração reutiliza o snapshot. Uma escrita externa só aparece após refresh.
- O Mês reutiliza a mesma lista de `entriesForMonth` para a lista e para o calendário; a segunda consulta não varre novamente as Entries.
- Ao recuperar foco, a janela chama `CaptureController::refresh()` e observa gravações feitas por outra instância. Não existe sincronização em tempo real entre janelas ativas.
- `Entry::create` e `EntryParser::parse` exigem uma `QDate` explícita. O controller passa a data de `TodayProvider`; não há mais fábrica sem data consultando um relógio paralelo.

## Smoke de escala

Carga: 2.000 registros em SQLite, 1.600 na visão do mês atual e 400 no mês futuro. O cache foi aquecido antes das medições. Cada visão de leitura foi consultada 30 vezes, usando o mesmo getter por visão.

| Operação | Repetições | Tempo total |
|---|---:|---:|
| Hoje (`entries`) | 30 | 1 µs |
| Futuro (`entries`) | 30 | 1 µs |
| Mês (`entries` + `monthCalendar`) | 30 | 2 µs |
| Índice (`indexItems`) | 30 | 1 µs |
| Busca (uma consulta, incluindo debounce) | 1 | 201 ms |
| Captura (inserção + atualização do modelo ativo) | 1 | 19 ms |

Os tempos dos getters são totais para as 30 chamadas, medidos com `QElapsedTimer::nsecsElapsed()` e convertidos para microssegundos. Os números acima são da CI #147; uma execução anterior da mesma carga (#146) mediu Mês em 16 µs e captura em 15 ms, mostrando variação de runner nas operações curtas. São medições de escala do modelo/cache C++, não comparação antes/depois. O custo de QML, criação de delegates, layout, pintura e renderização não está incluído.

## Validação

- Build: passou.
- CTest: 78 aprovados, 0 falhas, 1 ignorado.
- Smoke QML: passou, incluindo temas, visões, diálogo, Enter/Esc e Ctrl+Z nos três itens focados.
- CI #147: sucesso.

O smoke não emitiu `QtWarningMsg` nem `QtCriticalMsg`. O log do scanner Qt ainda contém duas mensagens `qmldir file not found` para o diretório de desenvolvimento `QtQml`; elas não são warnings emitidos pela aplicação durante o smoke.
