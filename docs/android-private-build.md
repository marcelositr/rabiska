# Build Android privado

Esta é a trilha de build local da A1. O APK é de depuração, para instalação manual no próprio aparelho. Não há publicação, AAB, assinatura de release, serviço remoto ou upload do APK para o GitHub Actions.

## Toolchain fixada

- Qt **6.12.1**, com o kit Android correspondente à ABI confirmada do aparelho e o kit host Linux **gcc_64**.
- Android SDK Platform **37.0** e Build Tools **37.0.0**.
- Android NDK **30.0.16248370**.
- JDK **21**. O Qt 6.12 usa Gradle **9.5.1** e Android Gradle Plugin **9.2.1** no empacotamento. O NDK 30.0.16248370 é a versão indicada pela documentação oficial do Qt 6.12.
- API mínima do aplicativo: **28** (Android 9); compile SDK **37** e target SDK **36** (Android 16).

A documentação de Qt 6.12 lista as ABIs suportadas: arm64-v8a, armeabi-v7a, x86_64 e x86. **Não escolha uma ABI por suposição.** Confirme primeiro o modelo, a versão do Android e a arquitetura do aparelho; depois use o kit Qt que corresponda ao ABI.

| ABI Android | Nome do kit Qt |
| --- | --- |
| arm64-v8a | android_arm64_v8a |
| armeabi-v7a | android_armv7 |
| x86_64 | android_x86_64 |
| x86 | android_x86 |

## Preparar o ambiente

Instale pelo Qt Online Installer o Qt 6.12.1 para Linux desktop (gcc_64) e o kit Android exato da ABI confirmada. Instale também JDK 21 ou superior, Android SDK Command-line Tools e Ninja.

Com o SDK instalado em $HOME/Android/Sdk, instale os componentes fixados:

~~~sh
sdkmanager "platform-tools" "platforms;android-37" "build-tools;37.0.0" "ndk;30.0.16248370"
~~~

Defina os caminhos. Substitua o valor de QT_ANDROID_KIT pelo kit que corresponde à arquitetura confirmada; não copie um exemplo sem conferir o aparelho:

~~~sh
export QT_VERSION=6.12.1
export QT_ROOT="$HOME/Qt"
export QT_HOST_PATH="$QT_ROOT/$QT_VERSION/gcc_64"
export QT_ANDROID_KIT="android_<kit-da-ABI-confirmada>"
export QT_ANDROID_ROOT="$QT_ROOT/$QT_VERSION/$QT_ANDROID_KIT"
export ANDROID_SDK_ROOT="$HOME/Android/Sdk"
export ANDROID_NDK_ROOT="$ANDROID_SDK_ROOT/ndk/30.0.16248370"
~~~

Garanta que JAVA_HOME aponte para o JDK 21 e que $JAVA_HOME/bin e $ANDROID_SDK_ROOT/platform-tools estejam no PATH.

## Configurar e gerar o APK

Execute na raiz do repositório:

~~~sh
BUILD_DIR="build-android-$QT_ANDROID_KIT"

"$QT_ANDROID_ROOT/bin/qt-cmake" \
  -S . -B "$BUILD_DIR" -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTING=OFF \
  -DQT_HOST_PATH="$QT_HOST_PATH" \
  -DANDROID_SDK_ROOT="$ANDROID_SDK_ROOT" \
  -DANDROID_NDK_ROOT="$ANDROID_NDK_ROOT"

cmake --build "$BUILD_DIR" --target apk --parallel
~~~

O alvo apk produz um APK de depuração assinado com a chave de debug local padrão do Android/Gradle. Não configure QT_ANDROID_SIGN_APK, keystore de release nem alvo aab.

Localize o APK e valide o pacote:

~~~sh
APK="$(find "$BUILD_DIR" -type f -name '*.apk' -print -quit)"
test -n "$APK"
unzip -t "$APK"
if ! unzip -Z1 "$APK" | grep -qi 'qsqlite'; then
  echo "Plugin QSQLITE não encontrado no APK." >&2
  exit 1
fi
printf 'APK: %s\n' "$APK"
~~~

## Instalar manualmente

Ative a depuração USB no aparelho, conecte-o e confira que o ADB o reconhece:

~~~sh
adb devices
adb install -r "$APK"
~~~

Na primeira instalação, o Android pode solicitar autorização para instalar aplicativos provenientes do gerenciador de arquivos ou da origem usada para abrir o APK. Não é necessário publicar nem registrar uma conta de desenvolvedor.

## Dados e troca com Linux

