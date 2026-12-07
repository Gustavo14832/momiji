# Momiji TV 1.2.2 em recuperação

O pacote de teste usa `io.github.gustavo14832.momiji.tv.recovery`, código 30 e versão `1.2.2-recovery`. Ele mantém os dados da instalação estável em outro sandbox. Na candidata é necessário registrar os consoles ou usar o importador de inscrições e fazer o login PSN da própria instalação. A gravação de dados pelo Android durante uma atualização de produção ainda exige ensaio sobre uma cópia autorizada da instalação estável.

## Instalação da 1.2.3-recovery

A versão 1.2.3-recovery (código 31) reúne as mudanças de HEVC direto, resposta do controle, estatísticas de vídeo e descoberta de consoles. Na Mi Box com 1.2.1-mibox, ela aparece como uma segunda instalação. Os dados ficam separados. Para usar os consoles já registrados, exporte as inscrições pelo aplicativo anterior e importe-as no novo. Faça o login da PSN no novo aplicativo. Quem já usa a 1.2.2-recovery assinada com o mesmo certificado pode instalar a versão 31 por cima dela.

## Changelog

- A declaração de relógio usada por `session.c` passou a vir de `chiaki/time.h`. No ARM de 32 bits, a multiplicação de segundos por um milhão agora usa 64 bits desde o primeiro operando.
- O teste de referência ECDH revelou que o backend mbedTLS gerava um novo par depois de importar o par fornecido. A importação verifica a correspondência das chaves e preserva o par anterior se falhar. O teste voltou a passar no mesmo backend usado no Android.
- A espera PSN passou a consumir cada envelope de controle uma vez. Um ACK de outra requisição podia ser lido repetidamente. A etapa usa um prazo monotônico comum e distingue encerramento do WebSocket de ausência das notificações esperadas do console. O log identifica quais notificações chegaram. Os GETs de inspeção que descartavam o resultado foram retirados do caminho de conexão. A causa do incidente observado pelo proprietário ainda requer captura da sessão.
- Os logs de registro, mensagens de controle, RUDP, envelopes PSN e negociação deixaram de imprimir o material de autenticação identificado na auditoria. O pedido de vídeo registra dimensões, FPS, codec e kbit/s.
- O painel Vulkan usa os tempos reais informados pelo driver, mede até 1.200 intervalos e diferencia métricas indisponíveis. A medição da cauda de 0,1% exige pelo menos 1.000 intervalos. O painel mostra a ocupação atual da fila; a frequência dos quadros distintos do jogo precisa de captura externa.
- O áudio agora configura a saída a partir do formato PCM entregue pelo MediaCodec e descarta PCM do formato antigo na troca. O painel distingue o payload de áudio recebido com redundância do Opus útil entregue ao decoder. Os contadores excluem haptics e os cabeçalhos de transporte. A taxa obtida depende da sessão remota.
- A saída de efeitos usa os IDs positivos efetivamente alocados pelo AAudio e limita as tentativas após falha de rota. O fallback preserva reprodução comum. Os ensaios no telefone validaram a sessão de efeitos, frequência e canais. O efeito audível do XEQ precisa de comprovação na saída HDMI da Xiaomi.
- A reconstrução recuperou rótulos, arrays, cartões, identidade das linhas, ícones e contratos do formato de inscrições a partir do APK original. Os testes de conta/cookies, importação de documentos e identidade da lista exercitam o código Kotlin com fronteiras simuladas onde necessário. [Matriz de equivalência](tv-1.2.1-parity.md)

## Perfil inicial para a Mi Box

Use o PS5 por **Jogar longe de casa**, Ethernet na Box, **Nítida** com **100 Mbps solicitados**, **1080p60**, **HEVC SDR com saída direta** e proporção **Ajustar**. Selecione no monitor e na Box um modo Full HD compatível, confira a frequência efetiva e mantenha nitidez extra, redução de banding e upscaling desligados na primeira medição. O teste de negociação serializa os sete valores de 15 a 100 Mbps. O maior valor útil se determina pelo tráfego de vídeo montado, perda, recuperação, intervalos de apresentação e inspeção da mesma cena nas duas casas.

Mantenha a taxa PCM produzida pelo decoder, a saída HDMI do monitor e o preset habitual do XEQ. O caminho de produção do áudio usa Opus, PCM16 e Oboe. Converter esse PCM para um formato maior na saída não restaura precisão. A API de libopus oferece decodificação float, mas trocar o decoder, medir o custo e demonstrar uma vantagem nessa rota é trabalho experimental. [API oficial do decoder Opus](https://opus-codec.org/docs/opus_api-1.5/group__opus__decoder.html)

A categoria de jogo, os pedidos de prioridade e o caminho Vulkan dependem do Android e do driver. Observe componente, valores de formato, prioridade efetiva e apresentação. A ficha da Xiaomi especifica o produto; ela não informa quais opções proprietárias de MediaCodec esse firmware aceita. [Especificação Xiaomi](https://www.mi.com/global/product/xiaomi-tv-box-s-3rd-gen/specs/) · [Tempos de apresentação Vulkan](https://docs.vulkan.org/refpages/latest/refpages/source/VK_GOOGLE_display_timing.html)

## Reprodução e instalação de teste

O workflow `audio-xeq-compile.yml` prepara os submódulos, roda as suítes host e compila Debug e Release. O Android Gradle Plugin executa R8, shrinkResources e lintVital da variante de release. O CI produz um APK Release sem assinatura. Para ensaiar o release, use a cópia de recuperação assinada com certificado de teste, valide-a e instale-a pelo nome de arquivo. O Android deve mostrar um aplicativo separado. Se o Android informar conflito de assinatura, preserve as instalações existentes.

```sh
python3 scripts/verify-tv-update.py reference Momiji-TV-1.2.1-mibox.apk --tools "$ANDROID_HOME/build-tools/36.0.0"
python3 scripts/verify-tv-update.py recovery candidata-assinada.apk --tools "$ANDROID_HOME/build-tools/36.0.0" --recovery-cert "$SHA256_CERT_TESTE"
adb -s "$SERIAL_DA_BOX" install -r candidata-assinada.apk
```

O verificador confere pacote, versão, sinalizador depurável, ZIP e segmentos ELF dos binários das duas ABIs. O modo de produção exige o APK anterior confirmado por hash e o certificado original. O backup do código inclui um Git bundle e uma árvore offline com as revisões fixadas dos submódulos. Execute `scripts/backup-tv-source.sh /diretorio/de/backup` no clone publicado. [Alinhamento Android de 16 KB](https://developer.android.com/guide/practices/page-sizes) · [Verificação de assinaturas](https://developer.android.com/tools/apksigner)

Para avaliar o perfil, siga o ensaio A/B e B/A com a mesma cena, registre a alternância XEQ desligado/ligado/desligado e repita em uma sessão de horas. A promoção a produção depende de login real, D-pad, cores/HDMI, estabilidade PSN, funcionamento do XEQ, preservação das preferências e instalação sobre a 1.2.1 com a assinatura original. [Ensaio na Mi Box](ensaio-mi-box.md)
