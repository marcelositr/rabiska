# Build Android privado

Esta é a trilha de build privada A1. O objetivo é gerar um APK de depuração para instalação manual e validação no Samsung Galaxy A01 SM-A015M. Não há publicação, AAB, assinatura de release, serviço remoto, Play Store ou sincronização.

## Alvo confirmado

- Aparelho inicial: Samsung Galaxy A01 SM-A015M.
- Android: 12 (API 31), conforme firmware registrado no DayMark.
- ABI selecionada: **armeabi-v7a**, coerente com o processo Dart observado em `android_arm` nos testes do DayMark. Isso não afirma que o sistema operacional inteiro seja exclusivamente 32 bits.
- Kit Qt: **6.12.1 / android_armv7**; ferramentas host Linux **gcc_64**.
- API mínima do aplicativo: **28** (Android 9); compile SDK **36** e target SDK **36**.
- O Multilaser M7 3G Plus (Android 8.1/API 27) não atende ao min SDK 28 e não faz parte deste alvo. Não reduzir o min SDK sem decisão separada.

## Toolchain fixada

- Qt **6.12.1**, kit Android `android_armv7` e kit host Linux `gcc_64`.
- Android SDK Platform **36.0** e Build Tools **36.0.0**.
- Android NDK **30.0.16248370**.
- JDK **21**. O Qt 6.12 usa Gradle **9.5.1** e Android Gradle Plugin **9.2.1** no empacotamento.

## Build automatizado

O workflow [Android private APK](../.github/workflows/android.yml) dispara em cada push para a branch `android/a1-private-apk`. Ele é separado do workflow Linux e não é dependência nem pré-requisito do CI Linux.

O job configura Qt 6.12.1 para `android_armv7`, compila o alvo `apk`, inspeciona o pacote e publica o APK debug como artefato privado do run por 14 dias. O artefato contém:

- `Rabiska-debug-armeabi-v7a.apk`
- `SHA256SUMS`

O APK usa a chave debug efêmera do ambiente de build. Não configure keystore de release, `QT_ANDROID_SIGN_APK` nem alvo `aab`.

## Inspeção obrigatória do APK

O workflow falha se qualquer verificação abaixo não passar:

- Integridade ZIP do pacote.
- Plugin Qt SQL **QSQLITE** presente no APK.
- Manifesto empacotado sem permissões amplas de armazenamento ou acesso geral à mídia (`READ_EXTERNAL_STORAGE`, `WRITE_EXTERNAL_STORAGE`, `MANAGE_EXTERNAL_STORAGE` e permissões `READ_MEDIA_*`). O manifesto usa `tools:node="remove"` para excluir `WRITE_EXTERNAL_STORAGE`, que pode ser herdada dos metadados de dependência do Qt Core.
- Ícone de launcher presente no pacote e referência `ic_rabiska` no manifesto.
- `android:windowSoftInputMode="adjustResize"` presente no manifesto compilado.
- Pelo menos uma Activity exportada, necessária para o launcher.
- SHA-256 calculado para o APK final.

O manifesto-fonte em `android/AndroidManifest.xml` usa o seletor SAF e remove explicitamente `WRITE_EXTERNAL_STORAGE` durante a fusão dos manifestos. O Qt pode inserir essa permissão automaticamente a partir das dependências do módulo; a regra de remoção preserva as demais permissões padrão. A validação automatizada usa `aapt` no APK já empacotado, porque o Qt e o Gradle podem acrescentar metadados durante o deploy.

## Instalação manual

1. Baixe o artefato `Rabiska-debug-armeabi-v7a` na seção Artifacts do run concluído do GitHub Actions.
2. Extraia o ZIP e confira o APK contra o arquivo `SHA256SUMS`.
3. Ative a depuração USB no Galaxy A01, conecte-o e confirme que o ADB o reconhece.
4. Instale o APK debug. Se atualizar uma instalação anterior assinada com outra chave, desinstale-a primeiro; isso apaga os dados locais do aplicativo.
5. Abra o Rabiska e valide captura, teclado virtual, botão Voltar, persistência do rascunho e reinicialização.

A primeira instalação pode exigir autorização para instalar aplicativos provenientes da origem usada para abrir o APK. Não é necessário publicar nem registrar uma conta de desenvolvedor.

## Dados e troca Markdown com Linux

O banco e as configurações ficam no armazenamento privado do aplicativo, nos diretórios fornecidos pelo Android/Qt. A importação e a exportação usam o seletor nativo de documentos do Android (Storage Access Framework). O arquivo Markdown é a ponte manual entre Android e Linux; não há sincronização em segundo plano.

A exportação para uma URI `content://` usa `QSaveFile::setDirectWriteFallback(true)`, pois provedores SAF não expõem um diretório irmão para o arquivo temporário. Nesse caso a gravação é direta e perde a garantia de atomicidade do `QSaveFile`; a exportação para caminho local no Linux mantém a gravação atômica.