O banco e as configurações ficam no armazenamento privado do aplicativo, nos diretórios fornecidos pelo Android/Qt. A importação e a exportação usam o seletor nativo de documentos do Android (Storage Access Framework), fornecido pelo Qt Quick Dialogs no Android. O arquivo Markdown exportado é a ponte manual entre Android e Linux; não há sincronização em segundo plano.

A exportação para uma URI `content://` usa `QSaveFile::setDirectWriteFallback(true)`, pois provedores SAF não expõem um diretório irmão para o arquivo temporário. Nesse caso a gravação é direta e perde a garantia de atomicidade do `QSaveFile`; a exportação para caminho local no Linux mantém a gravação atômica.

## Voltar do Android e rascunho

O Qt 6.12 trata o Back do Android como pedido de navegação para segundo plano, não como evento `Window.onClosing`. O QML usa um `Shortcut` de janela com sequência `Back` enquanto o teclado virtual está visível: esse primeiro Back salva o rascunho e fecha o teclado. O rascunho também é sincronizado quando o teclado fica oculto ou quando o aplicativo perde o foco. Com o teclado já fechado, o próximo Back deixa o Android enviar o aplicativo para segundo plano.

## Checklist no aparelho

- Abrir o Rabiska e confirmar que a captura continua visível com o teclado virtual aberto.
- Digitar um rascunho sem capturar e pressionar Voltar uma vez: o teclado deve fechar, o Rabiska deve continuar aberto e o texto deve permanecer no campo.
- Pressionar Voltar novamente para enviar o app ao segundo plano; reabrir e confirmar que o rascunho ainda está no campo.
- Capturar o rascunho, encerrar e reabrir o aplicativo; confirmar que o registro está no Hoje.
- Exportar Markdown para um local escolhido pelo seletor Android; depois importar esse arquivo e confirmar o resultado.
- Alternar tema, favoritos e as cinco visões; confirmar que os dados permanecem após reiniciar o aplicativo.

## GitHub Actions

.github/workflows/android.yml é separado do CI Linux e só executa por workflow_dispatch. A ABI é uma entrada obrigatória, sem valor padrão. O job compila, verifica a integridade do APK e confirma que o plugin QSQLITE está dentro do pacote; não publica nem envia o APK como artefato.

**Detalhe do GitHub:** o botão de execução manual só fica disponível depois que o arquivo do workflow existir na branch padrão. Como A1 está sendo preparada numa branch isolada, esse botão só aparecerá quando o workflow chegar à branch padrão. O workflow não participa do CI Linux e não o bloqueia.

Para obter o arquivo privado para o aparelho antes disso, faça o build local e a instalação manual acima.

## Decisões de interface derivadas das diretrizes

- Abaixo de 600 dp, a sidebar dá lugar a uma barra inferior com os cinco destinos principais, mantendo a navegação de vistas simples e persistente.
- Os itens da barra usam toda a altura de 80 dp e largura mínima de 48 dp; o campo de captura tem 56 dp de altura. O objetivo é manter áreas de toque confortáveis sem apertar o texto.
- A cápsula do destino ativo usa a cor azul-caneta e cantos arredondados. A transição de seleção usa uma animação curta de 160 ms, sem efeitos decorativos que atrasem a navegação.
- Qt Quick Controls usa o estilo Material na variante Normal, própria para interfaces de toque. As cores de papel, tinta e caneta do Rabiska sobrescrevem a paleta Material. O estilo Material do Qt é uma implementação multiplataforma baseada nas diretrizes Google; não é o tema nativo do Android nem implementa automaticamente todo o Material 3 Expressive.

## Documentação oficial consultada

Material Design 3 / Material 3 Expressive:
- [Navigation bar](https://m3.material.io/components/navigation-bar/overview)
- [Accessible design](https://m3.material.io/foundations/accessible-design/overview)
- [Shape](https://m3.material.io/styles/shape/overview)
- [Motion](https://m3.material.io/styles/motion/overview)

Qt 6.12:
- [Material 3: visão geral e atualizações de 2026](https://m3.material.io/)
- [Material 3 Expressive: novidades e componentes adaptáveis](https://m3.material.io/blog/2026-wrapped)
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
- [Qt Quick Dialogs FileDialog](https://doc.qt.io/qt-6/qml-qtquick-dialogs-filedialog.html)
- [QSaveFile and direct-write fallback](https://doc.qt.io/qt-6.12/qsavefile.html)
- [Qt Android deployment and plugin dependency detection](https://doc.qt.io/qt-6.12/android-deploy-qt-tool.html)
- [Qt Quick Dialogs FileDialog](https://doc.qt.io/qt-6.12/qml-qtquick-dialogs-filedialog.html)
