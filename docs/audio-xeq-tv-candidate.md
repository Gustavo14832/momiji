# Momiji TV: experimental audio recovery / XEQ integration

**Status: source candidate only; NOT the installed Momiji TV 1.2.1 (versionCode 29).**

This branch begins at `twilight/remote-hevc-vulkan` (`adcc0c225772b487d84304fca36595bccdc1aa0e`). The customized TV release 1.2.1 (source commit `d92b41c16865d5bd39c0eb008ab47b80bf206834`) was not published and its sources are not available in GitHub. **Do not build this branch and distribute its APK as a drop-in replacement**: the missing video/PSN/lifecycle/UI fixes need to be recovered and rebased first.

## Scope

- `lib/src/audioreceiver.c`: process received prior-frame redundant audio units before newer source units, retaining haptics source-first ordering. A host contract using eight cases passed for this change; it uses opaque labels, not real Opus/PS5 audio.
- `android/app/src/main/cpp/audio-output.cpp`: for TV with external-effects preference enabled, request a real AAudio effects session on API 28+, query the effective ID after starting, and fall back to ordinary playback when effect allocation fails. Keep PCM 16-bit, actual sample rate/channels, Shared and LowLatency requests; do **not** claim 24/32-bit fidelity or zero additional delay.
- `android/app/src/main/java/com/metallic/chiaki/session/ExternalAudioEffects.kt`: open/close Android audio effect control session broadcast with effective ID and package name. A broadcast is NOT proof XEQ is actually applying an effect. Periodically reconcile changes while the stream exists and close on shutdown.
- Preference `audio_external_effects_xeq`: default enabled on TV, disabled otherwise; can be turned off to compare A/V sync. Existing choices are preserved.

## Why this is conditional

Android does not guarantee effects capability on every backend; Oboe notes OpenSL ES limitations. Effect-compatible AAudio sessions can add latency. Use the **actual session ID**, never 0/NONE. XEQ must be installed, set up to process the application session, and tested with the HDMI-to-monitor-to-analog-speaker route on the Mi Box.

No hidden EQ, compressor, resampling to 96 kHz, invented high-resolution bit depth, or elevated CPU/GPU permission is included.

## Required pre-release checks

1. Recover the **exact Momiji TV 1.2.1 source**, compare source and build configuration, and replay these changes on top without discarding previous network/PSN/video fixes.
2. Re-run the eight audio unit-order contracts and the original C/Android test suites.
3. Compile Kotlin/JNI and both ARM ABIs against pinned Android SDK/NDK/Oboe. GitHub Actions workflow `audio-xeq-compile.yml` is provided, but has not been observed passing.
4. Test `XEQ off → on → off`, stream open/close/reconnect, monitor HDMI playback, route changes, OpenSL fallback and native decoder errors on a real Mi Box.
5. Measure audio underruns and A/V delay with identical PSN and video profile. Effects may raise delay.
6. Build and sign only after checks, using **the private existing TV key outside source control**, the same `io.github.gustavo14832.momiji.tv` package, `versionCode > 29`, and verify `adb install -r` over 1.2.1.

**Do not commit signing keystores, secrets, or PSN tokens.**

## Test evidence (host)

Re-run on local patch fixture `Momiji-audio-XEQ-estudo-e-proposta.zip`:

```text
VARIANT: baseline
SUMMARY: baseline; missing_order_contracts=4/8
VARIANT: proposal
SUMMARY: proposal; missing_order_contracts=0/8
```

Cases: no-loss, one missing source with previous redundancy, burst redundancy, duplicate/old packets, startup padding, 16-bit sequence wrap, sources without redundancy, haptics unchanged.

Tests cover *frame order*, not actual decoder audio quality, HDMI/XEQ compatibility, or device-level latency.

## Reprodução na candidata de recuperação

O receptor real entrega redundância útil antes das fontes atuais e conserva a ordem prévia de haptics. Os oito casos usam marcadores, incluem perda, duplicação, reordenação e volta do contador de 16 bits. No Termux com Clang e ASan/UBSan passaram 8/8. Ao substituir apenas `audioreceiver.c` pelo arquivo de `adcc0c22`, passaram 4/8. A fila PCM completou 50 ciclos de troca com fragmentos parcialmente escritos e lidos.

