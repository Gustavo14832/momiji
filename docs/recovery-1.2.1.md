# Recuperação da versão Momiji TV 1.2.1

## Estado
Esta branch é uma reconstrução parcial, **não uma atualização de produção**. Base: adcc0c225772b487d84304fca36595bccdc1aa0e. O código exato da versão 1.2.1 (d92b41c16865d5bd39c0eb008ab47b80bf206834) não está disponível no repositório. A versão estável deve continuar instalada. O identificador isolado `io.github.gustavo14832.momiji.tv.recovery` evita substituição prematura.

Referência: APK 1.2.1-mibox, código 29, 8.533.971 bytes, SHA-256 `4c5f1ccec1ab47ec90fa87f3f436f77fead9a198fc92608804faf4406c5e2c25`. Identidade de produção `io.github.gustavo14832.momiji.tv`; SHA-256 do certificado `64b03827285befa3d0be43eaaf5c6b295e8b379410f08d015ad1d2e85a509927`. A chave privada nunca deve entrar no Git.

## Reconstrução realizada
- 5735 registros de recursos, 5296 identificadores, 623 XMLs compilados recuperados para inspeção local, não diretamente recompiláveis. 639 textos de configuração padrão. Paleta OLED #000000 / #FF963E.
- Comparação 1.2.0 → 1.2.1: 885 entradas ZIP idênticas, 74 alteradas, 1 nova, nenhuma removida; Vulkan binário idêntico para ambas as ABIs. DEX e núcleo JNI mudaram.
- 2b929c50a343259f857dbd5710df1d83465c6472: paleta, políticas Game Mode, padrões TV, descoberta local, Wi-Fi lock, preferências XEQ/fones, dependências protoc.
- 85c981b288b81dffb6400de8ebdcee19caafc446: foco de áudio, mute/drenagem PCM, sessão AAudio com fallback para saída normal.
- d1cca41d20d02e5b98b153abc47484cc4fb0427c: revisão de conta PSN, proteção de cache, refresh, perfil remoto e bitrate automático sem JNI.
- 8cae57546695440d6c9e3ccf9a082a74465e1da5: tentativas de login e serialização de limpeza de cookies WebView.

## Evidência desta reconstrução
- Host Kotlin: 11/11 contratos sobre PsnAccount.kt (blob a79009ba5574648e86a9748e5948ca144de4d475) e PsnSignInAttempt.kt (blob fe117ad3277eea901003d50626fed2c2f8186b54), com fronteiras simuladas; sem login Sony real.
- Host C: 8/8 contratos de ordenação da recuperação redundante de áudio; base falha 4/8. Código proposto audioreceiver.c blob 7429b1c0c4e68bea22ca172384ed6e73259ff1fe. Não mede qualidade sonora ou latência; sem Opus, rede ou Android.
- O fluxo CI anterior falhou por ausência de protoc. Dependências foram acrescentadas; não se presume sucesso da nova compilação.

## Bloqueios obrigatórios antes da entrega
- Restaurar e testar todas as correções nativas de rede/PSN (ownership, cancelamento, espera, Takion/RUDP, packetstats e feedbacksender), decoder e Surface; equivalência funcional do ciclo de sessão.
- Restaurar integralmente a interface TV original, recursos pt-BR, launcher/banner e foco D-pad; paleta isolada não comprova paridade.
- Testar foco, PCM, troca de rota, AAudio/Oboe, sessão de efeitos, funcionamento real XEQ e HDMI/monitor/caixa na Mi Box. Não assumir efeitos ou ganho de qualidade apenas pela sessão criada.
- Restaurar validação de documentos, ciclo de vida e preferências, e reproduzir a bateria histórica de testes.
- Compilar release ARM64/ARMv7, shrink/lint, verificar assinatura/alinhamento e testar instalação por cima da 1.2.1 mantendo dados.
- Só alterar o identificador de recuperação para o de produção, assinar com a chave original e usar versionCode >29 após passar os critérios de paridade. Nunca publicar a chave.

Até essas etapas estarem comprovadas, não rotular artefatos de CI ou desta branch como 1.2.2 de produção. Não fazer merge automático.

## Segunda etapa: recuperacao de rede, video e controle

- d27142c1aaa72e0268c93b5aef41664325b9a3cb: sincronizacao Takion, contagem de pacotes unicos, limpeza PSN mesmo sem WebSocket.
- ea1b4ddc6d1c45139a79fb8e9d679d52e8266306: validacao de Surface/MediaCodec, propagacao de falhas, troca de Surface, encerramento da thread de saida com espera limitada, serializacao do ciclo PSN e fallback Vulkan.
- 5c5fe1aeb41733b4862462d4db771ab3642bf8a4: RUDP, FEC zero, erros de envio e cancelamento PSN antes do lock da sessao.
- f43df71880b0ffd6db7a0d2bc5dbf208cd825053: propriedade de sockets, fechamento de conexoes nao transferidas e cancelamento no caminho de selecao.
- A fila de snapshots do controle (64 entradas) e o registro de nice efetivo tambem foram reconstruidos.

