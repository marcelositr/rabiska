# Rabiska

Uma folha eterna de digitação.

O Rabiska é um caderno digital de captura rápida: abre direto em Hoje, você escreve na próxima linha e continua. Não exige escolher módulo nem classificar antes de capturar.

Por dentro existe um único registro, o `Entry`. Hoje, Mês, Futuro, Índice, Busca e Coleção são visões sobre os mesmos registros SQLite, não lugares separados onde os dados moram.

## Estado atual

O Rabiska está em desenvolvimento, com foco em Linux desktop. O fluxo principal já inclui:

- captura de linhas comuns, tarefas, eventos e notas;
- prioridade, inspiração, coleção e agendamento por dia ou mês;
- visões Hoje, Mês, Futuro, Índice, coleção e Busca;
- conclusão, descarte, edição inline e desfazer de alterações persistidas;
- favoritos de coleções no Índice;
- temas claro e escuro;
- exportação e importação do conjunto de dados em Markdown.

**Android privado em desenvolvimento:** existe uma trilha de build para APK debug, destinada à instalação manual e testes em aparelhos selecionados. Não é uma versão Android estável ou oficial, não é publicada na Play Store e não oferece sincronização. A compatibilidade e os fluxos de troca de arquivos ainda dependem de validação em aparelho físico.

Ainda não há sincronização, contas, anexos, notificações ou pacotes binários oficiais. Linux continua sendo a plataforma estável de desenvolvimento e uso.

A especificação funcional está em [`docs/specification.md`](docs/specification.md); decisões técnicas e de produto estão em [`docs/decisions.md`](docs/decisions.md). A preparação e o checklist Android estão em [`docs/android-private-build.md`](docs/android-private-build.md).

## Captura

Os marcadores são opcionais. Texto sem marcador continua sendo uma linha válida.

| Marcador | Significado |
| --- | --- |
| `+` | Tarefa |
| `=` | Evento |
| `~` | Nota |
| `X` | Concluído |
| `*` | Prioridade |
| `!` | Inspiração |
| `#nome` | Coleção |
| `>2027-02` | Agendar para um mês |
| `>2027-02-15` | Agendar para um dia |

Exemplos:

```text
anotar consumo de energia
+ comprar cabo
X * revisar antena
~ ! ideia para o projeto
= consulta às 14h
+ * comprar conector #radio >2027-02-15
```

A sintaxe é ASCII e os marcadores estruturais precisam respeitar as regras de posição e isolamento. Marcadores ambíguos ou destinos inválidos permanecem como texto. A especificação contém as regras completas.

## Teclado

- **Ctrl+L**: focar a captura; na Busca, voltar para Hoje e focar a captura.
- **Ctrl+F**: abrir a Busca e focar o campo de pesquisa.
- **Ctrl+Z**: desfazer a última alteração persistida do registro. Não desfaz texto ainda não salvo nos campos. Em diálogos modais, o campo do diálogo mantém o undo local do Qt.
- **Enter** no diálogo de agendamento: confirmar.
- **Esc** no diálogo: cancelar.

A linha de captura aparece em Hoje, Mês, Futuro, Índice e Coleção. A Busca é somente consulta e não exibe campo de captura.

## Requisitos Linux

- Linux com ambiente gráfico e suporte a Qt Quick.
- CMake 3.21 ou mais recente.
- Ninja.
- Compilador C++20.
- Qt 6.4 ou mais recente, com Quick, Sql e Test.
- Módulo SQL SQLite do Qt e módulos QML usados pela interface.

No Debian/Ubuntu, as dependências de desenvolvimento e runtime usadas pela CI podem ser instaladas com:

```sh
sudo apt install cmake ninja-build g++ libxkbcommon-dev qt6-base-dev qt6-declarative-dev \
  qt6-declarative-dev-tools qt6-tools-dev qt6-tools-dev-tools \
  libqt6sql6-sqlite qml6-module-qtquick qml6-module-qtquick-controls \
  qml6-module-qtquick-layouts qml6-module-qtquick-dialogs \
  qml6-module-qtquick-templates qml6-module-qtquick-window \
  qml6-module-qtqml-workerscript
```