## Checklist de aceitação em aparelho físico

Os itens abaixo são testes manuais. O workflow pode validar o pacote, mas não consegue operar o telefone físico. Marque cada item somente depois de executá-lo no Galaxy A01.

### Instalação e uso

- [ ] Instalar o APK debug no Galaxy A01 SM-A015M com Android 12.
- [ ] Abrir o Rabiska e confirmar que a captura fica visível com o teclado virtual aberto.
- [ ] Digitar um rascunho sem capturar e pressionar Voltar uma vez: o teclado fecha, o Rabiska permanece aberto e o texto continua no campo.
- [ ] Pressionar Voltar novamente para enviar o app ao segundo plano; reabrir e confirmar que o rascunho permanece.
- [ ] Capturar o rascunho, encerrar e reabrir o aplicativo; confirmar o registro em Hoje.
- [ ] Alternar tema, favoritos e as cinco visões; reiniciar e confirmar a persistência.

### Troca Linux → Android

- [ ] No Linux, exportar os dados para um arquivo Markdown novo, por exemplo `rabiska-linux-to-android.md`.
- [ ] Transferir esse arquivo ao Galaxy A01 sem alterar o original.
- [ ] No Android, importar o arquivo pelo seletor SAF.
- [ ] Conferir registros, IDs, conteúdo e histórico importados.

### Troca Android → Linux

- [ ] No Android, exportar para um **arquivo novo**, por exemplo `rabiska-android-to-linux.md`; não sobrescrever o arquivo de origem nem um backup existente.
- [ ] Transferir o arquivo novo para o Linux.
- [ ] No Linux, importar o Markdown em uma cópia de teste do banco ou em um perfil de teste.
- [ ] Conferir registros, IDs, conteúdo e histórico importados.
- [ ] Registrar qualquer conflito de ID/conteúdo e confirmar que o arquivo exportado continua intacto.

### Resultado manual

- Data do teste: pendente.
- Aparelho/Android: Galaxy A01 SM-A015M / Android 12.
- Resultado instalação/uso: pendente de execução física.
- Resultado Linux → Android: pendente de execução física.
- Resultado Android → Linux: pendente de execução física.

Não declarar a aceitação Android completa até todos os itens manuais passarem.

## Decisões de interface derivadas das diretrizes

- Abaixo de 600 dp, a sidebar dá lugar a uma barra inferior com os cinco destinos principais, mantendo a navegação de vistas simples e persistente.
- Os itens da barra usam toda a altura de 80 dp e largura mínima de 48 dp; o campo de captura tem 56 dp de altura.
- A cápsula do destino ativo usa a cor azul-caneta e cantos arredondados. A transição de seleção usa uma animação curta de 160 ms.
- Qt Quick Controls usa o estilo Material na variante Normal, própria para interfaces de toque. As cores de papel, tinta e caneta do Rabiska sobrescrevem a paleta Material. O estilo Material do Qt é uma implementação multiplataforma baseada nas diretrizes Google; não é o tema nativo do Android nem implementa automaticamente todo o Material 3 Expressive.

## Documentação oficial consultada

Material Design 3 / Material 3 Expressive:
- [Navigation bar](https://m3.material.io/components/navigation-bar/overview)
- [Accessible design](https://m3.material.io/foundations/accessible-design/overview)
- [Shape](https://m3.material.io/styles/shape/overview)
- [Motion](https://m3.material.io/styles/motion/overview)

Qt 6.12:
- [Qt 6.12.1 Released](https://www.qt.io/blog/qt-6.12.1-released)
- [Qt for Android](https://doc.qt.io/qt-6.12/android.html)
- [Android Platform Notes: Back Key and Back Gesture](https://doc.qt.io/qt-6.12/android-platform-notes.html)
- [Qt for Android Prerequisites](https://doc.qt.io/qt-6.12/android-configure-dev-environment.html)
- [Qt 6.12 Android platform and ABI support](https://doc.qt.io/qt-6.12/supported-platforms.html)
- [Building Qt for Android Projects from Command Line](https://doc.qt.io/qt-6.12/android-building-projects-from-commandline.html)
- [Deploying an Application on Android](https://doc.qt.io/qt-6.12/deployment-android.html)
- [Material Style for Qt Quick Controls](https://doc.qt.io/qt-6.12/qtquickcontrols-material.html)
- [Qt Quick Controls Styles](https://doc.qt.io/qt-6.12/qtquickcontrols-styles.html)
- [QFile and Android content URIs](https://doc.qt.io/qt-6.12/qfile.html)
- [Qt Quick Dialogs FileDialog](https://doc.qt.io/qt-6.12/qml-qtquick-dialogs-filedialog.html)
- [QSaveFile and direct-write fallback](https://doc.qt.io/qt-6.12/qsavefile.html)
- [Qt Android deployment and plugin dependency detection](https://doc.qt.io/qt-6.12/android-deploy-qt-tool.html)