Teste local nesta etapa: 14/14 cenarios de packetstats, ASan/UBSan com mutexes POSIX e headers de teste; arquivo C conferido com blob Git 1ce889877d59f1286e358fa12b9175c0bd4a0539. Inclui primeira sequencia arbitraria, lacuna, reordenacao, duplicatas, janelas, concorrencia e rollover. O teste nao usa rede real nem mede latencia. Build aprovado na etapa anterior 8b986df15baed9a68cc9a0462f5664cfab00ae98 (run 47238777601); nao comprova os commits posteriores.

Ainda pendentes de equivalencia e validacao: metricas completas (percentis/RTT real versus fallback), detalhes do decoder e dos testes nativos, interface e traducoes integrais, contratos de audio/PSN/Surface e teste na Box. A identidade de recuperacao continua isolada; nenhum APK de producao foi liberado.

## Terceira etapa: audio, TV e metricas

- 23d0d177c4b24cfbbe5937c11a379cfa24ceaa50: verificacao de configure/start do decoder de audio, metadados PCM, encerramento e descarte de sessao que falhou, propriedade de dialogo.
- d403f4ac044d13fa81b3ee9abd74f68c534abe04: reconstrucao da tela inicial com barra lateral, configuracoes TV, marca, banner, icone, foco, refresh PSN e identificacao de rede. Ainda nao comprovada em Android TV real.
- db28a5e2c98234a416e8b78629e049238fcb5088: janela de 256 amostras de fila ate saida do decoder, percentis P95/P99 e idade de amostra, RTT inicial medido separado de fallback. Teste C local 6/6 com ASan/UBSan, sem teste de hardware. Blobs conferidos: recovery-timing.h 3380d6fe90615d42a4fe23051f470974b44870bb, test/recovery-timing.c ac986c19b7f36edeed9fc622643b6522bdc5b834. Este teste foi acrescentado ao CI. Nao equivale a todo o contrato de diagnostico de 94 longs nem a todas as fases da versao de referencia.
- Nesta etapa foram restaurados 168 textos da referencia extraida, mantendo as chaves e a assinatura dos formatos; 1 entradas incompatíveis ficaram intactas. Nao representa a traducao integral de recursos e arrays.

### Compilacoes verificadas

| Commit | GitHub Actions | Resultado |
| --- | --- | --- |
| d27142c1 | [47239615144](https://github.com/Gustavo14832/momiji/actions/runs/47239615144) | Debug aprovado |
| ea1b4ddc | [47239729531](https://github.com/Gustavo14832/momiji/actions/runs/47239729531) | Debug aprovado |
| 5c5fe1ae | [47240340099](https://github.com/Gustavo14832/momiji/actions/runs/47240340099) | Debug aprovado |
| f43df718 | [47240987606](https://github.com/Gustavo14832/momiji/actions/runs/47240987606) | Maven HTTP 429 durante resolucao de dependencias; nao compilou |
| cc397bbc | [47240671292](https://github.com/Gustavo14832/momiji/actions/runs/47240671292) | Debug aprovado, incluindo alteracoes anteriores |

Aprovacao de debug nao demonstra equivalencia com o APK original, desempenho, funcionamento PSN/XEQ, assinatura de release ou persistencia apos update. Os commits posteriores precisam de seu proprio resultado. O perfil alvo continua 1080p60, HEVC SDR, Vulkan Balanced, nitida 25 Mbps, ajuste manual ate 100 Mbps experimental, sem filtros por padrao. Nao aumentar buffers, bitrate ou prioridade arbitrariamente para fingir ganho. O caminho PCM16 continua; sem prova de audio lossless ou 24 bits originarios do PS5. XEQ e candidato a efeitos de sessao, nao garantia de processamento real.

### Decisao de entrega
A branch permanece isolada. Ainda faltam paridade integral dos recursos e da interface, contratos de timing/decoder adicionais, detalhes das correcoes anteriores de transporte e importacao, testes nativos e de ciclo de vida equivalentes, release assinada e ensaio na Mi Box S 3a geracao com PS5 remoto, Ethernet, HDMI e XEQ. Nao promover a 1.2.2 de producao apenas por um build bem sucedido. A referencia estavel 1.2.1 deve permanecer instalada.