`libxkbcommon-dev` fornece os headers e a biblioteca XKB usados pela configuração do Qt. Sem esse pacote, o CMake pode informar `Could NOT find XKB` com `XKB_LIBRARY` e `XKB_INCLUDE_DIR` ausentes.

O Rabiska usa os módulos QML compartilhados instalados pelo sistema em tempo de execução. Em Linux com Qt compartilhado, o CMake não executa a varredura de plugins estáticos: algumas distribuições, incluindo builds Debian, não fornecem targets CMake para cada plugin dinâmico, embora os próprios plugins continuem disponíveis ao carregador QML. Builds com Qt estático mantêm a importação e o vínculo dos plugins; Android mantém a finalização exigida pelo empacotamento.

Os nomes dos pacotes variam entre distribuições. No openSUSE, instale os pacotes de desenvolvimento do Qt 6 para Quick, SQL, Declarative e Test, além do plugin SQLite, Ninja, `libxkbcommon-devel` e dos módulos QML correspondentes.

## Compilar e executar

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/rabiska
```

Executar os testes:

```sh
ctest --test-dir build --output-on-failure
```

## Instalação Linux

A instalação usa os diretórios GNU padrão e respeita `CMAKE_INSTALL_PREFIX`. O prefixo padrão do CMake é `/usr/local`.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
sudo cmake --install build
```

Para instalar sem privilégios administrativos, configure um prefixo dentro da sua HOME, por exemplo `-DCMAKE_INSTALL_PREFIX="$HOME/.local"`, e execute `cmake --install build` sem `sudo`. O aplicativo instalado é iniciado pelo comando `rabiska`, desde que o diretório `bin` do prefixo esteja no `PATH`.

## Android privado (em desenvolvimento)

O build automatizado produz um APK debug para **armeabi-v7a**, ABI escolhida para o primeiro teste no Samsung Galaxy A01 SM-A015M a partir dos registros do DayMark que observaram o processo Dart em ARM de 32 bits. Isso não afirma que o sistema operacional inteiro seja exclusivamente 32 bits.

O workflow Android dispara em cada push para `android/a1-private-apk` e disponibiliza o APK debug como artefato do run por 14 dias. A instalação é manual. Não há Play Store, assinatura de release, AAB, sincronização ou promessa de compatibilidade geral. Consulte [o guia de build e validação](docs/android-private-build.md).

O Multilaser M7 3G Plus com Android 8.1/API 27 não atende ao min SDK 28 atual e permanece fora do alvo deste APK. O min SDK não será reduzido para acomodar esse aparelho sem uma decisão técnica separada.

## Dados, configurações e backup

O banco SQLite é criado em `QStandardPaths::AppDataLocation/rabiska.sqlite`. No Linux, o local padrão de dados segue o XDG, normalmente `$XDG_DATA_HOME/Rabiska/rabiska.sqlite` ou `~/.local/share/Rabiska/rabiska.sqlite`.

Tema e favoritos do Índice são preferências locais armazenadas por `QSettings`. No Linux, o arquivo de configuração segue o XDG, normalmente `$XDG_CONFIG_HOME/Rabiska/Rabiska.conf` ou `~/.config/Rabiska/Rabiska.conf`. Favoritos não fazem parte do banco nem do arquivo de exportação.

Faça backup pela função de exportação Markdown do próprio aplicativo e restaure usando a importação. O arquivo exportado contém registros e histórico. Não copie, mova nem apague o banco ou os arquivos auxiliares `-wal` e `-shm` enquanto o Rabiska estiver aberto: o SQLite pode estar usando esses arquivos para manter transações consistentes.

A importação preserva IDs e histórico e pode apontar conflitos quando encontra o mesmo ID com conteúdo divergente. Ela não é sincronização entre dispositivos.

## Licença

O Rabiska é distribuído sob **GPL-3.0-or-later**. O texto integral está em [`LICENSE`](LICENSE).