```sh
cc -std=gnu11 -O1 -g -fsanitize=address,undefined -Ilib/include \
  test/recovery-audio-order.c lib/src/audioreceiver.c lib/src/log.c \
  lib/src/thread.c lib/src/time.c lib/src/packetstats.c -pthread -o ./audio-order
./audio-order
c++ -std=c++17 -fsanitize=address,undefined -Iandroid/app/src/main/cpp \
  test/recovery-pcm-queue.cpp -o ./pcm-queue
./pcm-queue
```

O decoder consulta os metadados de saída do MediaCodec e abre Oboe com os canais e a taxa do PCM entregue. Um novo formato reinicia a fila antes do primeiro quadro, inclusive para uma nova instância do decoder. O tamanho válido vem de `AMediaCodecBufferInfo.size`. A representação interna continua PCM16. [Referência NDK](https://developer.android.com/ndk/reference/group/media#amediacodec_getoutputbuffer) e [contrato de formato Android](https://developer.android.com/reference/android/media/MediaFormat#KEY_PCM_ENCODING).

A execução do decoder de sistema no Samsung SM-A505F, Android API 33, usou 20 unidades Opus de silêncio de 20 ms em cada configuração. Para o cabeçalho de 48 kHz, o codec produziu 19.200 amostras mono e 38.400 estéreo. Para o cabeçalho estéreo de 24 kHz, o codec produziu 38.400 amostras a **48 kHz**. A revisão anterior reportava 24 kHz ao estágio de saída nesse terceiro caso, duplicando a duração nominal do mesmo PCM. A candidata passou nos três casos com ASan/UBSan, incluindo recriação do codec. O teste chama o decoder por seus callbacks de sessão e captura PCM na memória. A rota HDMI, os efeitos externos, a qualidade sonora percebida, a sessão PSN e a latência na TV Box continuam pendentes de medição.

```sh
# Termux no dispositivo Android
clang -std=gnu11 -O1 -g -fsanitize=address,undefined \
  -Iandroid/app/src/main/cpp -Ilib/include test/android-audio-decoder.c \
  android/app/src/main/cpp/audio-decoder.c lib/src/log.c lib/src/thread.c \
  lib/src/time.c -pthread -lmediandk -o ./audio-device
timeout 15 ./audio-device
```

## Saída AAudio com a sessão de efeitos no Android

No SM-A505F/API 33, um ensaio nativo da saída Oboe real reproduziu comportamento indefinido ao ler o ID de efeitos positivo. A revisão de Oboe fixada representava IDs com um enum C++ de faixa insuficiente. A configuração CMake gera no diretório de build o cabeçalho com o tipo subjacente `int32_t` e o utiliza tanto no Oboe quanto no consumidor JNI. A revisão do submódulo continua reproduzível. Com ASan e UBSan configurado para encerrar no primeiro erro, passaram seis aberturas de saída AAudio a 48 kHz e PCM16. Os perfis mono/estéreo com integração desligada, ligada e desligada novamente retornaram respectivamente zero, IDs positivos e zero. O ensaio enviou silêncio e exercitou a alocação, a substituição e a liberação da saída. A escuta e o processamento pelo XEQ no HDMI da Xiaomi requerem o dispositivo alvo.

A candidata conserva uma tentativa de reabrir a sessão de efeitos após a primeira desconexão que tinha ID válido. Se houver nova desconexão, tenta reprodução comum e respeita o roteamento explícito. Desconexões repetidas encerram a tentativa automática até mudar a rota ou o formato. O teste C++ da política percorre as transições em simulação. Os totais de quadros PCM preenchidos com silêncio e de amostras descartadas por fila cheia passam a ser registrados ao encerrar cada sessão, incluindo a partida. Esses contadores medem a fila do aplicativo. Para medir um xrun do driver, latência A/V ou atraso analógico, é necessário observar a saída real.

```sh
# No Termux com os compiladores, CMake, Ninja e o submódulo Oboe disponíveis
git submodule update --init android/app/src/main/cpp/oboe
cmake -S test/android-audio-device -B build-audio-device -G Ninja \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_C_FLAGS='-fsanitize=address,undefined -fno-sanitize-recover=undefined' \
  -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-sanitize-recover=undefined'
cmake --build build-audio-device
timeout 20 build-audio-device/audio-effects
c++ -std=c++17 -Iandroid/app/src/main/cpp test/recovery-audio-reconnect.cpp -o ./audio-reconnect
./audio-reconnect
```
