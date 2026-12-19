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

Ainda não há sincronização, contas, anexos, notificações, versão Android ou pacotes binários oficiais. Linux primeiro, Android depois: a implementação disponível agora é para Linux desktop.

A especificação funcional está em [`docs/specification.md`](docs/specification.md); decisões técnicas e de produto estão em [`docs/decisions.md`](docs/decisions.md).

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

## Requisitos

- Linux com ambiente gráfico e suporte a Qt Quick.
- CMake 3.21 ou mais recente.
- Ninja.
- Compilador C++20.
- Qt 6.4 ou mais recente, com Quick, Sql e Test.
- Módulo SQL SQLite do Qt e módulos QML usados pela interface.

No Debian/Ubuntu, as dependências de desenvolvimento e runtime usadas pela CI podem ser instaladas com:

```sh
sudo apt install cmake ninja-build g++ qt6-base-dev qt6-declarative-dev \
  qt6-declarative-dev-tools qt6-tools-dev qt6-tools-dev-tools \
  libqt6sql6-sqlite qml6-module-qtquick qml6-module-qtquick-controls \
  qml6-module-qtquick-layouts qml6-module-qtquick-dialogs \
  qml6-module-qtquick-templates qml6-module-qtquick-window \
  qml6-module-qtqml-workerscript
```

Os nomes dos pacotes variam entre distribuições. No openSUSE, instale os pacotes de desenvolvimento do Qt 6 para Quick, SQL, Declarative e Test, além do plugin SQLite, Ninja e dos módulos QML correspondentes.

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

## Dados, configurações e backup

O banco SQLite é criado em `QStandardPaths::AppDataLocation/rabiska.sqlite`. No Linux, o local padrão de dados segue o XDG, normalmente `$XDG_DATA_HOME/Rabiska/rabiska.sqlite` ou `~/.local/share/Rabiska/rabiska.sqlite`.

Tema e favoritos do Índice são preferências locais armazenadas por `QSettings`. No Linux, o arquivo de configuração segue o XDG, normalmente `$XDG_CONFIG_HOME/Rabiska/Rabiska.conf` ou `~/.config/Rabiska/Rabiska.conf`. Favoritos não fazem parte do banco nem do arquivo de exportação.

Faça backup pela função de exportação Markdown do próprio aplicativo e restaure usando a importação. O arquivo exportado contém registros e histórico. Não copie, mova nem apague o banco ou os arquivos auxiliares `-wal` e `-shm` enquanto o Rabiska estiver aberto: o SQLite pode estar usando esses arquivos para manter transações consistentes.

A importação preserva IDs e histórico e pode apontar conflitos quando encontra o mesmo ID com conteúdo divergente. Ela não é sincronização entre dispositivos.

## Licença

O Rabiska é distribuído sob **GPL-3.0-or-later**. O texto integral está em [`LICENSE`](LICENSE).
